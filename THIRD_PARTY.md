# Third-party code

| Component | Use | License |
|:--|:--|:--|
| [3dsrecomp](https://github.com/nathsou/3dsrecomp) by nathsou | The recompiler and the runtime this port patches ([patches/](patches)) | EUPL-1.2 |
| [Mesa](https://mesa3d.org) (Turnip) | Vulkan driver for Adreno, in the app | MIT |
| [libadrenotools](https://github.com/bylaws/libadrenotools) by bylaws | Loading Turnip in the app | BSD-2-Clause |
| [SDL](https://libsdl.org) | Window, sound and controls | zlib |
| [shaderc](https://github.com/google/shaderc) (with glslang and SPIRV-Tools) | Shaders for Vulkan | Apache-2.0 |
| [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers) | Vulkan's declarations | Apache-2.0 / MIT |

## In the converter's downloads

| What | License |
|:--|:--|
| [zig](https://ziglang.org) (the compiler, with LLVM and clang) | MIT; LLVM: Apache-2.0 with exceptions |
| [Python](https://www.python.org) and [PyInstaller](https://pyinstaller.org) | PSF; GPL with an exception for the apps it makes |
| Android NDK's link-time files and C++ library | Apache-2.0 with LLVM exceptions |

Skipping story scenes reads the game's cutscene state at the offsets documented by the
[Ocarina of Time 3D Randomizer](https://github.com/gamestabled/OoT3D_Randomizer) (used as a reference: none of its
code is here).

This repository contains none of the game's files: its code is recompiled, and its data read, from the player's own
copy, on the player's own computer.
