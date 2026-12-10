// Which Vulkan driver the game uses (vk_trampolines.cpp passes every Vulkan call to it). The runtime needs Vulkan 1.3
// with push descriptors; the Thor's Snapdragon 8 Gen 2 has them in its own driver, the Thor Lite's Adreno 650 may not
// (it depends on its firmware). So, once, before the first Vulkan call:
//   1. the system's driver, if it has what the runtime needs;
//   2. otherwise Turnip (Mesa's Vulkan driver for Adreno GPUs, built from source and shipped in the APK as
//      libvulkan_freedreno.so), loaded in place of the system's by libadrenotools;
//   3. otherwise the system's driver anyway (the runtime then draws on the CPU, as it always did without Vulkan).
// THOR_VK=system or THOR_VK=turnip (environment) skips the choice.
#include <android/log.h>
#include <dlfcn.h>
#include <unistd.h>
#include <vulkan/vulkan.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "adrenotools/driver.h"

namespace {
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "thor", __VA_ARGS__)

PFN_vkGetInstanceProcAddr gipa;
VkInstance instance;  // the last made (instance-level functions are found through it)
std::once_flag chosen;

// has a device what the runtime needs (vulkan.cpp's init_device)? name: the device's, for the log
bool suitable(PFN_vkGetInstanceProcAddr g, std::string &name) {
    if (!g) return false;
    auto create = (PFN_vkCreateInstance)g(nullptr, "vkCreateInstance");
    if (!create) return false;
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &app;
    VkInstance in = VK_NULL_HANDLE;
    if (create(&ci, nullptr, &in) != VK_SUCCESS) return false;
    auto get = [&](const char *n) { return g(in, n); };
    auto enumerate = (PFN_vkEnumeratePhysicalDevices)get("vkEnumeratePhysicalDevices");
    auto props = (PFN_vkGetPhysicalDeviceProperties)get("vkGetPhysicalDeviceProperties");
    auto exts = (PFN_vkEnumerateDeviceExtensionProperties)get("vkEnumerateDeviceExtensionProperties");
    auto feats = (PFN_vkGetPhysicalDeviceFeatures2)get("vkGetPhysicalDeviceFeatures2");
    auto destroy = (PFN_vkDestroyInstance)get("vkDestroyInstance");
    bool ok = false;
    uint32_t n = 0;
    if (enumerate && props && exts && feats && enumerate(in, &n, nullptr) == VK_SUCCESS && n) {
        std::vector<VkPhysicalDevice> pd(n);
        enumerate(in, &n, pd.data());
        for (VkPhysicalDevice d : pd) {
            VkPhysicalDeviceProperties p;
            props(d, &p);
            name = p.deviceName;
            if (p.apiVersion < VK_API_VERSION_1_3) continue;
            uint32_t ne = 0;
            exts(d, nullptr, &ne, nullptr);
            std::vector<VkExtensionProperties> e(ne);
            exts(d, nullptr, &ne, e.data());
            bool push = false;
            for (auto &x : e) push = push || !strcmp(x.extensionName, VK_KHR_PUSH_DESCRIPTOR_EXTENSION_NAME);
            VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
            VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &f13};
            VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &f12};
            feats(d, &f2);
            if (push && f13.dynamicRendering && f13.synchronization2 && f12.timelineSemaphore &&
                f12.storageBuffer8BitAccess && f2.features.depthClamp && f2.features.shaderClipDistance) {
                ok = true;
                break;
            }
        }
    }
    if (destroy) destroy(in, nullptr);
    return ok;
}

PFN_vkGetInstanceProcAddr gipa_of(void *lib) {
    return lib ? (PFN_vkGetInstanceProcAddr)dlsym(lib, "vkGetInstanceProcAddr") : nullptr;
}

void *open_turnip() {
    const char *dir = getenv("THOR_LIB_DIR");  // (the app's nativeLibraryDir, from ThorActivity)
    if (!dir) return nullptr;
    std::string d = std::string(dir) + "/";
    if (access((d + "libvulkan_freedreno.so").c_str(), R_OK)) return nullptr;
    return adrenotools_open_libvulkan(RTLD_NOW | RTLD_LOCAL, ADRENOTOOLS_DRIVER_CUSTOM, nullptr, d.c_str(), d.c_str(),
                                      "libvulkan_freedreno.so", nullptr, nullptr);
}

void choose() {
    const char *want = getenv("THOR_VK");
    const bool only_system = want && !strcmp(want, "system"), only_turnip = want && !strcmp(want, "turnip");
    std::string name;
    PFN_vkGetInstanceProcAddr sys = gipa_of(dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL));
    if (!only_turnip && (only_system || suitable(sys, name))) {
        gipa = sys;
        printf("[thor] Vulkan: the system's driver (%s)\n", name.c_str());
        LOGI("Vulkan: the system's driver (%s)", name.c_str());
        return;
    }
    const std::string sys_name = name;
    PFN_vkGetInstanceProcAddr tu = gipa_of(open_turnip());
    if (tu && (only_turnip || suitable(tu, name))) {
        gipa = tu;
        printf("[thor] Vulkan: Turnip (%s); the system's driver (%s) lacks what the game needs\n", name.c_str(),
               sys_name.c_str());
        LOGI("Vulkan: Turnip (%s)", name.c_str());
        return;
    }
    gipa = sys;
    printf("[thor] Vulkan: no driver with what the game needs (system: %s, Turnip: %s)\n",
           sys_name.empty() ? "none" : sys_name.c_str(), tu ? "no device" : "not loaded");
    LOGI("Vulkan: no suitable driver");
}
}  // namespace

void *thor_vk_proc(const char *name) {
    std::call_once(chosen, choose);
    return gipa ? (void *)gipa(instance, name) : nullptr;
}

// the two the generated trampolines leave out
#pragma GCC visibility push(default)
extern "C" {
PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance in, const char *name) {
    std::call_once(chosen, choose);
    return gipa ? gipa(in, name) : nullptr;
}
VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo *ci, const VkAllocationCallbacks *a, VkInstance *out) {
    auto p = (PFN_vkCreateInstance)thor_vk_proc("vkCreateInstance");
    if (!p) return VK_ERROR_INITIALIZATION_FAILED;
    const VkResult r = p(ci, a, out);
    if (r == VK_SUCCESS) instance = *out;
    return r;
}
}
#pragma GCC visibility pop
