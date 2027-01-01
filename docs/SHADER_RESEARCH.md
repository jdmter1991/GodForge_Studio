# Shader output and lighting
Decoded G-buffer:

| Target | Content |
|---|---|
| 0 | square-root YCoCg color in xy (chroma alternates per pixel, bias .498039), z metalness, w = sqrt(F0 / .16) |
| 1 | normal |
| 2 | x AO, z = 1 - roughness, w = flags; the top three bits are the shading model |
| 3 | glow or scatter; the strand direction for hair |
| 4 | motion |

What one light adds follows the game's own deferred light shader (below). The studio's three lamps, its surroundings and the skin scatter tint are GodForge's own. Exposure 0.62 makes a surface facing the lights show close to its texture color.

Average color of the hair pixels in the default three-quarter view, lit against texture (sRGB):

| Character | Texture | Lit |
|---|---|---|
| Kratos | 64 54 50 | 65 55 51 |
| Atreus | 74 56 43 | 83 58 42 |
| Thor | 80 57 30 | 87 60 35 |

These averages were measured before the lighting followed the game's shader. Against close-ups from the running game (winter, house area): Kratos's beard relative to his skin 0.34 here and 0.32 there, red/blue 1.17 and 1.21; Atreus's hair red/blue 1.52 and 1.67.

## The game's light shader
Read from `forwardplusdeferred_ps` and `forwardplusdeferredcompute_cs`.

- Shading model (flag bits 5-7): 1-4 scattering, 5 and 6 hair, 7 specular tinted by target 3. Target 2: y fuzz (weight of the cloth lobe), z gloss. Normal w = length of the filtered normal, which softens the light edge.
- F0 = 0.16 s^2, F90 = saturate(50 F0); metals: albedo x F90. Model 6 tints F0 with the hair color and adds a second, untinted lobe.
- Diffuse is Burley's in its normalized form, highlight GGX. Target 3 w is anisotropy; **Kratos's beard has none**, so strand-shaped highlights were wrong there.
- Specular is limited by the smaller of shadow and specular occlusion. Lamps are widened by their half angle / pi.
- Cut-outs are dithered with a pattern that changes per frame, pixel and triangle; the game averages over time, GodForge over samples.

**Estimated:** width shift 0.12 and share 0.35 of the second hair lobe. The program sets them at run time and they were not found.

## Ambient shadows
`ssao_ao_cs` is ground-truth ambient occlusion (Jimenez et al. 2016). Without it skin behind a beard gets full light and the beard looks see-through.

- Settings in the program (0x140513535): radius 0.33 m, kept between 0.15 and 0.5 of the picture's height; 1 direction and 4 steps per frame, step = t^1.5; strength 1, exponent 1. Directions turn over six frames and four pixels.
- `reflection_cs` takes the smaller of this value and the material's AO, then the paper's colored bounce (constants 2.0404, -0.3324, -4.7951, 0.6417, 2.7552, 0.6903).
- Zone setting 0x2A overrides it: strength +0x48, radius +0x50, exponent +0x58. All seven found set the strength to 0, which switches the effect off there.
- GodForge averages two directions per sample and does not blur. Capsule shadows and screen-space reflections are not done.

## Final picture
Exposure, bloom, white balance, vignette, color table addressed in ARRI LogC, tone curve, sRGB. Exposure = clamp(-average log2 luminance - 2.473931 + Bias, Exposure -/+ Range / 2). Tone curve y = x^a / (x^s b + c) with 0.18 and white 16 fixed. White balance: T. Helland's temperature formula and Bradford's matrix; both sets of constants are in the program. Bloom and vignette are not drawn.
