#!/usr/bin/env python3
"""Makes the converter's kit: what it needs to make the game for the AYN Thor out of the player's own copy (core.py).
Nothing of the game is in it.

  make_kit.py KIT src RECOMP                   3dsrecomp's tools (extract, recompiler), its headers, the game's profile
  make_kit.py KIT zig ZIG_DIR [mac]            the compiler (zig, for the computer the converter runs on; with mac, also
                                               what it needs to make the game for macOS)
  make_kit.py KIT mac BUILD [SDL3.framework]   the runtime for macOS: 3dsrecomp's app made with GAMES (it loads the
                                               game's code as a module) in BUILD, SDL, the precompiled shaders
  make_kit.py KIT android BUILD SDL3.so        the runtime for Android, made by android/CMakeLists.txt in BUILD
                                               (ninja runtime_kit adrenotools), what links it, and the app around it
                                               (ANDROID_HOME with the NDK, JAVA_HOME)"""
import glob, os, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(HERE)
TITLE = '0004000000033600'     # Ocarina of Time 3D, Europe


def copy(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    shutil.copy(src, dst)


def src(kit, recomp):
    out = os.path.join(kit, 'src')
    for f in ('extract.py', 'ctrcrypto.py', '__init__.py'):
        if os.path.exists(os.path.join(recomp, 'tools', f)):
            copy(os.path.join(recomp, 'tools', f), os.path.join(out, 'tools', f))
    shutil.copytree(os.path.join(recomp, 'tools', 'recomp'), os.path.join(out, 'tools', 'recomp'), dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns('__pycache__'))
    open(os.path.join(out, 'tools', '__init__.py'), 'a').close()
    for h in glob.glob(os.path.join(recomp, 'runtime', '*.h')):  # (the generated code includes cpu.h, and it rt.h)
        copy(h, os.path.join(out, 'runtime', os.path.basename(h)))
    for f in os.listdir(os.path.join(recomp, 'games', TITLE)):
        copy(os.path.join(recomp, 'games', TITLE, f), os.path.join(out, 'games', TITLE, f))
    copy(os.path.join(recomp, 'LICENSE'), os.path.join(out, 'LICENSE-3dsrecomp'))


def zig(kit, d, also=''):
    """without what only other systems need (zig's own libc++ too: the NDK's comes with the Android part)"""
    keep = ('aarch64-linux-musl', 'generic-musl', 'aarch64-linux-any', 'any-linux') + (('any-darwin', 'aarch64-macos') if also == 'mac' else ())
    out = os.path.join(kit, 'zig')
    skip = {'libcxx', 'libcxxabi', 'libunwind', 'libtsan', 'docs', 'glibc', 'wasi', 'freebsd', 'netbsd', 'openbsd'}
    def ignore(path, names):
        rel = os.path.relpath(path, d).replace(os.sep, '/')
        if rel in ('lib', 'lib/libc'):
            return [n for n in names if n in skip]
        if rel == 'lib/libc/include':
            return [n for n in names if not n.startswith(keep)]
        return []
    for n in ('zig', 'zig.exe'):
        if os.path.exists(os.path.join(d, n)):
            copy(os.path.join(d, n), os.path.join(out, n))
    copy(os.path.join(d, 'LICENSE'), os.path.join(out, 'LICENSE'))
    shutil.copytree(os.path.join(d, 'lib'), os.path.join(out, 'lib'), ignore=ignore, dirs_exist_ok=True)


def android(kit, build, libsdl):
    out = os.path.join(kit, 'android')
    lib = os.path.join(out, 'lib')
    os.makedirs(lib, exist_ok=True)
    ndk = sorted(glob.glob(os.path.join(os.environ['ANDROID_HOME'], 'ndk', '*')))[-1]
    tc = glob.glob(os.path.join(ndk, 'toolchains', 'llvm', 'prebuilt', '*'))[0]
    ar, strip = os.path.join(tc, 'bin', 'llvm-ar'), os.path.join(tc, 'bin', 'llvm-strip')
    sysroot = os.path.join(tc, 'sysroot', 'usr', 'lib', 'aarch64-linux-android')
    clang_lib = glob.glob(os.path.join(tc, 'lib', 'clang', '*', 'lib', 'linux'))[0]
    # the runtime, and the static libraries it uses, as one archive (no debug information: a smaller kit)
    cache = open(os.path.join(build, 'CMakeCache.txt')).read()
    val = lambda k: [l.split('=', 1)[1] for l in cache.splitlines() if l.startswith(k + ':')][0]
    parts = [os.path.join(build, 'libruntime_kit.a'), os.path.join(val('SHADERC'), 'libshaderc_combined.a'),
             os.path.join(build, 'adrenotools', 'libadrenotools.a'),
             os.path.join(build, 'adrenotools', 'lib', 'linkernsbypass', 'liblinkernsbypass.a')]
    with tempfile.TemporaryDirectory() as t:
        mri = 'create %s\n' % os.path.join(t, 'libruntime.a') + ''.join('addlib %s\n' % p for p in parts) + 'save\nend\n'
        subprocess.run([ar, '-M'], input=mri, text=True, check=True)
        subprocess.run([strip, '--strip-debug', '-o', os.path.join(out, 'libruntime.a'), os.path.join(t, 'libruntime.a')], check=True)
    # what the NDK links into every library: start and end, its C++ library, the compiler's helpers, the system's
    for f in ('crtbegin_so.o', 'crtend_so.o', 'libc.so', 'libm.so', 'libdl.so', 'liblog.so', 'libandroid.so', 'libEGL.so',
              'libGLESv3.so'):
        copy(os.path.join(sysroot, '33', f), os.path.join(lib, f))
    for f in ('libc++_static.a', 'libc++abi.a'):
        copy(os.path.join(sysroot, f), os.path.join(lib, f))
    copy(os.path.join(clang_lib, 'libclang_rt.builtins-aarch64-android.a'), os.path.join(lib, 'libclang_rt.builtins.a'))
    copy(os.path.join(clang_lib, 'aarch64', 'libunwind.a'), os.path.join(lib, 'libunwind.a'))
    copy(libsdl, os.path.join(lib, 'libSDL3.so'))
    # the app without the game: SDL, libadrenotools' hooks and Turnip (from BUILD/extra-libs), its Java side
    sdl_src = val('SDL_SOURCE') if 'SDL_SOURCE:' in cache else os.environ['SDL_SOURCE']
    subprocess.run([os.path.join(PORT, 'android', 'build-apk.sh'), sdl_src, libsdl, '-', os.path.join(out, 'base.apk')],
                   check=True, env=dict(os.environ, EXTRA_LIBS=os.path.join(build, 'extra-libs')))


def mac(kit, build, framework=None):
    """the app around the game (Contents/ of an .app): the runtime as 3dsrecomp's multi-game app (its executable
    recomp, which loads Frameworks/<title id>.dylib), SDL, the shaders compiled ahead of time"""
    c = os.path.join(kit, 'mac', 'app')
    shutil.rmtree(c, ignore_errors=True)
    copy(os.path.join(build, 'recomp'), os.path.join(c, 'MacOS', 'recomp'))
    os.makedirs(os.path.join(c, 'Frameworks'), exist_ok=True)
    os.makedirs(os.path.join(c, 'Resources'), exist_ok=True)
    if framework:
        shutil.copytree(framework, os.path.join(c, 'Frameworks', 'SDL3.framework'), symlinks=True)
    libs = sorted(glob.glob(os.path.join(build, 'shaders*.metallib')))
    if libs:
        copy(libs[0], os.path.join(c, 'Resources', 'shaders.metallib'))
    for f in ('LICENSE', 'THIRD_PARTY.md'):
        copy(os.path.join(PORT, f), os.path.join(c, 'Resources', f))


if __name__ == '__main__':
    kit, what = os.path.abspath(sys.argv[1]), sys.argv[2]
    {'src': src, 'zig': zig, 'android': android, 'mac': mac}[what](kit, *sys.argv[3:])
