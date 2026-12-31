#pragma once
// Readers for the PC 2018 containers. Layouts: docs/ARCHIVE_FORMATS.md
#include "core/common.h"
#include <mutex>
namespace gf {
enum class ResType : uint16_t { Ref = 0, Raw = 1, Object = 0x3D, Shader = 0x0B, Material = 0x14, Emitter = 0x51, Anim = 0x72, Model = 0x8E, Mesh = 0x98, TexHeader = 0x8021, TexData = 0x80A1, MeshData = 0x8198 };
struct WadEntry { uint16_t group = 0, type = 0; uint32_t size = 0; uint64_t offset = 0; Guid guid{}; std::string name;
    bool is(ResType t) const { return group == 1 && type == uint16_t(t); } };
class Wad {
public:
    explicit Wad(const fs::path&); 
    Wad(View bytes, std::string name); // for tests
    const std::string& name() const { return name_; }
    const std::vector<WadEntry>& entries() const { return entries_; }
    View data(const WadEntry& e) const { return v_.sub(size_t(e.offset), e.size); }
    View bytes() const { return v_; } View data(size_t i) const { return data(entries_.at(i)); }
    /// First entry with this name/type holding data; -1 if absent.
    int find(std::string_view name, ResType) const;
    int findGuid(const Guid&, ResType) const;
    /// References stored in the group (GroupStart..GroupEnd) that follows a definition entry.
    std::vector<size_t> children(size_t defIndex) const;
private:
    void parse(); std::unique_ptr<MappedFile> f_; View v_; std::string name_; std::vector<WadEntry> entries_;
    std::unordered_multimap<std::string, size_t> byName_; std::unordered_multimap<Guid, size_t, GuidHash> byGuid_;
};
struct TexBlock { uint64_t offset; uint32_t rawSize; uint64_t blockSize; uint8_t mipSmall, mipLarge; uint16_t file, width, height; };
class Texpack {
public:
    explicit Texpack(const fs::path& texpack); const std::string& name() const { return name_; }
    size_t count() const { return map_.size(); } bool contains(uint64_t h) const { return map_.count(h) != 0; }
    std::vector<TexBlock> blocks(uint64_t hash) const; // largest mip first
    /// Full GNF (0x100 header + tiled mips, largest first), or empty.
    /// `limit` leaves out chunks whose largest mip is bigger; `skipped` tells how many mips that were.
    std::vector<uint8_t> gnf(uint64_t hash, uint32_t limit = 0, uint32_t* skipped = nullptr) const;
    std::vector<View> pieces(uint64_t hash, uint32_t limit) const; // where gnf() will read
private: fs::path path_; std::string name_; std::vector<uint8_t> toc_; std::unordered_map<uint64_t, uint64_t> map_; mutable std::unique_ptr<MappedFile> data_; mutable std::mutex lock_;
};
class Lodpack {
public:
    explicit Lodpack(const fs::path& lodpack); const std::string& name() const { return name_; } size_t count() const { return map_.size(); }
    std::optional<View> find(uint64_t hash) const;
private: fs::path path_; std::string name_; struct Loc { uint64_t off; uint32_t size; }; std::unordered_map<uint64_t, Loc> map_; mutable std::unique_ptr<MappedFile> data_; mutable std::mutex lock_;
};
/// Asks Windows to read mapped ranges ahead, in disk order. A hint only: failures are ignored.
void prefetch(std::vector<View> ranges);
/// Read-only virtual filesystem over one installation.
class Game {
public:
    explicit Game(fs::path root);
    static std::vector<fs::path> detect();
    static bool looksValid(const fs::path&);
    const fs::path& root() const { return root_; } const fs::path& wadDir() const { return wads_; }
    std::string buildString() const;
    std::vector<std::string> wadNames() const;
    std::shared_ptr<Wad> wad(const std::string& name) const;
    std::vector<uint8_t> streamedGnf(uint64_t hash, std::string* pack = nullptr, uint32_t limit = 0, uint32_t* skipped = nullptr) const;
    std::optional<View> streamedMesh(uint64_t hash, std::string* pack = nullptr) const;
    void prefetchTextures(const std::vector<uint64_t>& hashes, uint32_t limit) const;
    const std::vector<std::unique_ptr<Texpack>>& texpacks() const { return tex_; } const std::vector<std::unique_ptr<Lodpack>>& lodpacks() const { return lod_; }
private: fs::path root_, wads_; std::vector<std::unique_ptr<Texpack>> tex_; std::vector<std::unique_ptr<Lodpack>> lod_; mutable std::map<std::string, std::weak_ptr<Wad>> open_; mutable std::unique_ptr<std::mutex> lock_ = std::make_unique<std::mutex>();
};
}
