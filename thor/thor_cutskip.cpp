// Skipping a story scene with Start (the Hacks page). Ocarina of Time 3D plays its story scenes from scripts (the
// cutscene context in the play state, "demo_play"); while one plays, Start fast-forwards it to its end: the game runs
// as fast as it can with drawing and sound off, and A is pressed every few frames so its dialogue moves on. Nothing
// is cut out of the scene, so whatever it gives or sets (items, flags, the next scene) happens as it would.
//
// The play state is found through the camera's update (Camera_Update, already dispatched for the free camera:
// profile.txt), whose camera holds a pointer to it. The layout is the OoT decompilation's as the 3DS game has it
// (the offsets agree with the Ocarina of Time 3D randomizer's notes).
#include "thor_cutskip.h"

#include <atomic>
#include <cstring>

#include "audio_iface.h"
#include "gpu_iface.h"
#include "rt.h"
#include "settings.h"

namespace thor_cutskip {
namespace {
constexpr u32 kCameraUpdate = 0x2d84c4;  // Camera_Update(Vec3s *dir, Camera *camera)
constexpr u32 CAM_GLOBAL_CTX = 0xd4;
constexpr u32 GCTX_CS = 0x2298, CS_STATE = 0x08, CS_FRAMES = 0x20;  // CutsceneContext: state (0 none), frames
constexpr u32 kGameMode = 0x588e3c;  // the save context's game mode: 0 while playing (not the title or file select)
constexpr int kSpeed = 2000;         // percent: as fast as the Thor goes
// VBlanks of play with no scene before the skip ends: a scene often leads to another, in the next place (the
// opening is six of them); while the next place loads the camera stands still, and that does not count
constexpr u64 kQuiet = 60;
constexpr u64 kLongest = 60 * 60 * 10;  // (a skip that never ends: ten minutes of the game's time at most)

std::atomic<int> cs_state;
std::atomic<u64> seen_at;  // the VBlank the camera last ran on (not while the game is paused)

void hook(CPU *c) {  // (on the game's thread, before the camera's update)
    const u32 cam = c->r[1];
    if (cam < 0x08000000 || cam >= 0x40000000) return;
    u32 gctx;
    memcpy(&gctx, gptr(cam + CAM_GLOBAL_CTX), 4);
    if (gctx < 0x08000000 || gctx >= 0x40000000) return;
    const int s = *gptr(gctx + GCTX_CS + CS_STATE);
    if (s != cs_state.load(std::memory_order_relaxed)) {
        u16 f;
        memcpy(&f, gptr(gctx + GCTX_CS + CS_FRAMES), 2);
        s32 mode;
        memcpy(&mode, gptr(kGameMode), 4);
        LOG("[cutskip] scene state %d (frame %u, game mode %d, entrance %x)\n", s, f, mode,
            *(s32 *)gptr(kGameMode - 0x14e4));
    }
    cs_state.store(s, std::memory_order_relaxed);
    seen_at.store(g_frame, std::memory_order_relaxed);
}

bool skip_on;
int saved_speed;
u64 quiet, began;

bool camera_runs() { return g_frame - seen_at.load(std::memory_order_relaxed) < 8; }

bool scene_now() {
    s32 mode;
    memcpy(&mode, gptr(kGameMode), 4);
    return cs_state.load(std::memory_order_relaxed) != 0 && camera_runs() && mode == 0;
}
void begin() {
    skip_on = true;
    quiet = 0;
    began = g_frame;
    saved_speed = g_settings.speed;
    g_settings.speed = kSpeed;
    gpu::set_skip_draws(true);
    audio::set_volume(0);
    LOG("[cutskip] skipping the scene\n");
}
void end() {
    skip_on = false;
    g_settings.speed = saved_speed;
    gpu::set_skip_draws(false);
    audio::set_volume(g_settings.volume / 100.0f);
    LOG("[cutskip] scene skipped\n");
}
}  // namespace

void install() { rt_add_dispatch_hook(kCameraUpdate, hook); }

bool in_scene() { return g_settings.thor_cutskip && scene_now(); }
bool skipping() { return skip_on; }
int speed_shown() { return skip_on ? saved_speed : g_settings.speed; }

u32 filter(u32 buttons, u32 start, u32 a, u64 frame) {
    static u32 before;
    static bool keep_start;  // Start, once it began a skip, stays away from the game until it is let go
    const bool pressed = (buttons & start) && !(before & start);
    before = buttons;
    if (skip_on) {
        if (scene_now()) quiet = 0;
        else if (camera_runs()) quiet++;  // (not while a place loads)
        if (quiet > kQuiet || g_frame - began > kLongest || !g_settings.thor_cutskip) end();
    } else if (pressed && in_scene()) {
        begin();
        keep_start = true;
    }
    if (!(buttons & start)) keep_start = false;
    if (keep_start) buttons &= ~start;
    // only A, pressed and let go while a scene plays (each line of its text moves on); nothing between scenes
    if (skip_on) buttons = quiet == 0 && (frame / 4) % 2 == 0 ? a : 0;
    return buttons;
}
}  // namespace thor_cutskip
