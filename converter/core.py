"""Turns the player's own copy of The Legend of Zelda: Ocarina of Time 3D into an Android app (.apk) for the AYN Thor,
or into the game installed on this computer (macOS).

Everything is made on the player's own computer, from their own copy: its code is translated to C (3dsrecomp's
recompiler) and compiled (zig), then put with the kit's runtime into the app, with the game's files. The kit (made by
converter/make_kit.py) has none of the game. An encrypted copy is read with keys from the player's own console
(boot9.bin, aes_keys.txt), looked for next to the copy and in Azahar's or Citra's folder; none come with this."""
import glob, json, os, plistlib, re, shutil, struct, subprocess, sys, time, zlib
from concurrent.futures import ThreadPoolExecutor, as_completed
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import apk

FROZEN = getattr(sys, 'frozen', False)
WIN, MAC = os.name == 'nt', sys.platform == 'darwin'
BIN = os.path.dirname(os.path.abspath(sys.executable))
KIT = os.environ.get('OOT_KIT') or os.path.join(*([BIN, '..', 'Resources'] if FROZEN and MAC else [BIN] if FROZEN else [os.path.dirname(HERE)]), 'kit')
KIT = os.path.abspath(KIT)
# the packed app is its own Python (app.py --run); on Windows, a copy of it that can print
PY = [os.path.join(BIN, 'tool.exe') if WIN else sys.executable, '--run'] if FROZEN else [sys.executable]
QUIET = {'creationflags': 0x08000000} if WIN else {}
TITLES = {'0004000000033600': 'Europe'}        # the versions this port is made for (games/<title id>/profile.txt)
OTHER = {'0004000000033500': 'USA', '0004000000033400': 'Japan', '000400000008F800': 'Korea', '000400000008F900': 'China / Taiwan'}
NAME = 'The Legend of Zelda: Ocarina of Time 3D'
MAC_TARGET = 'aarch64-macos.13.0'
HERE_TARGET = 'win' if WIN else 'mac'          # the game made to be played on this computer
GAME_FLAGS = '-O2 -w -ffp-contract=off -fno-strict-aliasing -std=gnu11'.split()


class Problem(Exception):
    """something to tell the player"""


def kit(*p):
    return os.path.join(KIT, *p)
SRC = kit('src')


def home(*p):
    """where the converter keeps its work: the same folder every time, so that a second conversion is quick"""
    d = os.environ.get('OOT_WORK')
    if not d:
        base = os.environ.get('LOCALAPPDATA') if WIN else os.path.expanduser('~/Library/Application Support' if MAC else '~/.cache')
        d = os.path.join(base, 'aynthor-recomps', 'ocarina-3d')
    os.makedirs(d, exist_ok=True)
    return os.path.join(d, *p)


def _env():
    return dict(os.environ, PYTHONUTF8='1', PYTHONDONTWRITEBYTECODE='1', ZIG_GLOBAL_CACHE_DIR=home('zig'),
                ZIG_LOCAL_CACHE_DIR=home('zig'))


def _call(cmd, cwd=SRC):
    r = subprocess.run(cmd, cwd=cwd, env=_env(), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **QUIET)
    text = r.stdout.decode('utf-8', 'replace')
    if r.returncode:
        with open(home('error.txt'), 'w', encoding='utf-8') as f:
            f.write(' '.join(cmd) + '\n\n' + text)
        raise Problem(_explain(text))
    return text


def _explain(text):
    """the extractor's and the recompiler's own words, for the player"""
    if 'not an NCCH/NCSD/CIA' in text:
        return 'This file is not a 3DS game. Choose a .3ds, .cci, .cxi or .cia file.'
    if re.search(r'boot9|aes_keys|slot0x|KeyX|title key', text):
        return ('This copy of the game is encrypted. Put boot9.bin, from your own 3DS, next to it (or in Azahar\'s or '
                'Citra\'s sysdata folder), or use a decrypted copy.')
    if re.search(r'seeddb|seed', text):
        return 'This copy needs its seed: put seeddb.bin, from your own 3DS, next to it.'
    return 'Something went wrong.\nThe details are in ' + home('error.txt')


def zig():
    return os.environ.get('OOT_ZIG') or kit('zig', 'zig.exe' if WIN else 'zig')


def _extract(dump, tell):
    """the game's files, in the work folder: exheader.bin, code.bin, romfs.bin, info.json"""
    out = home('game')
    info = os.path.join(out, 'info.json')
    stamp = home('game.from')
    me = '%s %d %d' % (os.path.abspath(dump), os.path.getsize(dump), int(os.path.getmtime(dump)))
    if os.path.exists(info) and os.path.exists(stamp) and open(stamp).read() == me:
        return json.load(open(info))
    shutil.rmtree(out, ignore_errors=True)
    if shutil.disk_usage(home()).free < 2 << 30:
        raise Problem('There is not enough space: 2 GB needed.')
    _call(PY + [os.path.join(SRC, 'tools', 'extract.py'), dump, out, '--no-unpack'])
    with open(stamp, 'w') as f:
        f.write(me)
    return json.load(open(info))


def can_install_here():
    """the kit has what makes the game for this computer"""
    return os.path.isdir(kit(HERE_TARGET))


def which(dump):
    """the title id and the region of a copy, without extracting it; Problem if it is not this game"""
    info = _extract(dump, lambda *a: None)
    tid = str(info.get('program_id', '')).upper().replace('0X', '').zfill(16)
    if tid in TITLES:
        return tid, TITLES[tid]
    if tid in OTHER:
        raise Problem('This is the %s version. This port is made for the European one for now.' % OTHER[tid])
    raise Problem('This is not The Legend of Zelda: Ocarina of Time 3D.')


def _recompile(tid):
    gen = home('gen')
    stamp = os.path.join(gen, 'made.from')
    me = open(os.path.join(home('game'), 'code.bin'), 'rb').read(4096).hex()[:64] + str(os.path.getsize(os.path.join(home('game'), 'code.bin')))
    if os.path.exists(stamp) and open(stamp).read() == me:
        return gen
    shutil.rmtree(gen, ignore_errors=True)
    g = os.path.join(SRC, 'games', tid)
    _call(PY + ['-m', 'tools.recomp.gen', home('game'), gen, '--extra', os.path.join(g, 'functions.txt'),
                '--dispatched', os.path.join(g, 'dispatched.txt')])
    with open(stamp, 'w') as f:
        f.write(me)
    return gen


def _compile(gen, target, tick):
    """the translated code, for the Thor (64-bit ARM Android) or this computer: one object per file; what is already
    made is kept"""
    obj = home('obj', target)
    os.makedirs(obj, exist_ok=True)
    z = os.path.join(os.path.dirname(zig()), 'lib')
    if target == 'android':     # (Android's C library is not zig's: the code only needs the C headers, musl's do)
        cc = [zig(), 'clang', '--target=aarch64-linux-android33', '-fPIC', '-mno-outline-atomics', '-nostdinc',
              '-isystem', os.path.join(z, 'include'), '-isystem', os.path.join(z, 'libc', 'include', 'aarch64-linux-musl'),
              '-isystem', os.path.join(z, 'libc', 'include', 'generic-musl'), '-isystem', os.path.join(z, 'libc', 'include', 'any-linux')]
    else:
        cc = [zig(), 'cc', '-target', MAC_TARGET, '-fPIC']
    cc += [*GAME_FLAGS, '-I' + os.path.join(SRC, 'runtime'), '-I' + gen]
    jobs = []
    for f in sorted(glob.glob(os.path.join(gen, '*.c'))):
        o = os.path.join(obj, os.path.basename(f) + '.o')
        jobs.append((cc + ['-c', f, '-o', o], o))
    todo = [(c, o) for c, o in jobs if not (os.path.exists(o) and os.path.getmtime(o) >= os.path.getmtime(c[-3]))]
    done = len(jobs) - len(todo)
    with ThreadPoolExecutor(int(os.environ.get('OOT_JOBS', 0)) or max(1, os.cpu_count() or 4)) as pool:
        work = [pool.submit(_call, c, obj) for c, o in todo]
        try:
            for w in as_completed(work):
                w.result()
                done += 1
                tick(done / len(jobs))
        except BaseException:
            for w in work:
                w.cancel()
            for c, o in todo:          # (a half-made object must not be taken for a made one next time)
                if os.path.exists(o) and not os.path.getsize(o):
                    os.remove(o)
            raise
    return [o for _, o in jobs]


def _link(objs, out):
    k, lib = kit('android'), kit('android', 'lib')
    args = ['-shared', '-soname=libmain.so', '-z', 'max-page-size=16384', '-z', 'now', '--build-id=none', '--no-undefined',
            '--eh-frame-hdr', '--gc-sections', '--strip-all', '--export-dynamic', '-Bsymbolic-functions', '-m', 'aarch64linux',
            '-o', out, os.path.join(lib, 'crtbegin_so.o'), *objs,
            '--whole-archive', os.path.join(k, 'libruntime.a'), '--no-whole-archive',
            os.path.join(lib, 'libSDL3.so'), os.path.join(lib, 'libc++_static.a'), os.path.join(lib, 'libc++abi.a'),
            *[os.path.join(lib, 'lib%s.so' % n) for n in 'EGL GLESv3 android log m dl'.split()],
            os.path.join(lib, 'libclang_rt.builtins.a'), os.path.join(lib, 'libunwind.a'), os.path.join(lib, 'libc.so'),
            os.path.join(lib, 'libclang_rt.builtins.a'), os.path.join(lib, 'libunwind.a'), os.path.join(lib, 'libdl.so'),
            os.path.join(lib, 'crtend_so.o')]
    rsp = out + '.rsp'          # (Windows: a command cannot be that long)
    with open(rsp, 'w', encoding='utf-8') as f:
        f.write('\n'.join('"' + a.replace('\\', '/') + '"' for a in args))
    _call([zig(), 'ld.lld', '@' + rsp], home())


def _module(objs, out):
    """macOS: the game's code as a module the kit's app loads; what it uses of the runtime is found in the app"""
    rsp = out + '.rsp'
    with open(rsp, 'w', encoding='utf-8') as f:
        f.write('\n'.join('"%s"' % a for a in ['-shared', '-Wl,-undefined,dynamic_lookup', '-o', out, *objs]))
    _call([zig(), 'cc', '-target', MAC_TARGET, '@' + rsp], home())


def _icon(size):
    """the game's own icon (its large one, 48x48, from the player's copy) as a PNG, size x size; None without one"""
    try:
        with open(os.path.join(home('game'), 'exefs', 'icon.bin'), 'rb') as f:
            smdh = f.read()
    except OSError:
        return None
    if len(smdh) < 0x24C0 + 48 * 48 * 2 or smdh[:4] != b'SMDH':
        return None
    px = [0] * (48 * 48)
    for i in range(48 * 48):          # (8x8 tiles, each in Morton order: RGB565)
        tile, t = divmod(i, 64)
        x = (tile % 6) * 8 + (t & 1 | (t >> 1) & 2 | (t >> 2) & 4)
        y = (tile // 6) * 8 + ((t >> 1) & 1 | (t >> 2) & 2 | (t >> 3) & 4)
        px[y * 48 + x] = struct.unpack_from('<H', smdh, 0x24C0 + i * 2)[0]
    rows = b''
    for y in range(size):
        rows += b'\0' + b''.join(bytes(((c >> 11) * 255 // 31, ((c >> 5) & 63) * 255 // 63, (c & 31) * 255 // 31, 255))
                                 for c in (px[(y * 48 // size) * 48 + x * 48 // size] for x in range(size)))
    chunk = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def _place(src, dst):
    """a big file of the game into the app: a second name for it when it can be (no space taken), else a copy"""
    if os.path.lexists(dst):
        os.remove(dst)
    try:
        os.link(src, dst)
    except OSError:
        if shutil.disk_usage(os.path.dirname(dst)).free < os.path.getsize(src) + (1 << 28):
            raise Problem('There is not enough space: %.1f GB needed.' % (os.path.getsize(src) / 1e9 + 0.3))
        shutil.copyfile(src, dst)


def _mac_app(tid, module):
    """the game in ~/Applications: the kit's app (the runtime and SDL), with the game's code and files"""
    app = os.path.expanduser('~/Applications/Ocarina of Time 3D.app')
    new = home('app')
    shutil.rmtree(new, ignore_errors=True)
    c = os.path.join(new, 'Contents')
    shutil.copytree(kit('mac', 'app'), c, symlinks=True)
    shutil.copy(module, os.path.join(c, 'Frameworks', tid + '.dylib'))
    g, src = os.path.join(c, 'Resources', 'games', tid), home('game')
    os.makedirs(os.path.join(g, 'exefs'))
    for f in ('exheader.bin', 'code.bin', 'info.json', 'romfs.bin'):
        _place(os.path.join(src, f), os.path.join(g, f))
    for f in glob.glob(os.path.join(src, 'exefs', '*')):
        shutil.copy(f, os.path.join(g, 'exefs'))
    for f in ('profile.txt', 'pipelines.bin', 'functions.txt', 'dispatched.txt'):
        if os.path.exists(os.path.join(SRC, 'games', tid, f)):
            shutil.copy(os.path.join(SRC, 'games', tid, f), g)
    png = _icon(128)
    if png:
        with open(os.path.join(c, 'Resources', 'icon.icns'), 'wb') as f:
            f.write(b'icns' + struct.pack('>I', len(png) + 16) + b'ic07' + struct.pack('>I', len(png) + 8) + png)
    with open(os.path.join(c, 'Info.plist'), 'wb') as f:
        plistlib.dump({'CFBundleName': 'Ocarina of Time 3D', 'CFBundleDisplayName': 'Ocarina of Time 3D',
                       'CFBundleIdentifier': 'io.github.aynthor-recomps.ocarina-3d', 'CFBundleExecutable': 'recomp',
                       'CFBundleIconFile': 'icon', 'CFBundlePackageType': 'APPL', 'CFBundleVersion': '1',
                       'CFBundleShortVersionString': '1.0', 'NSHighResolutionCapable': True, 'LSMinimumSystemVersion': '13.0',
                       'LSApplicationCategoryType': 'public.app-category.games', 'GCSupportsControllerUserInteraction': True}, f)
    _call(['/usr/bin/codesign', '--force', '--sign', '-', os.path.join(c, 'Frameworks', tid + '.dylib')], home())
    _call(['/usr/bin/codesign', '--force', '--sign', '-', new], home())
    os.makedirs(os.path.dirname(app), exist_ok=True)
    if os.path.isdir(app):
        shutil.rmtree(app)
    shutil.move(new, app)
    return app


def convert(dump, target='android', out=None, tell=lambda text, part: None):
    """dump: the player's copy (.3ds/.cci/.cxi/.cia, decrypted or with their keys); target: 'android' (an .apk for the
    AYN Thor: out, or next to the copy) or 'mac' (the game installed in ~/Applications). Returns what was made."""
    dump = os.path.abspath(dump)
    tell('Reading the game', 0.0)
    with ThreadPoolExecutor(1) as one:       # (a minute or two without a word: the bar goes on by itself)
        w, t = one.submit(which, dump), 0
        while not w.done():
            tell('Reading the game', 0.15 * (1 - 2.0 ** (-t / 40)))
            time.sleep(0.25)
            t += 0.25
        tid, region = w.result()
    tell('Translating the game', 0.15)
    with ThreadPoolExecutor(1) as one:
        w, t = one.submit(_recompile, tid), 0
        while not w.done():
            tell('Translating the game', 0.15 + 0.25 * (1 - 2.0 ** (-t / 60)))
            time.sleep(0.25)
            t += 0.25
        gen = w.result()
    tell('Building the game', 0.4)
    objs = _compile(gen, target, lambda p: tell('Building the game', 0.4 + 0.45 * p))
    tell('Finishing', 0.86)
    if target == 'mac':
        module = home('obj', 'mac', 'game.dylib')
        _module(objs, module)
        tell('Installing the game', 0.9)
        app = _mac_app(tid, module)
        tell('Done', 1.0)
        return app
    so = home('libmain.so')
    _link(objs, so)
    if not out:
        out = os.path.join(os.path.dirname(dump), 'Ocarina of Time 3D (AYN Thor).apk')
    g = home('game')
    files = {'lib/arm64-v8a/libmain.so': so, 'assets/game/romfs.bin': (os.path.join(g, 'romfs.bin'), True)}
    for f in ('exheader.bin', 'code.bin', 'info.json'):
        files['assets/game/' + f] = os.path.join(g, f)
    for f in glob.glob(os.path.join(g, 'exefs', '*')):
        files['assets/game/exefs/' + os.path.basename(f)] = f
    for f in ('profile.txt', 'pipelines.bin', 'functions.txt', 'dispatched.txt'):
        p = os.path.join(SRC, 'games', tid, f)
        if os.path.exists(p):
            files['assets/game/' + f] = p
    tell('Making the app', 0.9)
    apk.make(kit('android', 'base.apk'), files, out, apk.load_key(home('key.json')))
    tell('Done', 1.0)
    return out


if __name__ == '__main__':      # core.py DUMP android|mac [OUT.apk]: the same as the app, in a terminal
    try:
        print(convert(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None,
                      lambda t, p: print('%3d%% %s' % (p * 100, t), flush=True)))
    except Problem as e:
        sys.exit(str(e))
