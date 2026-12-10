// runtime/text.h on Android: the text drawn by ThorActivity.textImage (Android's Paint, the system font) and
// uploaded as an SDL texture, premultiplied.
#include "text_android.h"

#include <jni.h>

#include <cmath>
#include <mutex>

namespace {
std::mutex mx;
jclass activity;  // ThorActivity (found while the library loads: other threads cannot find the app's classes)
jmethodID image_m, width_m;

JNIEnv *env() { return (JNIEnv *)SDL_GetAndroidJNIEnv(); }

// textImage's answer to premultiplied R G B A bytes
bool image(const std::string &s, float px, SDL_Color c, bool bold, float outline, int pad, std::vector<uint32_t> &out, int &w, int &h) {
    JNIEnv *e = env();
    if (!e || !activity) return false;
    jstring js = e->NewStringUTF(s.c_str());
    const jint argb = (jint)((uint32_t)c.a << 24 | (uint32_t)c.r << 16 | (uint32_t)c.g << 8 | c.b);
    auto arr = (jintArray)e->CallStaticObjectMethod(activity, image_m, js, (jfloat)px, argb, (jboolean)bold, (jfloat)outline, (jint)pad);
    e->DeleteLocalRef(js);
    if (e->ExceptionCheck()) {
        e->ExceptionClear();
        return false;
    }
    if (!arr) return false;
    const jsize n = e->GetArrayLength(arr);
    std::vector<jint> v(n);
    e->GetIntArrayRegion(arr, 0, n, v.data());
    e->DeleteLocalRef(arr);
    if (n < 2) return false;
    w = v[0];
    h = v[1];
    if ((jsize)(2 + (size_t)w * h) > n) return false;
    out.resize((size_t)w * h);
    for (size_t i = 0; i < out.size(); i++) {
        const uint32_t p = (uint32_t)v[2 + i], a = p >> 24;
        const uint32_t r = ((p >> 16) & 255) * a / 255, g = ((p >> 8) & 255) * a / 255, b = (p & 255) * a / 255;
        out[i] = a << 24 | b << 16 | g << 8 | r;
    }
    return true;
}

text::Texture upload(SDL_Renderer *r, const std::vector<uint32_t> &img, int w, int h) {
    text::Texture t{SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h), w, h};
    SDL_UpdateTexture(t.tex, nullptr, img.data(), w * 4);
    SDL_SetTextureBlendMode(t.tex, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    return t;
}
}  // namespace

extern "C" JNIEXPORT jint JNI_OnLoad(JavaVM *vm, void *) {
    JNIEnv *e;
    if (vm->GetEnv((void **)&e, JNI_VERSION_1_6) != JNI_OK) return JNI_VERSION_1_6;
    if (jclass c = e->FindClass("io/github/aynthor_recomps/oot3d/ThorActivity")) {
        activity = (jclass)e->NewGlobalRef(c);
        image_m = e->GetStaticMethodID(activity, "textImage", "(Ljava/lang/String;FIZFI)[I");
        width_m = e->GetStaticMethodID(activity, "textWidth", "(Ljava/lang/String;FZ)F");
    }
    if (e->ExceptionCheck()) e->ExceptionClear();
    return JNI_VERSION_1_6;
}

namespace text {
bool render_pixels(const std::string &s, float px, SDL_Color c, bool bold, std::vector<uint32_t> &out, int &w, int &h) {
    std::lock_guard<std::mutex> lk(mx);
    return image(s, px, c, bold, 0, 0, out, w, h);
}

float width(const std::string &s, float px, bool bold) {
    std::lock_guard<std::mutex> lk(mx);
    JNIEnv *e = env();
    if (!e || !activity) return 2;
    jstring js = e->NewStringUTF(s.c_str());
    const float w = e->CallStaticFloatMethod(activity, width_m, js, (jfloat)px, (jboolean)bold);
    e->DeleteLocalRef(js);
    if (e->ExceptionCheck()) {
        e->ExceptionClear();
        return 2;
    }
    return w;
}

Texture render(SDL_Renderer *r, const std::string &s, float px, SDL_Color c, bool bold) {
    std::vector<uint32_t> img;
    int w = 1, h = 1;
    {
        std::lock_guard<std::mutex> lk(mx);
        if (!image(s, px, c, bold, 0, 0, img, w, h)) img.assign(1, 0), w = h = 1;
    }
    return upload(r, img, w, h);
}

Texture render_outlined(SDL_Renderer *r, const std::string &s, float px, int pad) {
    std::vector<uint32_t> img;
    int w = 1, h = 1;
    {
        std::lock_guard<std::mutex> lk(mx);
        if (!image(s, px, SDL_Color{255, 255, 255, 255}, true, px * 0.11f, pad, img, w, h)) img.assign(1, 0), w = h = 1;
    }
    return upload(r, img, w, h);
}
}  // namespace text

// thor_text (the Thor panel's text, thor_panel.h) through the same Android drawing
#include "thor_panel.h"
bool thor_text(const std::string &s, float px, uint32_t rgba, bool bold, float outline, std::vector<uint32_t> &out, int &w, int &h) {
    std::lock_guard<std::mutex> lk(mx);
    const SDL_Color c{(Uint8)(rgba & 255), (Uint8)((rgba >> 8) & 255), (Uint8)((rgba >> 16) & 255), (Uint8)(rgba >> 24)};
    return image(s, px, c, bold, outline, (int)std::ceil(outline) + 1, out, w, h);
}

