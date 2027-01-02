# Shader output and lighting
Decoded G-buffer:

| Target | Content |
|---|---|
| 0 | square-root YCoCg color in xy (chroma alternates per pixel, bias .498039), z metalness, w = sqrt(F0 / .16) |
| 1 | normal |
| 2 | x AO, z = 1 - roughness, w = flags; the top three bits are the shading model |
| 3 | glow or scatter; the strand direction for hair. Glow carries the factor 2^(0.9 x cameraAmbientExposure), see EFFECT_FORMATS.md |
| 4 | motion |

What one light adds follows the game's own deferred light shader (below). The studio's three lamps and its surroundings are GodForge's own. All three lamps throw shadows, and the picture of each lamp in the surroundings is hidden where its shadow falls: otherwise they shine through the head and wet surfaces, such as the inside of a mouth, look lit from within. Exposure 0.62 makes a surface facing the lights show close to its texture color.

Averages from before the two sections below (contact shadows, open direction); average color of the hair pixels in the default three-quarter view, lit against texture (sRGB):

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

- Second lobe (set by the program at 0x1404D3090): hair gloss + 0.2, share 0.15; skin (flag value 4) gloss - 0.2 and + 0.4 above that, share 0.2.
- Specular occlusion: x = saturate((N.V + ao)^gloss - 1 + ao), then x + (1 - N.V)^3 (1 - x).
- Models 1-4 let light through: `forwardplusshadowsresolve_cs` stores the depth between light and point in metres (d / 4, square root). Shadow = 1 - 50 d; absorbed light = exp2((d + 0.01)(log2 color - 1.5)), spread by Henyey-Greenstein (0.5 skin, 0.3 thin and volume, 0.9 glossy volume), weighted by the largest channel of target 3.
- Light from all around (`reflection_cs`): an even and a directed part scaled by roughness and view angle, the normal bent towards the eye, the mirror direction bent towards the normal by roughness cubed.
- Skin blur (`ssss_cs`, built at 0x140531DF0): light before albedo, two crossed passes, eight places, six-Gaussian skin profile. Strength 1.142, 1, 0.877; falloff 0.934, 0.481, 0.453; reach 800 pixels / tan(half view angle) x width^3; depth weight 18; longest step 1/32 of the picture.

**Inferred:** the reach keeps its proportion to a 1080-line picture. The blur of the probe light (diffuse and specular) is taken as 1; the program's value was not found.

## Ambient shadows
`ssao_ao_cs` is ground-truth ambient occlusion (Jimenez et al. 2016). Without it skin behind a beard gets full light and the beard looks see-through.

- Settings in the program (0x140513535): radius 0.33 m, kept between 0.15 and 0.5 of the picture's height; 1 direction and 4 steps per frame, step = t^1.5; strength 1, exponent 1. Directions turn over six frames and four pixels.
- `reflection_cs` takes the smaller of this value and the material's AO, then the paper's colored bounce (constants 2.0404, -0.3324, -4.7951, 0.6417, 2.7552, 0.6903).
- Zone setting 0x2A overrides it: strength +0x48, radius +0x50, exponent +0x58. All seven found set the strength to 0, which switches the effect off there.
- GodForge averages two directions per sample and does not blur. Capsule shadows are not done. Screen-space reflections: LEVELS.md.
- **Open direction**: the shader also finds where the open side lies (strength 4, falloff 0.5) and `ssao_blur_cs` stores it with the length of the smoothed value. `reflection_cs` uses only the part of the surroundings on that side, for even and mirrored light: k = 1.5 (1 - length) - 0.5; weights 1.772454 (1 - k) and 0.767495 (1 - k^2). Without it beards were too light and looked see-through.

## Contact shadows
`forwardplusshadowsresolve_cs`, for every light: 8 steps of 2 pixels towards the light in the depth picture, thickness 0.1 m, from 0.1 to 75 m. Flag 8 of target 2 marks surfaces that receive them, the lowest bit of the depth those that cast them (inferred: flag 16). Taken as given: screen scale 1, no fading.

## Studio tone curve
GodForge's own, for the studio view only: with m the strongest channel, x 1.45 / (1 + (1.45 m)^2.5)^0.4. It keeps hues and leaves dark tones alone. Hair relative to skin: Kratos 0.170, in the game's menu 0.144; Atreus 0.157 and 0.132.

## Final picture
Exposure, bloom, white balance, vignette, color table addressed in ARRI LogC, tone curve, sRGB. Exposure = clamp(-average log2 luminance - 2.473931 + Bias, Exposure -/+ Range / 2). Tone curve y = x^a / (x^s b + c) with 0.18 and white 16 fixed. White balance: T. Helland's temperature formula and Bradford's matrix; both sets of constants are in the program. Bloom and vignette are not drawn.
