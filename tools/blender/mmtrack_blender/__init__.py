"""Micro Maniacs track folders (mmtrack) in Blender: import, edit, export, build a mod."""
bl_info = {
    "name": "Micro Maniacs Tracks (mmtrack)",
    "author": "MicroManRecomp",
    "version": (0, 2, 0),
    "blender": (4, 2, 0),
    "location": "3D View > Sidebar > mmtrack",
    "description": "Import Micro Maniacs track folders, edit them and build them as a mod",
    "category": "Import-Export",
}

try:
    import bpy  # noqa: F401
except ImportError:          # convert.py is also used (and tested) without Blender
    bpy = None

if bpy is not None:
    from . import ops

    def register():
        ops.register()

    def unregister():
        ops.unregister()
