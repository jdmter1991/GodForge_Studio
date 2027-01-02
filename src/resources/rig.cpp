#include "resources/rig.h"
#include <cmath>
#include <functional>
namespace gf {
static constexpr float Radians = .01745329238f, Degrees = 57.2958298f;
static RigInput input(View d, size_t o) { RigInput i; i.node = d.str(d.at<uint32_t>(o), 28); i.value = d.at<float>(o + 8); i.source = d.at<uint32_t>(o + 8); i.remap = d.at<uint8_t>(o + 12) != 0; for (size_t k = 0; k < 2; ++k) { i.from[k] = d.at<float>(o + 16 + 4 * k); i.to[k] = d.at<float>(o + 24 + 4 * k); } return i; }
std::string rigId(const Guid& g) { uint32_t v[3]; memcpy(v, g.data(), 12); char b[40]; snprintf(b, sizeof b, "%08x-%04x-%04x-%04x-%04x", v[0], v[1] >> 16, v[1] & 65535, v[2] >> 16, v[2] & 65535); return b; }
/// "B5D1C26495FB2F4A-D464...": the archive id as four hexadecimal numbers.
static Guid materialGuid(const std::string& t) { Guid g{}; if (t.size() != 33 || t[16] != '-') throw ParseError("wrinkle material id"); for (size_t k = 0; k < 4; ++k) { const size_t at = 8 * k + (k > 1); uint32_t v = 0; for (size_t i = at; i < at + 8; ++i) { const char c = t[i]; const int h = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (h < 0) throw ParseError("wrinkle material id"); v = v * 16 + uint32_t(h); } memcpy(g.data() + 4 * k, &v, 4); } return g; }
RigNode decodeRigNode(View d) {
    RigNode n; if (d.at<uint16_t>(0) != 2) throw ParseError("rig node version"); const int kind = d.at<uint16_t>(2) & 255; if (kind < 100 || kind > 108 || kind == 103) throw ParseError("unknown rig node type " + std::to_string(kind)); n.kind = RigKind(kind); n.frame = d.at<M44>(0x18); n.frame.m[0][3] = n.frame.m[1][3] = n.frame.m[2][3] = 0; n.frame.m[3][3] = 1;
    static const uint32_t sizes[] = {352, 280, 1168, 0, 328, 536, 1296, 912, 1192}; const uint32_t size = d.at<uint32_t>(0x60); if (size != sizes[kind - 100]) throw ParseError("rig node size"); const size_t at = 0x6C + 4 * (size_t(d.at<uint16_t>(0x68)) + d.at<uint16_t>(0x6A)); View s = d.from(at); s.check(0, size);
    const uint32_t outs = s.at<uint32_t>(0x104), ins = s.at<uint32_t>(0x108); if (outs > 32 || ins > 32) throw ParseError("rig node port count");
    auto inputs = [&](size_t count) { for (size_t k = 0; k < count; ++k) n.in.push_back(input(s, k < 8 ? 32 * k : 0x110 + 32 * (k - 8))); }; auto outputs = [&](size_t count, size_t rest) { n.out.push_back(s.at<uint32_t>(0x100)); for (size_t k = 1; k < count; ++k) n.out.push_back(s.at<uint32_t>(rest + 4 * (k - 1))); }; auto joint = [&](size_t o) { n.joint = s.at<uint16_t>(o); };
    switch (n.kind) {
        case RigKind::PoseReader: outputs(1, 0); joint(0x118); n.axis = s.at<uint8_t>(0x120); n.curve = s.at<int32_t>(0x124); if (n.axis > 2) throw ParseError("pose reader axis"); for (size_t k = 0; k < 2; ++k) { n.angle[k] = s.at<float>(0x12C + 4 * k); n.twist[k] = s.at<float>(0x138 + 4 * k); n.slide[k] = s.at<float>(0x144 + 4 * k); } n.twistFree = s.at<float>(0x134); n.slideFree = s.at<float>(0x140); break;
        case RigKind::MultiTrigger: if (ins > 8) throw ParseError("trigger inputs"); inputs(ins); outputs(1, 0); n.mode = s.at<uint8_t>(0x114); break;
        case RigKind::DriverBank: inputs(ins); outputs(32, 0x410); break;
        case RigKind::MaterialDriver: { inputs(ins); outputs(32, 0x410); n.map = s.at<int32_t>(0x4A0); if (n.map < 0 || n.map > 2) throw ParseError("wrinkle map number"); n.material = materialGuid(s.str(s.at<uint32_t>(0x498), 40)); break; }
        case RigKind::TransformAttr: outputs(9, 0x120); joint(0x118); n.translate = s.at<uint8_t>(0x140) != 0; n.scale = s.at<uint8_t>(0x141) != 0; n.rotate = s.at<uint8_t>(0x142) != 0; n.world = s.at<uint8_t>(0x143) == 1; break;
        case RigKind::Sample: { auto& x = n.sample; x.kernel = s.at<uint8_t>(0x110); x.base = s.at<uint8_t>(0x111) != 0; x.width = s.at<float>(0x194); if (x.kernel > 7) throw ParseError("rig sample kernel"); for (size_t k = 0; k < 32; ++k) { x.value.push_back(s.at<float>(0x114 + 4 * k)); x.key.push_back(s.at<float>(0x198 + 4 * k)); } break; }
        case RigKind::Blend: { inputs(ins); outputs(32, 0x410); n.mode = int(outs); const uint32_t c = s.at<uint32_t>(0x48C); if (c > 16) throw ParseError("rig sample count"); for (size_t k = 0; k < 16; ++k) n.sampleIds.push_back(s.str(s.at<uint32_t>(0x490 + 8 * k), 28)); n.transforms = int(c); break; }
        case RigKind::Driver: joint(0x388); n.translate = s.at<uint32_t>(0x370) != 0; n.rotate = s.at<uint32_t>(0x374) != 0; n.scale = s.at<uint32_t>(0x378) != 0; n.transforms = std::max(1, s.at<int32_t>(0x37C)); if (n.transforms > 3) throw ParseError("rig driver transforms"); inputs(9 * size_t(n.transforms)); break;
    }
    return n;
}
float rigKernel(int k, float d, float width) {
    const float w = width * width; switch (k) {
        case 0: return std::exp(-5 * d / w);
        case 1: return std::exp(-5 * std::sqrt(d / w));
        case 2: return d > w ? 0 : 1 - std::sqrt((d + 1e-5f) / w);
        case 3: return d < w ? std::sqrt(1 - d / w) : 0;
        case 4: case 5: return d > 0 ? std::log(d) * -.2f * w : w;
        case 6: return d > 0 ? (d - 1) * (d - 1) * w - 1e-5f : w;
        case 7: return d > 0 ? (1 - d * d) * w : w;
    } throw ParseError("rig sample kernel");
}
static float between(float v, const float (&r)[2]) { const float lo = std::min(r[0], r[1]), hi = std::max(r[0], r[1]); return 1 - (std::clamp(v, lo, hi) - lo) / (r[1] - r[0] + 1e-4f); }
float readPose(const RigNode& n, const M44& m) {
    auto angle = [&](int a) { V3 r{m.m[a][0], m.m[a][1], m.m[a][2]}; const float l = len(r), c = (a == 0 ? r.x : a == 1 ? r.y : r.z) / (l > 0 ? l : 1); return std::acos(std::clamp(c, -1.f, 1.f)) * Degrees; };
    float v = between(angle(n.axis), n.angle); auto also = [&](float free, float x) { free = std::clamp(free, 0.f, 1.f); v = v * x * (1 - free) + v * free; };
    if (n.twistFree < 1) also(n.twistFree, between(angle(n.axis == 0 ? 1 : 0), n.twist)); if (n.slideFree < 1) also(n.slideFree, between(len(V3{m.m[3][0], m.m[3][1], m.m[3][2]}), n.slide));
    return n.curve == 1 ? v * v * (3 - 2 * v) : n.curve == 2 ? 1 - std::exp(-5 * v * v) : n.curve == 3 ? (v > .5f ? 1 : 2 * v) : v;
}
M44 rigMatrix(const float* v, bool translate, bool rotate, bool scale) {
    M44 r; if (scale) for (int k = 0; k < 3; ++k) r.m[k][k] = v[6 + k];
    if (rotate) for (int a = 0; a < 3; ++a) { const float s = std::sin(v[3 + a] * Radians), c = std::cos(v[3 + a] * Radians); M44 t; const int p = (a + 1) % 3, q = (a + 2) % 3; t.m[p][p] = t.m[q][q] = c; t.m[p][q] = s; t.m[q][p] = -s; r = mul(r, t); }
    if (translate) for (int k = 0; k < 3; ++k) r.m[3][k] = v[k]; return r;
}
void rigValues(const M44& m, bool translate, bool rotate, bool scale, float* v) {
    auto& a = m.m; for (int k = 0; k < 3; ++k) { v[k] = translate ? a[3][k] : 0; v[3 + k] = 0; v[6 + k] = scale ? len(V3{a[k][0], a[k][1], a[k][2]}) : 1; } if (!rotate) return;
    const float flat = std::sqrt(a[0][0] * a[0][0] + a[0][1] * a[0][1]); v[4] = std::atan2(-a[0][2], flat) * Degrees; if (flat > 1e-6f) { v[3] = std::atan2(a[1][2], a[2][2]) * Degrees; v[5] = std::atan2(a[0][1], a[0][0]) * Degrees; } else v[3] = std::atan2(-a[2][1], a[1][1]) * Degrees;
}
/// Turns the samples into weights that give every sample back at its own key: W = Kt (K Kt + 0.0001)^-1, as the game does.
static std::vector<float> solve(const std::vector<RigSample>& s, size_t keys) {
    const size_t n = s.size(); std::vector<double> K(n * n), A(n * n), I(n * n); for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < n; ++j) { float d = 0; for (size_t k = 0; k < keys; ++k) { const float x = s[i].key[k] - s[j].key[k]; d += x * x; } K[i * n + j] = rigKernel(s[j].kernel, d, s[j].width); }
    if (n == 1) return {float(1 / K[0])}; for (size_t i = 0; i < n; ++i) { for (size_t j = 0; j < n; ++j) for (size_t k = 0; k < n; ++k) A[i * n + j] += K[i * n + k] * K[j * n + k]; A[i * n + i] += 1e-4f; I[i * n + i] = 1; }
    for (size_t c = 0; c < n; ++c) { size_t p = c; for (size_t r = c + 1; r < n; ++r) if (std::fabs(A[r * n + c]) > std::fabs(A[p * n + c])) p = r; if (std::fabs(A[p * n + c]) < 1e-12) throw ParseError("rig samples cannot be solved"); for (size_t k = 0; k < n; ++k) { std::swap(A[p * n + k], A[c * n + k]); std::swap(I[p * n + k], I[c * n + k]); } const double f = 1 / A[c * n + c]; for (size_t k = 0; k < n; ++k) { A[c * n + k] *= f; I[c * n + k] *= f; } for (size_t r = 0; r < n; ++r) if (const double g = A[r * n + c]; r != c && g != 0) for (size_t k = 0; k < n; ++k) { A[r * n + k] -= g * A[c * n + k]; I[r * n + k] -= g * I[c * n + k]; } }
    std::vector<float> w(n * n); for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < n; ++j) { double v = 0; for (size_t k = 0; k < n; ++k) v += K[k * n + i] * I[k * n + j]; w[i * n + j] = float(v); } return w;
}
HelperRig::HelperRig(std::vector<RigNode> all, const Skeleton& sk) {
    std::unordered_map<std::string, size_t> byId; std::unordered_map<uint32_t, std::pair<size_t, int>> maker; for (size_t i = 0; i < all.size(); ++i) { auto& n = all[i]; if (n.joint >= int(sk.bones.size())) throw ParseError("rig joint number"); byId[n.id] = i; for (size_t k = 0; k < n.out.size(); ++k) if (uint32_t o = n.out[k]; o && o != ~0u) maker[o] = {i, int(k)}; }
    auto source = [&](const RigInput& x) -> std::pair<size_t, int> { if (!x.source) return {0, -1}; if (auto it = byId.find(x.node); it != byId.end()) { auto& o = all[it->second].out; if (auto p = std::find(o.begin(), o.end(), x.source); p != o.end()) return {it->second, int(p - o.begin())}; } auto it = maker.find(x.source); return it == maker.end() ? std::pair<size_t, int>{0, -1} : it->second; };
    std::vector<size_t> order; std::vector<char> seen(all.size()); std::function<void(size_t)> visit = [&](size_t i) { if (seen[i]) return; seen[i] = 1; for (auto& x : all[i].in) if (auto [from, port] = source(x); port >= 0) visit(from); order.push_back(i); }; for (size_t i = 0; i < all.size(); ++i) visit(i);
    std::vector<int> slot(all.size()); int count = 0; for (size_t i : order) { slot[i] = count; count += int(all[i].out.size()); } given_ = size_t(count); values_ = given_ + sk.values.size(); for (auto& [id, at] : maker) outs_[id] = slot[at.first] + at.second; std::unordered_map<uint32_t, int> given; for (size_t i = 0; i < sk.values.size(); ++i) given.emplace(sk.values[i].id, int(given_ + i));
    for (size_t i : order) { auto& n = all[i]; if (n.kind == RigKind::Sample) continue; slot_.push_back(slot[i]); wire_.push_back(int(wires_.size())); solver_.push_back(-1);
        for (auto& x : n.in) { Wire w; if (auto [from, port] = source(x); port >= 0) w.from = slot[from] + port; else if (auto it = given.find(x.source); x.source && it != given.end()) w.from = it->second; if (w.from >= 0) { if (x.remap) { w.remap = int(maps_.size()); const float lo = std::min(x.from[0], x.from[1]), hi = std::max(x.from[0], x.from[1]); maps_.push_back({lo, hi, x.to[0], (x.to[1] - x.to[0]) / (x.from[1] - x.from[0] + 1e-4f)}); } } else if (x.source /* else the file leaves this input empty */) { ++unconnected; char t[24]; snprintf(t, sizeof t, " value %08x", x.source); open.push_back(n.id + " from " + x.node + t); } wires_.push_back(w); }
        if (n.kind == RigKind::Blend) { Solver s; s.inputs = int(n.in.size()); s.outputs = n.mode; for (int k = 0; k < s.outputs; ++k) s.base.push_back(k % 9 > 5 ? 1.f : 0.f); int had = 0; for (auto& id : n.sampleIds) { if (had >= n.transforms) break; auto it = byId.find(id); if (id.rfind("0-0", 0) == 0) continue; if (it == byId.end() || all[it->second].kind != RigKind::Sample) { ++unconnected; continue; } auto& x = all[it->second].sample; if (x.base) { std::copy_n(x.value.begin(), s.outputs, s.base.begin()); continue; } s.s.push_back(x); ++had; } s.samples = had; if (had) s.weight = solve(s.s, size_t(s.inputs)); solver_.back() = int(solvers_.size()); solvers_.push_back(std::move(s)); }
        if (n.kind == RigKind::Driver) { driven_.push_back(n.joint); if (wires_[size_t(wire_.back())].from < 0) throw ParseError("rig driver without a source"); for (int t = 0; t < n.transforms; ++t) if (int f = wires_[size_t(wire_.back() + 9 * t)].from; f < 0 || f + 9 > count) throw ParseError("rig driver source"); }
        faces_ |= n.kind == RigKind::MaterialDriver; nodes_.push_back(n); }
    std::vector<char> under(sk.bones.size()); for (int j : driven_) under[size_t(j)] = 1; for (size_t i = 0; i < under.size(); ++i) { if (sk.bones[i].parent >= 0 && under[size_t(sk.bones[i].parent)]) under[i] = 1; if (under[i]) below_.push_back(int(i)); }
}
void HelperRig::apply(const Skeleton& sk, std::vector<M44>& w, const std::vector<float>* given, std::vector<FaceWrinkles>* face, std::vector<float>* all) const {
    if (face) face->clear(); if (all) all->clear(); if ((driven_.empty() && !(face && faces_) && !all) || w.size() < sk.bones.size()) return; auto up = [&](int j) { return sk.bones[size_t(j)].parent; }; auto parent = [&](int j) { return up(j) < 0 ? M44{} : w[size_t(up(j))]; };
    std::unordered_map<int, M44> local; local.reserve(below_.size()); for (int j : below_) local[j] = mul(w[size_t(j)], inverse(parent(j))); auto inParent = [&](int j) { if (auto it = local.find(j); it != local.end()) return it->second; return mul(w[size_t(j)], inverse(parent(j))); };
    std::vector<float> v(values_); if (given) std::copy_n(given->begin(), std::min(given->size(), values_ - given_), v.begin() + std::ptrdiff_t(given_)); auto in = [&](const Wire& x) { if (x.from < 0) return 0.f; const float y = v[size_t(x.from)]; if (x.remap < 0) return y; auto& m = maps_[size_t(x.remap)]; return (std::clamp(y, m.lo, m.hi) - m.lo) * m.slope + m.to; };
    for (size_t i = 0; i < nodes_.size(); ++i) { auto& n = nodes_[i]; float* o = v.data() + slot_[i]; const Wire* x = wires_.data() + wire_[i]; const size_t c = n.in.size();
        switch (n.kind) {
            case RigKind::PoseReader: *o = readPose(n, mul(w[size_t(n.joint)], inverse(mul(n.frame, parent(n.joint))))); break;
            case RigKind::MultiTrigger: { float r = 0; for (size_t k = 0; k < c; ++k) { const float y = in(x[k]); if (!k) r = y; else if (n.mode == 0) r = std::min(r, y); else if (n.mode == 1) r = std::max(r, y); else if (n.mode == 2) r += y; else if (n.mode == 3) r *= y; else if (n.mode == 4) r *= std::max(0.f, y); } if (c > 1 && n.mode == 2) r /= float(c); if (c && n.mode == 4) r = std::pow(r, 1 / float(c)); *o = r; break; }
            case RigKind::DriverBank: case RigKind::MaterialDriver: for (size_t k = 0; k < c; ++k) o[k] = in(x[k]);
                if (face && n.kind == RigKind::MaterialDriver) { auto f = std::find_if(face->begin(), face->end(), [&](auto& q) { return q.material == n.material; }); if (f == face->end()) { face->push_back({n.material, {}}); f = face->end() - 1; } std::copy_n(o, 32, f->value.begin() + 32 * n.map); } break;
            case RigKind::TransformAttr: rigValues(n.world ? w[size_t(n.joint)] : inParent(n.joint), n.translate, n.rotate, n.scale, o); break;
            case RigKind::Blend: { auto& s = solvers_[size_t(solver_[i])]; float key[32]{}, close[16]{}, share[16]{}; for (size_t k = 0; k < c; ++k) key[k] = in(x[k]); for (size_t a = 0; a < s.s.size(); ++a) { float d = 0; for (size_t k = 0; k < c; ++k) { const float y = key[k] - s.s[a].key[k]; d += y * y; } close[a] = rigKernel(s.s[a].kernel, d, s.s[a].width); } for (size_t a = 0; a < s.s.size(); ++a) for (size_t b = 0; b < s.s.size(); ++b) share[b] += close[a] * s.weight[a * s.s.size() + b]; for (size_t k = 0; k < size_t(s.outputs); ++k) { o[k] = s.base[k]; for (size_t a = 0; a < s.s.size(); ++a) o[k] += share[a] * (s.s[a].value[k] - s.base[k]); } break; }
            case RigKind::Driver: { M44 m; for (int t = 0; t < n.transforms; ++t) { M44 a = rigMatrix(v.data() + x[9 * t].from, n.translate, n.rotate, n.scale); m = t ? mul(a, m) : a; } local[n.joint] = m; w[size_t(n.joint)] = mul(m, parent(n.joint)); break; }
            case RigKind::Sample: break;
        } }
    for (int j : below_) w[size_t(j)] = mul(local[j], parent(j)); if (all) *all = std::move(v);
}
std::shared_ptr<const HelperRig> loadRig(const Wad& w, size_t object, const Skeleton& sk) {
    auto& E = w.entries(); std::vector<RigNode> n; size_t bad = 0; for (size_t i = object; i-- > 0;) { auto& e = E[i]; if (e.is(ResType::Object) || e.is(ResType::Model)) break; if (e.group != 1 || e.type != 1 || !e.size || e.name.rfind("AN_", 0) != 0) continue; try { n.push_back(decodeRigNode(w.data(i))); n.back().id = rigId(e.guid); if (n.back().joint >= int(sk.bones.size())) { n.pop_back(); ++bad; } } catch (const ParseError&) { ++bad; } }
    if (n.empty() && !bad) return nullptr; std::reverse(n.begin(), n.end()); const size_t count = n.size(); try { auto r = std::make_shared<HelperRig>(std::move(n), sk); r->damaged = bad; return r; } catch (const ParseError&) { auto r = std::make_shared<HelperRig>(); r->damaged = bad + count; return r; }
}
}
