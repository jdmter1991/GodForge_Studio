# Weapons
Leviathan Axe (`axe00`), Blades of Chaos (`explosive00`), Guardian Shield (`kratosshield00`), Mimir (`mimirhead00`); Atreus: Talon Bow, quiver, knife. Rank and grip parts are selected per slot, states separately: `--state shield:DefBlockEnter03@0.6` opens the shield. Clips for a weapon's material rig (`kratosShield00_ON`) are not offered as states. A weapon plays its own clip of the same name in step with the character. Blades are hidden until chosen or until a blade animation is played.

Not done: Thor's hammer (`thorhammer00`) is not attached.

## Placement
Every weapon rig has a `zeroJoint`. In clips made for character and weapon together it carries the weapon's place in the **character's** space, and the attachment joint must not be applied on top, unless the clip names an attachment joint for the weapon; then that joint counts (ANIMATION_FORMATS.md, type 4). A survey of the 46 such clips of Kratos and Atreus confirms it: all move `zeroJoint`, and only this reading puts the weapon at the hand. `DeerBreathGesture01` fits neither reading and stays on the joint.

A state picked by hand uses the clip for the weapon's shape only. Shield attacks and blocks without a shield clip of their own show the shield unfolded (the end of `DefBlockEnter03`); that choice goes by the animation's name and is not read from game data.

## Folded shield
Joints 11-13 and 16-21 of the shield are switched by type 8 tracks. Without a shield clip they stay hidden, as at the end of its "exit" clips.
