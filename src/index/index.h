#pragma once
// SQLite asset index: incremental (size+mtime per WAD), cancellable, contains only names and locations, never asset bytes.
#include "archives/archives.h"
#include <atomic>
struct sqlite3;
namespace gf {
struct AssetRow { int64_t id = 0; std::string wad, name; uint32_t entry = 0; uint16_t group = 0, type = 0; uint32_t size = 0; };
struct ActRow { std::string wad, package, name; bool streamed = false; float duration = 0; uint32_t clips = 0; };
struct IndexStats { uint32_t wadsTotal = 0, wadsParsed = 0, wadsSkipped = 0, wadsRemoved = 0; uint64_t assets = 0, acts = 0; std::vector<std::string> errors; double seconds = 0; };
class Index {
public:
    static constexpr int kSchema = 1;
    explicit Index(const fs::path& db); ~Index(); Index(const Index&) = delete;
    IndexStats update(const Game&, const std::atomic<bool>* cancel = nullptr, const std::function<void(uint32_t, uint32_t, const std::string&)>& progress = {}, unsigned threads = 3);
    /// type < 0 matches every type; text uses case-insensitive substring matching. References (type 0) are not indexed.
    std::vector<AssetRow> search(const std::string& text, int type = -1, const std::string& wad = {}, uint32_t limit = 500) const;
    std::vector<ActRow> acts(const std::string& text, const std::string& package = {}, uint32_t limit = 500) const;
    /// For each name the archive to take it from, using as few archives as possible.
    std::map<std::string, std::string> homes(const std::vector<std::string>& names, int type) const; std::vector<std::string> levels() const; /* archives with placed static geometry */
    std::map<int, uint64_t> typeCounts() const; uint64_t assetCount() const; static fs::path defaultPath();
private: void exec(const char*) const; sqlite3* db_ = nullptr;
};
const char* typeName(uint16_t group, uint16_t type);
}
