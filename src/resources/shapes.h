#pragma once
// Shapes a mesh takes on point by point as its pose or expression changes ("PSD", pose space deformation, in the game's program): a cheek that
// rises, an eyelid that folds, cloth that bunches at an elbow. Added to the resting mesh before the skin weights move it. Layout: docs/MESH_SHAPES.md
#include "resources/resources.h"
namespace gf {
/// A set of shapes that is looked up together: `inputs` numbers of the rig are compared with the key pose of every shape.
struct ShapeGroup { std::string name; std::vector<uint32_t> source; /* id of the rig output behind each input */ std::vector<std::string> shape; std::vector<float> solve, key, width; std::vector<int> kernel; std::vector<uint8_t> on; };
/// How far one group moves the points of one drawn part. Each sample packs nine numbers per point: offset, change of the normal, change of the tangent.
struct ShapePart { uint32_t draw = 0, vertices = 0, bits = 0; int group = 0; std::array<uint8_t, 9> field{}; std::array<float, 9> scale{}, move{}; std::vector<uint16_t> sample; /* per shape; at or past the number of samples: none */ std::vector<uint16_t> point; std::vector<std::vector<uint16_t>> data; /* per sample: nine numbers a point, unpacked but not scaled */ };
struct ShapeUse { int shape = 0; float weight = 0; };
class ShapeSet {
public:
    std::vector<ShapeGroup> groups; std::vector<ShapePart> parts; std::vector<std::vector<int>> slot; /* where each input stands in the rig's values, -1: nowhere */
    size_t unconnected = 0;
    /// Finds every input among the outputs of the rig.
    void connect(const HelperRig&);
    /// The shapes each group shows for these rig values: at most eight, in the order of the file.
    std::vector<std::vector<ShapeUse>> uses(const std::vector<float>& values) const;
    static std::vector<ShapeUse> uses(const ShapeGroup&, const float* input);
    bool moves(uint32_t draw) const;
    /// Moves the points of the drawn part `draw`. Arrays hold the resting mesh and receive the result.
    void apply(uint32_t draw, const std::vector<std::vector<ShapeUse>>&, std::vector<V3>& pos, std::vector<V3>& nrm, std::vector<V4>& tan) const;
};
/// `block` starts at the offset the mesh definition names at 0x40; `data` is the mesh's own vertex data in the archive.
ShapeSet decodeShapes(View block, View data);
}
