# Helper joint graph (`AN_*`)
Code: `src/resources/rig.{h,cpp}`; used by `Scene::drive` (`src/render/scene.cpp`). Look at one with `godforge rig <character>` or `godforge rig <wad> <model> --verbose`.

Armor plates, straps, belts and muscles hang on joints that no clip moves. After every pose the game works them out from the other joints with a small node graph. Without it those joints only ride along with their parent, and the armor bends in the wrong places.

Each node is a resource (group 1, type 1, name `AN_...`) standing right before the `goProto...` entry of the skeleton it belongs to. 118 archives have some. Kratos has 234 driven joints, Sindri and Freya 15, Magni 7, Brok 1. Atreus, Baldur and Modi have only nodes that feed materials. Thor, Helheim Zeus and young Kratos have none.

## Header
| Offset | Content |
|---|---|
| 0x00 | `u16` 2 |
| 0x02 | `u16`, low byte: node type |
| 0x18 | matrix (pose reader: the frame it measures in) |
| 0x60 | `u32` size of the structure |
| 0x68, 0x6A | `u16` count of joint references and of node references |
| 0x6C | one `u32` per reference, then the structure |

In the structure: first output id at 0x100, output count 0x104, input count 0x108. Inputs are 32 bytes each, eight from 0x00 and the rest from 0x110: text offset of the source node, `u32` output id at 8, remap switch at 12, source range at 16 and target range at 24. An input whose source does not exist reads 0. Output ids repeat within one graph, so a link needs the node and the id.

## Nodes
| Type | Size | Does |
|---|---|---|
| 100 pose reader | 352 | joint 0x118, axis 0x120, curve 0x124, angles 0x12C: 1 within the first angle, 0 beyond the second. Twist (0x134-0x13C) and distance (0x140-0x148) can narrow it |
| 101 trigger | 280 | joins inputs, mode 0x114: smallest, largest, average, product, geometric mean |
| 102 bank | 1168 | passes up to 32 values on |
| 103 | - | not seen in any archive looked at; refused |
| 104 attribute | 328 | joint 0x118 as nine values: move, turn in degrees, scale. Switches 0x140-0x142, 0x143 = 1: in world space |
| 105 sample | 536 | one pose of a blend: kernel 0x110, base 0x111, 32 values 0x114, width 0x194, 32 keys 0x198 |
| 106 blend | 1296 | mixes up to 16 samples by how near the inputs are to their keys |
| 107 driver | 912 | writes a joint (0x388). Switches move 0x370, turn 0x374, scale 0x378; 1-3 transforms (0x37C) |
| 108 material driver | 1192 | passes values to a material |

Blend: the distance to each key goes through the sample's kernel; the shares come from `W = Kt (K Kt + 0.0001)^-1`, and the result is `base + sum(share * (value - base))`. Without a base sample the base is no move, no turn, scale 1. A blend names its samples by the first 96 bits of their archive id.

Driver: `S * Rx * Ry * Rz + T` replaces the joint's matrix in its parent. Further transforms are multiplied in front. Joints below follow.

## Confirmed
- Formulas, offsets and sizes were read from the game's program.
- In the rest pose every driven joint comes back to its rest place: Kratos 234 of 234, Sindri and Freya 15 of 15, Magni 7 of 7, Brok 1 of 1, all within 0.04 cm. No node was unreadable.
- Skinning is the game's: four joints, its weights, no change to either.

## Open
- Not compared with the running game.
- Material drivers are worked out but not passed on, so wrinkles of the face do not come and go. 9 to 14 inputs per main character come from the facial animation and read 0; they only feed materials.
