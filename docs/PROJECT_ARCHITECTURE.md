# Architecture
| Layer | Folder | Role |
|---|---|---|
| Core | `src/core` | bounds-checked `View`, mapped files, math, hashing, errors |
| Archives | `src/archives` | WAD, texpack, lodpack, game detection |
| Resources | `src/resources` | models, skeletons, materials, textures, gear, animation, move data |
| Render | `src/render` | D3D11: runs the original pixel shaders into the original G-buffer layout, then GodForge's own lighting; texture-space baking |
| Export | `src/export` | renderer-independent `ExScene`, then GLB, Blender, Ghoul2/MD3/PK3, package, projects |
| Index | `src/index` | SQLite asset index, built by a separate `godforge_indexing` process |
| Front ends | `src/gui`, `src/cli` | Dear ImGui app and command line over the same library |

The app exports by running `godforge.exe` as a child process on a saved project, so an export cannot freeze or crash the viewport and can be cancelled.

JSON outputs carry a `schema` name and version: `godforge.package/1`, `godforge.ja/1`, `godforge.combat/1`, `godforge.effect/1`, `godforge.material/1`, `godforge.dependencies/1`, `godforge.animations/1`.
