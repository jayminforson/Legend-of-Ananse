# Kaggle GPU job: Qwen-Image-Edit-2509 (Apache-2.0) turns each concept image into clean model sheets:
# neutral A-pose front + back with empty hands, and each held prop on its own. Outputs /kaggle/working/sheets/*.png
import os, subprocess, sys, glob, time, json, traceback
def sh(c):
    print(">>", c, flush=True); return subprocess.run(c, shell=True).returncode
t0 = time.time()
sh("nvidia-smi --query-gpu=name,memory.total --format=csv")
sh("pip install -q -U git+https://github.com/huggingface/diffusers 'transformers>=4.51' accelerate gguf bitsandbytes peft")
import torch
import torch.nn.functional as F
_sdpa = F.scaled_dot_product_attention
def _chunked(query=None, key=None, value=None, attn_mask=None, dropout_p=0.0, is_causal=False, scale=None, **kw):
    q, k, v = query, key, value
    if is_causal or q.shape[-2] <= 1536:
        return _sdpa(q, k, v, attn_mask=attn_mask, dropout_p=dropout_p, is_causal=is_causal, scale=scale, **kw)
    outs = []
    for i in range(0, q.shape[-2], 1024):
        m = attn_mask
        if m is not None and m.dim() >= 2 and m.shape[-2] > 1:
            m = m[..., i:i + 1024, :]
        outs.append(_sdpa(q[..., i:i + 1024, :], k, v, attn_mask=m, dropout_p=dropout_p, scale=scale, **kw))
    return torch.cat(outs, dim=-2)
F.scaled_dot_product_attention = _chunked
from PIL import Image
from huggingface_hub import list_repo_files, hf_hub_download
from diffusers import QwenImageEditPlusPipeline, QwenImageTransformer2DModel, GGUFQuantizationConfig
from transformers import Qwen2_5_VLForConditionalGeneration, BitsAndBytesConfig
print("setup secs", int(time.time() - t0), "bf16?", torch.cuda.is_bf16_supported(), flush=True)
DT = torch.bfloat16
files = list_repo_files("QuantStack/Qwen-Image-Edit-2509-GGUF")
gg = [f for f in files if f.endswith(".gguf")]; print(gg, flush=True)
pick = next((f for q in ("Q4_K_S", "Q4_0", "Q3_K_M") for f in gg if q in f), gg[0]); print("using", pick, flush=True)
tr = QwenImageTransformer2DModel.from_single_file(hf_hub_download("QuantStack/Qwen-Image-Edit-2509-GGUF", pick),
        quantization_config=GGUFQuantizationConfig(compute_dtype=DT), torch_dtype=DT,
        config="Qwen/Qwen-Image-Edit-2509", subfolder="transformer")
te = Qwen2_5_VLForConditionalGeneration.from_pretrained("Qwen/Qwen-Image-Edit-2509", subfolder="text_encoder",
        quantization_config=BitsAndBytesConfig(load_in_4bit=True, bnb_4bit_quant_type="nf4", bnb_4bit_compute_dtype=DT), torch_dtype=DT, device_map={"": 1})
pipe = QwenImageEditPlusPipeline.from_pretrained("Qwen/Qwen-Image-Edit-2509", transformer=tr, text_encoder=te, torch_dtype=DT)
STEPS = 40; CFG = 4.0
try:
    pipe.load_lora_weights("lightx2v/Qwen-Image-Lightning", weight_name="Qwen-Image-Edit-2509/Qwen-Image-Edit-2509-Lightning-8steps-V1.0-bf16.safetensors")
    STEPS = 8; CFG = 1.0; print("lightning lora on", flush=True)
except Exception as e:
    print("no lora:", e, flush=True)
TE = pipe.text_encoder
pipe.transformer.to("cpu")
from diffusers.pipelines.qwenimage.pipeline_qwenimage_edit_plus import calculate_dimensions
KEEP = ("Keep the face, skin tone, hairstyle, body build, clothing, cloth patterns, jewellery, markings and all colours exactly as in the image. "
        "Plain flat light-grey background, soft even shadowless studio lighting, crisp sharp detail, full body visible from head to feet, nothing cropped.")
POSE = "standing straight in a neutral A-pose: arms held straight down and slightly away from the body at about 30 degrees, palms open, hands empty, feet a little apart. "
JOBS = json.load(open(glob.glob("/kaggle/input/**/sheets_jobs.json", recursive=True)[0]))
ONLY = [s for s in os.environ.get("ONLY", "Onini").split(",") if s]
os.makedirs("/kaggle/working/sheets", exist_ok=True)
# Phase 1: encode every prompt with the text encoder alone on GPU 1
work = []
for name, job in JOBS.items():
    if ONLY and name not in ONLY: continue
    src = glob.glob(f"/kaggle/input/**/{job.get('src', name)}.jpg", recursive=True)
    if not src: print("missing", name, flush=True); continue
    img = Image.open(src[0]).convert("RGB"); img.thumbnail((896, 896))
    who = job.get("who", "the character"); pose = job.get("pose", POSE); rm = job.get("remove", "anything held in the hands")
    prompts = {"front": f"Turn this into a character model-sheet view of {who}, facing the camera, {pose}Remove {rm}. {KEEP}",
               "back": f"Show {who} seen from directly behind, back to the camera, {pose}Remove {rm}. {KEEP}"}
    for i, p in enumerate(job.get("props", [])):
        prompts[f"prop{i}"] = f"Show only {p}, by itself, upright and centred, whole object visible, with no person and no hands. Keep its exact shape, materials, carvings and colours. Plain flat light-grey background, soft even lighting, crisp detail."
    if "front_prompt" in job: prompts["front"] = job["front_prompt"]
    for k in job.get("skip", []): prompts.pop(k, None)
    cw, ch = calculate_dimensions(384 * 384, img.width / img.height)
    cimg = pipe.image_processor.resize(img, ch, cw)
    for kind, prompt in prompts.items():
        with torch.no_grad():
            pe, pm = pipe.encode_prompt(prompt=prompt, image=[cimg], device=torch.device("cuda:1"))
        work.append((name, kind, img, pe.cpu(), pm.cpu() if pm is not None else None))
        torch.cuda.empty_cache()
print("encoded", len(work), flush=True)
pipe.text_encoder = None; del TE, te; import gc; gc.collect(); torch.cuda.empty_cache()
# Phase 2: transformer split 50/50 across the two GPUs
pipe.transformer.to("cuda:0"); pipe.vae.to("cuda:0")
def _mv(x, d):
    if torch.is_tensor(x): return x.to(d)
    if isinstance(x, (list, tuple)): return type(x)(_mv(y, d) for y in x)
    if isinstance(x, dict): return {k: _mv(v, d) for k, v in x.items()}
    return x
blocks = pipe.transformer.transformer_blocks; half = len(blocks) // 2
for b in blocks[half:]:
    b.to("cuda:1")
    b.register_forward_pre_hook(lambda m, a, k: (_mv(a, "cuda:1"), _mv(k, "cuda:1")), with_kwargs=True)
    b.register_forward_hook(lambda m, a, o: _mv(o, "cuda:0"))
torch.cuda.empty_cache(); pipe.vae.enable_tiling()
sh("nvidia-smi --query-gpu=name,memory.used --format=csv")
for name, kind, img, pe, pm in work:
    try:
        t = time.time()
        out = pipe(image=[img], prompt_embeds=pe.to("cuda:0"), prompt_embeds_mask=(pm.to("cuda:0") if pm is not None else None),
                   num_inference_steps=STEPS, true_cfg_scale=CFG, generator=torch.manual_seed(7),
                   height=1024 if kind.startswith("prop") else 1216, width=768 if kind.startswith("prop") else 832).images[0]
        torch.cuda.empty_cache()
        out.save(f"/kaggle/working/sheets/{name}_{kind}.png")
        print("SHEET", name, kind, int(time.time() - t), "s", flush=True)
    except Exception:
        traceback.print_exc()
print("DONE secs", int(time.time() - t0), flush=True)
