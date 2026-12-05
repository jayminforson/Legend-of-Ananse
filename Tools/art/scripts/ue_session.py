# One editor session: export Manny, import the static art, then quit.
import unreal, os, traceback
d = os.path.dirname(os.path.abspath(__file__)) if "__file__" in dir() else os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/scripts")
for f in ("ue_export_manny.py", "ue_import_static.py"):
    try:
        exec(open(os.path.join(os.path.expanduser("~/Desktop/Legend of Ananse/ArtSource/scripts"), f)).read(), {"__name__": "__main__"})
        unreal.log(f"SESSION_OK {f}")
    except Exception:
        unreal.log_error("SESSION_FAIL " + f + "\n" + traceback.format_exc())
unreal.SystemLibrary.quit_editor()
