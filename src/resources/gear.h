#pragma once
// Selectable equipment, derived from the visibility-group labels the game stores in each model (never from a fixed mesh list).
#include "resources/resources.h"
#include <set>
namespace gf {
struct GearOption { std::string id, label; std::vector<int> groups; std::map<size_t, uint32_t> looks; /* mesh part -> material of the variant this item wears */ std::string item, description; /* the game's own record */ };
struct GearSlot { std::string id, label; bool optional = true; int selected = -1; /* -1 = nothing equipped */ std::vector<GearOption> options; int find(std::string_view id) const; };
struct Gear {
    std::vector<GearSlot> slots; std::set<int> base; /* always shown */ std::set<int> overlays; /* effect-only passes, never part of the appearance */ std::vector<uint32_t> rest; /* each mesh part's own material; empty when nothing swaps */ std::map<int, std::string> loose; /* labelled groups that no rule claims: hidden, listed for manual use */
    GearSlot* slot(std::string_view id); bool select(std::string_view slot, std::string_view option); /* "none" clears an optional slot */ std::set<int> visible() const; std::vector<uint32_t> materials() const; /* of every mesh part, with the chosen items' variants */
};
/// `materials` (WAD holding the model) lets effect-only overlays (wind, height, refraction passes) be recognised from their shader permutations.
Gear buildGear(const Model&, const Wad* materials = nullptr); std::string partLabel(const Model&, const SubMesh&);
}
