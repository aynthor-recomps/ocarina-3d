// The options the Thor's panel offers (thor_panel.h), tied to 3dsrecomp's own settings: each change is applied at
// once and saved, as its in-game menu does.
#include <algorithm>
#include <string>

#include "audio_iface.h"
#include "freecam.h"
#include "gpu_iface.h"
#include "menu.h"
#include "settings.h"
#include "thor_cutskip.h"
#include "thor_panel.h"

namespace {
template <class T>
int step(T now, std::initializer_list<T> list, int dir) {  // the index of the next value in list (wrapping)
    const std::vector<T> v(list);
    auto it = std::find(v.begin(), v.end(), now);
    const int i = it == v.end() ? 0 : (int)(it - v.begin());
    return (i + dir + (int)v.size()) % (int)v.size();
}
std::string on_off(bool b) { return b ? tr("On") : tr("Off"); }
}  // namespace

void thor_options_install() {
    std::vector<thor_panel::Option> o;
    o.push_back({tr("Graphics quality"),
                 [] {
                     switch (g_settings.scale) {
                     case 0: {  // (and the resolution it has chosen)
                         const int k = gpu::scale();
                         return std::string(tr("Automatic")) + (k > 0 ? " (" + std::to_string(k) + "×)" : "");
                     }
                     case 1: return std::string(tr("quality|Original"));
                     case 2: return std::string(tr("Light"));
                     case 3: return std::string(tr("Balanced"));
                     default: return std::string(tr("High"));
                     }
                 },
                 [](int d) {
                     static const int v[] = {0, 1, 2, 3, 4};
                     g_settings.scale = v[step(g_settings.scale, {0, 1, 2, 3, 4}, d)];
                     frontend_set_scale_mode(g_settings.scale);
                     settings_save();
                 }});
    o.push_back({tr("Smooth edges"),
                 [] { return g_settings.msaa <= 1 ? std::string(tr("edges|Off")) : std::to_string(g_settings.msaa) + "×"; },
                 [](int d) {
                     static const int v[] = {1, 2, 4};
                     g_settings.msaa = v[step(g_settings.msaa, {1, 2, 4}, d)];
                     settings_save();
                 },
                 tr("after restarting the game")});
    o.push_back({tr("Top screen"),
                 [] { return std::string(g_settings.thor_wide ? tr("Widescreen") : tr("screen|Original")); },
                 [](int) {
                     g_settings.thor_wide = !g_settings.thor_wide;
                     frontend_set_thor_wide();
                     settings_save();
                 }});
    o.push_back({tr("Bottom screen sharpness"),
                 [] {
                     static const char *const n[] = {"Off", "Low", "Medium", "High"};
                     return std::string(tr(n[std::clamp(g_settings.thor_sharp, 0, 3)]));
                 },
                 [](int d) {
                     g_settings.thor_sharp = (std::clamp(g_settings.thor_sharp, 0, 3) + d + 4) % 4;
                     settings_save();
                 }});
    o.push_back({tr("Textures"),
                 [] {
                     const char *n = gpu::texture_filter_name(g_settings.tex_filter);
                     const std::string s = n ? n : "";
                     if (s == "Off") return std::string(tr("textures|Original"));
                     if (s == "Sharp") return std::string(tr("Sharp"));
                     if (s == "Smooth") return std::string(tr("Smooth"));
                     return s;
                 },
                 [](int d) {
                     const int n = std::max(1, gpu::texture_filter_count());
                     g_settings.tex_filter = (g_settings.tex_filter + d + n) % n;
                     gpu::set_texture_filter(g_settings.tex_filter);
                     settings_save();
                 }});
    if (freecam::configured()) {
        o.push_back({tr("Camera on the right stick"), [] { return std::string(g_settings.free_camera ? tr("camera|On") : tr("camera|Off")); },
                     [](int) {
                         g_settings.free_camera = !g_settings.free_camera;
                         settings_save();
                     }});
        o.push_back({tr("Camera up and down"), [] { return std::string(g_settings.camera_invert_y ? tr("Inverted") : tr("camera|Normal")); },
                     [](int) {
                         g_settings.camera_invert_y = !g_settings.camera_invert_y;
                         settings_save();
                     }});
    }
    o.push_back({tr("Volume"), [] { return g_settings.volume ? std::to_string(g_settings.volume) + "%" : std::string(tr("Mute")); },
                 [](int d) {
                     g_settings.volume = std::clamp(g_settings.volume + d * 10, 0, 100);
                     audio::set_volume(g_settings.volume / 100.0f);
                     settings_save();
                 }});
    o.push_back({tr("Show FPS"), [] { return on_off(g_settings.show_fps); },
                 [](int) {
                     g_settings.show_fps = !g_settings.show_fps;
                     settings_save();
                 }});
    // the Hacks page: what the 3DS itself never offered
    std::vector<thor_panel::Option> h;
    h.push_back({tr("Game speed"),
                 [] {
                     const int v = thor_cutskip::speed_shown();
                     std::string s = std::to_string(v / 100) + (v % 100 ? "." + std::to_string(v % 100 / 10) : "") + "×";
                     return v == 100 ? s + " (" + tr("speed|Normal") + ")" : s;
                 },
                 [](int d) {
                     static const int v[] = {100, 150, 200, 250, 300};
                     g_settings.speed = v[step(g_settings.speed, {100, 150, 200, 250, 300}, d)];
                     settings_save();
                 },
                 tr("everything, music and voices included")});
    h.push_back({tr("Skip story scenes"), [] { return on_off(g_settings.thor_cutskip); },
                 [](int) {
                     g_settings.thor_cutskip = !g_settings.thor_cutskip;
                     settings_save();
                 },
                 tr("with START, while one plays")});
    thor_panel::set_options(std::move(o), std::move(h));
}
