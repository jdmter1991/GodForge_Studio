#pragma once
// Values of a material that change by themselves: running water, drifting fog sheets, flickering glow. Layout: docs/ANIMATION_FORMATS.md, "Value tracks".
#include "resources/resources.h"
namespace gf {
struct ValueTrack { std::vector<uint32_t> floats; /* which of the clip's numbers */ float frameTime = 1.f / 30; uint32_t lead = 0, frames = 0, tail = 0; /* frames the first and last value are held */ std::vector<float> values; /* frames x floats */ float at(size_t number, float seconds) const; };
struct MaterialMotion {
    struct Target { uint64_t name = 0, layer = 0; uint32_t first = 0, count = 0; }; std::vector<Target> targets; std::vector<ValueTrack> tracks; float seconds = 0;
    /// Writes the values for a moment (looped) into a copy of the material's constants. Returns how many parameters it found.
    size_t apply(const Material&, std::vector<uint8_t>& constants, float time) const;
};
/// The value tracks of the act "default" of an animation package; empty when it has none.
MaterialMotion decodeMotion(View package);
/// Animation packages of an archive by the hash of their name; a material finds its own there by its id.
std::map<uint64_t, size_t> motionPackages(const Wad&);
}
