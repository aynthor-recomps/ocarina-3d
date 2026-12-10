// Contrast-adaptive sharpening of the bottom picture (see thor_sharpen.h), on the CPU, split over a few threads.
#include "thor_sharpen.h"

#include <algorithm>
#include <cmath>
#include <thread>

#include "settings.h"

float thor_sharpness() {
    switch (g_settings.thor_sharp) {
    case 0: return -1;
    case 1: return 0.3f;
    case 3: return 1.0f;
    default: return 0.6f;
    }
}

namespace {
inline float ch(uint32_t p, int c) { return ((p >> (c * 8)) & 255) / 255.0f; }

// k: the neighbours' distance, the picture's scale over the 3DS's 320 pixels (the game's art is drawn at that scale);
// they are read from bl, the picture averaged over k x k (else a far neighbour is one pixel of a texture's grain, and
// the sharpening turns grain into speckles). The centre is the picture lightly smoothed (sm: over 3 x 3), which takes
// the steps off its edges (the art is magnified), so the result is crisp and smooth at once.
void rows(const uint32_t *px, const uint32_t *sm, const uint32_t *bl, int w, int h, int pitch, int bp, uint32_t *out, int y0, int y1, float peak, int k) {
    for (int y = y0; y < y1; y++) {
        const uint32_t *up = bl + (size_t)std::max(0, y - k) * bp, *mid = sm + (size_t)y * bp, *bm = bl + (size_t)y * bp,
                       *dn = bl + (size_t)std::min(h - 1, y + k) * bp;
        uint32_t *o = out + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            const int xl = std::max(0, x - k), xr = std::min(w - 1, x + k);
            uint32_t res = 0xff000000u;
            for (int c = 0; c < 3; c++) {
                const float a = ch(up[xl], c), b = ch(up[x], c), cc = ch(up[xr], c);
                const float d = ch(bm[xl], c), e = ch(mid[x], c), f = ch(bm[xr], c);
                const float g = ch(dn[xl], c), hh = ch(dn[x], c), i = ch(dn[xr], c);
                // (CAS: the cross's min and max, plus the 3x3's, so 0..2)
                const float mn1 = std::min({b, d, e, f, hh}), mx1 = std::max({b, d, e, f, hh});
                const float mn = mn1 + std::min({mn1, a, cc, g, i}), mx = mx1 + std::max({mx1, a, cc, g, i});
                const float amp = std::sqrt(std::clamp(std::min(mn, 2.0f - mx) / std::max(mx, 1e-5f), 0.0f, 1.0f));
                // (and only where there is an edge: a texture's fine grain, of little contrast, is left as it is)
                const float edge = std::clamp((mx1 - mn1 - 0.05f) / 0.10f, 0.0f, 1.0f);
                const float wt = amp * peak * edge * edge * (3 - 2 * edge);
                const float v = std::clamp((e + (b + d + f + hh) * wt) / (1 + 4 * wt), 0.0f, 1.0f);
                res |= (uint32_t)(v * 255 + 0.5f) << (c * 8);
            }
            o[x] = res;
        }
    }
}
// bl = px averaged over a (2r+1) square: a box blur, its rows then its columns, with running sums
void box(const uint32_t *px, int w, int h, int pitch, int r, std::vector<uint32_t> &tmp, std::vector<uint32_t> &bl) {
    tmp.resize((size_t)w * h);
    bl.resize((size_t)w * h);
    auto pass = [&](const uint32_t *src, int sstride, int sstep, uint32_t *dst, int dstride, int dstep, int lines, int len) {
        for (int l = 0; l < lines; l++) {
            const uint32_t *s = src + (size_t)l * sstride;
            uint32_t *d = dst + (size_t)l * dstride;
            int sum[3] = {};
            auto at = [&](int i) { return s[(size_t)std::clamp(i, 0, len - 1) * sstep]; };
            for (int i = -r; i <= r; i++)
                for (int c = 0; c < 3; c++) sum[c] += (at(i) >> (c * 8)) & 255;
            const int n = 2 * r + 1;
            for (int i = 0; i < len; i++) {
                d[(size_t)i * dstep] = (uint32_t)(sum[0] / n) | (uint32_t)(sum[1] / n) << 8 | (uint32_t)(sum[2] / n) << 16 | 0xff000000u;
                const uint32_t in = at(i + r + 1), out = at(i - r);
                for (int c = 0; c < 3; c++) sum[c] += (int)((in >> (c * 8)) & 255) - (int)((out >> (c * 8)) & 255);
            }
        }
    };
    pass(px, pitch, 1, tmp.data(), w, 1, h, w);         // rows
    pass(tmp.data(), 1, w, bl.data(), 1, w, w, h);      // columns
}
}  // namespace

const uint32_t *thor_sharpen_cpu(const uint32_t *px, int w, int h, int pitch, std::vector<uint32_t> &out) {
    const float s = thor_sharpness();
    if (s < 0 || w < 3 || h < 3) return px;
    out.resize((size_t)w * h);
    const float peak = -1.0f / (8.0f + (5.0f - 8.0f) * s);
    const int k = std::max(1, (int)std::lround(w / 320.0));
    static std::vector<uint32_t> tmp, bl, sm;
    if (k > 1) box(px, w, h, pitch, k / 2, tmp, bl), box(px, w, h, pitch, std::max(1, k / 4), tmp, sm);
    const uint32_t *mid = k > 1 ? sm.data() : px;
    const uint32_t *near = k > 1 ? bl.data() : px;
    const int bp = k > 1 ? w : pitch;
    const int n = std::clamp((int)std::thread::hardware_concurrency(), 1, 8);
    std::vector<std::thread> t;
    for (int i = 1; i < n; i++) t.emplace_back(rows, px, mid, near, w, h, pitch, bp, out.data(), h * i / n, h * (i + 1) / n, peak, k);
    rows(px, mid, near, w, h, pitch, bp, out.data(), 0, h / n, peak, k);
    for (auto &th : t) th.join();
    return out.data();
}
