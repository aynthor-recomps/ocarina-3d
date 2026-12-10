#!/bin/bash
# The Android app: android/build-apk.sh SDL_SOURCE LIBSDL3.so LIBMAIN.so OUT.apk
# (LIBMAIN.so "-": the app without it, the converter's base, unsigned; EXTRA_LIBS: where the extra .so are)
# (SDL_SOURCE: SDL3's source folder, for its Java side; the libraries built for arm64-v8a; and every .so in
# extra-libs/ beside LIBMAIN.so: libadrenotools' hooks and Turnip). Signed with the debug key
# unless APK_KEYSTORE / APK_KEY_PASS name another.
set -e
cd "$(dirname "$0")"
[ -d "$ANDROID_HOME" ] && [ -x "$JAVA_HOME/bin/javac" ] || { echo "Set ANDROID_HOME and JAVA_HOME first"; exit 1; }
sdl="$1"; libsdl="$2"; libmain="$3"; apk="$4"
bt="$(ls -d "$ANDROID_HOME"/build-tools/* | sort -V | tail -1)"; jar="$(ls "$ANDROID_HOME"/platforms/android-3*/android.jar | sort -V | tail -1)"
strip="$(ls -d "$ANDROID_HOME"/ndk/*/toolchains/llvm/prebuilt/*/bin/llvm-strip | tail -1)"
out="$(mktemp -d)"; mkdir -p $out/classes $out/dex $out/lib/arm64-v8a
"$JAVA_HOME/bin/javac" -nowarn --release 11 -cp "$jar" -d $out/classes $(find java "$sdl/android-project/app/src/main/java" -name '*.java')
PATH="$JAVA_HOME/bin:$PATH" "$bt/d8" --release --min-api 33 --lib "$jar" --output $out/dex $(find $out/classes -name '*.class')
"$bt/aapt2" compile --dir res -o $out/res.zip
"$bt/aapt2" link --debug-mode -I "$jar" --manifest AndroidManifest.xml -o $out/raw.apk $out/res.zip
[ "$libmain" != - ] && "$strip" -o $out/lib/arm64-v8a/libmain.so "$libmain"
cp "$libsdl" $out/lib/arm64-v8a/libSDL3.so
for f in "${EXTRA_LIBS:-$(dirname "$libmain")/extra-libs}"/*.so; do [ -f "$f" ] && "$strip" -o $out/lib/arm64-v8a/$(basename "$f") "$f"; done
(cd $out/dex && zip -q ../raw.apk classes.dex)
(cd $out && zip -q raw.apk lib/arm64-v8a/*.so)   # (installed to the app's library folder: libadrenotools loads from there)
if [ "$libmain" = - ]; then cp $out/raw.apk "$apk"; rm -r "$out"; ls -la "$apk"; exit 0; fi
"$bt/zipalign" -f -p 4 $out/raw.apk $out/aligned.apk
"$bt/apksigner" sign --ks "${APK_KEYSTORE:-$HOME/.android/debug.keystore}" --ks-pass "pass:${APK_KEY_PASS:-android}" --out "$apk" $out/aligned.apk
rm -r "$out"
ls -la "$apk"
