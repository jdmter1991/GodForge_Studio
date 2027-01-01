# Resource types (group, type)
| Pair | Meaning | State |
|---|---|---|
| 1, 0x00 | reference by GUID | decoded |
| 1, 0x01 | raw blob | preserved |
| 1, 0x05 | pose drivers (PCA, DCL) | preserved |
| 1, 0x07 | WND, WLP | preserved |
| 1, 0x09 | PHY physics | preserved |
| 1, 0x18 | `SCR_cloth` cloth setup | decoded, see PHYSICS.md |
| 1, 0x0B | shader | used as is |
| 1, 0x14 | material | decoded |
| 1, 0x3D | object with skeleton (`go*`, `goProto*`) | decoded |
| 1, 0x51 | particle effect node | decoded, some settings without known meaning; EFFECT_FORMATS.md |
| 1, 0x72 | animation package | decoded |
| 1, 0x8E | model | decoded |
| 1, 0x98 | mesh definition | decoded, tail preserved |
| 1, 0x8021 | texture header | decoded |
| 0x1D, 0x80A1 | texture data | decoded |
| 0x1D, 0x8198 | mesh vertex and index data | decoded |
| 0x24, 0 | Lua 5.2 chunk | preserved, never executed |

Meshes: Y up, metres, characters face -Z, clockwise winding (exporters flip it). The fourth skin weight is one minus the other three. Vertex semantic 11 (four bytes / 255) is the painted layer blend: the original `opaque_vs` copies it to TEXCOORD5. Semantics 12, 13 and 14 go to TEXCOORD5, 6 and 7; 15 is a second packed tangent frame. 8 is unidentified. Levels: LEVELS.md.
