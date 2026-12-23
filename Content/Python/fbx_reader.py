"""Choice of FBX reader for the import scripts."""
import unreal


def use_reader_for(kind):
    """Skinned meshes are read with ufbx, the other reader included in Interchange. The default one rejects the bind
    pose of rigs with a bent ankle ("invalid bind poses... rebound using the time zero pose") and leaves the feet
    rotated around it. Clips and static meshes keep the default reader. Call it right before each import."""
    settings = unreal.get_default_object(unreal.InterchangeFbxTranslatorSettings)
    settings.set_editor_property("use_ufbx_parser", kind == "skeletal")
