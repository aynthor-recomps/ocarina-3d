// Text on Android (text_android.cpp): runtime/text.h's functions, drawn by Android's own fonts through
// ThorActivity.textImage, plus the pixels alone for drawing that does not go through SDL (the Thor's strip).
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

#include "text.h"

namespace text {
// the text's pixels, premultiplied, bytes R G B A; false: no text could be drawn
bool render_pixels(const std::string &s, float px, SDL_Color c, bool bold, std::vector<uint32_t> &out, int &w, int &h);
}  // namespace text
