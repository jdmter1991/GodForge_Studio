# Weapons
Leviathan Axe (`axe00`), Blades of Chaos (`explosive00`), Guardian Shield (`kratosshield00`), Mimir (`mimirhead00`); Atreus: Talon Bow, quiver, knife. Rank and grip parts are selected per slot, states separately: `--state shield:DefBlockEnter03@0.6` opens the shield. Clips for a weapon's material rig (`kratosShield00_ON`) are not offered as states. A weapon plays its own clip of the same name in step with the character. Blades are hidden until chosen or until a blade animation is played.

The snake that holds the axe on Kratos's back is mesh group 152 of his own model and is always shown.

Thor's hammer (`thorhammer00`) hangs on `JOMeleeHolster1_JOLeftUpperLeg1Twist0_0`. In the secret ending its own clip `For200_House` keeps it exactly there. The long braid of his beard is part of his head mesh and moves with the head alone; when he bows his head in that scene, most of it sinks into his chest. The scene's script hides and shows only the whole figure.

## Placement
Every weapon rig has a `zeroJoint`. In clips made for character and weapon together it carries the weapon's place in the **character's** space, and the attachment joint must not be applied on top, unless the clip names an attachment joint for the weapon; then that joint counts (ANIMATION_FORMATS.md, type 4). A survey of the 46 such clips of Kratos and Atreus confirms it: all move `zeroJoint`, and only this reading puts the weapon at the hand. `DeerBreathGesture01` fits neither reading and stays on the joint.

A state picked by hand uses the clip for the weapon's shape only. Shield attacks and blocks without a shield clip of their own show the shield unfolded (the end of `DefBlockEnter03`); that choice goes by the animation's name and is not read from game data.

## Folded shield
Joints 11-13 and 16-21 of the shield are switched by type 8 tracks. Without a shield clip they stay hidden, as at the end of its "exit" clips.

## Effects and streaks
The viewport and `render` play what a move shows (COMBAT_DATA.md): particle effects on the weapons and the streak behind the axe. "Effects" or `--no-effects` turns them off, `--effect name` keeps one.

**Ranks** (inferred): effects ask for six axe levels; the four blade ranks stand for levels 0, 1, 3 and 5. The upgrade data gives the six levels the trails 1, 2, 3, 3, 4, 4, which fits.

**Streak of the axe** (0x6A7330, 0x78FD50, 0x78BF00, 0x78D680), models `axetrail01` to `04` in `r_perm`:
- Four joints of the axe are followed: linkJoint, midwaytrailJoint, midwaytrailJoint02, StaffEmbedJoint. One step per 1/60 s, at most 60, none older than TrailDuration.
- Each joint's steps form a cubic B-spline, walked by length. The band has a piece every 20 cm; the first piece is left out. Texture: u from the tail to the blade, v across.
- TrailScaleWidth shortens the band from the tail. During FadeOutTime it shrinks to nothing.
- The edge shape is worked out and then replaced by 1 (0x78C287); the least width is not read.
- Two programs per material: one bends the picture behind, one adds light. The strength is 3, 10, 10 and 60 for the four models.

Not done: the streaks along the blades' chains (`bladetrail*`; what links them to the data was not found), fire and glow along the chains, and the places a weapon changes to during a move. Atreus and enemies play no effects.
