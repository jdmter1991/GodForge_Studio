#pragma once
// Pieces shared by the GLB writers.
#include "export/exscene.h"
namespace gf {
using json = nlohmann::json;
struct Bin { std::vector<uint8_t> d; json views = json::array(), acc = json::array(); std::map<std::string, int> reuse;
    int view(const void* p, size_t n, int target = 0) { while (d.size() & 3) d.push_back(0); json v{{"buffer", 0}, {"byteOffset", d.size()}, {"byteLength", n}}; if (target) v["target"] = target; auto b = static_cast<const uint8_t*>(p); d.insert(d.end(), b, b + n); views.push_back(v); return int(views.size()) - 1; }
    int accessor(const void* p, size_t count, size_t stride, int comp, const char* type, int target = 0, const float* lo = nullptr, const float* hi = nullptr, int n = 3) { json a{{"bufferView", view(p, count * stride, target)}, {"componentType", comp}, {"count", count}, {"type", type}}; if (lo) { a["min"] = std::vector<float>(lo, lo + n); a["max"] = std::vector<float>(hi, hi + n); } acc.push_back(a); return int(acc.size()) - 1; } };
inline std::vector<float> flat(const M44& m) { return {&m.m[0][0], &m.m[0][0] + 16}; } // row-vector rows are glTF columns
void saveGlb(const fs::path&, json& document, Bin&);
}
