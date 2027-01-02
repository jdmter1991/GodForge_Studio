# Shapes a mesh takes on point by point
Besides the joints, the game moves single points of a mesh with the pose: cheeks and lids in an expression, a shirt at the elbow, fur on a lifted shoulder. Its program calls this PSD (pose space deformation). Read from the update at 0x14043D270, the look-up at 0x14043AF70, the choice at 0x14043AA40, and the compute shaders `blendshape0` to `blendshape7`. Code: `src/resources/shapes.cpp`.

## Where it is
The mesh definition (`MG_`) holds the offset of the block as a u32 at **0x40**; 0 means none. Offsets in the block count from its start.

| Block | Content |
| --- | --- |
| 0x00 | groups, 0x24 bytes each: name (32), u16 number of shapes N, u16 number of inputs M |
| 0x04 | solve matrices, N x N floats per group, one after the other |
| 0x08 | key poses, N x M floats per group |
| 0x0C, 0x10 | per shape: width (float), kernel (i32, the same eight as in RIG_NODES.md; 0 and 2 occur) |
| 0x14 | parts, 0x90 bytes each, below |
| 0x18 | u32 per input: the id of the rig output it reads |
| 0x1C | names of the inputs |
| 0x20 | names of the shapes, 32 bytes each |
| 0x24 | one byte per shape: 0 switches it off. The first shape (`restPose`) is off in all six characters looked at |
| 0x28 | u16 counts: groups, parts, floats of the matrices / solve, shapes, inputs |

| Part | Content |
| --- | --- |
| 0x14 | nine bytes: bits of each packed number; 0x1E their sum |
| 0x20, 0x44 | nine floats to scale with, nine to subtract first |
| 0x69 | bytes per point of the drawn mesh |
| 0x6A | u16 draw number, equal to +0x64 of the drawn part it moves. Only the finest detail level has any |
| 0x6C, 0x6E | u16 points, u16 samples |
| 0x70 | u32 size of the whole drawn mesh in bytes |
| 0x74, 0x76 | u16 group, u16 dwords per sample |
| 0x78 | u64, counted from the part: u16 per shape, which sample it shows; a number past the last sample means none |
| 0x80, 0x88 | u64 offsets in the mesh's own `_gpu` entry: the samples, and u16 numbers of the points they move |

The data is in the archive's `_gpu` entry even when the mesh itself is streamed from a lodpack.

## What happens
1. The inputs are outputs of the driver banks of the rig. Squared distance to each key pose, through the kernel, times the solve matrix gives one weight per shape, held between 0 and 1.
2. Of the shapes that are on, the eight strongest are kept.
3. Each point adds `weight x (packed - subtract) x scale` to its position, normal and tangent, in that order. Normal and tangent are brought back to length 1. The skin weights are applied afterwards and are not changed.

## Checks
- Kratos, Atreus, Baldur, Freya, Magni and a troll: every input finds its rig output, every part finds its mesh, and packed sizes agree for all parts.
- Of 54 character archives, 24 have shapes; all of them read without an error and with every input and part connected.
- Fed with a stored key pose, a group gives that shape back. Exceptions are a few groups whose key poses are nearly the same.
- The stored normals follow the reshaped surface: between a quarter and two thirds of the difference from the triangles' own normals goes away (not for the troll, where it stays the same).
- Not compared with the running game.

`rig <character> --shapes` prints this for any model; `render --no-shapes` shows a pose without them.

## Differences
- The game rounds the results to 10 bits per normal after every part; GodForge keeps them exact.
- Exports carry the mesh at rest and no shapes.
