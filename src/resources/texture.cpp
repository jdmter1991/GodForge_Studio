#include "resources.h"
#include <algorithm>
#include <bit>
namespace gf {
// PS4-style 1D-thin micro tiling: 8x8 element tiles, Morton order inside the tile.
void detile(const uint8_t* src, size_t n, uint8_t* dst, uint32_t W, uint32_t H, uint32_t B) {
    size_t o = 0;
    for (uint32_t ty = 0; ty < H; ty += 8) for (uint32_t tx = 0; tx < W; tx += 8) for (uint32_t i = 0; i < 64; ++i, o += B) {
        uint32_t x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4);
        if (o + B > n) throw ParseError("tiled surface truncated"); if (tx + x < W && ty + y < H) memcpy(dst + (size_t(ty + y) * W + tx + x) * B, src + o, B);
    }
}
static DXGI_FORMAT mapFormat(uint32_t f, uint32_t t, uint32_t& B, uint32_t& px) {
    bool srgb = t == 9, sn = t == 1; px = 4; B = 16;
    switch (f) {
    case 0x23: B = 8; return srgb ? DXGI_FORMAT_BC1_UNORM_SRGB : DXGI_FORMAT_BC1_UNORM;
    case 0x24: return srgb ? DXGI_FORMAT_BC2_UNORM_SRGB : DXGI_FORMAT_BC2_UNORM;
    case 0x25: return srgb ? DXGI_FORMAT_BC3_UNORM_SRGB : DXGI_FORMAT_BC3_UNORM;
    case 0x26: B = 8; return sn ? DXGI_FORMAT_BC4_SNORM : DXGI_FORMAT_BC4_UNORM;
    case 0x27: return sn ? DXGI_FORMAT_BC5_SNORM : DXGI_FORMAT_BC5_UNORM;
    case 0x28: return sn ? DXGI_FORMAT_BC6H_SF16 : DXGI_FORMAT_BC6H_UF16;
    case 0x29: return srgb ? DXGI_FORMAT_BC7_UNORM_SRGB : DXGI_FORMAT_BC7_UNORM;
    } px = 1;
    switch (f) {
    case 0x01: B = 1; return sn ? DXGI_FORMAT_R8_SNORM : DXGI_FORMAT_R8_UNORM;
    case 0x02: B = 2; return t == 7 ? DXGI_FORMAT_R16_FLOAT : DXGI_FORMAT_R16_UNORM;
    case 0x03: B = 2; return sn ? DXGI_FORMAT_R8G8_SNORM : DXGI_FORMAT_R8G8_UNORM;
    case 0x04: B = 4; return DXGI_FORMAT_R32_FLOAT;
    case 0x05: B = 4; return t == 7 ? DXGI_FORMAT_R16G16_FLOAT : DXGI_FORMAT_R16G16_UNORM;
    case 0x06: B = 4; return DXGI_FORMAT_R11G11B10_FLOAT;
    case 0x0A: B = 4; return srgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : sn ? DXGI_FORMAT_R8G8B8A8_SNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    case 0x0C: B = 8; return t == 7 ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R16G16B16A16_UNORM;
    } return DXGI_FORMAT_UNKNOWN;
}
Texture decodeGnf(View g, uint32_t missing) {
    if (g.at<uint32_t>(0) != 0x20464E47) throw ParseError("not a GNF image");
    Texture t; uint32_t a = g.at<uint32_t>(0x14), b = g.at<uint32_t>(0x18), c = g.at<uint32_t>(0x1C), d = g.at<uint32_t>(0x20); View px = g.from(0x100);
    t.gnfFormat = a >> 20 & 63; t.gnfNumType = a >> 26 & 15; t.width = (b & 0x3FFF) + 1; t.height = (b >> 14 & 0x3FFF) + 1; uint32_t mips = (c >> 16 & 15) + 1, pitch = (d >> 13 & 0x3FFF) + 1; 
    for (int i = 0; i < 4; ++i) t.swizzle[i] = uint8_t(c >> (3 * i) & 7);
    uint32_t B, bl; t.format = mapFormat(t.gnfFormat, t.gnfNumType, B, bl); if (t.format == DXGI_FORMAT_UNKNOWN) throw ParseError("unsupported GNF format " + std::to_string(t.gnfFormat) + "/" + std::to_string(t.gnfNumType));
    size_t src = 0;
    for (uint32_t m = 0; m < mips; ++m) {
        uint32_t w = std::max(1u, t.width >> m), h = std::max(1u, t.height >> m), ew = (w + bl - 1) / bl, eh = (h + bl - 1) / bl;
        uint32_t align = std::max(8u, 256u / (8u * B)), pw = m ? std::bit_ceil(ew) : std::max(ew, (pitch + bl - 1) / bl), ph = m ? std::bit_ceil(eh) : eh; // mip 0 pitch is explicit; tail mips are padded to powers of two
        pw = (pw + align - 1) / align * align; ph = (ph + 7) & ~7u; size_t tiled = size_t(pw) * ph * B;
        if (m < missing) continue;
        if (src + size_t(pw) * ph * B > px.n) break; // streamed tail not present
        std::vector<uint8_t> tmp(size_t(pw) * ph * B); detile(px.p + src, px.n - src, tmp.data(), pw, ph, B); size_t o = t.pixels.size(), row = size_t(ew) * B; t.pixels.resize(o + row * eh);
        for (uint32_t y = 0; y < eh; ++y) memcpy(&t.pixels[o + row * y], &tmp[size_t(y) * pw * B], row); t.mips.push_back({w, h, o, row, row * eh}); src += tiled;
    }
    if (t.mips.empty()) throw ParseError("GNF contains no complete mip"); return t;
}
uint64_t textureHashFromName(std::string_view n) { auto k = n.rfind('_'); if (k == n.npos || n.size() - k - 1 != 16) return 0; uint64_t v = 0; for (char c : n.substr(k + 1)) { int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) return 0; v = v << 4 | unsigned(d); } return v; }
std::optional<Texture> loadTexture(const Game& g, const Wad& w, const std::string& n, uint32_t limit) {
    uint64_t h = textureHashFromName(n); if (h) { std::string pk; uint32_t gone = 0; auto b = g.streamedGnf(h, &pk, limit, &gone); if (!b.empty()) { auto t = decodeGnf(b, gone); t.name = n; t.hash = h; t.source = pk + ".texpack"; return t; } }
    int hd = w.find(n, ResType::TexHeader); if (hd < 0) return {}; int dt = -1; auto& E = w.entries();
    for (int k = hd - 1; k >= 0 && k >= hd - 4; --k) if (E[k].type == 0x80A1 && E[k].name == n) { dt = k; break; }
    if (dt < 0) return {}; View H = w.data(size_t(hd)), D = w.data(size_t(dt)); auto gnf = H.sub(0x64, 0x100).copy(); gnf.insert(gnf.end(), D.p, D.p + D.n); auto t = decodeGnf(gnf); t.name = n; t.hash = h; t.source = w.name() + ".wad"; return t;
}
}
