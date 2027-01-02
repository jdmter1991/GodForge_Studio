# Cloth, hair and fur
Code: `src/physics/cloth.{h,cpp}`, connected in `Scene::simulate` (`src/render/scene.cpp`).

## What is original and what is ours
| Part | Source |
|---|---|
| Cloth grids, rest lengths, fixed points, pull strength, driven joints, body capsules | the game's `SCR_cloth` resource |
| Per-cloth steps, passes, gravity share, damping, stiffness, body-motion share, collision margin | the same resource, named by the game's settings table |
| Cloth motion in 21 cutscene clips | the clip itself; it is played as it is |
| The solver's formulas, wind | GodForge |
| Hair, beard and fur motion: helper joints `GF_hair_*` / `GF_fur_*`, reach and springs | GodForge. The meshes keep the game's own weights; the swing is added to the finished skinning and is zero while nothing swings. The five test characters have no such data in the game; Kratos's beard is skinned to his head and face joints only |

The result follows the game's settings but not its code. It has been compared with the game's baked cutscene cloth (below), not with a recording of the running game. In the game Kratos's beard and furs therefore probably move only with his joints; turn **Hair and fur** off for that look. Some other characters do have beard cloth in the game (`CNbeardClothCloth`, `CNmustacheClothCloth`).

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
### Settings block
Order, names, ranges and defaults come from a plain data table in `GoW.exe`. **Confirmed** by the match: the constant fields equal the listed defaults, `TargetFPS` is 60, width and height equal the cloth record, and the switches hold only 0 or 1.

- 0x00-0x7C, floats: VerletSteps, ConstraintSteps, PinScale, PinFalloff, damp, gscale, MotionResponceXZ, MotionResponceY, debugval, AnimBlend, GoalStrength, Softness, WorldMotionScale, WorldRotScale, CollisionResponse, debugval1, debugval2, CollisionScale, PrimaryStiffness, SecondaryStiffness, ShearStiffness, RepelStrength, MaxTravelDistance, CollisionRadiusScale, FrictionCoefficient, PinStrengthen, PinWeaken, MassScale, MaxMotionDistance, CullDistance, WindScale, WindInvFrequency
- 0x80-0xF0, `u32` switches: DrawGrid ... UseSecondaryConstraints (0x88), UseShearConstraints (0x8C), DisableCollision (0x94), AutoSimSteps (0xD4) ... CinematicMode (0xF0)
- 0xF4 width, 0xF8 height, 0xFC tweakID, 0x100 attrVersion, 0x104 TargetFPS, 0x108 collisionID, 0x10C RootJointName

Most floats are stored as a share of their range (the table marks which). `godforge cloth <character>` prints them converted.

**Used:** VerletSteps, ConstraintSteps, damp, gscale, GoalStrength, WorldMotionScale, WorldRotScale, the three stiffnesses, CollisionRadiusScale and the switches named above.
**Interpretation:** what each one does is read from its name. `damp` enters as 0.5 x its value per second, a factor chosen by comparison; the result depends on it only weakly.
**Known but not used:** all others, including MotionResponce, Softness, FrictionCoefficient and the game's wind.
**Unknown:** the extra arrays from 0x98 of the cloth record.

## Comparison with the game's own cloth motion
21 cutscene clips carry cloth motion made by the developers (20 for Kratos, some shared with Atreus and Thor). The solver was run on the same body motion without seeing the original cloth. Root mean square distance of free cloth joints, in cm:

| Scene | No physics | First version | Game settings |
|---|---|---|---|
| Kratos, Hel, blades | 15.4 | 8.7 | 9.1 |
| Kratos, Hel, later | 13.6 | 8.6 | 8.9 |
| Kratos, Henge | 17.4 | 15.5 | 15.5 |
| Kratos, Alfheim fall | 21.5 | 22.1 | 22.0 |
| Thor, epilogue 10-16 s | 4.3 | 4.5 | 4.5 |
| Atreus, Henge | 12.3 | - | 11.8 |

How lively the cloth is compared with the original (1.0 = the same) went from 0.93-1.49 to 0.87-1.23 on Kratos's skirts.

The table was measured with the earlier damping factor of 0.15. With 0.5, in the three windows where the original cloth really moves:

| Scene | Distance, cm | Liveliness |
|---|---|---|
| Snake head, 5 s | 6.9 | 0.43 |
| Snake head, 25 s | 4.9 | 0.86 |
| Kratos, Henge, 60 s | 6.5 | 1.03 |

In most other windows of these clips the cloth is parked and says nothing about motion.

This reference has limits. In several scenes the baked cloth passes up to 12 cm through the legs, so it was made offline and not by the game's live solver; poses there cannot match exactly. In the Hel and Thor scenes it mostly keeps to the decoded capsules within 1-3 cm, which supports their meaning.

| Model | Cloths |
|---|---|
| Kratos | 7: front, back, left and right skirt, pelt flap, ash pouch, Mimir strap |
| Atreus | 3: skirt, pouch, belt rope; the quiver has 1 of its own |
| Thor | 5: cape, hood, skirt, chest strings, arm strings |
| Zeus, young Kratos | none, and no strand hair |

## Behavior
- Steps and passes come from each cloth (mostly 4 steps per frame at 60 fps, 3 passes). Clips with their own cloth motion keep it, unless **Replace original cloth motion** is on (`--replace-cloth`). A time jump starts from a settled state one second earlier, so stills and exports are repeatable. When a clip loops, the cloth is carried along with the jump of the pose, and it is moved rigidly when a camera cut puts the body somewhere else; both used to throw it about. Time left over from a step is kept for the next frame.
- A point that starts inside a capsule is never pushed further out than its rest distance, so tight clothing does not puff up.
- Physics moves only cloth and helper joints (and what hangs from them). A test checks that all other joints stay exactly as animated.
- Fast attacks can stretch single links for a moment: 17 % worst case in Kratos's blade attack, 21 % in his first axe attack, 28 % in an Atreus cutscene. The game's own cutscene cloth differs from its rest lengths by 3-9 % on average.
- Collision covers the original capsules only. Cloth can pass through arms, weapons and other cloth.
- Bind pose shows the authored shape; motion needs a playing clip.

## Use
App: **Physics** in the animation panel (cloth, hair and fur, stiffness, damping, gravity, wind). Command line: `--no-cloth`, `--no-hair`, `--no-physics`, `--wind <m/s> --wind-direction <degrees>`. Settings are saved in projects.

GLB and Blender exports contain the cloth motion as normal joint keys. Hair, beard and fur are exported with the game's own weights and do not swing. `--hair-joints` (app: **Swinging hair and fur**) adds the `GF_*` joints and gives them part of the weights; four weights per point cannot hold both exactly, so this is an approximation. For Jedi Academy the original-rig profile keeps the joints; the own and standard profiles have only the 53 game bones, so cloth and hair follow the nearest bone.
