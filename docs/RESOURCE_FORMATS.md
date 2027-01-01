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

## Names as hashes
Confirmed: h = 0; for every byte of the upper-case name: h += byte, h *= 1025, h ^= h >> 6, in 64 bits and without a closing step. It reproduces all 670 animation names of `heroa00`, and the part, look, object and material ids below.

## Material looks
Confirmed: material +0x20 is the hash of the authored name. +0xD8 offset and +0xDC count give a list of 16-byte entries {u64 hash of the look's name, u16 index into the material's own `MAT_` children, first six letters of the name}. Example: the chest plate of Zeus is the ordinary part `defense02_shoulders` in the look `spartan01_shoulders`, that of Ares the same part in `spartan02_shoulders`.

## Equipment
Confirmed, `exec/dc/pc_le/wad_r_perm.dcb`: every item has an id string (`KratosArmorChest_TankSet_Tier02`, `SonArmorBonus03`, `KratosShield_04`). The u32 at 24 bytes before it is the number of its name, the one at 20 bytes before it that of its description, in `MSGS_TXT` of `r_lang_en` (lines `*number*`, then the text). After the id follow entries {u64 hash of the part label, u64 hash of the look or 0}; the list repeats for each upgrade stage, and only the first is read. A shield record instead states {look, hash of `gokratosshield00`}.

Armor and shields are therefore listed under the names the game shows, with the parts and looks the game gives them. Items marked `_NGP` ("+") are listed only when they look different from the plain one. Without the table or the texts, GodForge falls back to choosing parts by their labels.

Not decoded: the rest of the item record, and the parts of a few labels no item names (`speed04_arms`, `offense02_chains`).
