#pragma once
// GodForge core: bounded reads, read-only mapped files, small math.
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace gf {
namespace fs = std::filesystem;
struct ParseError : std::runtime_error { using std::runtime_error::runtime_error; };
/// Bounds-checked view over immutable bytes. Every parser reads through this.
struct View {
    const uint8_t* p = nullptr; size_t n = 0;
    View() = default; View(const uint8_t* d, size_t s) : p(d), n(s) {}
    View(const std::vector<uint8_t>& v) : p(v.data()), n(v.size()) {}
    template <class T> T at(size_t o) const { check(o, sizeof(T)); T v; std::memcpy(&v, p + o, sizeof(T)); return v; }
    View sub(size_t o, size_t s) const { check(o, s); return {p + o, s}; }
    View from(size_t o) const { check(o, 0); return {p + o, n - o}; }
    std::string str(size_t o, size_t maxLen) const {
        if (o > n) throw ParseError("string offset out of range");
        size_t e = o, lim = (maxLen > n - o) ? n : o + maxLen;
        while (e < lim && p[e]) ++e;
        return {reinterpret_cast<const char*>(p) + o, e - o};
    }
    void check(size_t o, size_t s) const {
        if (o > n || s > n - o) throw ParseError("read of " + std::to_string(s) + " bytes at " + std::to_string(o) + " exceeds " + std::to_string(n));
    }
    std::vector<uint8_t> copy() const { return {p, p + n}; }
};
/// Read-only memory map. Game files are opened with GENERIC_READ only and are never modified.
class MappedFile {
public:
    explicit MappedFile(const fs::path&); ~MappedFile();
    MappedFile(const MappedFile&) = delete; MappedFile& operator=(const MappedFile&) = delete;
    View view() const { return {data_, size_}; }
private:
    void *file_ = nullptr, *map_ = nullptr; const uint8_t* data_ = nullptr; size_t size_ = 0;
};
using Guid = std::array<uint8_t, 16>;
struct GuidHash { size_t operator()(const Guid& g) const { uint64_t a, b; memcpy(&a, g.data(), 8); memcpy(&b, g.data() + 8, 8); return size_t(a ^ (b * 0x9E3779B97F4A7C15ull)); } };
std::string hex(const void* p, size_t n);
std::string hex64(uint64_t v);
std::string lower(std::string s);
std::string safeName(std::string s);
std::string utf8(const fs::path&);
void writeFile(const fs::path&, const void*, size_t);
inline float halfToFloat(uint16_t h) { uint32_t s = uint32_t(h & 0x8000) << 16, e = (h >> 10) & 31, m = h & 1023; if (!e) return (s ? -1.f : 1.f) * float(m) * std::ldexp(1.f, -24); return std::bit_cast<float>(s | ((e == 31 ? 255u : e + 112u) << 23) | (m << 13)); }
struct V2 { float x = 0, y = 0; };
struct V3 { float x = 0, y = 0, z = 0; };
struct V4 { float x = 0, y = 0, z = 0, w = 0; };
struct Quat { float x = 0, y = 0, z = 0, w = 1; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-12f ? a * (1 / l) : V3{0, 0, 1}; }
/// Row-vector convention (v * M), translation in m[3][0..2], matching the game's stored matrices.
struct M44 { float m[4][4]{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}; };
M44 mul(const M44& a, const M44& b);
M44 inverse(const M44&);
M44 transpose(const M44&);
V3 xformPoint(const M44&, V3); V3 xformDir(const M44&, V3);
M44 compose(V3 t, Quat q, V3 s); void decompose(const M44&, V3& t, Quat& q, V3& s);
Quat slerp(Quat a, Quat b, float t);
}
