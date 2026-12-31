# Cloth, hair and fur
Code: `src/physics/cloth.{h,cpp}`, connected in `Scene::simulate` (`src/render/scene.cpp`).

## What is original and what is ours
| Part | Source |
|---|---|
| Cloth grids, rest lengths, fixed points, pull strength, driven joints, body capsules | the game's `SCR_cloth` resource |
| Cloth solver, gravity, air drag, stiffness, collision response | GodForge |
| Hair, beard and fur motion: helper joints `GF_hair_*` / `GF_fur_*`, weights and springs | GodForge. The five test characters have no such data in the game; Kratos's beard is skinned to his head and face joints only |

The result is plausible motion, not a copy of the game's own solver. It has not been compared with a recording of the running game.

## `SCR_cloth` (group 1, type 0x18)
An array descriptor is 16 bytes: `u32` offset relative to the descriptor itself, `u32` 0, `u16` count, `u16` stride, `u16` bytes, `u8`, `u8`.

| Offset | Stride | Content |
|---|---|---|
| 0x60 | 0xF8 | cloth records |
| 0x80 | 0x34 | capsules: joint, kind, 16-byte id, end A, end B, radius, in joint space |
| 0x90 | 0x34 | other colliders (kind 2, negative radius): meaning unknown, not used |
| 0xA0 | 0x17C | one settings block per cloth: attachment joint name at 0x10C, cloth name at 0x144 |

Cloth record: `u32` flags, width, height, driven joints; arrays at 0x20 (structure), 0x30 (two-step bend), 0x40 (diagonal), 0x50 (points), 0x60 (rest positions), 0x70 (driven joints). Links come in groups of four; the last group repeats a link to fill up.

**Confirmed:** every driven point lies on its skeleton joint in the bind pose (worst error 0.6 mm for Kratos, below 0.05 mm for Atreus and Thor); rest lengths equal the distances in the rest grid; a pull value of 1 marks the attached rows.
**Interpretation:** pull values below 1 are used as a soft pull towards the animated position.
**Unknown:** about 60 numbers in each settings block, and the extra arrays from 0x98. They are not used.

| Model | Cloths |
|---|---|
| Kratos | 7: front, back, left and right skirt, pelt flap, ash pouch, Mimir strap |
| Atreus | 3: skirt, pouch, belt rope; the quiver has 1 of its own |
| Thor | 5: cape, hood, skirt, chest strings, arm strings |
| Zeus, young Kratos | none, and no strand hair |

## Behavior
- 60 steps per second, two substeps, ten passes. A time jump starts from a settled state one second earlier, so stills and exports are repeatable. When a clip loops, the motion carries over.
- A point that starts inside a capsule is never pushed further out than its rest distance, so tight clothing does not puff up.
- Physics moves only cloth and helper joints (and what hangs from them). A test checks that all other joints stay exactly as animated.
- Fast attacks can stretch single links for a moment: 53 % worst case in Kratos's blade attack, 68 % in one Atreus cutscene; about 4 % in idle and block.
- Collision covers the original capsules only. Cloth can pass through arms, weapons and other cloth.
- Bind pose shows the authored shape; motion needs a playing clip.

## Use
App: **Physics** in the animation panel (cloth, hair and fur, stiffness, damping, gravity, wind). Command line: `--no-cloth`, `--no-hair`, `--no-physics`, `--wind <m/s> --wind-direction <degrees>`. Settings are saved in projects.

GLB and Blender exports contain the motion as normal joint keys. For Jedi Academy the original-rig profile keeps the joints; the own and standard profiles have only the 53 game bones, so cloth and hair follow the nearest bone.
