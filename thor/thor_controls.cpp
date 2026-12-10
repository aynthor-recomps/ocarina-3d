// The Thor's buttons the 3DS does not have, given to the game's touch screen: in Ocarina of Time 3D the item slots I
// and II, VIEW (first person) and the Ocarina sit on the bottom screen, where a thumb on the controls cannot reach.
// L2 and R2 hold I and II, L3 looks through VIEW, R3 plays the Ocarina.
#include "thor_panel.h"

namespace {
struct Spot {
    unsigned bit;
    int x, y;  // on the 3DS's bottom screen (320x240)
};
constexpr Spot kSpots[] = {{1, 294, 27}, {2, 294, 212}, {4, 27, 27}, {8, 27, 212}};
constexpr int kMinFrames = 8;  // (the game reads the touch screen at 30 fps or less: a shorter touch can be missed)
}  // namespace

// held: L2 1, R2 2, L3 4, R3 8. Once a frame; true: touch the screen at x, y this frame
bool thor_pad_touch(unsigned held, int &x, int &y) {
    static int cur = -1, age = 0;
    if (cur >= 0 && !(held & kSpots[cur].bit) && age >= kMinFrames) cur = -1;  // (a quick press lasts kMinFrames)
    if (cur < 0)
        for (int i = 0; i < 4; i++)
            if (held & kSpots[i].bit) {
                cur = i, age = 0;
                break;
            }
    if (cur < 0) return false;
    age++;
    x = kSpots[cur].x, y = kSpots[cur].y;
    return true;
}
