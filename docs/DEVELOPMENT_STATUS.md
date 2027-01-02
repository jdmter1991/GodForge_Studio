# Status, 2 January 2027
| Area | State |
|---|---|
| Kratos, Atreus, Thor, Zeus, young Kratos in the viewport | done |
| All other models in one list | done: all 95 characters and creatures load and show a body (looked at one by one in small pictures, not compared with the game); all 1,241 moving objects load (automatic check, not looked at); all 1,642 still ones load (automatic check) |
| Own texture sets with a menu per character | done |
| Hair, beard and fur colors | done: compared with their textures for all five characters, Mimir, 23 chest pieces and 10 tunics |
| Armor and shields by in-game name and look, weapon rank selection | done |
| Animations with synchronized weapons | done; hand poses chosen by our own rule |
| Move data | moves, follow-ups, events, timing done; damage and hit windows blocked |
| Effects | level effects, Kratos's weapon effects and the streak of the axe drawn with the original shaders; see EFFECT_FORMATS.md and WEAPON_SYSTEM.md for what is missing |
| Blender export | done |
| Jedi Academy export | own-proportions profile runs in NicJK; the others pass file checks only |
| Lossless package | done, tamper check tested |
| Levels in the viewport | done for the tested ones, with lights, seasons, haze, sky, decals, mist, waves, particles and ribbons |
| Walking through a level, trail in the snow | done for all five characters, on the game's own collision, with the walls scripts switch |
| Plants leaning away from bodies | done with the game's own map and shaders; not compared with the running game |
| Neighboring areas, mirrored surroundings | done; reflections not compared with the running game |
| Level export (GLB) | done; opened in Blender 4.1 |
| Helper joints of armor, belts and muscles | done; see RIG_NODES.md |
| Point-by-point mesh shapes (faces, sleeves, shoulders) | done in the viewport and renders, not in exports; see MESH_SHAPES.md |
| Cloth, hair and fur physics | done; see PHYSICS.md for what is original and what is ours |

## Tests
`unit`: 1865 checks on synthetic data. `game`: 223 checks over the five characters and one level, sampling 2,655 clips. Last run: all passed.

## Visual checks
Kept locally in `evidence/`, which git ignores because the images show game assets.

| Check | File | Result |
|---|---|---|
| Default Kratos | `1_default_kratos.png` | pass |
| Close-up | `2_close_up.png` | pass; transparent eye layers not drawn |
| Axe | `3_axe.png` | pass; hand partly open |
| Blades | `4_blades.png` | pass; hand partly open |
| Shield | `5_shield.png` | pass; shield on the forearm in block and attack |
| Blender opens | `blender_5_2_kratos.png`, `blender_4_1_kratos.png` | pass |
| JA loads | `ja_ingame_*.png`, `ja_engine.log` | pass in NicJK Vulkan |
| Combat preview | `8_combat_preview.png` | pass for confirmed fields |
