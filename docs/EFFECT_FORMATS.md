# Effects
Type 0x51 entries are the nodes of particle effects. A `goProto*` object lists the nodes of one effect. Layout and names were read from the game program and its compute shaders; `particles <archive> [--verbose]` prints them.

## Node
| Offset | Content |
|---|---|
| 0x02 | u16 kind: 0 `PEM_` emitter, 1 `FXG_` mesh, 2 `PDF_` force field, 3 `PTC_` particles |
| 0x18 | 4x4 matrix, places the node in its object |
| 0x58 | mesh name (`FXG_` only) |
| 0x5C | size of the record, counted to the end of the entry |
| 0x68 | number of pointers, followed by their places; the record starts after them |

A pointer is {u32 offset from the record, 0, u32 count}. Emitters and force fields end with their GUID as text. Particles list those GUIDs: emitters at +0x2F0, fields at +0x300, and the names of the meshes they draw at +0x310.

The settings carry the game's own names; the three tables are `kEmitterFields`, `kParticleFields` and `kForceFields` in `src/resources/particles.cpp`. Curves over the lifetime (opacity, scale, twist, velocity, lifetime, glow, distortion) have 16 bytes per point: {index, at, value, interpolation 0 steps / 1 straight / 2 smooth}; the color curve has 24. Points are stored in the order they were made, not sorted.

Flags used by the viewport: +0x20 RenderType (0 sprite, 1 small mesh, 2 ribbon, 3 decal box, 4 mist), +0x14A BlendMode (0 normal, 1 added, 2 solid, 3 premultiplied), +0x14E follows its object, +0x150 lives around the camera, shifted by CameraOffset (+0x154). The winter snow is such an effect: a box 10 m in front of the camera.

Emitters can thin out with distance: +0x88 start distance, +0x8C value there, +0x90 end distance, +0x94 value there; -1 means off. A far limit of -1 on a particle means the camera's own.

## Drawing
GodForge fills the program's 1100-byte record per effect and runs the game's own emission, simulation and drawing shaders.
- Materials of particles have shaders named only by a fingerprint. Their textures count from slot 58.
- A sheet of pictures is described in the texture entry (type 0x8021) at the offset stored at 0x60: {flags, pages, columns, 1/columns, 1/rows}.
- Shader variants come in pairs, n-th vertex with n-th pixel program. Of two one-target programs the longer one draws the color; the shorter writes how far to bend the picture behind: offset x and y, -1 on every other pixel as a counter, distance.
- **Bending** (`posteffectscombined_fullres`): offsets and distances add up; the distance is divided by the count. Of four bend lengths the longest is used that does not fetch something in front of the particle. The game shifts the four steps with a noise picture; GodForge averages four even shifts.

Inferred: BlendMode 3, the sides of the box around the camera (taken along the world's axes), the warm-up before the first picture, pairing by position.

**Against the game:** in the winter house view size, density and color of the flakes agree by eye with a picture of the running game. There is no measured comparison, and other effects have not been compared.

Not drawn: small meshes, ribbons, decal boxes, emitters on meshes and curves, single bursts started by scripts. `render-level` and the viewport count them. Transparent surfaces behind a bending particle are bent too; in the game they are not.

## Export
`export-effect` and packages write settings, curves and links under these names, unnamed values with their offset, and the whole node as hex. No `.efx` is written: nothing converts these effects to Jedi Academy's.
