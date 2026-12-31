#pragma once
// Minimal ZIP (PK3) support: reads stored and deflated entries, writes stored entries.
#include "core/common.h"
namespace gf {
std::vector<uint8_t> inflateRaw(View src, size_t expected);
class ZipReader { public: explicit ZipReader(const fs::path&); bool has(const std::string& name) const; std::vector<uint8_t> read(const std::string& name) const; /* names are compared in lower case */ private: struct Entry { uint32_t offset, packed, size, crc; uint16_t method; }; MappedFile f_; std::map<std::string, Entry> e_; };
uint32_t crc32(const void*, size_t);
/// Writes a PK3 from (archive name, bytes) pairs in a fixed order with a fixed timestamp, so equal input gives equal files.
void writeZip(const fs::path&, const std::map<std::string, std::vector<uint8_t>>& files);
}
