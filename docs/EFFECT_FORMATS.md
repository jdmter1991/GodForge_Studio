# Effects
Type 0x51 entries are nodes of Maya-style particle networks: `PEM_` emitters, `PTC_` particles, `PDF_` force fields, `FXG_` emission meshes. A `goProto*` object lists the nodes of one effect. Every node holds a u16 kind at 0x02 (0 PEM, 1 FXG, 2 PDF, 3 PTC) and a 4x4 matrix at 0x18; `FXG_` nodes name their mesh at 0x58.

Decoded: the graph, placement, meshes, materials and textures. **Blocker:** emission, lifetime, force and curve values are stored without names, and no confirmed layout ties them to parameters. They are exported raw, with the whole node as hex.

Status of every effect is therefore *partial*. No `.efx` is written, because it would have to invent those values. Kratos's archive contains 200 effects.
