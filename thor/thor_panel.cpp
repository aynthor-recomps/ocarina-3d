// The Thor's bottom display: our strip and options (see thor_panel.h). Everything is drawn here, on the CPU, from
// shapes and noise: carved dark wood like the game's frame, marble tablets like its file select, its gold corner
// brackets for what is chosen, white text with a dark outline. It is redrawn only when something changes.
#include "thor_panel.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <tuple>

namespace thor_panel {
namespace {
using u32 = uint32_t;

// ---- colours and pixels (premultiplied R G B A in a u32, as the display's buffers want)
struct Col {
    float r, g, b, a = 1;
};
Col hex(u32 h, float a = 1) { return {((h >> 16) & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, (h & 255) / 255.0f, a}; }
Col mix(Col x, Col y, float t) { return {x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t, x.a + (y.a - x.a) * t}; }
Col shade(Col c, float k) { return {std::min(1.0f, c.r * k), std::min(1.0f, c.g * k), std::min(1.0f, c.b * k), c.a}; }
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
float smooth(float e0, float e1, float x) {
    const float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3 - 2 * t);
}

struct Canvas {
    std::vector<u32> px = std::vector<u32>((size_t)W * H, 0);
    void blend(int x, int y, Col c, float cov = 1) {
        if (x < 0 || y < 0 || x >= W || y >= H) return;
        const float a = clamp01(c.a * cov);
        if (a <= 0) return;
        u32 &d = px[(size_t)y * W + x];
        const float k = 1 - a;
        const float dr = (d & 255) / 255.0f, dg = ((d >> 8) & 255) / 255.0f, db = ((d >> 16) & 255) / 255.0f, da = (d >> 24) / 255.0f;
        const float r = c.r * a + dr * k, g = c.g * a + dg * k, b = c.b * a + db * k, aa = a + da * k;
        d = (u32)(clamp01(r) * 255 + 0.5f) | (u32)(clamp01(g) * 255 + 0.5f) << 8 | (u32)(clamp01(b) * 255 + 0.5f) << 16 |
            (u32)(clamp01(aa) * 255 + 0.5f) << 24;
    }
    void clear(int y0, int y1) { std::fill(px.begin() + (size_t)y0 * W, px.begin() + (size_t)y1 * W, 0u); }
};

// ---- noise: value noise and its sum over octaves, for the wood's grain and the marble's clouds and veins
float hash(int x, int y) {
    u32 h = (u32)x * 374761393u + (u32)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}
float vnoise(float x, float y) {
    const int xi = (int)std::floor(x), yi = (int)std::floor(y);
    const float fx = x - xi, fy = y - yi, sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const float a = hash(xi, yi), b = hash(xi + 1, yi), c = hash(xi, yi + 1), d = hash(xi + 1, yi + 1);
    return a + (b - a) * sx + (c - a) * sy + (a - b - c + d) * sx * sy;
}
float fbm(float x, float y, int oct = 4) {
    float s = 0, amp = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) {
        s += vnoise(x, y) * amp;
        n += amp;
        x = x * 2.03f + 17.1f;
        y = y * 2.03f + 9.7f;
        amp *= 0.5f;
    }
    return s / n;
}

// the game's dark carved wood (its frame round the bottom screen)
Col wood(int x, int y) {
    const float g = fbm(x / 260.0f, y / 22.0f);
    const float fine = fbm(x / 34.0f + 40, y / 2.6f);
    Col c = mix(hex(0x24160a), hex(0x412a15), g);
    c = shade(c, 0.86f + fine * 0.28f);
    return c;
}
// the pale marble of its tablets
Col marble(int x, int y) {
    const float cloud = fbm(x / 95.0f, y / 80.0f);
    Col c = mix(hex(0xc2bd94), hex(0xe4dfbd), cloud);
    const float warp = fbm(x / 55.0f + 3, y / 55.0f + 7) * 7;
    const float v = std::fabs(std::sin(x * 0.019f + y * 0.031f + warp));
    const float vein = smooth(0.16f, 0.0f, v) * (0.25f + 0.55f * fbm(x / 40.0f + 11, y / 40.0f));
    c = mix(c, hex(0x8a8460), vein);
    const float v2 = std::fabs(std::sin(x * 0.043f - y * 0.017f + warp * 1.3f));
    c = mix(c, hex(0x9d9772), smooth(0.07f, 0.0f, v2) * 0.35f);
    return shade(c, 0.97f + hash(x, y) * 0.06f);
}

// the game's light stone (its touch screen's buttons): mottled, cracked, pitted
Col stone(int x, int y) {
    Col c = mix(hex(0xb8ae8a), hex(0xdcd4b3), fbm(x / 38.0f, y / 38.0f));
    c = shade(c, 0.9f + fbm(x / 8.0f + 50, y / 8.0f, 3) * 0.18f);
    const float v = std::fabs(fbm(x / 46.0f + 3, y / 28.0f + 1, 3) - 0.5f);
    c = mix(c, hex(0x7a7154), smooth(0.03f, 0.0f, v) * 0.85f);
    const float v2 = std::fabs(fbm(x / 23.0f + 8, y / 31.0f + 4, 3) - 0.5f);
    c = mix(c, hex(0x8c8466), smooth(0.02f, 0.0f, v2) * 0.5f);
    if (hash(x / 2, y / 2) > 0.985f) c = shade(c, 0.78f);
    return c;
}

// ---- shapes
// signed distance to a rounded box (negative inside)
float rbox(float px, float py, float x0, float y0, float x1, float y1, float r) {
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hx = (x1 - x0) / 2 - r, hy = (y1 - y0) / 2 - r;
    const float qx = std::fabs(px - cx) - hx, qy = std::fabs(py - cy) - hy;
    const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}
template <class F>  // f(x, y, d): every pixel of the box's area (plus a margin), d its signed distance
void each(Canvas &cv, float x0, float y0, float x1, float y1, float r, float margin, F f) {
    for (int y = std::max(0, (int)(y0 - margin)); y < std::min(H, (int)(y1 + margin + 1)); y++)
        for (int x = std::max(0, (int)(x0 - margin)); x < std::min(W, (int)(x1 + margin + 1)); x++)
            f(x, y, rbox(x + 0.5f, y + 0.5f, x0, y0, x1, y1, r));
}
void fill(Canvas &cv, float x0, float y0, float x1, float y1, float r, Col c) {
    each(cv, x0, y0, x1, y1, r, 1, [&](int x, int y, float d) { cv.blend(x, y, c, clamp01(0.5f - d)); });
}
void shadow(Canvas &cv, float x0, float y0, float x1, float y1, float r, float soft, float alpha) {
    each(cv, x0, y0, x1, y1, r, soft, [&](int x, int y, float d) { cv.blend(x, y, hex(0x000000, alpha), smooth(soft, -soft * 0.3f, d)); });
}

// a tablet: marble (or a colour's stone), bevelled, outlined, its shadow below; pressed: sunk a little
void tablet(Canvas &cv, float x0, float y0, float x1, float y1, bool pressed, const Col *tint = nullptr) {
    const float dy = pressed ? 4 : 0;
    shadow(cv, x0 + 2, y0 + 8, x1 + 2, y1 + (pressed ? 6 : 12), 12, 10, 0.55f);
    y0 += dy;
    y1 += dy;
    const float r = 11;
    each(cv, x0, y0, x1, y1, r, 1, [&](int x, int y, float d) {
        const float cov = clamp01(0.5f - d);
        if (cov <= 0) return;
        Col c = tint ? shade(*tint, 0.92f + fbm(x / 60.0f, y / 50.0f) * 0.16f) : marble(x, y);
        const float in = -d;  // pixels inside the edge
        const float ty = (y - y0) / (y1 - y0);
        if (in < 7) {  // the bevel: lit from above
            const float k = 1 - in / 7;
            c = ty < 0.5f ? mix(c, hex(0xffffff), 0.45f * k) : mix(c, hex(0x2a2416), 0.55f * k);
        }
        c = shade(c, 1.04f - ty * 0.12f);
        if (pressed) c = shade(c, 0.9f);
        if (in < 2.6f) c = mix(c, hex(0x17130b), clamp01((2.6f - in) / 1.6f));  // its dark outline
        cv.blend(x, y, c, cov);
    });
}

// a stone button: a thick slab (its side seen below its face), a rounded bevel, a dark outline; pressed, it sinks
// to the side's height. Returns the face's centre line.
float stone_button(Canvas &c, float x0, float y0, float x1, float y1, bool pressed) {
    const float lip = pressed ? 3 : 10, r = 16;
    shadow(c, x0 + 3, y0 + 12, x1 + 3, y1 + 7, r, 9, pressed ? 0.35f : 0.6f);
    each(c, x0, y0 + lip, x1, y1, r, 1, [&](int x, int y, float d) {  // its side
        const float cov = clamp01(0.5f - d);
        if (cov <= 0) return;
        Col k = shade(stone(x, y), 0.5f);
        if (-d < 3) k = mix(k, hex(0x15120c), clamp01((3 - -d) / 1.5f));
        c.blend(x, y, k, cov);
    });
    const float t0 = y0 + (pressed ? lip + 4 : 0), t1 = y1 - lip;
    each(c, x0, t0, x1, t1, r, 1, [&](int x, int y, float d) {  // its face
        const float cov = clamp01(0.5f - d);
        if (cov <= 0) return;
        Col k = stone(x, y);
        const float in = -d, ty = (y - t0) / (t1 - t0);
        if (in < 10) {
            const float t = 1 - in / 10;
            k = ty < 0.5f ? mix(k, hex(0xfffbea), 0.55f * t * t) : mix(k, hex(0x5e5741), 0.5f * t * t);
        }
        k = shade(k, 1.06f - ty * 0.14f);
        if (in < 3.2f) k = mix(k, hex(0x15120c), clamp01((3.2f - in) / 1.5f));
        c.blend(x, y, k, cov);
    });
    return (t0 + t1) / 2;
}

// the game's gold corner brackets round what is chosen
void brackets(Canvas &cv, float x0, float y0, float x1, float y1) {
    const float L = 40, T = 10, o = 3;
    auto bar = [&](float ax, float ay, float bx, float by, Col c) { fill(cv, ax, ay, bx, by, 2, c); };
    const float xs[2] = {x0 - 6, x1 + 6}, ys[2] = {y0 - 6, y1 + 6};
    for (int pass = 0; pass < 2; pass++) {
        const float e = pass == 0 ? o : 0;
        const Col c = pass == 0 ? hex(0x3b2a02) : hex(0xf3d13a);
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) {
                const float cx = xs[i], cy = ys[j], sx = i ? -1 : 1, sy = j ? -1 : 1;
                bar(std::min(cx, cx + sx * L) - e, std::min(cy, cy + sy * T) - e, std::max(cx, cx + sx * L) + e, std::max(cy, cy + sy * T) + e, c);
                bar(std::min(cx, cx + sx * T) - e, std::min(cy, cy + sy * L) - e, std::max(cx, cx + sx * T) + e, std::max(cy, cy + sy * L) + e, c);
            }
    }
    // a glint on each
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            const float cx = xs[i] + (i ? -T : 0), cy = ys[j] + (j ? -T : 0);
            fill(cv, cx + 2, cy + 2, cx + T - 2, cy + 4, 1, hex(0xfff6b8, 0.8f));
        }
}

// filled triangle (the value arrows), outlined
void triangle(Canvas &cv, float ax, float ay, float bx, float by, float cx, float cy, Col c, Col line) {
    auto edge = [](float px, float py, float x0, float y0, float x1, float y1) {
        const float ex = x1 - x0, ey = y1 - y0, l = std::sqrt(ex * ex + ey * ey);
        return ((px - x0) * ey - (py - y0) * ex) / l;
    };
    const float s = edge(cx, cy, ax, ay, bx, by) > 0 ? 1 : -1;
    const int x0 = (int)std::min({ax, bx, cx}) - 4, x1 = (int)std::max({ax, bx, cx}) + 4;
    const int y0 = (int)std::min({ay, by, cy}) - 4, y1 = (int)std::max({ay, by, cy}) + 4;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const float px = x + 0.5f, py = y + 0.5f;
            const float d = -std::min({s * edge(px, py, ax, ay, bx, by), s * edge(px, py, bx, by, cx, cy), s * edge(px, py, cx, cy, ax, ay)});
            cv.blend(x, y, line, clamp01(3.5f - d));
            cv.blend(x, y, c, clamp01(0.5f - d));
        }
}

// a cog (the Options icon), carved into the tablet
void cog(Canvas &cv, float cx, float cy, float R) {
    for (int y = (int)(cy - R * 1.4f); y <= (int)(cy + R * 1.4f); y++)
        for (int x = (int)(cx - R * 1.4f); x <= (int)(cx + R * 1.4f); x++) {
            const float dx = x + 0.5f - cx, dy = y + 0.5f - cy, len = std::sqrt(dx * dx + dy * dy);
            const float th = std::atan2(dy, dx);
            const float tooth = clamp01((std::cos(th * 8) - 0.15f) * 2.5f);
            const float outer = len - (R + R * 0.3f * tooth), inner = R * 0.42f - len;
            const float d = std::max(outer, inner);
            cv.blend(x + 1, y + 2, hex(0xffffff, 0.45f), clamp01(0.5f - d));  // the carving's lit lower edge
            cv.blend(x, y, hex(0x3d3320), clamp01(0.5f - d));
        }
}

// ---- text, through the system's font (cached: the same strings are drawn again and again)
struct TextImg {
    std::vector<u32> px;
    int w = 0, h = 0;
};
const TextImg &text_img(const std::string &s, float size, u32 rgba, bool bold, float outline) {
    static std::map<std::tuple<std::string, int, u32, bool, int>, TextImg> cache;
    auto key = std::make_tuple(s, (int)(size * 10), rgba, bold, (int)(outline * 10));
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    TextImg t;
    if (!thor_text(s, size, rgba, bold, outline, t.px, t.w, t.h)) t = TextImg{};
    return cache.emplace(key, std::move(t)).first->second;
}
// draws text with its left (align 0), centre (1) or right (2) at x, its middle at cy; returns its width
int text(Canvas &cv, const std::string &s, float x, float cy, float size, u32 rgba = 0xffffffff, float outline = 0, int align = 0,
         bool bold = true) {
    const TextImg &t = text_img(s, size, rgba, bold, outline);
    if (!t.w) return 0;
    const int x0 = (int)(align == 1 ? x - t.w / 2.0f : align == 2 ? x - t.w : x), y0 = (int)(cy - t.h / 2.0f);
    for (int y = 0; y < t.h; y++)
        for (int xx = 0; xx < t.w; xx++) {
            const u32 p = t.px[(size_t)y * t.w + xx];
            const u32 a = p >> 24;
            if (!a) continue;
            // (premultiplied in: back to straight for blend)
            const float af = a / 255.0f;
            cv.blend(x0 + xx, y0 + y, Col{(p & 255) / 255.0f / af, ((p >> 8) & 255) / 255.0f / af, ((p >> 16) & 255) / 255.0f / af, af});
        }
    return t.w;
}

// ---- the state
std::mutex m;
std::vector<Option> lists[2];  // (m) the pages: Options, Hacks
int page;                      // (m) the page shown
std::vector<Option> &cur() { return lists[page]; }  // (m)
bool open_now;                // (m)
int pressed = -1;             // (m) what a finger is on: kOptionsBtn, kBack, kRow + i (* 2 + 1: its right half)
int focus = -1;               // (m) the row last changed, or the one the d-pad is on (its brackets)
std::vector<std::pair<int, int>> todo;  // (m) changes asked for: (row, dir), or -2 close, or a page to open (see overlay)
bool dirty = true;            // (m)
Canvas cv;
uint64_t ver = 1;
// the strip's material, following the picture's lower edge (look): its colour, and wood (grain) or stone (mottled)
struct Look {
    float r = 0.20f, g = 0.125f, b = 0.063f, wood = 1;  // (to begin with: the game's dark wood)
};
Look look_now, look_target;  // (m)
constexpr int SH = H - PIC_H;
std::vector<float> wood_map, stone_map, crack_map;  // the strip's grain, per pixel, made once
Canvas layer;           // what lies on the material (grooves, ornament, the button): made when it changes
int layer_state = -1;   // (pressed) the layer was made for
std::vector<std::string> shown_values;  // the values as last drawn (redrawn when one changes elsewhere)

constexpr int kOptionsBtn = 1, kBack = 2, kHacksBtn = 3, kTab = 10, kRow = 100;  // (kTab + page: the header's tabs)
// the strip's Options tablet; the options' rows, header and Back
constexpr float SB_X0 = 868, SB_Y0 = 954, SB_X1 = 1206, SB_Y1 = 1052;
constexpr float HB_X0 = 560, HB_X1 = 838;  // the Hacks tablet, left of Options
constexpr float HD_Y0 = 26, HD_Y1 = 122, ROW_X0 = 54, ROW_X1 = 1186;
constexpr float AREA_Y0 = 150, AREA_Y1 = 930;  // the rows' area, between the header and Back
constexpr float BK_X0 = 34, BK_Y0 = 958, BK_X1 = 336, BK_Y1 = 1054;
constexpr float VAL_X0 = 760;  // the value's part of a row (its arrows at both ends)
float row_gap() { return cur().size() > 6 ? 12.0f : 24.0f; }  // (m) (closer, and lower, when there are more)
float row_h() {  // (m)
    const float n = (float)std::max<size_t>(cur().size(), 1);
    return std::min(108.0f, (AREA_Y1 - AREA_Y0 - (n - 1) * row_gap()) / n);
}
float row_y0(int i) {  // (m) the rows centred in their area
    const float n = (float)cur().size(), all = n * row_h() + (n - 1) * row_gap();
    return AREA_Y0 + std::max(0.0f, (AREA_Y1 - AREA_Y0 - all) / 2) + i * (row_h() + row_gap());
}

int hit(float x, float y) {  // (m)
    if (!open_now) {
        if (y < SB_Y0 || y >= SB_Y1 + 8) return -1;
        return x >= SB_X0 && x < SB_X1 ? kOptionsBtn : x >= HB_X0 && x < HB_X1 ? kHacksBtn : -1;
    }
    if (y >= HD_Y0 && y < HD_Y1 && x >= 36 && x < 1204) return kTab + (x >= W / 2.0f ? 1 : 0);
    if (x >= BK_X0 && x < BK_X1 && y >= BK_Y0 && y < BK_Y1 + 8) return kBack;
    for (size_t i = 0; i < cur().size(); i++)
        if (x >= ROW_X0 && x < ROW_X1 && y >= row_y0(i) && y < row_y0(i) + row_h())
            return kRow + (int)i * 2 + (x >= VAL_X0 && x < (VAL_X0 + ROW_X1) / 2 ? 0 : 1);
    return -1;
}

// ---- drawing
void draw_wood(int y0, int y1) {
    for (int y = y0; y < y1; y++)
        for (int x = 0; x < W; x++) cv.blend(x, y, wood(x, y));
}
void diamond(float cx, float cy, float r, Col c) {
    for (int y = (int)(cy - r - 2); y <= (int)(cy + r + 2); y++)
        for (int x = (int)(cx - r - 2); x <= (int)(cx + r + 2); x++) {
            const float d = (std::fabs(x + 0.5f - cx) + std::fabs(y + 0.5f - cy) - r) * 0.7071f;
            cv.blend(x, y, c, clamp01(0.5f - d));
        }
}

void make_maps() {
    wood_map.resize((size_t)W * SH);
    stone_map.resize((size_t)W * SH);
    crack_map.resize((size_t)W * SH);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < W; x++) {
            const int Y = PIC_H + y;
            const size_t i = (size_t)y * W + x;
            wood_map[i] = (0.72f + 0.56f * fbm(x / 260.0f, Y / 22.0f)) * (0.86f + 0.28f * fbm(x / 34.0f + 40, Y / 2.6f));
            stone_map[i] = 0.8f + 0.28f * fbm(x / 60.0f, Y / 60.0f) + 0.16f * fbm(x / 12.0f + 7, Y / 12.0f, 3) + (hash(x, Y) - 0.5f) * 0.07f;
            crack_map[i] = smooth(0.025f, 0.0f, std::fabs(fbm(x / 110.0f + 5, Y / 40.0f + 9, 3) - 0.5f));
        }
}
void make_layer(int p) {
    std::fill(layer.px.begin() + (size_t)PIC_H * W, layer.px.end(), 0u);
    // the picture's lower edge: a shadow cast on the strip, then a groove (dark, its lit lower lip)
    for (int y = PIC_H; y < PIC_H + 16; y++)
        for (int x = 0; x < W; x++) layer.blend(x, y, hex(0x000000, 0.55f * (1 - (y - PIC_H) / 16.0f)));
    fill(layer, 0, PIC_H + 2, W, PIC_H + 5, 1.5f, hex(0x000000, 0.7f));
    fill(layer, 0, PIC_H + 5, W, PIC_H + 7, 1, hex(0xffffff, 0.16f));
    // a carved panel with the ornament: a gold inlay with diamonds, as the game's frames have
    each(layer, 30, 958, HB_X0 - 30, 1050, 14, 2, [&](int x, int y, float d) {
        if (d < 0) layer.blend(x, y, hex(0x000000, 0.2f));
        if (std::fabs(d + 1.5f) < 1.8f) layer.blend(x, y, hex(0x000000, 0.75f), clamp01(1.8f - std::fabs(d + 1.5f)));
        if (std::fabs(d - 2.0f) < 1.4f) layer.blend(x, y, hex(0xffffff, 0.2f), clamp01(1.4f - std::fabs(d - 2.0f)));
    });
    const float cy = 1004, x0 = 74, x1 = HB_X0 - 74;
    fill(layer, x0, cy - 3, x1, cy + 3, 2, hex(0x000000, 0.8f));
    fill(layer, x0 + 2, cy - 1, x1 - 2, cy + 1, 1, hex(0xc9a24e, 0.8f));
    fill(layer, x0, cy + 3, x1, cy + 5, 1, hex(0xffffff, 0.15f));
    for (int i = 0; i <= 8; i++) {
        const float x = x0 + (x1 - x0) * i / 8;
        const float r = i % 4 == 0 ? 22 : i % 2 == 0 ? 14 : 7;
        Canvas &c = layer;
        auto dia = [&](float cx, float cy2, float rr, Col col) {
            for (int y = (int)(cy2 - rr - 2); y <= (int)(cy2 + rr + 2); y++)
                for (int xx = (int)(cx - rr - 2); xx <= (int)(cx + rr + 2); xx++) {
                    const float d = (std::fabs(xx + 0.5f - cx) + std::fabs(y + 0.5f - cy2) - rr) * 0.7071f;
                    c.blend(xx, y, col, clamp01(0.5f - d));
                }
        };
        dia(x + 1.5f, cy + 2.5f, r, hex(0xffffff, 0.25f));
        dia(x, cy, r, hex(0x0a0603, 0.95f));
        dia(x, cy, r - 4, hex(0x6b4f2a));
        dia(x, cy, r * 0.45f, hex(0xe0bb5a));
        dia(x - r * 0.12f, cy - r * 0.12f, r * 0.18f, hex(0xfff2b0, 0.8f));
    }
    // the Options button, a slab of the game's stone
    const float mid = stone_button(layer, SB_X0, SB_Y0 - 6, SB_X1, SB_Y1 + 4, p == kOptionsBtn);
    cog(layer, SB_X0 + 62, mid, 23);
    text(layer, tr("Options"), SB_X0 + 112, mid, 46, 0xffffffff, 4.5f);
    // the Hacks button beside it: a fast-forward sign
    const float hm = stone_button(layer, HB_X0, SB_Y0 - 6, HB_X1, SB_Y1 + 4, p == kHacksBtn);
    for (float dx : {0.0f, 24.0f})
        triangle(layer, HB_X0 + 34 + dx, hm - 20, HB_X0 + 34 + dx, hm + 20, HB_X0 + 62 + dx, hm, hex(0xf0cd3c), hex(0x3b2a02));
    text(layer, tr("Hacks"), HB_X0 + 112, hm, 46, 0xffffffff, 4.5f);
    layer_state = p;
}
void draw_strip() {
    cv.clear(0, PIC_H);
    if (wood_map.empty()) make_maps();
    const int p = pressed == kOptionsBtn || pressed == kHacksBtn ? pressed : 0;
    if (layer_state != p) make_layer(p);
    const Look L = look_now;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < W; x++) {
            const size_t i = (size_t)y * W + x;
            const float mul = stone_map[i] + (wood_map[i] - stone_map[i]) * L.wood;
            const float cr = 1 - crack_map[i] * (1 - L.wood) * 0.45f;
            float r = L.r * mul * cr, g = L.g * mul * cr, b = L.b * mul * cr;
            const u32 l = layer.px[(size_t)(PIC_H + y) * W + x];  // (premultiplied) over the material
            const float la = 1 - (l >> 24) / 255.0f;
            r = (l & 255) / 255.0f + r * la;
            g = ((l >> 8) & 255) / 255.0f + g * la;
            b = ((l >> 16) & 255) / 255.0f + b * la;
            cv.px[(size_t)(PIC_H + y) * W + x] = (u32)(clamp01(r) * 255 + 0.5f) | (u32)(clamp01(g) * 255 + 0.5f) << 8 |
                                                  (u32)(clamp01(b) * 255 + 0.5f) << 16 | 0xff000000u;
        }
}

void draw_header(float y0, float y1, const std::string &title) {
    shadow(cv, 40, y0 + 6, 1200, y1 + 10, 18, 10, 0.6f);
    fill(cv, 36, y0, 1204, y1, 18, hex(0x120a04, 0.97f));
    // its double border, as the game's banner
    each(cv, 36, y0, 1204, y1, 18, 0, [&](int x, int y, float d) {
        const float in = -d;
        if (std::fabs(in - 7) < 2.2f) cv.blend(x, y, hex(0xd8c89a), clamp01(2.2f - std::fabs(in - 7)));
        if (std::fabs(in - 13) < 1.1f) cv.blend(x, y, hex(0x9c8c62, 0.9f), clamp01(1.1f - std::fabs(in - 13)));
    });
    for (float x : {60.0f, 1180.0f})
        for (float y : {y0 + 22, y1 - 22}) diamond(x, y, 7, hex(0xd8c89a));
    text(cv, title, W / 2.0f, (y0 + y1) / 2, 46, 0xffffffff, 0, 1);
}
// the header as two tabs, Options and Hacks: the page shown bright and underlined in gold
void draw_tabs(float y0, float y1) {
    draw_header(y0, y1, "");
    const char *names[2] = {tr("Options"), tr("Hacks")};
    for (int i = 0; i < 2; i++) {
        const float cx = i ? W * 0.75f - 18 : W * 0.25f + 18, cy = (y0 + y1) / 2;
        const int w = text(cv, names[i], cx, cy - 4, 46, i == page ? 0xffffffff : 0xff8a9aa6, 0, 1);
        if (i == page) fill(cv, cx - w / 2.0f, y1 - 30, cx + w / 2.0f, y1 - 25, 2, hex(0xe0bb5a));
    }
    fill(cv, W / 2.0f - 1.5f, y0 + 24, W / 2.0f + 1.5f, y1 - 24, 1, hex(0xd8c89a, 0.6f));
}

void draw_options() {
    draw_wood(0, H);
    for (int y = 0; y < H; y++)  // a soft vignette, so the tablets stand out
        for (int x = 0; x < W; x++) {
            const float dx = (x - W / 2.0f) / (W / 2.0f), dy = (y - H / 2.0f) / (H / 2.0f);
            cv.blend(x, y, hex(0x000000, 0.45f), clamp01((dx * dx + dy * dy - 0.35f) * 0.8f));
        }
    draw_tabs(HD_Y0, HD_Y1);
    shown_values.clear();
    for (size_t i = 0; i < cur().size(); i++) {
        const Option &o = cur()[i];
        const float y0 = row_y0(i), y1 = y0 + row_h(), cy = (y0 + y1) / 2;
        const bool p = pressed == kRow + (int)i * 2 || pressed == kRow + (int)i * 2 + 1;
        tablet(cv, ROW_X0, y0, ROW_X1, y1, p);
        const float dy = p ? 4 : 0;
        text(cv, o.label, ROW_X0 + 40, cy + dy, 40, 0xffffffff, 4);
        // the value between its two arrows
        const std::string v = o.value();
        shown_values.push_back(v);
        const float ax0 = VAL_X0 + 26, ax1 = ROW_X1 - 40, mid = (ax0 + ax1) / 2;
        triangle(cv, ax0 - 14, cy + dy, ax0 + 10, cy - 18 + dy, ax0 + 10, cy + 18 + dy, hex(0xf0cd3c), hex(0x3b2a02));
        triangle(cv, ax1 + 14, cy + dy, ax1 - 10, cy - 18 + dy, ax1 - 10, cy + 18 + dy, hex(0xf0cd3c), hex(0x3b2a02));
        const bool noted = !o.note.empty();
        text(cv, v, mid, cy + dy - (noted ? 12 : 0), 40, 0xffffffff, 4, 1);
        if (noted) text(cv, o.note, mid, cy + dy + 26, 22, 0xff24343d, 0, 1, true);
        if ((int)i == focus) brackets(cv, ROW_X0, y0 + dy, ROW_X1, y1 + dy);
    }
    // Back, the game's red tablet
    const bool p = pressed == kBack;
    const Col red = hex(0xb23a44);
    tablet(cv, BK_X0, BK_Y0, BK_X1, BK_Y1, p, &red);
    const float dy = p ? 4 : 0, cy = (BK_Y0 + BK_Y1) / 2 + dy;
    // its curled arrow
    triangle(cv, BK_X0 + 40, cy, BK_X0 + 70, cy - 20, BK_X0 + 70, cy + 20, hex(0xf6ece0), hex(0x3a0e12));
    fill(cv, BK_X0 + 66, cy - 7, BK_X0 + 104, cy + 7, 3, hex(0xf6ece0));
    text(cv, tr("Back"), BK_X0 + 122, cy, 44, 0xffffffff, 4.5f);
    text(cv, tr("The game is paused while the options are open."), 1186, (BK_Y0 + BK_Y1) / 2, 24, 0xff94bbcd, 0, 2, false);
}

void redraw() {  // (m)
    if (open_now) draw_options();
    else draw_strip();
    ver++;
    dirty = false;
}
}  // namespace

void set_options(std::vector<Option> opts, std::vector<Option> hacks) {
    std::lock_guard<std::mutex> lk(m);
    lists[0] = std::move(opts);
    lists[1] = std::move(hacks);
    dirty = true;
}

bool is_open() {
    std::lock_guard<std::mutex> lk(m);
    return open_now;
}

bool pad(Pad b) {
    std::lock_guard<std::mutex> lk(m);
    if (!open_now) {
        if (b != PAD_MENU) return false;  // (Select: the Options page)
        todo.push_back({-3, 0});
        return true;
    }
    const int n = (int)cur().size();
    switch (b) {
    case PAD_MENU: case PAD_BACK: todo.push_back({-2, 0}); break;
    case PAD_PAGE: todo.push_back({page ? -3 : -4, 0}); break;
    case PAD_UP: case PAD_DOWN:
        if (n) focus = focus < 0 ? 0 : (focus + (b == PAD_UP ? n - 1 : 1)) % n;
        dirty = true;
        break;
    default:
        if (focus >= 0 && focus < n) todo.push_back({focus, b == PAD_LEFT ? -1 : 1});
        break;
    }
    return true;
}

bool touch(bool down, float x, float y) {
    std::lock_guard<std::mutex> lk(m);
    const int h = down ? hit(x, y) : -1;
    if (down) {
        if (h != pressed) dirty = true;
        pressed = h;
    } else if (pressed >= 0) {  // a tap ends on what it began on: do it
        const int was = pressed;
        pressed = -1;
        dirty = true;
        if (was == kOptionsBtn) todo.push_back({-1, 0});
        else if (was == kHacksBtn) todo.push_back({-5, 0});
        else if (was == kTab || was == kTab + 1) todo.push_back({was == kTab ? -1 : -5, 0});
        else if (was == kBack) todo.push_back({-2, 0});
        else if (was >= kRow) todo.push_back({(was - kRow) / 2, (was - kRow) % 2 ? 1 : -1});
        return true;
    }
    return open_now || y >= PIC_H;
}

void look(const uint32_t *px, int w, int h, int pitch) {
    if (!px || w <= 0 || h <= 0) return;
    // what frames the picture's lower part: its lowest rows and its sides' lower half, on a grid. The colour most of
    // it has (4 bits a channel), then its mean; dark gaps (shadows, the space between buttons) only count when most
    // of it is dark (a cutscene's black screen).
    static int count[4096];
    static float sum[4096][3];
    int n = 0, dark = 0;
    const int step = std::max(1, w / 200);
    auto add = [&](int x, int y) {
        const u32 c = px[(size_t)y * pitch + x];
        const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
        n++;
        if (r * 3 + g * 6 + b < 10 * 22) dark++;
        const int k = (r >> 4) << 8 | (g >> 4) << 4 | b >> 4;
        count[k]++;
        sum[k][0] += r, sum[k][1] += g, sum[k][2] += b;
    };
    for (int y = h - std::max(3, h * 15 / 100); y < h; y += std::max(1, step / 2))
        for (int x = 0; x < w; x += step) add(x, y);
    for (int y = h / 2; y < h; y += step)
        for (int x = 0; x < w * 12 / 100; x += step) add(x, y), add(w - 1 - x, y);
    const bool all_dark = dark * 10 > n * 8;
    int best = -1;
    for (int k = 0; k < 4096; k++) {
        const int r = (k >> 8) * 16 + 8, g = ((k >> 4) & 15) * 16 + 8, b = (k & 15) * 16 + 8;
        if (!all_dark && r * 3 + g * 6 + b < 10 * 22) continue;
        if (count[k] && (best < 0 || count[k] > count[best])) best = k;
    }
    if (best < 0) return;
    float r = sum[best][0] / count[best] / 255, g = sum[best][1] / count[best] / 255, b = sum[best][2] / count[best] / 255;
    for (int k = 0; k < 4096; k++) count[k] = 0, sum[k][0] = sum[k][1] = sum[k][2] = 0;
    const float mx = std::max({r, g, b}), mn = std::min({r, g, b}), sat = mx > 0.02f ? (mx - mn) / mx : 0;
    Look t;
    t.wood = smooth(0.18f, 0.42f, sat) * (r > b * 1.25f && r >= g * 0.95f ? 1.0f : 0.0f);  // warm and coloured: wood
    // a frame round the picture: a little darker than its edge, never glaring, never quite black
    const float lum = 0.3f * r + 0.59f * g + 0.11f * b, k = std::min(0.85f, 0.3f / std::max(lum, 0.001f));  // (darker than the buttons on it)
    t.r = std::max(0.025f, r * k), t.g = std::max(0.022f, g * k), t.b = std::max(0.02f, b * k);
    std::lock_guard<std::mutex> lk(m);
    look_target = t;
}

const uint32_t *overlay(uint64_t &version) {
    std::vector<std::pair<int, int>> now;
    {
        std::lock_guard<std::mutex> lk(m);
        now.swap(todo);
    }
    for (auto [what, dir] : now) {  // (on the game's thread: the settings are changed here)
        std::lock_guard<std::mutex> lk(m);
        // -1 / -3: the Options page (-3: on its first row, from the buttons); -5 / -4: the same for Hacks
        if (what == -1 || what == -3 || what == -4 || what == -5)
            open_now = true, page = what == -4 || what == -5, focus = what == -3 || what == -4 ? 0 : -1, shown_values.clear();
        else if (what == -2) open_now = false;
        else if (what >= 0 && what < (int)cur().size()) {
            auto change = cur()[what].change;
            focus = what;
            m.unlock();
            change(dir);
            m.lock();
        }
        dirty = true;
    }
    std::lock_guard<std::mutex> lk(m);
    if (!open_now) {  // the strip's material eases to the picture's over a few frames
        Look &a = look_now;
        const Look &b = look_target;
        const float d = std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b) + std::fabs(a.wood - b.wood) * 0.2f;
        if (d > 0.004f) {
            const float k = d < 0.02f ? 1 : 0.22f;
            a.r += (b.r - a.r) * k, a.g += (b.g - a.g) * k, a.b += (b.b - a.b) * k, a.wood += (b.wood - a.wood) * k;
            dirty = true;
        }
    }
    if (open_now && !dirty) {  // a value changed elsewhere (a key, the game's own menu)
        for (size_t i = 0; i < cur().size() && i < shown_values.size(); i++)
            if (cur()[i].value() != shown_values[i]) dirty = true;
    }
    if (dirty) redraw();
    version = ver;
    return cv.px.data();
}
}  // namespace thor_panel
