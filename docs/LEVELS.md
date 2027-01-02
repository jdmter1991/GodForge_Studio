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

**Attached geometry.** With a non-zero attach ID the matrix is relative to a joint of the owning object: world = placement x joint x owner. The owner's scale applies to the radius too.

**Joints of placed objects.** The rest place of an object's first joint repeats the place of the object itself (94 to 98 % of the objects that are not at their parent's origin agree up to rounding, in four levels). Everything that hangs on joint j therefore uses rest(j) x inverse(rest(0)). That holds for child objects, collision bodies and attached geometry. Checked by eye: flames in their bowls, the eight realm towers and the ring around the temple in `cal100_hub`, trunks standing on the ground at the house.

**Who owns attached geometry.** An attach ID is the same kind of number as the ID of a static object: 63 of the 145 attach IDs of `cal100_hub` are IDs of objects there, and that object is the owner. The function behind the numbers is not known. For the others GodForge takes the owner under which most pieces land within 5 cm of the object they belong to (inferred).

**Painted blends.** Vertex semantic 11 reaches the pixel shader as TEXCOORD5 and mixes the layers of a material: snow over soil, moss over rock, paint over wood.

**Cut-outs.** Leaves and grass have a companion depth shader whose name ends in 7. Where there are two, the longer one works on checkerboard pixel pairs; the shorter one is used here.

**Near fade.** Some cut-out shaders remove a surface that is closer to the camera than about 0.8 m and bring it back by 4 m. Maps for export are therefore baked from 8 m.

**Shared materials.** A material that is only named in a level is defined in another archive. GodForge finds it through its index; build the index once for complete colors.

## Inferred
- Draw flags, from object names: 0x80 main view, 0x100 shadow, 0x08 reflection. The first two are applied: of some 26,000 draws in `for200_house`, 5,457 are only for the picture and 1,132 only for shadows. 0x200 (cut-out), 0x02 (vista) and 0x400 (bounced light) are guesses.
- Models placed exactly at the origin hold world-space vertices and are versions for different points of the story.
- If no owner fits and both the placement and the joint are more than 60 m from the origin, the placement is taken as it is. This concerns 87 pieces at the house (candles, bark cups); the file does not say so.

## Light and weather
Light comes from the level and its region's archives (`for075_lighting`, `for075_lights`, ...). Seasons are separate state objects: `fogcubes`, `snowcubes`, `stormfx`.

| Record | Content |
|---|---|
| 0x35, class 0x37 | light: 0 spot, 1 point, 2 sun, 3 fill |
| 0x35, class 0x3A | probe volume `GIV_*`: spherical harmonics in four volume textures, index volume with cells of 4 m, priority +0x7C, metres per voxel +0x80 |
| 0x18 | zone settings by class: 0x28 sky light, 0x29 shadow splits, 0x2A ambient shadows, 0x2B exposure, 0x2C color table, 0x31 haze, 0x32 mist, 0x76 wind (direction as three half floats +0x48, strength +0x50, gusts +0x58) |
| type 5, group 1 | projected decal `DCL_*`: unit cube at +0x18 projected along Y, fade angle +0x78, strength +0x84 |

**Haze** (0x140410A40): falloff = (e^(5 VerticalFalloff) - 1) x 0.006783654913, density = (e^(9 DensityMultiplier) - 1) x 0.000178064685. Densities count in halvings: what remains is 2^(-density).

**Mist** (`volumetric_fog_*_cs`, 0x1404D9220): density as stored, full below `VerticalRelativePosition` **measured from the camera's height**, thinning with e^(-VerticalFalloff x height) above it, faded in between one and two start distances. The air in front of the camera is cut into 240 x 135 x 128 cells, slice = 0.2 log2(1 + 31 distance / reach). Each cell scatters with its density and absorbs with DensityOpacity; sun, lamps and the probes' first coefficient x 0.282 light it evenly from all sides (1 / 4 pi). Rows are summed from front to back. Transparent surfaces and particles read the same cells.

**Deep snow.** Eight levels draw the snow's height from above into a texture; GodForge runs the same shaders for the whole level at once.

**Pressed snow.** Kratos, Atreus, the axe and some objects carry simple shapes on their joints with the material `MAT_C381C6126F07AFCB` (Kratos: 12 shapes of 286 vertices). They are drawn from above into the same height texture before the snow is made from it, so the snow sinks where feet, knees or the axe touch it. Models without these shapes leave no trail. Order: untouched heights, shapes (the lower value stays), limits such as rocks (the higher value stays), snow. Inferred: the two blend operations; the shader names and results fit. In the shade the pressed snow comes out brighter than the crust beside it; that is what the game's shader writes, but it was not compared with the running game.

**Areas loaded together.** `exec/dc/pc_le/gbl_wadloadtable.dcb`, name `DC_gbl_wadloadtable` at 0x88. At 0xD0 {pointer, count} of area rows (32 bytes: area hash, state hash, pointer, count), at 0xE0 the same for loading zones (40 bytes: area, zone, variation, pointer, count). Each row lists archives through pointers to strings. Pointers count from their own place. Names with `$` are placeholders. Inferred: `~` in front means the archive may stay but is not asked for. Hash: the same as for other names.

**Mirrored surroundings.** Zone setting class 0x34: EnableSSR +0x48, SSRMinimumGloss +0x50, RayDistance (u16) +0x56, ScreenBorder +0x5C, ObjectThickness +0x64; the byte after each says "not set". Rays follow the surface's gloss in steps of 1.5 pixels at half size and count as a hit between 1 - thickness / depth and 0.99 of the ray's depth. The result replaces the sky's reflection by saturate(2 x hits - 0.25), fading at the border and below the minimum gloss. Not compared with a picture from the running game.

**Collision.** Resource type 0x23, read by `src/resources/collision.cpp`. Every solid body in the archives reads (about 33,000 solid bodies and 10,000 areas). Entries are named index_kind_joint. The program names its library Sony Physics Effects.

- Header: u32 version 4, u8 kind +0x0C (0 solid; 2, 3, 5, 6 areas that start something), u8 shapes +0x0D, u8 surfaces +0x0E, u16 joint +0x10, u8 length of a shape record +0x12 (40 solid, 112 areas), authoring path +0x14 (128 bytes).
- Shape records from 0x94, 40 bytes: position 3f, quaternion xyzw, u32 layer +0x1C, u32 layers it stops +0x20, u8 surface +0x24 (0xFF: one per triangle), u8 type +0x26. Then 40 bytes per surface (u32 ID +0x0C, GUID +0x10), then each shape's own data.
- Types, axis along X: 0 ball (radius), 1 box (three half sizes, negative on mirrored objects), 2 capsule and 3 cylinder (radius, half length), 4 hull (`PECV`), 5 large mesh (`PELM`), 6 ball again. A capsule's half length can be negative; its size counts.
- `PECV`: u16 version 0x0700 +4, half size 3f +6, u8 corners +0x12, u16 index count +0x13, u32 size +0x15, corners from +0x24, then u16 triangles.
- `PELM`: u16 version 0x0700 +4, u8 variant +6 (2 plain, 3 packed), center 3f +7, half size 3f +0x13, u32 pieces +0x1F, u32 size +0x33, margin +0x37, then from +0x40 a tree (u32 size, u32 nodes, 11 bytes each). Each piece: u32 size, u8 corners, edges, facets, box 6f, corners (12 bytes, or 3 x int16 as a share of the mesh's box), edges of 4 bytes, facets of 26 or 16 bytes (three corner numbers, three edge numbers, u32 surface), then a tree of 9 bytes per node.
- Layers, from the program's own table: Environment 0x2, Player 0x4, AI 0x8, GroundVehicle 0x10, Water 0x20, Camera 0x40, Projectile 0x80, Ragdoll 0x200, Throwable 0x400, InvisibleBarrier 0x800, Custom1 to 3 0x1000 to 0x4000, Trigger 0x8000, FightSpaceObstacle 0x10000.
- Bodies hang on object prototypes by GUID. Place in the world: shape x joint at rest x object.
- Radius before length is confirmed by fit: trunks of pines and Kratos' limbs lie inside their shapes.

Unknown: what sets type 6 apart from type 0 (it is used for heads and limb joints). Inferred: +0x13 of the header marks a body as one of several pieces. The 112-byte records of areas are counted, not read. Type 9 (`PHY_PhysicsObject`) is a 176-byte body description.

**Walls that scripts switch.** Scripts are Lua 5.2 chunks (group 0x24, type 0): two paths of 256 bytes, u32 1, then the chunk from 0x204 (header `1B4C7561 52 00 01 04 08 04 04 00`: 8-byte text lengths, numbers are floats). `src/resources/scripts.cpp` reads them as data and never runs them. Level objects are named there as `GameObjects.<name>`, in the archive as `go<name>`. `HideCollision` takes away an object's collision, `ShowCollision` brings it back: 310 such objects in 89 areas.

- The flag 0x10000 at +0x64 of a placed object means that its collision starts switched off. Inferred: all six switched objects that carry it are switched on by a script, and none of the 141 that scripts only switch off has it.
- A wall also starts off when `OnScriptLoaded`, `OnFirstStart` or `OnStart` always hides it, directly or through a function it always calls. What is done only under a condition counts as not done.
- Each such wall is a layer, "Switched walls / name", in the state the area has on the first visit. `walls <archive>` lists them with the functions that switch them.
- Not followed: walls found through a search (`FindSingleGOByName`), a script's own object (`thisObj`), tables of objects. They keep their collision.

**Walking** in the level view uses that collision: shapes that stop the player are floors and walls, those that stop the camera hold the camera. Where the game has no floor, visible surfaces count (without plants). Level > Collision, or `render-level --collision`, draws the shapes: orange stops the character, red is an invisible wall, blue stops only the camera. Ours, not the game's: floors up to 60 degrees, steps up to 55 cm, body 32 cm in radius. Speeds are those of the clips (Kratos: walk 1.5, jog 3.0, run 4.0 m/s). Characters without such clips borrow those of Kratos by joint name, and the log says so. Where the game's Kratos stops was not compared with the running game.

Inferred:
- Which zone applies: by area number in the name, the plain one last.
- Far scenery (`for000_sky`) hangs below the real ground where the probes are black, so it is lit by the sky alone.
- The moving of probe lookups off the surface.
- Surfaces whose only texture is `TX_grid_*`, or whose material is the program's plain green one (`MAT_47997E0930AD7824`, no textures; used by `locator`, `pwaypoint`, `dynamicnav_root` and the like), are placeholders; they are in a layer of their own, off at first.

**White balance** (0x1409D4170, 0x1409D42D0, 0x1409D3530): T. Helland's temperature approximation as linear light, adapted to D65 with the Bradford matrix. The program multiplies row vectors by that matrix as stored for column vectors, so it is applied transposed; the brightness is not renormalized. At 3200 K white becomes 0.58, 1.08, 1.58, and violet turns blue. The tone curve starts at middle grey (.18); darker values pass unchanged.

**Sky light.** The record of a sky cube (0x8021) ends with 18 sets of 12 floats (red, green, blue x 4 spherical harmonics) from 0x164: full, top, top with bounce, each plain, clamped and geometric, then the same for diffuse light. Surfaces use set 7, top with bounce (0x284).

**Against the game.** House area in winter, colors before the tone curve, red and blue relative to green: sunlit snow 1.00/0.91, shaded snow 0.99/1.04, haze 1.25/1.35 in the game; GodForge gives the same within about 5%.

**Bloom** (shaders `posteffectscombined_halfres`, `bloom_cs`; constants filled at 0x1404135D0): the exposed picture is reduced to a quarter, each group of four weighted by 1/(1 + brightest). Brightness l = .299 R + .587 G + .114 B passes a ramp ((l - Start) / (Full - Start)) ^ ContributionFalloff and is limited to MaxLuminance with MaxFalloff. A 25-tap blur of NarrowBloomSigma pixels runs at that size, a 37-tap blur of WideBloomSigma at half of it; they are added with FinalScale x their own scale, after exposure and before white balance. The radii are pixels of the game's render size; GodForge uses those of a 1080-line picture for every size.

**Vignette**: v = saturate((x Scale y (1-x)(1-y)) ^ Falloff (1 - Brightness) + Brightness), blended from VignetteColor (black by default), after white balance.

**Lamp shadows** (`forwardplusshadowsresolve_cs`): up to 16 lamps at a time, one depth map each; size, filter radius in texels and bias come from the lamp's record (+0x5A, +0x64, +0x60). Eight comparisons on a fixed disc turned per pixel; scattering surfaces read the thickness instead. Here: 16 places of 1024 for the nearest lamps. A spot lamp takes one; a point lamp takes two and looks along the six axes with maps of at most 512. The layout for point lamps is our own, and reading the bias as metres is a guess: as an offset in map depth, the campfire's 0.2 in `foot100_base` erased most of its shadows. The distance at which the game drops a shadow (+0x5C) is not applied.

**Lamp fading**: nothing beyond CullingDistance (+0x28) from the camera. Inferred: the fade ends there and is CullingFadeDistance (+0x2C) long; no lamp stores a fade longer than its distance.

**Against the game, characters**: Kratos standing in the winter light (`render-level --stand kratos`): beard to cheek brightness .24 to .28 depending on the spot, .24 in a picture from the running game; red to blue of the beard .83 against .81.

Particles: EFFECT_FORMATS.md.

**Running water.** Rivers and drifting skies shift their textures along a flow map. Their shaders read `windTime`, which the program sets to seconds x 0.01 (0x1404D3CE5; the seconds add up every frame at 0x1404780BC). Other water has a clip of its own: ANIMATION_FORMATS.md, "Value tracks". Only the texture moves; the lake surface that is lifted by a drawn height map (`crt_waterheight_*`) stays flat.

**Live maps.** Some textures are not files: the game draws them from above while it runs, and materials read them. A definition is a resource of type 1, 453 bytes: u16 10 and 3 at the start, start color 3f +0x90 and its alpha +0xA0, how it is cleared u32 +0x80 (0 not, 1 color, 2 fade, 3 and 4 shift along and fade, 5 shift along), size u16 x 2 +0x184, covered area in metres 3f +0x188, id as text +0x1A0. Found: `waterheightsRT` (512 x 512 for 10 x 10 m), `watermasksRT` (920 x 510), `beachesRT`, two for deep snow, `WindAdjust`, `watercaustics_RT`, `magicBridgeRT`, `peakMagicRT`, `Bifrost_RT` and a few more. How a material names them: MATERIAL_SYSTEM.md. Checked in 16 archives: every live map a material asks for has a definition. Inferred: +0x78 what it follows (0 the player, 1 the camera), +0x84 width of the edge that is cleared. Unknown: +0x7C, +0x88, +0x9C.

**Waves.** Invisible sheets over the water carry `heights_customrt_ps` (height) and `waterfoam_flow_customrt_ps` (foam). GodForge runs these shaders into both maps; the lake's own shader then steps along the view ray through the heights, lifts the surface by R x G x 0.45 m and writes its own depth. Ours, not the game's: 3072 x 3072 for 120 m in front of the camera (more when it is far away) instead of 10 m around the player. Inferred: alpha blending of the sheets and their order. Looked at on the Lake of Nine, not compared side by side with the running game. The other live maps, snow and plants aside, keep their start color.

**Plants in the wind.** A placed plant has a `WLP_<id>` record (type 7, 88 bytes: 0x50010, own id at +0x0C, then 15 values) among its prototype's children. Read from the program's code and shaders:

| At | Value | At | Value | At | Value |
|---|---|---|---|---|---|
| +0x1C | lowSpeedDensity | +0x30 | rotationMode (u32) | +0x44 | treeMode (u32) |
| +0x20 | highSpeedDensity | +0x34 | stretchiness | +0x48 | treeBend |
| +0x24 | highSpeed | +0x38 | useWindAtPivot | +0x4C | treeWeightScale |
| +0x28 | weightScale | +0x3C | swaySpring | +0x50 | treeHeight |
| +0x2C | bend | +0x40 | swayDamping | +0x54 | treeLeafLag |

- Meshes: vertex semantic 14 (TEXCOORD7, four half floats) is the offset to the point a leaf turns about, and how far it bends. Trunks have semantic 13 (TEXCOORD6, one float) instead: only how far. Parts with neither stay stiff even on a plant that moves (fallen logs). The original vertex shaders move the corners but leave the normals as they are.
- GodForge runs the game's `windleaves_cs_820ead78` once per step for all plants of a level; it keeps 96 bytes of state and writes 160 bytes for each. The bending itself is our version of the original vertex shader code.
- The shader's noise volume (64 x 32 x 64, random directions) is made by the program when it starts, so ours differs in its numbers, not in its kind. It drifts with the wind: offset -= wind x (1 + gusts) x time.
- Wind: zone setting 0x76, usually in a zone of its own. The byte that marks a value as not set is ignored for it: the program's blending (0x14058D8C0) never reads it, and most winds carry it on their direction. Scripts choose among several strengths; GodForge takes the area's own, else the season's, else the one with the plainest name (guess).
- Kratos' house: 8,381 of 20,826 placed parts move; 4 belong to an object with several records, where the first is used (guess); 160 have bend data but no record and stay still.
- Missing: placed wind sources (`WND_`) and the game's small wind simulation around the player, which characters stir (`WND_windWake`). Looked at in winter and storm, not compared side by side with the running game.

**Plants and bodies.** Plants lean away from characters through the live map `WindAdjust` (384 x 384 for 30 x 30 m around the player, heights above a whole metre below the feet, start color 32).

- Who pushes: at least 24 character archives hold simple shapes with a material whose shader is `windadjust_customrt_ps`. It writes the height of the shape: R is the lowest height, A a second height that climbs 0.4 m a second (the time a plant has been free). Characters without such shapes leave plants alone.
- Each step the game's `customrt_clearscrollcopy_cs_1e238528` moves the old map along with the player and lets A climb, except within about 0.65 m of the middle. GodForge runs both shaders as they are.
- Who leans: materials that name the map as an input, about 98 in 10 archives; 4,388 parts at Kratos' house, 2,090 in `for100_river`. Their vertex shader reads the map at the point a leaf turns about, leans it away from the low place (up the slope of R) by at most weightScale x the plant's size (size counts up to 1), and swings it back with swaySpring. That formula is our version of the original code.
- Inferred, not read from the game: where shapes overlap the lowest counts, R is replaced and A only takes lower values; the middle of the map is the middle of the body's shapes; the map is dropped 10 s after the last body left.
- To see it: `godforge render-level for100_river --stand kratos --stand-at=-366,39,-790 --walk=-366,39,-778 --time 3`, with `--no-push` for the same picture without it. `godforge plants <level> --verbose` lists where such plants stand. Not compared side by side with the running game.

Some far trees are baked onto cards whose own opacity maps hold solid triangles with straight sides; close up that shows, also in their shadows. It is in the files.

Not drawn: rings around boats and swimmers. The game can place local reflection probes (class 0x39), but no level does. Neighboring areas are loaded as far as video memory allows; cutscenes, enemies and sound archives are left out.

## Not decoded
Instance flags at +0x64 other than 0x10000, object kind 4, some mesh-decal outputs.

## Export
`export-level` writes one GLB: a group per layer, a node per placement, meshes shared between placements, finest detail. Each material is baked by its original shader. Repeating textures stay repeating; when a mesh spans several tiles, up to eight go into one image. Painted blends become the most common mix plus vertex colors measured from the original shader. Use `--radius` with `--near x,y,z` for part of a level; the Kratos house with 25 m around it is 3.2 million triangles and 260 MB.
