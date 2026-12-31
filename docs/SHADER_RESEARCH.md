# Shader output and lighting
Decoded G-buffer:

| Target | Content |
|---|---|
| 0 | square-root YCoCg color in xy (chroma alternates per pixel, bias .498039), z metalness, w = sqrt(F0 / .16) |
| 1 | normal |
| 2 | x AO, z = 1 - roughness, w = flags; the top three bits are the shading model |
| 3 | glow or scatter; the strand direction for hair |
| 4 | motion |

Lighting is **GodForge's own**, not the game's. Hair pixels use normalized strand lobes after Marschner et al. 2003; an earlier version had a highlight about three times too strong, which turned Kratos's dark brown beard grey. Exposure 0.62 makes a surface facing the lights show close to its texture color.

Average color of the hair pixels in the default three-quarter view, lit against texture (sRGB):

| Character | Texture | Lit |
|---|---|---|
| Kratos | 64 54 50 | 65 55 51 |
| Atreus | 74 56 43 | 83 58 42 |
| Thor | 80 57 30 | 87 60 35 |

No comparison against a frame captured from the running game has been made.
