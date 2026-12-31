# Jedi Academy
| Profile | `--profile` | Skeleton | State |
|---|---|---|---|
| A, original rig | `original` | the game's joints | written and re-read; 608 bones, not tried in an engine |
| B, retargeted | `own` | 53 JA bones with the character's proportions, stock frames plus chosen GOW clips | loads and animates in NicJK |
| C, stock animations | `standard` | unchanged `_humanoid.gla` | file checks pass; not tried in an engine |
| D, lossless | `export-package` | everything | see NICJK_COMPATIBILITY.md |

Needs `--ja <GameData>` or a detected installation to read `_humanoid.gla`. Output: GLM, GLA, `.skin`, `.shader`, `.mtr`, textures, weapon GLM and MD3, `.sab` files and a metadata JSON. Surfaces are split at 999 vertices, 1,990 triangles and 32 bones; exceeding a limit is an error.

Two layout rules cost a crash and are now covered by a test: surface-hierarchy records have no padding, and `ofsSurfHierarchy` points past the offset table.
