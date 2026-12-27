"""same_flags.py: refuses a release that compiles C with other settings than the toolkit gives it.

    same_flags.py ninja BUILD.NINJA GEN RELEASE.TOML [TEXT...]   the C files in the folder GEN, as CMake compiled them here
    same_flags.py line FLAGS RELEASE.TOML [TEXT...]              FLAGS: what the game's Makefile gives its translated C
    same_flags.py line FLAGS =GIVEN [TEXT...]                    GIVEN: other flags than release.toml's cflags

The player's computer compiles the translated C with release.toml's cflags; the build that was tested, with the toolkit's own.
One left out, such as -fwrapv, or cancelled by a later one, builds a game that is subtly another. A define counts when the files TEXT
(folders or single files) name it, or the system's headers may ask about it (NDEBUG, or a name that begins with _); without TEXT all of them count."""
# From AntTools (https://github.com/AntAir267/AntTools, Unlicense), release/hooks/same_flags.py.
import os
import re
import shlex
import sys
import tomllib

# (what doesn't change what C code does in a program: debug information, warnings, folders, where it can be loaded)
SKIP = re.compile(r'-g(\d|gdb\d?|dwarf\S*|line-tables-only)?$|-W(?![pal],)|-w$|-pipe$|-f(file|debug|macro)-prefix-map=|-f(no-)?(color-)?diagnostics|'
                  r'-f(no-)?(pic|PIC|pie|PIE|semantic-interposition|exceptions)$|-fvisibility=')
TWO = ('-include', '-isystem', '-idirafter', '-iquote', '-I', '-mllvm', '-Xclang', '-D', '-U')
FOLDERS = ('-isystem', '-idirafter', '-iquote', '-I')
EXTRA = {'-fsanitize=undefined': 'off'}         # (Zig puts it in where nothing is said)


def settings(flags):
    """{setting: value} of a line of flags, the last one's as the compiler has it"""
    out, it = {}, iter(shlex.split(flags) if isinstance(flags, str) else flags)
    for w in it:
        arg = None
        for t in TWO:
            if w == t:
                arg = next(it, '')
            elif t in ('-I', '-D', '-U', '-isystem', '-idirafter', '-iquote') and w.startswith(t):
                w, arg = t, w[len(t):]
            if arg is not None:
                break
        if w in FOLDERS or SKIP.match(w):
            continue
        if w == '-include':
            out[w] = out.get(w, ()) + (os.path.basename(arg),)
        elif w == '-D':
            name = re.match(r'\w*', arg)[0]
            value = arg[len(name):]
            out.pop('-U' + name, None)
            out['-D' + name] = value[1:] if value[:1] == '=' else value or '1'
        elif w == '-U':
            out.pop('-D' + arg, None)
            out['-U' + arg] = 'on'
        elif arg is not None:                   # (-mllvm --name=value)
            name, _, value = arg.partition('=')
            out['%s %s' % (w, name)] = value if _ else 'on'
        elif re.match(r'-O', w):
            out['-O'] = w[2:] or '1'
        elif re.match(r'-fno-sanitize=', w):
            out['-fsanitize=' + w.split('=', 1)[1]] = 'off'
        elif re.match(r'-[fm]no-', w):
            out[w[:2] + w[5:]] = 'off'
        else:
            name, _, value = w.partition('=')
            out[name] = value if _ else 'on'
    return out


def differences(wanted, given, text=None):
    """what is not the same: ['-fwrapv: on, not given', ...]"""
    a, b, out = settings(wanted), settings(given), []
    for k in list(a) + [k for k in b if k not in a]:
        if a.get(k) == b.get(k) or (k not in a and EXTRA.get(k) == b[k]):
            continue
        if k[:2] in ('-D', '-U') and text is not None and k[2:3] != '_' and k[2:] != 'NDEBUG' and not re.search(r'\b%s\b' % re.escape(k[2:]), text):
            continue                            # (the runtime's: the translated C never asks about it)
        out.append('%s: %s in the build that was tested, %s here' % (k, a.get(k, 'not given'), b.get(k, 'not given')))
    return out


def edges(ninja, gen):
    """{(rule, FLAGS, DEFINES)} of the C files in the folder gen and those in it"""
    found, here = set(), None
    with open(ninja, encoding='utf-8') as f:
        lines = f.read().replace('$\n', ' ').split('\n')
    for line in lines + ['build ']:
        if line.startswith('build '):
            if here:
                found.add((here['rule'], here.get('FLAGS', ''), here.get('DEFINES', '')))
            m = re.search(r': (\S+) (?:\S*/)?%s/\S+\.c( |$)' % re.escape(gen.strip('/')), line)
            here = {'rule': m[1]} if m else None
        elif here is not None and ' = ' in line:
            k, v = line.strip().split(' = ', 1)
            here[k] = v
    return found


def rule_adds(ninja, rules):
    """the flags that the rules' own commands add (CMake's have none)"""
    text, out = '', []
    for p in (ninja, os.path.join(os.path.dirname(ninja), 'CMakeFiles/rules.ninja')):
        if os.path.exists(p):
            with open(p, encoding='utf-8') as f:
                text += f.read().replace('$\n', ' ') + '\n'
    for r in sorted(rules):
        m = re.search(r'^rule %s\n(?:[ \t]+.*\n)*?[ \t]+command = (.*)' % re.escape(r), text, re.M)
        if not m:
            sys.exit('same_flags.py: no rule %s for the translated C' % r)
        known = r'-MF \S+|-MT \S+|-o \S+|-MD|-MMD|-c |\$in\b|\$DEFINES|\$INCLUDES|\$FLAGS|\$\{LAUNCHER\}|\$\{CODE_CHECK\}'
        out += [w for w in re.sub(known, ' ', m[1]).split() if w[0] in '-$']
    return out


def folder_text(places):
    out = []
    for d in places:
        if not os.path.exists(d):
            sys.exit('same_flags.py: no %s' % d)
        for dp, dn, fn in os.walk(d) if os.path.isdir(d) else [(os.path.dirname(d), [], [os.path.basename(d)])]:
            for n in sorted(fn):
                if n.endswith(('.h', '.c', '.inc')):
                    with open(os.path.join(dp, n), encoding='utf-8', errors='replace') as f:
                        out.append(f.read())
    return '\n'.join(out)


def main(kind, *args):
    if kind == 'ninja':
        ninja, gen, given, *text = args
        found = edges(ninja, gen)
        if not found:
            sys.exit('same_flags.py: no C file of %s in %s' % (gen, ninja))
        wanted = ['%s %s' % (d, f) for r, f, d in sorted(found)]
        adds = rule_adds(ninja, {r for r, f, d in found})
        if adds:
            sys.exit('same_flags.py: the build\'s own rule adds flags to the translated C: %s' % ' '.join(adds))
        text = [gen] + text
    else:
        line, given, *text = args
        wanted = [line]
    if given.startswith('='):
        what, given = 'the packager\'s own flags', given[1:]
    else:
        with open(given, 'rb') as f:
            what, given = 'release.toml\'s cflags', tomllib.load(f)['launcher']['cflags']
    for w in wanted:
        s = settings(w)
        if not s or any(k[0] != '-' for k in s):        # (what make says when it fails is no line of flags)
            sys.exit('same_flags.py: these are no settings of a compiler: %.200s' % w)
    text = folder_text(text) if text else None
    diff = list(dict.fromkeys(d for w in wanted for d in differences(w, given, text)))
    if diff:
        sys.exit('%s are not the settings the toolkit compiles this C with: %s' % (what, '; '.join(diff)))
    print('settings: %s are the toolkit\'s' % what)


if __name__ == '__main__':
    main(*sys.argv[1:])
