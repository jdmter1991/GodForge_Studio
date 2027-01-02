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
- **Bending** (`posteffectscombined_fullres`): offsets and distances add up; the distance is divided by the count. Of four bend lengths the longest is used that does not fetch something in front of the particle. The game shifts the four steps with a noise picture; GodForge averages sixteen even shifts. Particles give the offset in pixels; the viewport keeps it as strong as in a picture of 1080 lines. Not compared with the running game: close to the camera the blades' heat is strong.

Inferred: BlendMode 3, the sides of the box around the camera (taken along the world's axes), the warm-up before the first picture, pairing by position.

**Against the game:** in the winter house view size, density and color of the flakes agree by eye with a picture of the running game. There is no measured comparison, and other effects have not been compared.

Not drawn: decal boxes, emitters on curves, single bursts started by scripts. Small meshes are read but belong to such bursts: none of 779 in eight areas runs by itself. `render-level` and the viewport count them. Transparent surfaces behind a bending particle are bent too; in the game they are not.

## Ribbons
RenderType 2 uses the sprites' shaders; each particle is one row across the strip, and the simulation writes the rows of a strip one after another.
- Flags at offset 300 of the program's record: bit 12 ribbon, 13 TessellateRibbonWidth (+0x25D), 15 SecondaryAlign 5 to 8, 16 PerParticleLifeSpan, 18 RibbonUVMode (+0x25C) is 2, 27 sorting (never for ribbons), 30 RibbonOpacityRemap (+0x14D). Offset 320 holds a random number shared by the strip.
- 6 corners per row, 18 when the width is divided. Rows come in batches of 64; a full batch hands its last row (three for align 5 and 6) to the next one. `particlepcrepack_cs` puts the batches in order.
- Job flags: 1 oldest batch, 2 newest, 4 sort. 8 is not traced and left off.

## Small meshes
RenderType 1: the names at +0x310 are child objects (`go` + name in lower case) with one model each; every particle picks one of them by chance. The objects are patterns, not part of the place, and are not shown (inferred).

## Effects driven by an animation
Tracks of kind 7 in an animation package change settings of an effect over time.
- The package's table at the offset stored at 0x40 has 32 bytes per track: kind, then at +16 the node's GUID, its text read as four little-endian numbers. The clip's 24-byte states stand in the same order, with the seconds per frame at +12 and the offset of the track at +16.
- Track: u16 setting (times 4 = offset in the record), u16 encoding, u16 keys at +8, u16 first frame at +10, u16 offset of the values at +14. Encodings 0 and 8 hold plain floats. Those with bit 0x2 are not understood; they are counted and reported (3 at the house, 9 in the hub, 41 in `stn200_lakeext`).
- Clip flags at +0x40: 1 in the low two bits repeats, 2 plays once. Inferred from effects; not checked on walking clips.
- A clip that plays once belongs to an event, so its last value counts. Most end with a rate of 0, which turns the effect off; braziers and glows stay on.

## Particles per second
0x63AE60: min((k x Rate [+0x4C] + ScaleRateOffset [+0xB4]) x RateModulate [+0xA0], EmissionCap [+0xC4]). k is the room of the emitter times ScaleRateBySize (+0xAC), for emitters with a volume. ScaleRateBySpeed (+0xA8) and ScaleRateByDistance (+0xB0) give nothing while the emitter stands still, unless EmitBySpeedInverseThreshold (+0xC0) is set. The offset only counts when one of these is used.
- BySpeed: k is multiplied by the speed of the emitter above the threshold +0xB8, and is 0 below it. ByDistance: by the distance moved above +0xBC. Inverse threshold: k *= 1 - clamp(distance / (threshold x time)).
- With a RateMode other than 0 the emitter works in bursts: BurstCount, BurstStart, BurstInterval. At most 1000 particles per step.
- Inherited velocity (flag +0x14F): the emitter's own times +0x98, limited by +0x9C.

## Emitters on a mesh
Type 2 takes its places from a `MSH_` record (group 9, type 0): u32 points, u32 triangles, 16 bytes FF, points x 24 (position, normal), triangles x 8 (three u16 corners, u16 running share of the area). A companion record (group 46, type 2) lists names of 72 bytes.

## Exposure
Shaders read `fxExposure` = E and `cameraAmbientExposure` = `fxAmbientExposure` = -2 - E, with E the exposure of the picture in stops (0x1404D3F0B to 0x1404D3F3D). Glow multiplied by 2^(-2 - E) therefore keeps its brightness on the screen.

The glow of loot inside closed chests (`gochestpouch*`, four alternatives per chest) is left out until a script would open them (inferred).

`render-level --shots` accepts `fx=` with a part of an effect's or particle's name to draw only those.

## Export
`export-effect` and packages write settings, curves and links under these names, unnamed values with their offset, and the whole node as hex. No `.efx` is written: nothing converts these effects to Jedi Academy's.
