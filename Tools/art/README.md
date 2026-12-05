# Art pipeline (Blender → Unreal)

Everything here is built by script, headless, so any asset can be regenerated or tweaked by editing code.

- Blender 4.5 LTS with the MPFB 2 extension (2.0.18). MPFB output is CC0.
- Design sources: Jaymin's *Character Bible* and *Environment Build Spec for Blender* (project library).

| Script | Builds |
|---|---|
| `alib.py` | Shared helpers: procedural textures, materials, lathe/tube modelling, preview renders |
| `people.py` | MPFB human base with the game-engine rig, painted skin, cloth wrap and skirt |
| `build_ananse.py` | Kweku Ananse (Prologue look) and his hooked staff |
| `build_cast.py` | Hungry ghost, Grave-Keeper, Owuo's Herald, Ntikuma, Onini (`-- ghost/keeper/herald/ntikuma/onini/all`) |
| `build_env.py` | Shared Asante kit (SHR), village and funeral-ground props (VIL), the giant fallen palm (TAN) |
| `preview_scenes.py` | Village diorama and cast lineup renders |
| `export_static.py` | FBX export of every static mesh with `UCX_` convex collision |
| `ue_import_static.py` | Unreal import into `/Game/Environment/<Region>` and `/Game/Ananse/Art/Props`, LODs at 50/25/12 % |
| `ue_export_manny.py` | Exports the template's Manny mesh so characters can be skinned to `SK_Mannequin` |
| `bind_to_manny.py` | Poses a character to Manny's limbs, transfers weights, exports a skeletal FBX for `SK_Mannequin` |
| `commit_art.sh` | Commits art to `art/act1-designs` without touching the shared checkout |

Run any Blender script with `Blender -b -P scripts/<name>.py`. Patterns are generic (spirals, stripes, a snake);
no specific Adinkra symbol is used until the cultural reviewer approves it.
