#!/usr/bin/env python3
"""Build TsuchiOS icon packs from open-source icon sets.

Every icon slot the launcher asks for (UI tiles, status bar, one per console)
is mapped to a glyph in each set; the SVG is fetched from a pinned npm release
on jsDelivr, coloured white and rasterised with rsvg-convert. The launcher tints
white (mono) icons itself, so one PNG serves selected and dimmed states.

Consoles have no logos in these sets (and logos are trademarks anyway), so
they are drawn by form factor: cartridge console, handheld (portrait or
landscape), disc console, arcade, computer, game engine, Game & Watch, floppy.
The rail labels each icon with the system ID.

    python3 tools/icons/build_icon_packs.py OUT_ASSETS_DIR [--cache DIR]

writes OUT/icons/packs/<pack>/{*.png,pack.txt,LICENSE}. Needs rsvg-convert.
"""
import argparse
import os
import re
import subprocess
import sys
import urllib.request

PACKS = {
    "material": {
        "title": "Material",
        "credit": "Material Symbols Rounded (Google), Apache License 2.0",
        "license_url": "https://cdn.jsdelivr.net/npm/@material-symbols/svg-400@0.49.0/LICENSE",
        "url": "https://cdn.jsdelivr.net/npm/@material-symbols/svg-400@0.49.0/rounded/{}.svg",
    },
    "phosphor": {
        "title": "Phosphor",
        "credit": "Phosphor Icons duotone, MIT License",
        "license_url": "https://cdn.jsdelivr.net/npm/@phosphor-icons/core@2.1.1/LICENSE",
        "url": "https://cdn.jsdelivr.net/npm/@phosphor-icons/core@2.1.1/assets/duotone/{}-duotone.svg",
    },
    "lucide": {
        "title": "Lucide",
        "credit": "Lucide, ISC License",
        "license_url": "https://cdn.jsdelivr.net/npm/lucide-static@1.77.0/LICENSE",
        "url": "https://cdn.jsdelivr.net/npm/lucide-static@1.77.0/icons/{}.svg",
    },
}

# slot -> {pack: [candidates, first that exists wins]}
def m(material, phosphor, lucide):
    as_list = lambda v: v if isinstance(v, list) else [v]
    return {"material": as_list(material), "phosphor": as_list(phosphor), "lucide": as_list(lucide)}

UI = {
    "sm_game":         m("sports_esports", "game-controller", "gamepad-2"),
    "sm_systems":      m("grid_view", "squares-four", "layout-grid"),
    "sm_search":       m("search", "magnifying-glass", "search"),
    "sm_fav":          m("star", "star", "star"),
    "sm_recent":       m("history", "clock-counter-clockwise", "history"),
    "sm_settings":     m("settings", "gear-six", "settings"),
    "sm_system":       m("terminal", "terminal-window", "square-terminal"),
    "sm_network":      m("wifi", "wifi-high", "wifi"),
    "sm_bt":           m("bluetooth", "bluetooth", "bluetooth"),
    "sm_info":         m("info", "info", "info"),
    "sm_reader":       m("menu_book", "book-open", "book-open"),
    "sm_apps":         m("apps", "dots-nine", ["blocks", "layout-grid"]),
    "sm_power":        m("power_settings_new", "power", "power"),
    "sm_store":        m("storefront", "storefront", "store"),
    "sm_retroarch":    m("rocket_launch", "rocket-launch", "rocket"),
    "sm_ppsspp":       m("mobile_landscape", "device-mobile@rot90", "smartphone@rot90"),
    "sm_music":        m("music_note", "music-notes", "music"),
    "sm_video":        m("movie", "film-strip", "film"),
    "sm_ebook":        m("auto_stories", "book-bookmark", ["book-marked", "book"]),
    "sm_pdf":          m("picture_as_pdf", "file-pdf", "file-text"),
    "sm_files":        m("folder", "folder", "folder"),
    "sm_bili":         m("live_tv", "television", "tv"),
    "ap_image":        m("screenshot_monitor", "camera", "camera"),
    "status_wifi":     m("wifi", "wifi-high", "wifi"),
    "status_wifi_off": m("wifi_off", "wifi-slash", "wifi-off"),
    "status_bt":       m("bluetooth", "bluetooth", "bluetooth"),
    "default":         m("category", "cube", "box"),
}

FORM = {
    "cart":      m(["videogame_asset", "sports_esports"], "game-controller", ["gamepad", "gamepad-2"]),
    "hand_port": m(["mobile", "mobile_2"], "device-mobile", "smartphone"),
    # "@rot90": the portrait device glyph turned on its side (no landscape glyph in the set)
    "hand_land": m("mobile_landscape", "device-mobile@rot90", "smartphone@rot90"),
    "disc":      m("album", "disc", ["disc-3", "disc"]),
    "arcade":    m("joystick", "joystick", "joystick"),
    "computer":  m("computer", "desktop", "monitor"),
    "engine":    m("extension", "puzzle-piece", "puzzle"),
    "watch":     m("watch", "watch", "watch"),
    "floppy":    m("save", "floppy-disk", "save"),
}
SYSTEMS = {
    "cart": "FC SFC MD N64 PCE SMS A2600 A5200 A7800 SEGA32X VB".split(),
    "hand_port": "GB GBC NGP WS POKE".split(),
    "hand_land": "GBA GG LYNX PSP NDS".split(),
    "disc": "PS SATURN DREAMCAST MDCD NEOCD".split(),
    "arcade": "NEOGEO CPS1 CPS2 CPS3 MAME FBNEO VARCADE ATOMISWAVE NAOMI PGM2".split(),
    "computer": "MSX A800 AMIGA ATARIST C64 DOS".split(),
    "engine": "PORTS OPENBOR EASYRPG SCUMMVM PICO".split(),
    "watch": ["GW"],
    "floppy": ["FDS"],
}
# Icon file names the launcher's system table uses (src/data.c SYS_TABLE).
SYS_FILE = {"WS": "WSC", "A800": "a800", "A5200": "a52", "A7800": "a7800", "AMIGA": "amiga",
            "ATARIST": "atarist", "C64": "c64", "DOS": "dos", "OPENBOR": "openbor",
            "EASYRPG": "easyrpg", "SCUMMVM": "scummvm", "SEGA32X": "32x", "ATOMISWAVE": "atomiswave",
            "NAOMI": "naomi", "NEOCD": "neocd", "PGM2": "pgm2", "POKE": "poke"}


def fetch(url, cache):
    path = os.path.join(cache, re.sub(r"[^A-Za-z0-9._-]", "_", url.split("//", 1)[1]))
    if os.path.exists(path):
        return open(path, "rb").read() if os.path.getsize(path) else None
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "tsuchios-icon-build"})
        data = urllib.request.urlopen(req, timeout=30).read()
    except Exception:
        data = b""
    open(path, "wb").write(data)
    return data or None


def rotate90(svg):
    """Wrap the drawing in a 90-degree turn about the viewBox centre."""
    s = svg.decode("utf-8")
    vb = re.search(r'viewBox="([-\d.]+)[ ,]+([-\d.]+)[ ,]+([-\d.]+)[ ,]+([-\d.]+)"', s)
    x, y, w, h = (float(v) for v in vb.groups())
    cx, cy = x + w / 2, y + h / 2
    open_end = s.index(">", s.index("<svg")) + 1
    close = s.rindex("</svg>")
    s = s[:open_end] + '<g transform="rotate(90 %g %g)">' % (cx, cy) + s[open_end:close] + "</g>" + s[close:]
    return s.encode("utf-8")


def whiten(svg, pack):
    s = svg.decode("utf-8")
    s = s.replace("currentColor", "#ffffff")
    if pack == "material":                       # no colour attribute at all: default black
        s = re.sub(r"<svg\b", '<svg fill="#ffffff"', s, count=1)
    return s.encode("utf-8")


def rasterise(svg, out_png, size, cache):
    tmp = os.path.join(cache, "tmp.svg")
    open(tmp, "wb").write(svg)
    subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-o", out_png, tmp], check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--cache", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "work", "icon-cache"))
    ap.add_argument("--size", type=int, default=128)
    args = ap.parse_args()
    os.makedirs(args.cache, exist_ok=True)

    slots = dict(UI)
    for form, ids in SYSTEMS.items():
        for sid in ids:
            slots[SYS_FILE.get(sid, sid)] = FORM[form]

    missing = []
    for pack, meta in PACKS.items():
        out = os.path.join(args.out, "icons", "packs", pack)
        os.makedirs(out, exist_ok=True)
        for slot, cands in sorted(slots.items()):
            svg = None
            for name in cands[pack]:
                base, _, mod = name.partition("@")
                svg = fetch(meta["url"].format(base), args.cache)
                if svg:
                    if mod == "rot90":
                        svg = rotate90(svg)
                    break
            if not svg:
                missing.append("%s/%s (%s)" % (pack, slot, ", ".join(cands[pack])))
                continue
            rasterise(whiten(svg, pack), os.path.join(out, slot + ".png"), args.size, args.cache)
        lic = fetch(meta["license_url"], args.cache) or b""
        open(os.path.join(out, "LICENSE"), "wb").write(lic)
        open(os.path.join(out, "pack.txt"), "w", encoding="utf-8").write(
            "name=%s\ncredit=%s\n" % (meta["title"], meta["credit"]))
        print("%-9s %3d icons -> %s" % (pack, len(os.listdir(out)) - 2, out))
    if missing:
        print("MISSING:\n  " + "\n  ".join(missing))
        sys.exit(1)


if __name__ == "__main__":
    main()
