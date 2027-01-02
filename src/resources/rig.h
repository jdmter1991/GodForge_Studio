#pragma once
// The small node graph the game runs after every animation pose: it turns, slides and scales the helper joints of armor, belts and muscles
// that no clip moves itself. Layout and formulas: docs/RIG_NODES.md
#include "resources/resources.h"
namespace gf {
enum class RigKind : uint8_t { PoseReader = 100, MultiTrigger = 101, DriverBank = 102, TransformAttr = 104, Sample = 105, Blend = 106, Driver = 107, MaterialDriver = 108 };
struct RigInput { float value = 0; uint32_t source = 0; /* id of the output it reads */ std::string node; /* and the node that has it: output ids repeat */ bool remap = false; float from[2]{0, 1}, to[2]{0, 1}; };
struct RigSample { std::vector<float> key, value; float width = 1; int kernel = 0; bool base = false; };
struct RigNode {
    RigKind kind{}; std::string id; /* see rigId */ M44 frame; /* pose reader: what it measures against, inside the joint's parent */ std::vector<RigInput> in; std::vector<uint32_t> out; int joint = -1;
    int axis = 0, curve = 0; float angle[2]{}, twist[2]{}, slide[2]{}, twistFree = 1, slideFree = 1; // pose reader
    int mode = 0; bool translate = false, rotate = false, scale = false, world = false; int transforms = 1; // trigger, attribute, driver
    Guid material{}; int map = 0; // material driver: the archive id of the material, and which of its three wrinkle maps
    std::vector<std::string> sampleIds; RigSample sample; // blend, sample
};
RigNode decodeRigNode(View);
/// How blends name their samples: the first 96 bits of the sample's archive id as text (the last 32 differ by a fixed offset in every file).
std::string rigId(const Guid&);
/// How near a sample is, from the squared distance and the sample's width.
float rigKernel(int kernel, float squared, float width);
/// The reading of a pose reader: 1 inside the first angle, 0 beyond the second. `turned` is the joint seen from the reader's frame.
float readPose(const RigNode&, const M44& turned);
M44 rigMatrix(const float* nine, bool translate, bool rotate, bool scale); void rigValues(const M44&, bool translate, bool rotate, bool scale, float* nine);
/// How strongly each of a material's three wrinkle maps shows in each of its 32 face regions: map * 32 + region.
struct FaceWrinkles { Guid material{}; std::array<float, 96> value{}; };
class HelperRig {
public:
    HelperRig() = default; HelperRig(std::vector<RigNode>, const Skeleton&);
    /// Moves the driven joints, and whatever hangs on them, in place. `world` holds the clip's pose, `values` its numbers (see Skeleton::values), `face` receives what goes to materials.
    void apply(const Skeleton&, std::vector<M44>& world, const std::vector<float>* values = nullptr, std::vector<FaceWrinkles>* face = nullptr, std::vector<float>* all = nullptr /* receives every number of the graph, see slotOf */) const;
    /// Where the output with this id stands among those numbers, -1 if no node has it.
    int slotOf(uint32_t id) const { auto it = outs_.find(id); return it == outs_.end() ? -1 : it->second; }
    size_t size() const { return nodes_.size(); } const std::vector<RigNode>& nodes() const { return nodes_; } const std::vector<int>& driven() const { return driven_; }
    size_t unconnected = 0; std::vector<std::string> open; /* who asks, and for which value */ /* inputs whose source exists nowhere; the game reads them as 0 */ size_t damaged = 0; /* nodes that could not be read */
private:
    struct Wire { int from = -1; int remap = -1; }; struct Map { float lo, hi, to, slope; }; struct Solver { int first = 0, samples = 0, inputs = 0, outputs = 0; std::vector<RigSample> s; std::vector<float> weight, base; };
    std::vector<RigNode> nodes_; /* in the order they are worked out */ std::vector<int> slot_, wire_, solver_; std::vector<Wire> wires_; std::vector<Map> maps_; std::vector<Solver> solvers_; std::vector<int> driven_, below_; size_t values_ = 0, given_ = 0; /* slots, and where the clip's numbers stand in them */ bool faces_ = false; std::unordered_map<uint32_t, int> outs_;
};
/// The graph that belongs to the skeleton entry `object`: its nodes stand right before it. Null when there is none.
std::shared_ptr<const HelperRig> loadRig(const Wad&, size_t object, const Skeleton&);
}
