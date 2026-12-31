"""GodForge Studio importer for Blender 4.0 and newer."""
bl_info = {"name": "GodForge Studio", "author": "GodForge Studio", "version": (0, 1, 0), "blender": (4, 0, 0),
           "location": "File > Import > GodForge character (.glb)", "description": "Imports characters exported by GodForge Studio",
           "category": "Import-Export"}
import bpy
from bpy.props import BoolProperty, StringProperty
from bpy_extras.io_utils import ImportHelper
from . import core


class GODFORGE_OT_import(bpy.types.Operator, ImportHelper):
    bl_idname = "import_scene.godforge"
    bl_label = "Import GodForge character"
    bl_options = {"UNDO"}
    filename_ext = ".glb"
    filter_glob: StringProperty(default="*.glb", options={"HIDDEN"})
    in_place: BoolProperty(name="Add in-place actions", default=True, description="Also create a copy of each action without horizontal root motion")

    def execute(self, context):
        try:
            arm, _ = core.build(self.filepath, self.in_place, context)
        except Exception as e:
            self.report({"ERROR"}, str(e))
            return {"CANCELLED"}
        self.report({"INFO"}, "Imported " + (arm.name if arm else "model"))
        return {"FINISHED"}


def menu(self, context):
    self.layout.operator(GODFORGE_OT_import.bl_idname, text="GodForge character (.glb)")


def register():
    bpy.utils.register_class(GODFORGE_OT_import)
    bpy.types.TOPBAR_MT_file_import.append(menu)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu)
    bpy.utils.unregister_class(GODFORGE_OT_import)


if __name__ == "__main__":
    register()
