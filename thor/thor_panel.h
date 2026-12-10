// Our part of the AYN Thor's bottom display (1240x1080): the 3DS's bottom screen fills its top 1240x930, and this
// panel draws the rest: the strip below the picture (the Options tablet) and, while open, the options over the
// whole display. Drawn on the CPU in the game's own style (dark carved wood, marble tablets, gold corner brackets),
// the same on macOS and Android; nothing of the game's art is used, the look is made here.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace thor_panel {
constexpr int W = 1240, H = 1080, PIC_H = 930;  // the display, and the 3DS picture's part of it

// One line of the options: its name, its value now, and a change (dir -1 / +1). Supplied by thor_options.cpp.
struct Option {
    std::string label;
    std::function<std::string()> value;
    std::function<void(int dir)> change;
    std::string note;  // shown under the value, small ("" none)
};
void set_options(std::vector<Option> opts, std::vector<Option> hacks);  // the Options and Hacks pages

bool is_open();
// a finger on the bottom display, in its pixels (any thread). True: the panel took it, the game must not see it.
bool touch(bool down, float x, float y);
// the Thor's buttons (any thread): Select opens and closes the options; while they are open the d-pad moves between
// the rows and changes the value, A changes it too, B closes. True: the panel took the button, the game must not
// see it.
// L1 / R1 (PAD_PAGE) go between the pages.
enum Pad { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_OK, PAD_BACK, PAD_MENU, PAD_PAGE };
bool pad(Pad b);
// the bottom screen's picture as it changes (R G B A bytes, pitch in pixels): the strip takes on its lower edge's
// look (colour; wood or stone)
void look(const uint32_t *px, int w, int h, int pitch);
// once a frame on the game's thread: runs the changes asked for, redraws when needed. Returns the overlay to put
// over the picture (W x H, premultiplied, bytes R G B A) and a number that changes whenever it does.
const uint32_t *overlay(uint64_t &version);
}  // namespace thor_panel

// Our text in the game's language (thor_lang.cpp): key, the English text or "context|English".
const char *tr(const char *key);

// Text in the system's font, white-ish or any colour, with a dark outline when outline > 0 (thor_text_*.cpp/.mm):
// premultiplied pixels, bytes R G B A. rgba: the colour, R | G << 8 | B << 16 | A << 24.
bool thor_text(const std::string &s, float px, uint32_t rgba, bool bold, float outline, std::vector<uint32_t> &out, int &w,
               int &h);
