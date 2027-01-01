#pragma once
// What the game itself calls each piece of equipment, which mesh parts it shows and in which material variant.
// Layout and evidence: docs/RESOURCE_FORMATS.md, "Equipment".
#include "resources/gear.h"
namespace gf {
/// The engine's 64-bit name hash: one-at-a-time without the closing mix, over the upper-case name.
uint64_t nameHash(std::string_view);
struct ItemPart { uint64_t part = 0, look = 0; /* hash of the part label, and of the material variant or 0 */ };
struct EquipmentItem { std::string id, name, description; std::vector<ItemPart> parts; };
/// A shield is a whole object (`object`, the hash of its name) in one look, stated just before it; it comes back as one part with that look.
/// `known` holds the part labels of the model; anything else in a record is left alone.
std::vector<EquipmentItem> decodeEquipment(View table, const std::map<uint32_t, std::string>& texts, const std::set<uint64_t>& known, uint64_t object = 0);
std::map<uint32_t, std::string> decodeTexts(View);
/// Replaces the label-based armor choices by the game's items and appends their material variants to the model. Does nothing without the tables.
void addEquipment(const Game&, const Wad&, Model&, Gear&);
}
