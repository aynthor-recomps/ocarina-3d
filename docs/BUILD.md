# Building it yourself

Players only need the converter ([README](../README.md)). This is for building the converter's kit, and the game
directly, from source. Nothing here downloads or contains the game: it is made from your own copy.

## What you need

- [3dsrecomp](https://github.com/nathsou/3dsrecomp) at commit `1649de2`, with [patches/3dsrecomp-thor.patch](../patches/3dsrecomp-thor.patch) applied (`git apply`)
- Android SDK with NDK 27, JDK 17, CMake, Ninja, Python 3.10+
- SDL 3.4 built for Android (arm64-v8a), [shaderc](https://github.com/google/shaderc) built for Android, the [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers)
- [libadrenotools](https://github.com/bylaws/libadrenotools) (source) and Turnip: [Mesa](https://mesa3d.org) 26.2 built for Android with meson:
  ```
  -Dplatforms=android -Dplatform-sdk-version=30 -Dandroid-stub=true -Dandroid-libbacktrace=disabled
  -Dgallium-drivers= -Dvulkan-drivers=freedreno -Dfreedreno-kmds=kgsl -Dllvm=disabled -Dopengl=false
  -Dgles1=disabled -Dgles2=disabled -Degl=disabled -Dglx=disabled -Dzstd=disabled -Dexpat=disabled
  -Dbuildtype=release -Dcpp_args=-Wno-c++11-narrowing
  ```

## The game for Android, directly

```sh
# in 3dsrecomp: the game's files from your copy, and its code as C
python3 tools/extract.py GAME.3ds data/oot3d --no-unpack     # (--boot9 boot9.bin for an encrypted copy)
sh tools/regen.sh data/oot3d oot3d

cmake -S android -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_HOME/ndk/<version>/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-33 \
  -DRECOMP=<3dsrecomp> -DSHADERC=<shaderc> -DVULKAN_HEADERS=<include> -DSDL3_DIR=<sdl>/lib/cmake/SDL3 \
  -DADRENOTOOLS=<libadrenotools> -DTURNIP=<mesa build>/src/freedreno/vulkan/libvulkan_freedreno.so
ninja -C build main
android/build-apk.sh <SDL source> <sdl>/lib/libSDL3.so build/libmain.so oot3d.apk
```

That app reads the game from `Android/data/io.github.aynthor_recomps.oot3d/files/game` (copy `data/oot3d` there).

## The converter's kit

```sh
ninja -C build runtime_kit adrenotools
python3 converter/make_kit.py kit src <3dsrecomp>
python3 converter/make_kit.py kit zig <zig 0.17 folder>
SDL_SOURCE=<SDL source> python3 converter/make_kit.py kit android build <sdl>/lib/libSDL3.so
OOT_KIT=kit python3 converter/core.py GAME.3ds android out.apk  # or mac; or converter/app.py, with a window
```

`kit/android` and `kit/src` are the same for every computer; the release workflow
([converter.yml](../.github/workflows/converter.yml)) takes them from the `kit` release and adds zig and Python for
macOS and Windows. The `.apk` is signed with a key the converter makes once on the player's computer, so a game
converted again installs over the old one and keeps its saves.

For macOS, the workflow also builds the game's runtime (3dsrecomp with [the patch](../patches/3dsrecomp-thor.patch),
`-DGAMES=...`) and `make_kit.py kit mac <build> <SDL3.framework>` puts it in the kit; the converter then compiles the
game's code into a module and installs `Ocarina of Time 3D.app`.

The Android converter: `converter/android/build.sh kit <Python for Android prefix> <zig for aarch64 Linux> out.apk`.
