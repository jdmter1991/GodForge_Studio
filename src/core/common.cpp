#include "common.h"
#include <windows.h>
#include <fstream>
namespace gf {
MappedFile::MappedFile(const fs::path& p) {
    file_ = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file_ == INVALID_HANDLE_VALUE) { file_ = nullptr; throw std::runtime_error("cannot open " + utf8(p)); }
    LARGE_INTEGER s; GetFileSizeEx(file_, &s); size_ = size_t(s.QuadPart);
    if (!size_) return;
    map_ = CreateFileMappingW(file_, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (map_) data_ = static_cast<const uint8_t*>(MapViewOfFile(map_, FILE_MAP_READ, 0, 0, 0));
    if (!data_) { if (map_) CloseHandle(map_); CloseHandle(file_); throw std::runtime_error("cannot map " + utf8(p)); }
}
MappedFile::~MappedFile() { if (data_) UnmapViewOfFile(data_); if (map_) CloseHandle(map_); if (file_) CloseHandle(file_); }
std::string hex(const void* p, size_t n) { static const char* d = "0123456789abcdef"; std::string s; auto b = static_cast<const uint8_t*>(p); for (size_t i = 0; i < n; ++i) { s += d[b[i] >> 4]; s += d[b[i] & 15]; } return s; }
std::string hex64(uint64_t v) { char b[17]; snprintf(b, sizeof b, "%016llX", (unsigned long long)v); return b; }
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::string safeName(std::string s) { for (auto& c : s) if (strchr("<>:\"/\\|?*[]", c) || (unsigned char)c < 32) c = '_'; while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back(); return s.empty() ? "unnamed" : s; }
std::string utf8(const fs::path& p) { auto u = p.u8string(); return {reinterpret_cast<const char*>(u.data()), u.size()}; }
void writeFile(const fs::path& p, const void* d, size_t n) {
    if (p.has_parent_path()) fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary); f.write(static_cast<const char*>(d), std::streamsize(n));
    if (!f) throw std::runtime_error("cannot write " + utf8(p));
}
M44 mul(const M44& a, const M44& b) { M44 r; for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) { float v = 0; for (int k = 0; k < 4; ++k) v += a.m[i][k] * b.m[k][j]; r.m[i][j] = v; } return r; }
M44 transpose(const M44& a) { M44 r; for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) r.m[i][j] = a.m[j][i]; return r; }
M44 inverse(const M44& a) { // affine
    const auto& m = a.m; double c00 = double(m[1][1]) * m[2][2] - double(m[1][2]) * m[2][1], c01 = double(m[1][2]) * m[2][0] - double(m[1][0]) * m[2][2], c02 = double(m[1][0]) * m[2][1] - double(m[1][1]) * m[2][0];
    double det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02; if (std::abs(det) < 1e-30) return {}; double d = 1 / det; M44 r;
    r.m[0][0] = float(c00 * d); r.m[1][0] = float(c01 * d); r.m[2][0] = float(c02 * d);
    r.m[0][1] = float((double(m[0][2]) * m[2][1] - double(m[0][1]) * m[2][2]) * d); r.m[1][1] = float((double(m[0][0]) * m[2][2] - double(m[0][2]) * m[2][0]) * d); r.m[2][1] = float((double(m[0][1]) * m[2][0] - double(m[0][0]) * m[2][1]) * d);
    r.m[0][2] = float((double(m[0][1]) * m[1][2] - double(m[0][2]) * m[1][1]) * d); r.m[1][2] = float((double(m[0][2]) * m[1][0] - double(m[0][0]) * m[1][2]) * d); r.m[2][2] = float((double(m[0][0]) * m[1][1] - double(m[0][1]) * m[1][0]) * d);
    for (int j = 0; j < 3; ++j) r.m[3][j] = -(m[3][0] * r.m[0][j] + m[3][1] * r.m[1][j] + m[3][2] * r.m[2][j]);
    return r;
}
V3 xformPoint(const M44& a, V3 v) { auto& m = a.m; return {v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0] + m[3][0], v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1] + m[3][1], v.x * m[0][2] + v.y * m[1][2] + v.z * m[2][2] + m[3][2]}; }
V3 xformDir(const M44& a, V3 v) { auto& m = a.m; return {v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0], v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1], v.x * m[0][2] + v.y * m[1][2] + v.z * m[2][2]}; }
M44 compose(V3 t, Quat q, V3 s) {
    float x = q.x, y = q.y, z = q.z, w = q.w; M44 r;
    r.m[0][0] = (1 - 2 * (y * y + z * z)) * s.x; r.m[0][1] = 2 * (x * y + z * w) * s.x; r.m[0][2] = 2 * (x * z - y * w) * s.x;
    r.m[1][0] = 2 * (x * y - z * w) * s.y; r.m[1][1] = (1 - 2 * (x * x + z * z)) * s.y; r.m[1][2] = 2 * (y * z + x * w) * s.y;
    r.m[2][0] = 2 * (x * z + y * w) * s.z; r.m[2][1] = 2 * (y * z - x * w) * s.z; r.m[2][2] = (1 - 2 * (x * x + y * y)) * s.z;
    r.m[3][0] = t.x; r.m[3][1] = t.y; r.m[3][2] = t.z; return r;
}
void decompose(const M44& a, V3& t, Quat& q, V3& s) {
    auto& m = a.m; t = {m[3][0], m[3][1], m[3][2]}; V3 r0{m[0][0], m[0][1], m[0][2]}, r1{m[1][0], m[1][1], m[1][2]}, r2{m[2][0], m[2][1], m[2][2]};
    s = {len(r0), len(r1), len(r2)}; if (dot(cross(r0, r1), r2) < 0) s.x = -s.x;
    auto sc = [](V3 v, float k) { return std::abs(k) > 1e-12f ? v * (1 / k) : v; }; r0 = sc(r0, s.x); r1 = sc(r1, s.y); r2 = sc(r2, s.z);
    float tr = r0.x + r1.y + r2.z;
    if (tr > 0) { float k = std::sqrt(tr + 1) * 2; q = {(r1.z - r2.y) / k, (r2.x - r0.z) / k, (r0.y - r1.x) / k, k / 4}; }
    else if (r0.x > r1.y && r0.x > r2.z) { float k = std::sqrt(1 + r0.x - r1.y - r2.z) * 2; q = {k / 4, (r0.y + r1.x) / k, (r2.x + r0.z) / k, (r1.z - r2.y) / k}; }
    else if (r1.y > r2.z) { float k = std::sqrt(1 + r1.y - r0.x - r2.z) * 2; q = {(r0.y + r1.x) / k, k / 4, (r1.z + r2.y) / k, (r2.x - r0.z) / k}; }
    else { float k = std::sqrt(1 + r2.z - r0.x - r1.y) * 2; q = {(r2.x + r0.z) / k, (r1.z + r2.y) / k, k / 4, (r0.y - r1.x) / k}; }
}
Quat slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; if (d < 0) { b = {-b.x, -b.y, -b.z, -b.w}; d = -d; }
    float u = 1 - t, v = t; if (d < .9995f) { float th = std::acos(d), sn = std::sin(th); u = std::sin(u * th) / sn; v = std::sin(v * th) / sn; }
    Quat r{a.x * u + b.x * v, a.y * u + b.y * v, a.z * u + b.z * v, a.w * u + b.w * v}; float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w); return {r.x / l, r.y / l, r.z / l, r.w / l};
}
}
