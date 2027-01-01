#pragma once
// The part of a surface inside a projected decal's box, as geometry of its own.
#include "render/renderer.h"
namespace gf {
struct CutSurface { std::vector<V3> pos, nrm; std::vector<V2> uv; std::vector<float> alpha; std::vector<uint32_t> indices; /* game winding, like SubMesh */ };
/// Appends what lies inside `box` of a part placed at `world`, lifted off the surface by `lift` metres. Texture coordinates span the box as Renderer::bakeBox draws it.
void cutSurface(CutSurface&, const SubMesh&, const M44& world, const ProjectedDecal& box, float lift);
}
