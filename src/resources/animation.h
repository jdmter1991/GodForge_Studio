#pragma once
// Skeletal animation: ANM packages (inline + .as streamed acts), rig layouts, and the keyed/uniform clip codec. Layout: docs/ANIMATION_FORMATS.md
#include "resources/resources.h"
namespace gf {
struct JointPose { V3 scale{1, 1, 1}; Quat rot; V3 pos; };
/// Codec-order description of a rig. animToJoint maps codec channels to skeleton joints; runtime-driven joints have no channel.
struct RigLayout { uint32_t hash = 0, jointCount = 0, channelCount = 0, floatCount = 0; struct Segment { uint32_t firstJoint, joints, firstChannel, channels; }; std::vector<Segment> segments;
    std::vector<JointPose> defaults; std::vector<float> floatDefaults; std::vector<int> animToJoint; std::vector<int> drivenJoints; float worstMatch = 0; };
struct ClipState { uint32_t type, count, stride; float frameTime; uint64_t offset; };
struct ClipRef { std::string name; float duration = 0; uint64_t block = 0; /* absolute offset of the clip header in its container */ uint64_t skin = 0; /* absolute payload offset */ bool hasSkin = false; std::vector<ClipState> states; };
struct Act { std::string name; uint64_t hash = 0; bool streamed = false; uint64_t offset = 0; uint32_t size = 0, flags = 0; std::vector<ClipRef> clips; std::string error; };
struct AnimPose { std::vector<JointPose> channels; std::vector<float> floats; };
/// A value that changes in steps: one per frame, the last one held. Attachment tracks hold the joint a weapon hangs on, on/off tracks whether a joint's parts are shown.
struct StepTrack { uint32_t id = 0; float frameTime = 1.f / 30; std::vector<uint32_t> values; uint32_t at(float seconds) const; };
std::vector<StepTrack> decodeSteps(View container, const ClipRef&, const ClipState&);
class SkinClip {
public:
    explicit SkinClip(View payload); // validates the header and every group table
    uint32_t frames() const { return nf_; } float fps() const { return fps_; } float seconds() const { return nf_ > 1 ? float(nf_ - 1) / fps_ : 0; } uint32_t rigHash() const { return hash_; } float tolerance() const { return tol_; } bool uniform() const { return !(enc_ & 0x20); }
    uint32_t channels() const; std::map<uint8_t, uint32_t> opcodes() const;
    void sample(float frame, const RigLayout&, AnimPose& out) const;
    std::vector<StepTrack> attach, visible; // filled in by AnimPackage::clip
private:
    struct Group { uint32_t off, seg, n; uint8_t joints, floats; std::vector<uint16_t> keys; std::vector<uint32_t> offs; }; struct Item { size_t a, b; float t; };
    void find(const Group&, float frame, size_t base, const uint16_t* p, std::vector<Item>&) const;
    View b_; uint32_t hash_ = 0, nf_ = 0; uint16_t enc_ = 0; float fps_ = 30, tol_ = 0; std::vector<Group> g_;
};
class AnimPackage {
public:
    AnimPackage(const Game&, const std::string& wad, const std::string& anmName, const Skeleton&);
    const std::vector<Act>& acts() const { return acts_; } const RigLayout& rig() const { return rig_; } const std::string& wad() const { return wadName_; } const std::string& name() const { return name_; }
    std::shared_ptr<SkinClip> clip(const Act&, const ClipRef&) const; int find(std::string_view act) const; View container(const Act&) const; View bytes() const { return d_; }
    static std::vector<std::string> list(const Wad&);
private: std::shared_ptr<Wad> wadp_; std::string wadName_, name_; View d_; std::unique_ptr<MappedFile> as_; std::vector<Act> acts_; RigLayout rig_;
};
std::vector<Act> parseActs(View anm, View streamFile);
RigLayout decodeRigLayout(View anm, const Skeleton&);
/// Writes channel transforms onto a copy of the bind pose and returns world matrices (scale is not inherited through segment-scale compensation; see docs).
std::vector<M44> poseWorld(const Skeleton&, const RigLayout&, const AnimPose&);
}
