// The AYN Thor's bottom display (see thor_android.h), drawn with OpenGL ES 3 on the Presentation's surface, from the
// game's thread: the 3DS's bottom picture scaled to 1240x930 and sharpened in the same pass (thor_sharpen.h's
// contrast-adaptive sharpening; its blurred neighbours are the picture's mipmap levels), then our panel over it
// (thor_panel.h). The GPU does the work, so a picture that changes every frame (the map in play) costs the CPU only
// its upload.
#include "thor_android.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <sys/system_properties.h>
#include <jni.h>
#include <unistd.h>
#include <dirent.h>
#include <dlfcn.h>
#include <signal.h>
#include <sys/syscall.h>
#include <unwind.h>
#include <string>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "thor_panel.h"
#include "thor_sharpen.h"

namespace {
using thor_panel::W, thor_panel::H, thor_panel::PIC_H;  // the display, and the picture's part of it

std::mutex m;
std::condition_variable cv;
ANativeWindow *next_win;    // (m) the surface ThorActivity gave last (null: none)
bool win_changed;           // (m) next_win is not the one in use yet
std::vector<uint32_t> src;  // (m) the newest picture, src_w x src_h
int src_w, src_h;           // (m)
bool pic_new;               // (m) a picture not uploaded yet

// (the game's thread)
ANativeWindow *win;
EGLDisplay dpy = EGL_NO_DISPLAY;
EGLContext ctx = EGL_NO_CONTEXT;
EGLConfig cfg;
EGLSurface surf = EGL_NO_SURFACE;
GLuint prog_pic, prog_ov, tex_pic, tex_ov;
GLint u_rect_pic, u_rect_ov, u_texel, u_peak, u_lods, u_k;
int tex_w, tex_h, levels;
uint64_t panel_shown;
bool have_pic, gl_failed;

std::atomic<bool> finger;
std::atomic<float> finger_x, finger_y;
// a touch lasts at least this many reads (frames): the game reads the touch screen at 30 fps or less, so a quick
// tap would often fall between two reads and be lost
constexpr int kMinTouchFrames = 8;
std::atomic<int> touch_left;

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "thor", __VA_ARGS__)

const char *kVs = R"(#version 300 es
uniform vec4 rect;  // x0 y0 x1 y1 in clip space
out vec2 uv;
void main() {
    vec2 p = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    uv = vec2(p.x, 1.0 - p.y);  // (the images' first row is their top)
    gl_Position = vec4(mix(rect.xy, rect.zw, p), 0.0, 1.0);
})";
// the picture: thor_sharpen.cpp's formula. Its centre is the picture lightly smoothed (mip level lods.x), its
// neighbours are k pixels away (the art's scale) in a level averaged over about k x k (lods.y)
const char *kFsPic = R"(#version 300 es
precision highp float;
uniform sampler2D tex;
uniform vec2 texel;  // one pixel of the picture, in uv
uniform float peak;  // CAS's negative lobe, 0: no sharpening
uniform vec2 lods;
uniform float k;
in vec2 uv;
out vec4 o;
void main() {
    if (peak == 0.0) { o = vec4(textureLod(tex, uv, 0.0).rgb, 1.0); return; }
    vec3 e = textureLod(tex, uv, lods.x).rgb;
    vec2 t = texel * k;
    vec3 a = textureLod(tex, uv + t * vec2(-1, -1), lods.y).rgb, b = textureLod(tex, uv + t * vec2(0, -1), lods.y).rgb;
    vec3 c = textureLod(tex, uv + t * vec2(1, -1), lods.y).rgb, d = textureLod(tex, uv + t * vec2(-1, 0), lods.y).rgb;
    vec3 f = textureLod(tex, uv + t * vec2(1, 0), lods.y).rgb, g = textureLod(tex, uv + t * vec2(-1, 1), lods.y).rgb;
    vec3 h = textureLod(tex, uv + t * vec2(0, 1), lods.y).rgb, i = textureLod(tex, uv + t * vec2(1, 1), lods.y).rgb;
    vec3 mn1 = min(min(min(b, d), min(e, f)), h), mx1 = max(max(max(b, d), max(e, f)), h);
    vec3 mn = mn1 + min(min(mn1, a), min(min(c, g), i)), mx = mx1 + max(max(mx1, a), max(max(c, g), i));
    vec3 amp = sqrt(clamp(min(mn, 2.0 - mx) / max(mx, vec3(1e-5)), 0.0, 1.0));
    vec3 edge = smoothstep(0.0, 1.0, clamp((mx1 - mn1 - 0.05) / 0.10, 0.0, 1.0));
    vec3 w = amp * peak * edge;
    o = vec4(clamp((e + (b + d + f + h) * w) / (1.0 + 4.0 * w), 0.0, 1.0), 1.0);
})";
const char *kFsOv = R"(#version 300 es
precision mediump float;
uniform sampler2D tex;
in vec2 uv;
out vec4 o;
void main() { o = texture(tex, uv); })";

GLuint shader(GLenum type, const char *s) {
    GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &s, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(sh, sizeof log, nullptr, log);
        LOGE("shader: %s", log);
    }
    return sh;
}
GLuint program(const char *fs) {
    GLuint p = glCreateProgram();
    glAttachShader(p, shader(GL_VERTEX_SHADER, kVs));
    glAttachShader(p, shader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) LOGE("program not linked");
    return ok ? p : 0;
}

bool gl_init() {  // the display and context, once
    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, nullptr, nullptr)) return false;
    const EGLint attrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8,
                            EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    EGLint n = 0;
    if (!eglChooseConfig(dpy, attrs, &cfg, 1, &n) || n < 1) return false;
    const EGLint cattrs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, cattrs);
    return ctx != EGL_NO_CONTEXT;
}
void gl_objects() {  // with the context current, once
    prog_pic = program(kFsPic);
    prog_ov = program(kFsOv);
    u_rect_pic = glGetUniformLocation(prog_pic, "rect");
    u_texel = glGetUniformLocation(prog_pic, "texel");
    u_peak = glGetUniformLocation(prog_pic, "peak");
    u_lods = glGetUniformLocation(prog_pic, "lods");
    u_k = glGetUniformLocation(prog_pic, "k");
    u_rect_ov = glGetUniformLocation(prog_ov, "rect");
    glGenTextures(1, &tex_ov);
    glBindTexture(GL_TEXTURE_2D, tex_ov);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, W, H);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    GLuint vao;  // (no vertex data: the quads come from gl_VertexID, but ES 3 wants a vertex array bound)
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
}

// SDL may draw the top display with OpenGL ES on this same thread: its context is put back after ours is used
struct KeepCurrent {
    EGLDisplay d = eglGetCurrentDisplay();
    EGLSurface dr = eglGetCurrentSurface(EGL_DRAW), rd = eglGetCurrentSurface(EGL_READ);
    EGLContext c = eglGetCurrentContext();
    ~KeepCurrent() {
        if (c != EGL_NO_CONTEXT) eglMakeCurrent(d, dr, rd, c);
        else if (dpy != EGL_NO_DISPLAY) eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
};

// takes the surface ThorActivity gave last (the game's thread), and lets nativeBottom return
void take_window() {
    std::unique_lock<std::mutex> lk(m);
    if (!win_changed) return;
    if (surf != EGL_NO_SURFACE) {
        eglDestroySurface(dpy, surf);  // (not current: ours is made current only while drawing)
        surf = EGL_NO_SURFACE;
    }
    if (win) ANativeWindow_release(win);
    win = next_win;
    next_win = nullptr;
    win_changed = false;
    pic_new = pic_new || !src.empty();  // (the picture again on the new surface)
    lk.unlock();
    cv.notify_all();
    if (!win) return;
    if (ctx == EGL_NO_CONTEXT && !gl_init()) {
        LOGE("no OpenGL ES 3 for the bottom display");
        gl_failed = true;
        return;
    }
    ANativeWindow_setBuffersGeometry(win, W, H, AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM);
    surf = eglCreateWindowSurface(dpy, cfg, win, nullptr);
    KeepCurrent keep;
    if (surf == EGL_NO_SURFACE || !eglMakeCurrent(dpy, surf, surf, ctx)) {
        LOGE("bottom display: no EGL surface");
        surf = EGL_NO_SURFACE;
        return;
    }
    eglSwapInterval(dpy, 0);  // (never wait for the display: this is the game's thread)
    if (!prog_pic) gl_objects();
    panel_shown = 0;  // (the panel again too)
}
}  // namespace

namespace thor_android {
void bottom_image(const uint32_t *px, int w, int h, int pitch) {
    thor_panel::look(px, w, h, pitch);  // (the strip follows the picture's lower edge)
    std::lock_guard<std::mutex> lk(m);
    src.resize((size_t)w * h);
    for (int y = 0; y < h; y++) memcpy(src.data() + (size_t)y * w, px + (size_t)y * pitch, (size_t)w * 4);
    src_w = w, src_h = h;
    pic_new = true;
}

void bottom_present() {
    uint64_t pv = 0;
    const uint32_t *ov = thor_panel::overlay(pv);  // (our strip and options, over the picture)
    take_window();
    if (gl_failed || surf == EGL_NO_SURFACE) return;
    {
        std::lock_guard<std::mutex> lk(m);
        if (!pic_new && pv == panel_shown) return;  // (nothing new: the display keeps its picture)
    }
    KeepCurrent keep;
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) return;
    bool upload;
    {
        std::lock_guard<std::mutex> lk(m);
        upload = pic_new && src_w > 0;
        if (upload) {
            if (src_w != tex_w || src_h != tex_h) {  // (a new size: a new texture, with its mipmap levels)
                if (tex_pic) glDeleteTextures(1, &tex_pic);
                glGenTextures(1, &tex_pic);
                glBindTexture(GL_TEXTURE_2D, tex_pic);
                levels = 1 + (int)std::floor(std::log2((double)std::max(src_w, src_h)));
                glTexStorage2D(GL_TEXTURE_2D, levels, GL_RGBA8, src_w, src_h);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                tex_w = src_w, tex_h = src_h;
            }
            glBindTexture(GL_TEXTURE_2D, tex_pic);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, src_w, src_h, GL_RGBA, GL_UNSIGNED_BYTE, src.data());
            pic_new = false;
        }
    }
    if (upload) {
        glGenerateMipmap(GL_TEXTURE_2D);
        have_pic = true;
    }
    if (!upload && pv == panel_shown) return;  // (nothing new: the display keeps its picture)
    if (pv != panel_shown) {
        glBindTexture(GL_TEXTURE_2D, tex_ov);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, ov);
        panel_shown = pv;
    }
    glViewport(0, 0, W, H);
    glDisable(GL_BLEND);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    if (have_pic) {
        glUseProgram(prog_pic);
        glBindTexture(GL_TEXTURE_2D, tex_pic);
        const float y0 = 1 - 2.0f * PIC_H / H;
        glUniform4f(u_rect_pic, -1, y0, 1, 1);
        glUniform2f(u_texel, 1.0f / tex_w, 1.0f / tex_h);
        const float s = thor_sharpness();
        glUniform1f(u_peak, s < 0 ? 0.0f : -1.0f / (8.0f + (5.0f - 8.0f) * s));
        const int k = std::max(1, (int)std::lround(tex_w / 320.0));
        const float lb = std::log2((float)k);  // (k x k: level log2 k; the centre's 3 x 3: about a level less)
        glUniform2f(u_lods, k > 1 ? std::max(0.0f, lb - 1) : 0.0f, k > 1 ? lb : 0.0f);
        glUniform1f(u_k, (float)k);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // (premultiplied)
    glUseProgram(prog_ov);
    glBindTexture(GL_TEXTURE_2D, tex_ov);
    glUniform4f(u_rect_ov, -1, -1, 1, 1);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    eglSwapBuffers(dpy, surf);
}

bool touch_at(float &x, float &y) {
    if (!finger && touch_left.load() <= 0) return false;
    if (!finger) touch_left--;
    x = finger_x;
    y = finger_y;
    return true;
}

bool take_menu() { return false; }

const char *model() {
    static const char *m = [] {
        char soc[PROP_VALUE_MAX] = "", board[PROP_VALUE_MAX] = "";
        __system_property_get("ro.soc.model", soc);
        __system_property_get("ro.board.platform", board);
        if (!strcmp(soc, "SM8250") || !strcmp(board, "kona")) return "Thor Lite";  // Snapdragon 865, Adreno 650
        if (!strcmp(soc, "SM8550") || !strcmp(board, "kalama")) return "Thor";     // Snapdragon 8 Gen 2, Adreno 740
        return "";
    }();
    return m;
}

// 4x (1600x960, the most there is) where the GPU has room for it; the Thor Lite's Adreno 650 starts at 3x
// (1200x720): starting higher, the first minutes would drop frames until the automatic resolution came down
int auto_scale_start() { return !strcmp(model(), "Thor Lite") ? 3 : 4; }  // (the panel's Options replace the runtime's menu on the Thor)
}  // namespace thor_android

// ---- ThorActivity's natives
// A new surface, or none (null): the game's thread takes it at its next frame. Waits for that (a while at most), as
// Android may destroy the old surface once this returns.
extern "C" JNIEXPORT void JNICALL Java_io_github_aynthor_1recomps_oot3d_ThorActivity_nativeBottom(JNIEnv *env, jclass, jobject surface) {
    std::unique_lock<std::mutex> lk(m);
    if (next_win) ANativeWindow_release(next_win);
    next_win = surface ? ANativeWindow_fromSurface(env, surface) : nullptr;
    win_changed = true;
    cv.wait_for(lk, std::chrono::milliseconds(500), [] { return !win_changed; });
}

extern "C" JNIEXPORT void JNICALL Java_io_github_aynthor_1recomps_oot3d_ThorActivity_nativeTouch(JNIEnv *, jclass, jint down, jfloat x, jfloat y) {
    if (thor_panel::touch(down, x, y)) {  // the strip or the open options: not the game's
        finger = false;
        return;
    }
    finger_x = x;
    finger_y = y;
    const bool was = finger;
    finger = down && y < PIC_H;  // (the 3DS's touch screen: the picture only)
    if (finger && !was) touch_left = kMinTouchFrames;
}

// the game's saves and settings go to the app's own folder (ThorActivity sets it before loading this library)
__attribute__((constructor)) static void to_app_folder() {
    if (const char *d = getenv("RECOMP_ANDROID_FILES")) {
        chdir(d);
        // what the runtime prints (its log, a fatal error's reason) goes to a file there: Android drops stdout/stderr
        freopen("stdout.txt", "w", stdout);
        freopen("stderr.txt", "w", stderr);
        setvbuf(stdout, nullptr, _IOLBF, 0);
        setvbuf(stderr, nullptr, _IONBF, 0);
    }
}

// (THOR_STATS) a file "dump" beside the saves: every thread's stack in the log, then the file is removed
namespace {
int dump_sig() { return SIGRTMAX - 3; }  // (the runtime samples with SIGRTMAX - 2; the game threads let both in)
struct Trace {
    std::atomic<int> n{-1};
    void *pc[40];
};
Trace *g_trace;
_Unwind_Reason_Code trace_one(_Unwind_Context *c, void *a) {
    Trace *t = (Trace *)a;
    int k = t->n.load(std::memory_order_relaxed);
    if (k >= 40) return _URC_END_OF_STACK;
    t->pc[k] = (void *)_Unwind_GetIP(c);
    t->n.store(k + 1, std::memory_order_relaxed);
    return _URC_NO_REASON;
}
void on_dump_sig(int) {
    Trace *t = g_trace;
    if (!t) return;
    t->n.store(0);
    _Unwind_Backtrace(trace_one, t);
    t->n.store(t->n.load() | 0x10000);  // (done)
}
void dump_threads() {
    struct sigaction sa{};
    sa.sa_handler = on_dump_sig;
    sa.sa_flags = SA_RESTART;
    sigaction(dump_sig(), &sa, nullptr);
    std::vector<int> tids;
    if (DIR *d = opendir("/proc/self/task")) {
        while (dirent *e = readdir(d))
            if (e->d_name[0] != '.') tids.push_back(atoi(e->d_name));
        closedir(d);
    }
    for (int tid : tids) {
        if (tid == gettid()) continue;
        char name[64] = "?", path[64];
        snprintf(path, sizeof path, "/proc/self/task/%d/comm", tid);
        if (FILE *f = fopen(path, "r")) {
            if (fgets(name, sizeof name, f)) name[strcspn(name, "\n")] = 0;
            fclose(f);
        }
        Trace &t = *new Trace;  // (kept: a late answer must not land in another's)
        g_trace = &t;
        t.n.store(-1);
        syscall(SYS_tgkill, getpid(), tid, dump_sig());
        for (int i = 0; i < 3000 && (t.n.load() < 0 || !(t.n.load() & 0x10000)); i++) usleep(1000);
        g_trace = nullptr;
        const int got = t.n.load();
        const int n = got < 0 ? 0 : got & 0xffff;
        fprintf(stderr, "[thor] thread %d %s:%s\n", tid, name, got < 0 ? " (no answer)" : "");
        for (int i = 0; i < n && i < 40; i++) {
            Dl_info di{};
            if (dladdr(t.pc[i], &di) && di.dli_fname) {
                const char *lib = strrchr(di.dli_fname, '/');
                fprintf(stderr, "    %s+%lx %s\n", lib ? lib + 1 : di.dli_fname, (unsigned long)((char *)t.pc[i] - (char *)di.dli_fbase),
                        di.dli_sname ? di.dli_sname : "");
            } else {
                fprintf(stderr, "    %p\n", t.pc[i]);
            }
        }
    }
    fflush(stderr);
}
}  // namespace

// THOR_STATS=1 (env.txt): every 2 s, the process's memory mappings, threads and resident memory, for finding leaks
namespace {
struct StatsWatch {
    StatsWatch() {
        if (const char *dir = getenv("RECOMP_ANDROID_FILES")) chdir(dir);  // (test captures land beside the saves)
        if (!getenv("THOR_STATS")) return;
        std::thread([] {
            for (;;) {
                int maps = 0, threads = 0;
                long rss = 0;
                if (FILE *f = fopen("/proc/self/maps", "r")) {
                    for (int c; (c = fgetc(f)) != EOF;) maps += c == '\n';
                    fclose(f);
                }
                if (FILE *f = fopen("/proc/self/status", "r")) {
                    char l[256];
                    while (fgets(l, sizeof l, f)) {
                        sscanf(l, "Threads: %d", &threads);
                        sscanf(l, "VmRSS: %ld", &rss);
                    }
                    fclose(f);
                }
                fprintf(stderr, "[thor] stats: %d maps, %d threads, %ld MB\n", maps, threads, rss / 1024);
                __android_log_print(ANDROID_LOG_INFO, "thor", "stats: %d maps, %d threads, %ld MB", maps, threads, rss / 1024);
                if (const char *dir = getenv("RECOMP_ANDROID_FILES")) {
                    const std::string f = std::string(dir) + "/dump";
                    if (access(f.c_str(), F_OK) == 0) {
                        unlink(f.c_str());
                        dump_threads();
                    }
                }
                std::this_thread::sleep_for(std::chrono::seconds(2));
            }
        }).detach();
    }
} stats_watch;
}  // namespace
