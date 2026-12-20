# Unreal 5.7 editor Python: tone the two hub forge/altar point lights in Lvl_Hub_Art down to a warm ember glow
# without rebuilding the whole art level (ue_env_levels.py build_hub() spawns them with the same values).
# Run in the editor, e.g. UnrealEditor Ananse.uproject -ExecCmds="py <this file>".
import unreal

INTENSITY_CD = 80.0
RADIUS = 500.0
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

les.load_level("/Game/Ananse/Maps/Lvl_Hub_Art")
n = 0
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PointLight):
        lc = a.light_component
        unreal.log_warning(f"HUBFIX {a.get_actor_label()} at {a.get_actor_location()} was {lc.intensity} cd r{lc.attenuation_radius}")
        lc.set_intensity(INTENSITY_CD)
        lc.set_attenuation_radius(RADIUS)
        n += 1
les.save_current_level()
unreal.log_warning(f"HUBFIX set {n} point lights to {INTENSITY_CD} cd, radius {RADIUS}")
