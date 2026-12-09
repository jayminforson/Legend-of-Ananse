# Fetch the Kaggle job's log (and, with --files, its output files) without the bulky repo folder.
import sys, os, json, urllib.request
from kagglesdk import KaggleClient
from kagglesdk.kernels.types.kernels_api_service import ApiListKernelSessionOutputRequest
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
with KaggleClient() as c:
    r = ApiListKernelSessionOutputRequest(); r.user_name = 'boatengkissibenjamin'; r.kernel_slug = 'ananse-creatures-3d'
    o = c.kernels.kernels_api_client.list_kernel_session_output(r)
    log = o.log or ''
    try:
        log = ''.join(x.get('data', '') for x in json.loads(log))
    except Exception:
        pass
    open(os.path.join(out, 'run.log'), 'w').write(log)
    for f in (o.files or []):
        if "--files" in sys.argv and not f.file_name.startswith("Hunyuan3D-2/"):
            urllib.request.urlretrieve(f.url, os.path.join(out, os.path.basename(f.file_name)))
            print("GOT", f.file_name)
