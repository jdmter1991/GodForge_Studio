# Materials
A material lists textures with slots, parameters with hashed names, a constant block, and its shaders. The first texture slot comes from the material's `StartTexture`; otherwise from the view data's `StartTexture` + 3; otherwise from the largest of 41, 27 and 11 that does not exceed the lowest slot used.

GodForge runs the **original pixel shader** with the original constants, so layered skin, cloth and metal materials are not re-created by hand. Hair, fur and torn cloth use the separate original depth shader for their cut-out. Faces wrinkle with the expression: see RIG_NODES.md.

- Two transparent eye layers (`MAT_04D597AE99CC6530`, `MAT_ABD2C79E5EFDF440`) have no opaque-pass shader and are skipped.
- Effect-only overlays are listed in the export metadata, not exported as surfaces.
- Helheim Zeus and young Kratos have no color texture in the game. They show an 18% grey stand-in until you supply one with a texture set (README), Materials > Replace color or `--color MATERIAL=image`. A project file you open uses only the textures it lists; a texture set is not added to it. `--roughness MATERIAL=image` does the same for roughness.

`bake-material` runs the same shaders in texture space to produce color, normal, AO/roughness/metal and glow maps.

**Live maps in a material.** Header 0x30 to 0xAF: eight 16-byte ids of maps drawn while the game runs; 0xB0: id of the map this material is itself drawn into. The low 3 bits of a texture entry tell its kind: 0 empty, 1 texture file, 2 live map (the number beside it points into the eight ids, and its byte 2 is 103 + that number), 4 rare, unknown (2 cases). Shaders find size and place under the same number in `customRTs`. The maps themselves: LEVELS.md.
