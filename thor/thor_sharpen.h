// Sharpening of the 3DS's bottom picture on the Thor's bottom display: contrast-adaptive sharpening (after AMD's
// FidelityFX CAS): each pixel is pushed away from its four neighbours' mean, less where the area already has strong
// contrast, so edges and the game's small 2D art get crisper without halos or noise. The Android build does it on
// the GPU as it scales the picture to the display (thor_android.cpp, the same formula); macOS on the CPU, here.
#pragma once
#include <cstdint>
#include <vector>

// the setting (Settings::thor_sharp 0-3) as CAS's sharpness: < 0 off, else 0..1
float thor_sharpness();
// px (R G B A bytes, pitch in pixels) sharpened into out (w x h); returns px itself when sharpening is off
const uint32_t *thor_sharpen_cpu(const uint32_t *px, int w, int h, int pitch, std::vector<uint32_t> &out);
