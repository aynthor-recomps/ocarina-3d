// Skipping a story scene with Start (thor_cutskip.cpp): the Hacks page's option, Ocarina of Time 3D's own scenes.
#pragma once
#include "cpu.h"

namespace thor_cutskip {
void install();     // once, before the game runs
bool in_scene();    // one of the game's scripted scenes is playing, and Start would skip it
bool skipping();    // a skip is under way (the game runs flat out, not drawn, silent)
int speed_shown();  // the game speed chosen (not the skip's)
// once a VBlank, the buttons held: what the game gets. Start while a scene plays begins the skip (and is kept from
// the game); while it lasts, only A, pressed every few frames
u32 filter(u32 buttons, u32 start, u32 a, u64 frame);
}  // namespace thor_cutskip
