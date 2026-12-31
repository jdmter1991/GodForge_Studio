# Blender
`export-blender` writes a GLB, then runs your Blender in the background with `blender/build_blend.py` to produce a `.blend`: armature, meshes, weapons, baked and original textures, actions with in-place copies, and a validation report. `blender/godforge_blender` is the matching add-on.

Checked with Blender 4.1.1 and 5.2.0: 1,249 bones, 108 meshes, 23 materials, no unweighted vertices, no missing images.

Blender's own lighting decides the final look; the base color maps are the same ones the viewport uses.
