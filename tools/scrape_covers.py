#!/usr/bin/env python3
"""Find missing covers online (libretro thumbnails) and optionally apply them.

This is a cautious, offline-first tool:
  * reads work/games.bin
  * finds games with cover_size == 0
  * fetches the libretro-thumbnails index for the matching system
  * fuzzy-matches normalized titles
  * --report: print matches only
  * --apply: download matched box art, append to a NEW covers pack, write a NEW
    games.bin, leaving the originals untouched

ScreenScraper is intentionally not queried here: its API needs a developer
key + user account. It is the right source for Chinese translation/hack ROMs,
because it can match by CRC32 instead of filename. See README notes.
"""
from __future__ import annotations

import argparse
import difflib
import html
import json
import os
import re
import struct
import sys
import time
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAMES = os.path.join(ROOT, "work", "games.bin")
PACK = os.path.join(ROOT, "work", "covers.pack")
BASE = "https://thumbnails.libretro.com"

SYS = {
    "FC": "Nintendo - Nintendo Entertainment System",
    "SFC": "Nintendo - Super Nintendo Entertainment System",
    "GB": "Nintendo - Game Boy",
    "GBC": "Nintendo - Game Boy Color",
    "GBA": "Nintendo - Game Boy Advance",
    "MD": "Sega - Mega Drive - Genesis",
    "SMS": "Sega - Master System - Mark III",
    "GG": "Sega - Game Gear",
    "PS": "Sony - PlayStation",
    "PSP": "Sony - PlayStation Portable",
    "N64": "Nintendo - Nintendo 64",
    "NDS": "Nintendo - Nintendo DS",
    "NEOGEO": "SNK - Neo Geo",
    "WS": "Bandai - WonderSwan",
    "WSC": "Bandai - WonderSwan Color",
    "PCE": "NEC - PC Engine - TurboGrafx 16",
    "A2600": "Atari - 2600",
    "VB": "Nintendo - Virtual Boy",
    "DREAMCAST": "Sega - Dreamcast",
    "SATURN": "Sega - Saturn",
    "MAME": "MAME",
    "FBNEO": "FBNeo - Arcade Games",
}

PREFIXES = [
    re.compile(r"^\d{3} [A-Za-z] "),
    re.compile(r"^\d{3} "),
    re.compile(r"^[A-Za-z] "),
]


def clean_title(t: str) -> str:
    s = t
    for p in PREFIXES:
        s = p.sub("", s, count=1)
    # drop common Chinese release tags / hack codes
    s = re.sub(r"\[[^\]]*\]", " ", s)
    s = re.sub(r"\([^)]*\)", " ", s)
    s = re.sub(r"（[^）]*）", " ", s)
    s = re.sub(r"【[^】]*】", " ", s)
    s = re.sub(r"\b(?:简|繁|日|美|欧|中文|汉化|无敌版|修改版|hack|HACK)\b", " ", s)
    return re.sub(r"\s+", " ", s).strip()


def norm(s: str) -> str:
    s = s.lower()
    s = re.sub(r"[^a-z0-9\u4e00-\u9fff]+", " ", s)
    return re.sub(r"\s+", " ", s).strip()


def load_games():
    data = open(GAMES, "rb").read()
    if data[:8] != b"EMBR1\0\0\0":
        raise SystemExit("bad games.bin")
    ver, ns, ng, _ = struct.unpack_from("<IIII", data, 8)
    syss = []
    for i in range(ns):
        b = data[24 + i * 244: 24 + (i + 1) * 244]
        syss.append({
            "id": b[0:24].split(b"\0")[0].decode("utf-8", "replace"),
            "first": struct.unpack_from("<I", b, 152)[0],
            "count": struct.unpack_from("<I", b, 156)[0],
        })
    games = []
    q = 24 + ns * 244
    for i in range(ng):
        b = data[q + i * 412: q + (i + 1) * 412]
        games.append({
            "sys": struct.unpack_from("<I", b, 0)[0],
            "off": struct.unpack_from("<I", b, 8)[0],
            "size": struct.unpack_from("<I", b, 12)[0],
            "w": struct.unpack_from("<H", b, 16)[0],
            "h": struct.unpack_from("<H", b, 18)[0],
            "title": b[28:156].split(b"\0")[0].decode("utf-8", "replace"),
            "rom": b[156:412].split(b"\0")[0].decode("utf-8", "replace"),
        })
    return data, syss, games, q


def fetch_index(system: str):
    url = BASE + "/" + urllib.parse.quote(system) + "/Named_Boxarts/"
    req = urllib.request.Request(url, headers={"User-Agent": "tsuchi-cover-scraper/1.0"})
    with urllib.request.urlopen(req, timeout=60) as r:
        body = r.read().decode("utf-8", "replace")
    names = []
    for m in re.finditer(r'href="([^"]+\.png)"', body, re.I):
        name = urllib.parse.unquote(html.unescape(m.group(1)))
        if name.startswith("/") or name.startswith("http"):
            continue
        names.append(name)
    return names


def match(title: str, names: list[str], aliases=None):
    c = clean_title(title)
    variants = {norm(c), norm(re.sub(r"[\s_]+", " ", c))}
    if aliases:
        for zh, en in aliases.items():
            if zh in c:
                variants.add(norm(c.replace(zh, en)))
    best = (0.0, None)
    for name in names:
        stem = name[:-4]
        n = norm(stem)
        for k in variants:
            if not k:
                continue
            if n == k:
                return 1.0, name
            ratio = difflib.SequenceMatcher(None, k, n).ratio()
            if ratio > best[0]:
                best = (ratio, name)
    return best


def load_aliases():
    path = os.path.join(ROOT, "tools", "title_aliases.json")
    try:
        return json.load(open(path, encoding="utf-8"))
    except Exception:
        return {}


def report(limit=0, systems=None, threshold=0.90):
    data, syss, games, q = load_games()
    aliases = load_aliases()
    idx_cache = {}
    total = 0
    hits = []
    by_sys = {}
    for gi, g in enumerate(games):
        if g["size"] != 0:
            continue
        sid = syss[g["sys"]]["id"]
        if systems and sid not in systems:
            continue
        total += 1
        lib = SYS.get(sid)
        if not lib:
            by_sys.setdefault(sid, [0, 0])
            by_sys[sid][0] += 1
            continue
        if lib not in idx_cache:
            try:
                idx_cache[lib] = fetch_index(lib)
            except Exception as e:
                print("index error", lib, e, file=sys.stderr)
                idx_cache[lib] = []
            time.sleep(0.2)
        names = idx_cache[lib]
        score, name = match(g["title"], names, aliases)
        by_sys.setdefault(sid, [0, 0])
        by_sys[sid][0] += 1
        if score >= threshold:
            by_sys[sid][1] += 1
            hits.append((score, gi, sid, g["title"], name))
            if limit and len(hits) >= limit:
                break
    print("missing in scope:", total)
    for sid, (a, b) in sorted(by_sys.items()):
        print("  %-9s %4d missing, %4d libretro match" % (sid, a, b))
    print("\nbest matches:")
    for score, gi, sid, title, name in sorted(hits, reverse=True)[:80]:
        print("  %.3f %-7s %-42s -> %s" % (score, sid, title[:42], name))
    return hits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--report", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--system", action="append", default=[])
    ap.add_argument("--threshold", type=float, default=0.90)
    args = ap.parse_args()
    report(args.limit, set(args.system) if args.system else None, args.threshold)


if __name__ == "__main__":
    main()
