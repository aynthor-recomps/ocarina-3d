<div align="center">

# The Legend of Zelda: Ocarina of Time 3D for the AYN Thor

**Native on the AYN Thor, with both screens. No emulator.**

**English** · [Português](README.pt-BR.md)

<img src="docs/images/hero.jpg" alt="The game on the Thor: Link's house in 16:9 on top, the map and items on the bottom screen" width="70%">

</div>

## Contents

- [Download](#download)
- [What's better than an emulator](#whats-better-than-an-emulator)
- [AYN Thor models](#ayn-thor-models)
- [How to install](#how-to-install)
- [Controls](#controls)
- [Credits and license](#credits-and-license)

## Download

| Where | Converter | It makes |
|:--|:--|:--|
| **AYN Thor** (Android) | [Ocarina3D-Converter-Android.apk](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-Android.apk) | The game, installed on the Thor itself |
| **Mac** (Apple silicon, macOS 13+) | [Ocarina3D-Converter-macOS.zip](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-macOS.zip) | The game **to play on the Mac**, or the `.apk` for the Thor |
| **Windows** 10 or 11 (64-bit) | [Ocarina3D-Converter-Windows.zip](https://github.com/aynthor-recomps/ocarina-3d/releases/latest/download/Ocarina3D-Converter-Windows.zip) | The `.apk` for the Thor (playing on Windows: coming next) |

You need your own copy of the game, **European version** (`.3ds`, `.cci`, `.cxi` or `.cia`). The converter makes the game from it, on your own device. **No game files are included.**

## What's better than an emulator

- 🎮 **Native code**: the 3DS game translated to ARM ([3dsrecomp](https://github.com/nathsou/3dsrecomp)).
- 🖥️ **16:9 on the top screen**: the camera sees more of the world instead of stretching; drawn at up to 4× the 3DS's resolution, with sharp edges.
- 📱 **The bottom screen at the Thor's own resolution**, sharpened, with an **Options** panel built into the game's look.
- 🔘 **The Thor's buttons for the touch screen**: items I and II, first-person view and the Ocarina, no touching needed.
- 🚀 **Turnip** (open Adreno driver) built in, used when the system's driver lacks something the game needs.
- ⚙️ **Options**: graphics quality, smooth edges, top screen 16:9 or original, sharpness, camera on the right stick, volume, FPS.
- ⏩ **Hacks**: game speed 1×, 1.5×, 2×, 2.5× or 3× (the Thor keeps up at 3×), and **START skips a story scene** (it runs to its end in a few seconds, unseen and silent, so nothing it gives or sets is lost). In the game's language (English, French, German, Italian, Spanish, Portuguese).

## AYN Thor models

| Model | Chip | RAM | Status |
|:--|:--|:--|:--|
| **Thor Max** / **Pro** / **Thor** | Snapdragon 8 Gen 2 | 16 / 12 / 8 GB | 🟢 Tested on a Thor Pro: 30 fps (the game's own rate) at 4×, GPU under 20% busy |
| **Thor Lite** | Snapdragon 865 | 8 GB | 🟡 Starts at 3× resolution instead of 4×; not tested on one yet |

The game picks its resolution by itself (**Graphics quality: Automatic**) and lowers it if a scene gets slow.

## How to install

**On the Thor:** install the Android converter, open it, choose your copy of the game and tap **Convert and install** (some minutes; it needs about 2 GB free while it works).

**On a computer:**

1. Open the converter and choose what to make: **Install on this Mac** or **Make an .apk**.
2. Choose your copy of the game and click **Convert** (a few minutes).
3. On the Mac the game is now in Applications. The `.apk` (about 500 MB, the game is inside it): copy it to the Thor and open it there to install it.

An encrypted copy also needs `boot9.bin` from your own 3DS, next to the game file (or in Azahar's or Citra's `sysdata` folder).

## Controls

| Thor | In the game |
|:--|:--|
| L2 / R2 | Items **I** and **II** |
| L3 | First-person view (**VIEW**) |
| R3 | The **Ocarina** |
| Select | **Options** (D-pad to move, A to change, B to close, L1/R1 for **Hacks**) |
| Start, during a story scene | Skips it (can be turned off in Hacks) |
| Right stick | Camera (can be turned off in Options) |

## Credits and license

Made with [3dsrecomp](https://github.com/nathsou/3dsrecomp) by [nathsou](https://github.com/nathsou), which recompiles the game; this port adds the Thor's side ([patches/](patches), [thor/](thor), [android/](android), [converter/](converter)). Also [Mesa](https://mesa3d.org) (Turnip), [libadrenotools](https://github.com/bylaws/libadrenotools), [SDL](https://libsdl.org) and everyone in [THIRD_PARTY.md](THIRD_PARTY.md).

License: [EUPL-1.2](LICENSE). Build it yourself: [docs/BUILD.md](docs/BUILD.md).

The Legend of Zelda belongs to Nintendo. Part of [AYN Thor Dual-Screen Games](https://github.com/aynthor-recomps/aynthor-dualscreen-recomps). Not affiliated with Nintendo or with AYN.
