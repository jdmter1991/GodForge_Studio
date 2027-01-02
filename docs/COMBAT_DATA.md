# Move data (`exec/dc/pc_le/*.dcb`)
A WAD wrapper with sections 11 header, 12 data, 13 hash records (not decoded), 14 named exports, 15 pointer table, 35 (unknown). Pointers are self-relative signed 64-bit values.

Move (0x70 bytes): +0x00 transitions, +0x10 list of unknown purpose, +0x20 events, +0x38 animation hash, +0x40 variant hash. Transition: target move, then half-float open and close times at +8 and +0x0A, kind at +0x0C. Event: u16 type, u16 flags, half-float start and end, normalized to the clip.

Kratos's file has 2,962 moves, 341 linked to a known animation. All 73,762 event times lie inside their move.

| Event | Meaning | Evidence |
|---|---|---|
| 0x11, 0x13 | sound, looping sound | confirmed by strings |
| 0x24 family | script hook | confirmed by strings |
| 0x44, 0x1044 | quest counter | confirmed by strings |
| 0x1D, class 5D7D99A616A5798F | `SCR_MeterAdjust` | confirmed: the name gives this hash |
| 0x1D, class BB40116D50729C53 | `SCR_CreatureSlowdown` | confirmed: the name gives this hash |
| 1 | condition at +0x18, actions at +0x20 | confirmed by the program |

**Blocker:** the hash of type names is the one in RESOURCE_FORMATS.md, but the names themselves are not in the files, so damage, stun and hit-window fields are not claimed. `export-combat` keeps the raw objects.

## What a move shows
**Name hash** (64 bit): for each upper-case character h += c; h *= 1025; h ^= h >> 6. Event 0x1D holds the hash of its class at +0x10, its fields start at +0x18. Field names come from the tables in the program.

| Class | Fields |
|---|---|
| PlayFX | effect block +0x18, tint +0x30 |
| PlayWeaponTrail, ChainTrails (record) | attachment +0, TrailType +8, TrailIndex +0x10 (one byte), TrailDuration +0x14, TrailScaleWidth +0x18, TrailEdgeShape A-D +0x1C, TrailEdgeMinWidth +0x2C, FadeOutTime +0x30 |
| ChainFX | Side +0x18, flags +0x1C, RampAlong +0x20, MinSeparation +0x28, FinalTime +0x2C, ScaleMin/Max +0x30, effect block +0x38, Tint +0x40, FromBlade +0x50 |
| GlowChains | Side +0x18, GlowFlags +0x1C, RampAlong +0x20, RampMax +0x28, GlowEndTime +0x30, EmissiveMin +0x34, EmissiveMaxBegin +0x38, EmissiveMaxEnd +0x3C, PulseWidth +0x40, effect +0x48, tint +0x50 |
| SetAttachmentMode | AttachmentName +0x18, AttachMode +0x20, SwitchPercentage +0x28 |

Effect block (136 bytes): hash of the attachment +0 (0 is the character), of the effect +8, of the joint +0x10; scale +0x24, offset +0x30, rotation in degrees +0x3C, flags +0x48 (0x10: stays on the joint).

Conditions: type 0x3E asks for an item and a range of levels ({u16 item, u8 low, u8 high, ...}; item 1 is the axe with levels 0-5, 3 the blades with 0-4). 0x57 wants all of its parts (inferred). Cues that hang on any other condition are not played.
