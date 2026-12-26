#!/usr/bin/env python3
"""tools/release/setup_links_test.py LAUNCHER: setup never deletes or changes the player's files,
through a link or otherwise, and keeps the copy that was there until a complete, checked one takes its place.
Made-up files only, in throwaway folders: a tiny disc image and a two-file list of the game's files. Each case runs
the launcher's --setup-from; the build step after the copy fails (there is no compiler in the made-up bundle), which
is expected."""
import hashlib, os, struct, subprocess, sys, tempfile
exe = os.path.abspath(sys.argv[1])
FILES = {'default.xbe': b'made-up program', 'data/a.txt': b'made-up data'}

def image(path, damaged=False):
    S = 2048
    def ent(name, sec, size, attr): return struct.pack('<HHIIBB', 0, 0, sec, size, attr, len(name)) + name.encode()
    a = ent('data', 34, S, 0x10); a += b'\xff' * (-len(a) % 4)
    b = ent('default.xbe', 35, len(FILES['default.xbe']), 0)
    root = bytearray(a + b); struct.pack_into('<H', root, 2, len(a) // 4)       # data's right neighbour
    if damaged: struct.pack_into('<H', root, 2, 0x4000)
    vd = b'MICROSOFT*XBOX*MEDIA' + struct.pack('<II', 33, S)
    parts = {32: vd, 33: bytes(root), 34: ent('a.txt', 36, len(FILES['data/a.txt']), 0), 35: FILES['default.xbe'], 36: FILES['data/a.txt']}
    with open(path, 'wb') as f:
        for i in range(37): f.write(parts.get(i, b'').ljust(S, b'\0'))

def put(d, files=FILES):
    for k, v in files.items():
        os.makedirs(os.path.dirname(f'{d}/{k}'), exist_ok=True); open(f'{d}/{k}', 'wb').write(v)

def tree(d): return {os.path.relpath(f'{r}/{f}', d): open(f'{r}/{f}', 'rb').read() for r, _, fs in os.walk(d) for f in fs}

bad = 0
def case(name, make, old=False, also=()):
    global bad
    with tempfile.TemporaryDirectory(prefix='wr-links-') as t:
        os.makedirs(f'{t}/bundle'); os.makedirs(f'{t}/user')
        open(f'{t}/bundle/VERSION', 'w').write('wreckless-recompiled test\n')
        open(f'{t}/bundle/game.manifest.sha256', 'w').write(''.join(f'{hashlib.sha256(v).hexdigest()}  {k}\n' for k, v in FILES.items()))
        image(f'{t}/disc.iso'); image(f'{t}/damaged.iso', True)
        mine = f'{t}/mine'; put(mine, {**FILES, 'my notes.txt': b'keep'}); put(f'{t}/other')
        src, expect = make(t, mine)
        before = tree(mine)
        p = subprocess.run([exe, '--setup-from', src, '--no-launch'], env={**os.environ, 'WRECKLESS_USER': f'{t}/user',
                           'WRECKLESS_BUNDLE': f'{t}/bundle'}, capture_output=True, text=True, timeout=60)
        after = tree(mine); after.pop('.disc-checked', None)      # setup's own marker, in a folder used in place
        kept = after == before; g = f'{t}/user/game'
        got = all(os.path.isfile(f'{g}/{k}') and open(f'{g}/{k}', 'rb').read() == v for k, v in FILES.items())
        left = [d for d in ('game.setup-new', 'game.setup-old') if os.path.lexists(f'{t}/user/{d}')]
        ok = kept and got and not left and os.path.exists(f'{g}/old copy.txt') == old and all(tree(f'{t}/user/{d}') == FILES for d in also) and (expect is None or expect in p.stdout + p.stderr)
        bad |= not ok
        print(f"{'OK  ' if ok else 'FAIL'} {name}: the player's folder {'untouched' if kept else 'CHANGED, left: ' + str({k: len(v) for k, v in sorted(after.items())})}"
              f"; game/ {'complete' if got else 'NOT complete'}{'; left behind: ' + str(left) if left else ''}")
        if not ok: print('     expected', repr(expect), 'said:', (p.stdout + p.stderr)[-300:])

U = 'user/game'
def whole(t, m): os.symlink(m, f'{t}/{U}')
def inner(t, m): put(f'{t}/{U}'); os.symlink(m, f'{t}/{U}/Wreckless')
def part(t, m): os.makedirs(f'{t}/{U}'); os.symlink(f'{m}/data', f'{t}/{U}/data')
case('image, no links', lambda t, m: (f'{t}/disc.iso', None))
case('folder, no links', lambda t, m: (m, None))
case('image, game/ is a link', lambda t, m: (whole(t, m), (f'{t}/disc.iso', None))[1])
case('image, a link inside game/', lambda t, m: (inner(t, m), (f'{t}/disc.iso', None))[1])
case('the linked folder itself', lambda t, m: (whole(t, m), (m, None))[1])
def differ(t, m): open(f'{m}/data/a.txt', 'wb').write(b'the player changed this')
case('another folder, game/ is a link', lambda t, m: (whole(t, m), differ(t, m), (f'{t}/other', None))[2])
case('another folder, game/data is a link', lambda t, m: (part(t, m), differ(t, m), (f'{t}/other', None))[2])
OLD = {**FILES, 'old copy.txt': b'the copy that was there'}
def there(t): put(f'{t}/{U}', OLD)
def broken(t, k, v=None):          # another folder with one file wrong, missing, or unreadable (v a number: its mode)
    if v is None: os.rename(f'{t}/other/{k}', f'{t}/away')
    elif isinstance(v, int): os.chmod(f'{t}/other/{k}', v)
    else: open(f'{t}/other/{k}', 'wb').write(v)
def cut(t, *left):                 # what a setup that was stopped leaves
    for d in left: put(f'{t}/user/{d}', OLD if d.endswith('old') else {'default.xbe': b'half'})
def kept(name, expect, make, **k): case(name + ': the old copy is kept', lambda t, m: (there(t), make(t, m), (k.get('src', '{t}/other').format(t=t), expect))[2], old=True)
kept('image inside game/', 'Move the disc image', lambda t, m: image(f'{t}/{U}/disc.iso'), src='{t}/user/game/disc.iso')
kept('folder inside game/', 'Move that folder', lambda t, m: put(f'{t}/{U}/sub'), src='{t}/user/game/sub')
kept('a damaged list of files in the image', 'Could not read', lambda t, m: None, src='{t}/damaged.iso')
kept('an image cut short', 'Could not read', lambda t, m: os.truncate(f'{t}/disc.iso', 36 * 2048 + 5) or None, src='{t}/disc.iso')
def scratch(p):
    with open(p, 'r+b') as f: f.seek(36 * 2048); f.write(b'?')
kept('an image with a wrong file', "isn't the US disc", lambda t, m: scratch(f'{t}/disc.iso'), src='{t}/disc.iso')
kept('a file missing', 'is missing', lambda t, m: broken(t, 'data/a.txt'))
kept('a file wrong', "isn't the US disc", lambda t, m: broken(t, 'data/a.txt', b'another version'))
kept('a file that cannot be read', 'Could not copy', lambda t, m: broken(t, 'data/a.txt', 0))
case('a wrong file, game/ is a link', lambda t, m: (whole(t, m), broken(t, 'data/a.txt', b'x'), (f'{t}/other', "isn't the US disc"))[2])
case('after a stopped copy', lambda t, m: (cut(t, 'game.setup-new'), (f'{t}/other', None))[1])
case('stopped between the two renames, then a bad source', lambda t, m: (cut(t, 'game.setup-new', 'game.setup-old'), broken(t, 'data/a.txt'), (f'{t}/other', 'is missing'))[2], old=True)
case('game.setup-new and -old are links', lambda t, m: (os.symlink(m, f'{t}/user/game.setup-new'), there(t), os.symlink(m, f'{t}/user/game.setup-old'), (f'{t}/other', None))[3])
case("the player's own game.old and game.new", lambda t, m: (put(f'{t}/user/game.old'), put(f'{t}/user/game.new'), (f'{t}/other', None))[2], also=('game.old', 'game.new'))
case('game/ itself, a real folder', lambda t, m: (there(t), (f'{t}/{U}', None))[1], old=True)
case('links to files inside the old game/', lambda t, m: (put(f'{t}/{U}'), os.symlink(f'{m}/my notes.txt', f'{t}/{U}/notes'), (f'{t}/other', None))[2])
print('setup links:', 'FAIL' if bad else 'PASS'); sys.exit(bool(bad))
