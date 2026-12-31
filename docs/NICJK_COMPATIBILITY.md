# NicJK
Checked against NicJK_Unlimited 0b022953, Vulkan renderer, with a separate home folder: Kratos, Atreus, Thor, Zeus and young Kratos load, stand, run and attack holding the axe. Nothing in the engine or the installed game was changed.

Not checked: playing the exported GOW clips in the engine, shield and blades in the engine, vanilla JA, OpenJK and Rend2.

`export-package` is the source for a future native format: untouched entries, decoded data, move data, effects and animation index, each file with size and CRC-32 in `manifest.json`. `godforge validate <folder>` detects any change.
