import unreal, os, traceback
D = os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/scripts")
for f in ("ue_import_chars.py",):
    try:
        exec(open(os.path.join(D, f)).read(), {"__name__": "__main__"}); unreal.log(f"SESSION_OK {f}")
    except Exception:
        unreal.log_error("SESSION_FAIL " + f + "\n" + traceback.format_exc())
unreal.SystemLibrary.quit_editor()
