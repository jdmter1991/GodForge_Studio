#pragma once
// Every model of the game as one list, grouped so that people and animals come first.
#include "index/index.h"
namespace gf {
enum class ModelKind { Creature, Moving, Still }; /* people and animals; anything else with clips of its own; the rest */
struct ModelEntry { std::string name /* without MDL_ */, label, wad; ModelKind kind = ModelKind::Still; };
/// One entry per model name. Creatures are sorted by label, the others by name.
std::vector<ModelEntry> modelList(const Index&);
/// Readable name for a person or animal, empty for everything else. The file names are the game's; the labels are ours.
std::string creatureLabel(const std::string& model);
}
