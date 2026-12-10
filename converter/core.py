"""Turns the player's own copy of The Legend of Zelda: Ocarina of Time 3D into an Android app (.apk) for the AYN Thor.

Everything is made on the player's own computer, from their own copy: its code is translated to C (3dsrecomp's
recompiler) and compiled (zig), then put with the kit's runtime into the app, with the game's files. The kit (made by
converter/make_kit.py) has none of the game. An encrypted copy is read with keys from the player's own console
(boot9.bin, aes_keys.txt), looked for next to the copy and in Azahar's or Citra's folder; none come with this."""
import glob, json, os, re, shutil, subprocess, sys, time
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


def _compile(gen, tick):
    """the translated code, for the Thor (64-bit ARM Android): one object per file; what is already made is kept"""
    obj = home('obj')
    os.makedirs(obj, exist_ok=True)
    z = os.path.join(os.path.dirname(zig()), 'lib')
    cc = [zig(), 'clang', '--target=aarch64-linux-android33', '-fPIC', '-mno-outline-atomics', '-nostdinc',
          '-isystem', os.path.join(z, 'include'), '-isystem', os.path.join(z, 'libc', 'include', 'aarch64-linux-musl'),
          '-isystem', os.path.join(z, 'libc', 'include', 'generic-musl'), '-isystem', os.path.join(z, 'libc', 'include', 'any-linux'),
          *GAME_FLAGS, '-I' + os.path.join(SRC, 'runtime'), '-I' + gen]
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


def convert(dump, out=None, tell=lambda text, part: None):
    """dump: the player's copy (.3ds/.cci/.cxi/.cia, decrypted or with their keys). Returns the .apk made."""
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
    objs = _compile(gen, lambda p: tell('Building the game', 0.4 + 0.45 * p))
    tell('Finishing', 0.86)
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


if __name__ == '__main__':      # core.py DUMP [OUT.apk]: the same as the app, in a terminal
    try:
        print(convert(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None,
                      lambda t, p: print('%3d%% %s' % (p * 100, t), flush=True)))
    except Problem as e:
        sys.exit(str(e))
