// The AYN Thor's bottom display on Android (thor_android.cpp): the 3DS's bottom screen, scaled to 1240x930 with
// our strip of buttons in the 150 pixels below it, drawn into the surface of ThorActivity's Presentation.
#pragma once
#include <cstdint>

namespace thor_android {
// the bottom screen's newest picture (w x h at the internal scale, pitch in pixels, bytes R G B A): kept until shown
void bottom_image(const uint32_t *px, int w, int h, int pitch);
// draws the newest picture, if any came since the last call, and the strip (the frontend, once a frame)
void bottom_present();
// a finger on the bottom display now: where, in its 1240x1080 pixels (only the picture's part is the 3DS's)
bool touch_at(float &x, float &y);
// the Thor this is, by its chip: "Thor Lite" (Snapdragon 865), "Thor" (Snapdragon 8 Gen 2), or "" (another
// device); and the internal scale the automatic resolution starts at there (it goes up later when the GPU has room)
const char *model();
int auto_scale_start();
// the strip's Menu button was tapped since the last call
bool take_menu();
}  // namespace thor_android
