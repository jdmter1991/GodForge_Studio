# Levels
A level is one archive such as `for200_house`, `foot100_base` or `riv400_forestintro`. Checked on `for200_house`, `foot100_base`, `stn910_bossentrance`, `riv400_forestintro` and `alf550_insidelight`. The full game has many more; only these were looked at.

## Confirmed
**Scene tree.** Object entries (type 1/0x3D) carry a kind at +2: 1 prototype, 2 placed instance, 3 override. An instance (164 bytes) has its prototype GUID at +0x0C, name at +0x1C, parent prototype GUID at +0x54 (zero: world), rotation and position from +0x68, and parent joint at +0xA2.

**Static geometry.** `X_smsh` (0x0B, 40 bytes) is followed by `X_smsh_data`; an alignment entry of group 25 may stand between them. The data starts with twelve {relative offset, count} pairs at 0x28:

| # | Content |
|---|---|
| 0 | 48-byte matrices taking the cube [-1, 1] to each part's bounding box. Not placements |
| 1 | u16, use unknown |
| 2, 4, 7, 9 | u16 per draw: box, placement, part, object |
| 3 | placements: +0x00 matrix, +0x40 center, +0x4C radius, +0x50 attach ID, +0x58 joint, +0x68 detail levels {from, to, first draw, end draw} |
| 5 | 24-byte draws; flags first |
| 6 | parts, same layout as character meshes |
| 8 | objects with their path of instance GUIDs |
| 10, 11 | unknown |

With the placement matrix every vertex lies inside the stored bounding sphere. The `game` test repeats this check on `for200_house`.

**Attached geometry.** With a non-zero attach ID the matrix is relative to a joint of the owning object: world = placement x joint rest x owner. The owner's scale applies to the radius too.

**Painted blends.** Vertex semantic 11 reaches the pixel shader as TEXCOORD5 and mixes the layers of a material: snow over soil, moss over rock, paint over wood.

**Cut-outs.** Leaves and grass have a companion depth shader whose name ends in 7. Where there are two, the longer one works on checkerboard pixel pairs; the shorter one is used here.

**Near fade.** Some cut-out shaders remove a surface that is closer to the camera than about 0.8 m and bring it back by 4 m. Maps for export are therefore baked from 8 m.

**Shared materials.** A material that is only named in a level is defined in another archive. GodForge finds it through its index; build the index once for complete colors.

## Inferred
- Draw flags, from object names: 0x80 main view, 0x100 shadow, 0x08 reflection. 0x200 (cut-out), 0x02 (vista) and 0x400 (bounced light) are guesses.
- Models placed exactly at the origin hold world-space vertices and are versions for different points of the story.
- If both the placement and the joint are more than 60 m from the origin, the joint is ignored. This fits the falling debris it was made for; the file does not say so.
- For up to nine attach IDs per level more than one owner fits.

## Light and weather
Light comes from the level and its region's archives (`for075_lighting`, `for075_lights`, ...). Seasons are separate state objects: `fogcubes`, `snowcubes`, `stormfx`.

| Record | Content |
|---|---|
| 0x35, class 0x37 | light: 0 spot, 1 point, 2 sun, 3 fill |
| 0x35, class 0x3A | probe volume `GIV_*`: spherical harmonics in four volume textures, index volume with cells of 4 m, priority +0x7C, metres per voxel +0x80 |
| 0x18 | zone settings by class: 0x28 sky light, 0x29 shadow splits, 0x2A ambient shadows, 0x2B exposure, 0x2C color table, 0x31 haze, 0x32 mist |
| type 5, group 1 | projected decal `DCL_*`: unit cube at +0x18 projected along Y, fade angle +0x78, strength +0x84 |

**Haze** (0x140410A40): falloff = (e^(5 VerticalFalloff) - 1) x 0.006783654913, density = (e^(9 DensityMultiplier) - 1) x 0.000178064685.

**Mist** (`volumetric_fog_*_cs`, 0x1404D9220): density as stored, full below `VerticalRelativePosition` **measured from the camera's height**, thinning with e^(-VerticalFalloff x height) above it, faded in between one and two start distances. Ambient light at each point is the probes' first coefficient x 0.282. GodForge sums 16 points along the view.

**Deep snow.** Eight levels draw the snow's height from above into a texture; GodForge runs the same shaders once, without footprints.

Inferred:
- Which zone applies: by area number in the name, the plain one last.
- Far scenery (`for000_sky`) hangs below the real ground where the probes are black, so it is lit by the sky alone.
- The mist's forward scatter (0.6) and its sunlight; the moving of probe lookups off the surface.
- Surfaces whose only texture is `TX_grid_*` are placeholders; they are in a layer of their own, off at first.

**White balance** (0x1409D4170, 0x1409D42D0, 0x1409D3530): T. Helland's temperature approximation as linear light, adapted to D65 with the Bradford matrix. The program multiplies row vectors by that matrix as stored for column vectors, so it is applied transposed; the brightness is not renormalized. At 3200 K white becomes 0.58, 1.08, 1.58, and violet turns blue. The tone curve starts at middle grey (.18); darker values pass unchanged.

**Sky light.** The record of a sky cube (0x8021) ends with 18 sets of 12 floats (red, green, blue x 4 spherical harmonics) from 0x164: full, top, top with bounce, each plain, clamped and geometric, then the same for diffuse light. Surfaces use set 7, top with bounce (0x284).

**Against the game.** House area in winter, colors before the tone curve, red and blue relative to green: sunlit snow 1.00/0.91, shaded snow 0.99/1.04, haze 1.25/1.35 in the game; GodForge gives the same within about 5%.

Not drawn: particles, lamp shadows, local reflection probes, mist in front of transparent surfaces, water waves, footprints. Neighboring areas are not loaded, so the edge of a level looks cut off.

## Not decoded
Instance flags at +0x64, object kind 4, some mesh-decal outputs.

## Export
`export-level` writes one GLB: a group per layer, a node per placement, meshes shared between placements, finest detail. Each material is baked by its original shader. Repeating textures stay repeating; when a mesh spans several tiles, up to eight go into one image. Painted blends become the most common mix plus vertex colors measured from the original shader. Use `--radius` with `--near x,y,z` for part of a level; the Kratos house with 25 m around it is 3.2 million triangles and 260 MB.
