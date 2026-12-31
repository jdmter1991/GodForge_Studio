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
struct Move { uint32_t offset = 0; uint64_t act = 0, act2 = 0; std::vector<MoveLink> links; std::vector<MoveEvent> events; };
class CombatData {
public:
    explicit CombatData(const fs::path& dcb); const DataHeap& heap() const { return h_; } const std::vector<Move>& moves() const { return moves_; } const Move* at(uint32_t offset) const;
    /// What an event type does, and how sure we are: "confirmed" needs a readable name in the data itself.
    struct Meaning { const char* name; const char* evidence; }; static Meaning meaning(const MoveEvent&);
    nlohmann::json toJson(const std::vector<Act>& acts, const std::function<bool(const Move&, const std::string& act)>& keep, bool raw = true) const;
private: DataHeap h_; std::vector<Move> moves_; std::unordered_map<uint32_t, size_t> by_;
};
fs::path combatFile(const Game&, const std::string& wad);
}
