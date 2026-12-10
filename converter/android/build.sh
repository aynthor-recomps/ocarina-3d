#!/bin/bash
# The converter for Android.   converter/android/build.sh KIT PYTHON_PREFIX ZIG_DIR OUT.apk
# KIT: made by make_kit.py (src and android). PYTHON_PREFIX: prefix/ of python.org's Python for Android. ZIG_DIR: zig for aarch64 Linux.
set -e
kit="$(cd "$1" && pwd)"; py="$(cd "$2" && pwd)"; zig="$(cd "$3" && pwd)"; apk="$4"
cd "$(dirname "$0")/../.."
ndk="$(ls -d "$ANDROID_HOME"/ndk/* | sort -V | tail -1)"; bt="$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)"; jar="$(ls "$ANDROID_HOME"/platforms/android-3*/android.jar | sort -V | tail -1)"
ver="$(basename "$(ls -d "$py"/include/python3.*)")"
out="$(mktemp -d)"; lib=$out/apk/lib/arm64-v8a; k=$out/kit; mkdir -p $lib $k/zig/lib/libc/include $k/python/lib $out/classes $out/apk/assets
cp -R "$kit/src" "$kit/android" $k/
mkdir $k/converter && cp converter/app.py converter/core.py converter/apk.py $k/converter/
# the C headers the game's code needs (Android's own C library is in the kit's Android part)
cp -R "$zig/lib/include" $k/zig/lib/
for d in aarch64-linux-musl generic-musl aarch64-linux-any any-linux-any; do cp -R "$zig/lib/libc/include/$d" $k/zig/lib/libc/include/; done
cp -R "$py/lib/$ver" $k/python/lib/
(cd $k/python/lib/$ver && rm -rf test idlelib tkinter ensurepip turtledemo pydoc_data unittest asyncio sqlite3 curses dbm xmlrpc config-* && find . -name __pycache__ -prune -exec rm -rf {} +
 rm -f lib-dynload/_ssl* lib-dynload/_hashlib* lib-dynload/_sqlite3* lib-dynload/_test* lib-dynload/_ctypes_test* lib-dynload/xx*)
(cd $k && zip -qr9 $out/apk/assets/kit.zip .)
cp "$py/lib/lib$ver.so" $lib/
cp "$py/lib/libcrypto_python.so" $lib/      # (AES, for reading the game: tools/ctrcrypto.py)
cp "$zig/zig" $lib/libzig.so
"$ndk"/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android28-clang -O2 -I "$py/include/$ver" converter/android/py.c -o $lib/libpy.so -L "$py/lib" -l$ver
"$JAVA_HOME/bin/javac" -nowarn --release 11 -cp "$jar" -d $out/classes $(find converter/android/src -name '*.java')
PATH="$JAVA_HOME/bin:$PATH" "$bt/d8" --release --min-api 28 --lib "$jar" --output $out/apk $(find $out/classes -name '*.class')
"$bt/aapt2" compile --dir converter/android/res -o $out/res.zip
"$bt/aapt2" link -0 zip -I "$jar" --manifest converter/android/AndroidManifest.xml -o $out/raw.apk $out/res.zip
(cd $out/apk && zip -qr -n .zip ../raw.apk classes.dex assets lib)
python3 -c "import sys; sys.path.insert(0, 'converter'); sys.dont_write_bytecode = True; import os, apk; apk.make(sys.argv[1], {}, sys.argv[2], apk.load_key(os.path.expanduser('~/.android/aynthor-recomps.json')))" $out/raw.apk "$apk"
rm -r "$out"
echo "Done: $apk"
