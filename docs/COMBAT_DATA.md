# Move data (`exec/dc/pc_le/*.dcb`)
A WAD wrapper with sections 11 header, 12 data, 13 hash records (not decoded), 14 named exports, 15 pointer table, 35 (unknown). Pointers are self-relative signed 64-bit values.

Move (0x70 bytes): +0x00 transitions, +0x10 list of unknown purpose, +0x20 events, +0x38 animation hash, +0x40 variant hash. Transition: target move, then half-float open and close times at +8 and +0x0A, kind at +0x0C. Event: u16 type, u16 flags, half-float start and end, normalized to the clip.

Kratos's file has 2,962 moves, 341 linked to a known animation. All 73,762 event times lie inside their move.

| Event | Meaning | Evidence |
|---|---|---|
| 0x11, 0x13 | sound, looping sound | confirmed by strings |
| 0x24 family | script hook | confirmed by strings |
| 0x44, 0x1044 | quest counter | confirmed by strings |
| 0x1D, class 5D7D99A616A5798F | attack setup | candidate: 60% of attacks, 4% of others |
| 0x1D, class BB40116D50729C53 | attack window | candidate: 31% of attacks, 1% of others |

**Blocker:** the hash of type names is the one in RESOURCE_FORMATS.md, but the names themselves are not in the files, so damage, stun and hit-window fields are not claimed. `export-combat` keeps the raw objects.
