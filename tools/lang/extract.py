#!/usr/bin/env python3
"""Check UI translations against the launcher source.

The launcher's source strings are Chinese; lang/<code>.txt maps each one to a
translation ("<source>\\t<translation>", exact match, see src/gfx.c tr()).

  python tools/lang/extract.py              # report missing / stale for every lang/*.txt
  python tools/lang/extract.py --keys       # print every Chinese source string

A source line containing the marker ``notr`` is skipped: it is server HTML,
a shell example or another string the launcher's ``tr()`` cannot reach.

Exit status 1 when a translation misses source strings, so new UI text cannot
silently stay untranslated.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
LIT = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
ZH = re.compile(r'[一-鿿]')
# printf conversions, in order: translations must keep the same ones
FMT = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z)?[diouxXfeEgGcsp%]')


def decode(raw):
    """C string literal body -> str (\\xNN bytes form UTF-8)."""
    b = bytearray()
    i = 0
    while i < len(raw):
        c = raw[i]
        if c == '\\' and i + 1 < len(raw):
            n = raw[i + 1]
            if n == 'x':
                j = i + 2
                while j < len(raw) and j < i + 4 and raw[j] in '0123456789abcdefABCDEF':
                    j += 1
                b.append(int(raw[i + 2:j], 16))
                i = j
                continue
            b += {'n': b'\n', 't': b'\t', '\\': b'\\', '"': b'"'}.get(n, n.encode())
            i += 2
            continue
        b += c.encode('utf-8')
        i += 1
    try:
        return b.decode('utf-8')
    except UnicodeDecodeError:
        return None


def source_keys():
    keys = {}
    for path in sorted(glob.glob(os.path.join(ROOT, 'src', '*.c'))):
        text = open(path, encoding='utf-8').read()
        for lineno, line in enumerate(text.split('\n'), 1):
            stripped = line.lstrip()
            if stripped.startswith(('/*', '*', '//')):
                continue          # examples quoted in comments are not UI text
            if 'notr' in line:
                continue          # server HTML / shell examples, not launcher UI
            for m in LIT.finditer(line):
                s = decode(m.group(1))
                if s and ZH.search(s):
                    keys.setdefault(s, '%s:%d' % (os.path.basename(path), lineno))
    return keys


def load(path):
    table = {}
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n').rstrip('\r')
        if not line or line.startswith('#') or '\t' not in line:
            continue
        k, v = line.split('\t', 1)
        table[k] = v
    return table


def main():
    keys = source_keys()
    if '--keys' in sys.argv:
        for k, where in keys.items():
            print('%s\t%s' % (where, k))
        return 0
    rc = 0
    for path in sorted(glob.glob(os.path.join(ROOT, 'lang', '*.txt'))):
        table = load(path)
        missing = [k for k in keys if k not in table]
        stale = [k for k in table if k not in keys]
        bad_fmt = [k for k in table if k in keys and FMT.findall(k) != FMT.findall(table[k])]
        name = os.path.relpath(path, ROOT)
        print('%s: %d/%d translated, %d missing, %d stale, %d format mismatches'
              % (name, len(keys) - len(missing), len(keys), len(missing), len(stale), len(bad_fmt)))
        for k in missing:
            print('  missing  %s\t%s' % (keys[k], k))
        for k in stale:
            print('  stale    %s' % k)
        for k in bad_fmt:
            print('  format   %s  ->  %s' % (k, table[k]))
        if missing or bad_fmt:
            rc = 1
    return rc


if __name__ == '__main__':
    sys.exit(main())
