#pragma once
// Move data from exec/dc/pc_le/*.dcb. Layout and evidence: docs/COMBAT_DATA.md
#include "archives/archives.h"
#include "resources/animation.h"
#include <json.hpp>
#include <unordered_set>
namespace gf {
/// Typed object heap of one .dcb file. Pointers are self-relative; a table lists every one of them, so objects can be walked without guessing.
class DataHeap {
public:
    explicit DataHeap(const fs::path& dcb); View bytes() const { return d_; } size_t pointers() const { return ptr_.size(); } size_t objects() const { return starts_.size(); }
    bool isPointer(uint32_t at) const { return ptr_.count(at) != 0; } std::optional<uint32_t> follow(uint32_t at) const { auto i = ptr_.find(at); return i == ptr_.end() ? std::nullopt : std::optional(i->second); }
    uint32_t sizeOf(uint32_t object) const; /* up to the next referenced object */ std::string text(uint32_t object) const; /* printable string or empty */ const std::vector<uint32_t>& starts() const { return starts_; } const std::map<uint32_t, std::string>& named() const { return named_; }
private: std::unique_ptr<MappedFile> f_; View d_; std::unordered_map<uint32_t, uint32_t> ptr_; std::vector<uint32_t> starts_; std::map<uint32_t, std::string> named_;
};
struct MoveEvent { uint32_t offset = 0, size = 0; uint16_t type = 0, flags = 0; float start = 0, end = 0; uint64_t cls = 0; std::vector<std::string> texts; };
struct MoveLink { uint32_t offset = 0, size = 0; std::optional<uint32_t> target; float open = 0, close = 0; uint32_t kind = 0; std::optional<uint32_t> shared; };
/// "Kratos carries this, at a level from `low` to `high`." Item 1 is the axe, 3 the blades; most other numbers have no known name.
struct CueNeed { uint16_t item = 0; uint8_t low = 0, high = 0; };
/// Something a move shows at a moment: an effect at a joint, the streak behind a blade, fire along a chain. Times are fractions of the clip.
struct MoveCue {
    enum Kind { Effect, Trail, ChainEffect, ChainTrail, ChainGlow }; Kind kind = Effect; uint32_t offset = 0; float start = 0, end = 0;
    uint64_t attachment = 0, effect = 0, joint = 0; /* hashes of names; attachment 0 is the character */ V3 scale{1, 1, 1}, place, turn; /* degrees */ V4 tint{1, 1, 1, 1}; uint32_t flags = 0, side = 0; /* chains: 1 and 2 */ float numbers[9] = {}; /* of a streak, as stored at +0x14 */
    std::vector<CueNeed> needs; bool unclear = false; /* also depends on something that is not understood */
    /// Whether it happens with these items. `level` returns the level of an item, or -1 when it is not there.
    bool happens(const std::function<int(uint16_t)>& level) const;
};
struct Move { uint32_t offset = 0; uint64_t act = 0, act2 = 0; std::vector<MoveLink> links; std::vector<MoveEvent> events; };
class CombatData {
public:
    explicit CombatData(const fs::path& dcb); const DataHeap& heap() const { return h_; } const std::vector<Move>& moves() const { return moves_; } const Move* at(uint32_t offset) const;
    /// What a move shows, with the conditions it hangs on.
    std::vector<MoveCue> cues(const Move&) const;
    /// Moves that play this animation.
    std::vector<const Move*> movesOf(uint64_t act) const;
    /// What an event type does, and how sure we are: "confirmed" needs a readable name in the data itself.
    struct Meaning { std::string name; const char* evidence; }; static Meaning meaning(const MoveEvent&);
    nlohmann::json toJson(const std::vector<Act>& acts, const std::function<bool(const Move&, const std::string& act)>& keep, bool raw = true) const;
private: DataHeap h_; std::vector<Move> moves_; std::unordered_map<uint32_t, size_t> by_;
};
fs::path combatFile(const Game&, const std::string& wad);
}
