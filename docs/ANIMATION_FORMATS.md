# Animation
## Package
u32 magic 0x10000002; u16 type count at 0x30, act count at 0x32; u64 type table offset at 0x40; act offsets from 0x48. Type 0 points to the rig layout (magic 0x41480106): joint, channel, float and segment counts from 0x10; offsets at 0x20 (defaults), 0x24 (floats), 0x28 (inverse binds), 0x2C (segments), 0x30 (groups).

## Act and clip
Act: 0x10 kind (4 inline, 5 streamed from `.as`), 0x18 offset, 0x1C size, 0x20 hash, 0x28 name, 0x6C flags, 0x70 clip count, 0x78 clip offsets. Clip: 0x08 name, 0x5C duration, 0x62 state count, 24-byte states at 0x68. Skeletal payload magic 0x41430104: groups 0x0C, table 0x14, fps 0x1C, encoding 0x20, frames 0x22, tolerance 0x24.

## Commands
| Code | Use |
|---|---|
| 0B-0E | key search |
| 0F-14 | lerp, slerp, floats |
| 15, 16 | vector constants (float, half) |
| 17, 18 | quaternion constants (float, 48 bit) |
| 19 | float constants |
| 1A, 1B | vectors: half, range-quantized |
| 1C | smallest-three quaternion |
| 1D | q * exp(v) |
| 1E | pre * exp(v) * post |

1C components are centred: `(code - 2^(bits-1)) / 2^(bits-1) * sqrt(1/2)`. Component orders: (3,1,2,0), (0,3,2,1), (0,1,3,2), (0,1,2,3).

The `default` act also contains clips for material and effect rigs. Their channel count differs from the character rig, so they are refused rather than applied. Clips named `#Additive Blend` are additive layers.

## State tracks
States are 24-byte records with offsets relative to the clip. Type 0 is the skeleton, 8 switches, 4 joint references, 9 floats. A track has 16 bytes: u32 id, u32 0, u16 samples +8, u16 repeats +12, u16 data offset +14 from the record.

- **Type 8**, a byte per 1/60 s: 1 shows, 0 hides a joint and everything below it. The Guardian Shield folds this way.
- **Type 4**, a u32 per 1/30 s: the character joint a weapon hangs on. In Atreus's bow clips the weapon's own `zeroJoint` lands on that joint within 1 mm.

Where the repeats lie is unknown; the last sample is held.

## Hand poses
`LeftHandPoseBlend` and `RightHandPoseBlend` hold eight poses (cling, fist, open, relaxed, release, tense, weapon, weaponadjust). They are **offsets** in each joint's space: rotation = neutral x pose, position = neutral + pose. The neutral hand is the finger pose most clips start with (371 of Kratos's 589 left-hand clips exactly).

Inferred: which pose applies. The game chooses at run time; GodForge takes the weapon grip when something hangs on that hand, otherwise relaxed, and leaves clips alone that move the fingers. Pick another under **Hands** or with `--hands`, `--left-hand`, `--right-hand`.
