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

## Substitutes
Walk-through snow reads a height map that the running game draws. GodForge supplies an even one: white, mapped from above at 1/64 per metre. The objects that would draw the original map (`crt_deep_snow_initial_height` and `_max_height`) are recognized but not used.

## Not decoded
Lights (type 1/0x35, 300 bytes), instance flags at +0x64, object kind 4, some mesh-decal outputs.

## Export
`export-level` writes one GLB: a group per layer, a node per placement, meshes shared between placements, finest detail. Each material is baked by its original shader. Repeating textures stay repeating; when a mesh spans several tiles, up to eight go into one image. Painted blends become the most common mix plus vertex colors measured from the original shader. Use `--radius` with `--near x,y,z` for part of a level; the Kratos house with 25 m around it is 3.2 million triangles and 260 MB.
