#!/usr/bin/env python3
# Generate H700 launcher data + cover pack on the device.
# Usage: python3 gen_assets.py [--roms /mnt/sdcard/Roms] [--out /mnt/sdcard/tsuchi] [--src /mnt/data/tsuchi/src]
import os, sys, struct, json, time, shutil
from PIL import Image

ROMS = "/mnt/sdcard/Roms"
OUT = "/mnt/sdcard/tsuchi"
SRC = "/mnt/data/tsuchi/src"

# id, chinese name, icon file, libretro core, launch type, priority
SYSTEMS = [
    ("FC",        "红白机",        "FC.png",        "fceumm_libretro.so",              0, 100),
    ("SFC",       "超任",          "SFC.png",       "snes9x2005_plus_libretro.so",     0, 99),
    ("GBA",       "GBA",           "GBA.png",       "mgba_libretro.so",                0, 98),
    ("MD",        "世嘉MD",        "MD.png",        "genesis_plus_gx_libretro.so",     0, 97),
    ("PS",        "PlayStation",   "PS.png",        "pcsx_rearmed_libretro.so",        0, 96),
    ("GBC",       "GBC",           "GBC.png",       "gambatte_libretro.so",            0, 95),
    ("GB",        "Game Boy",      "GB.png",        "gambatte_libretro.so",            0, 94),
    ("NDS",       "NDS",           "NDS.png",       "drastic",                         1, 93),
    ("PSP",       "PSP",           "PSP.png",       "PPSSPPSDL",                       2, 92),
    ("NEOGEO",    "NeoGeo",        "NEOGEO.png",    "fbalpha2012_libretro.so",         0, 91),
    ("CPS1",      "CPS1",          "CPS1.png",      "fbalpha2012_libretro.so",         0, 90),
    ("CPS2",      "CPS2",          "CPS2.png",      "fbalpha2012_libretro.so",         0, 90),
    ("CPS3",      "CPS3",          "CPS3.png",      "fbalpha2012_libretro.so",         0, 89),
    ("MAME",      "MAME",          "MAME.png",      "mame2003_xtreme_libretro.so",     0, 88),
    ("FBNEO",     "街机",          "FBNEO.png",     "fbalpha2012_libretro.so",         0, 87),
    ("PCE",       "PC Engine",     "PCE.png",       "mednafen_pce_fast_libretro.so",   0, 86),
    ("SMS",       "世嘉SMS",       "SMS.png",       "genesis_plus_gx_libretro.so",     0, 85),
    ("GG",        "Game Gear",     "GG.png",        "genesis_plus_gx_libretro.so",     0, 84),
    ("WS",        "WonderSwan",    "WSC.png",       "mednafen_wswan_libretro.so",      0, 83),
    ("NGP",       "NeoGeo Pocket", "NGP.png",       "mednafen_ngp_libretro.so",        0, 82),
    ("PICO",      "PICO-8",        "PICO.png",      "fake08_libretro.so",              0, 81),
    ("PORTS",     "独立游戏",      "PORTS.png",     "",                                3, 80),
    ("N64",       "N64",           "N64.png",       "parallel_n64_libretro.so",        0, 79),
    ("DREAMCAST", "DC",            "DREAMCAST.png", "flycast_libretro.so",             4, 78),
    ("SATURN",    "Saturn",        "SATURN.png",    "yabasanshiro_libretro.so",        5, 77),
    ("VARCADE",   "竖屏街机",      "VARCADE.png",   "fbneo_libretro.so",               0, 76),
    ("A2600",     "Atari 2600",    "A2600.png",     "stella2014_libretro.so",          0, 75),
    ("VB",        "Virtual Boy",   "VB.png",        "mednafen_vb_libretro.so",         0, 74),
    ("GW",        "Game&Watch",    "GW.png",        "gw_libretro.so",                  0, 73),
    ("LYNX",      "Lynx",          "LYNX.png",      "handy_libretro.so",               0, 72),
    ("MSX",       "MSX",           "MSX.png",       "bluemsx_libretro.so",             0, 71),
    ("A800",      "Atari 800",     "a800.png",      "atari800_libretro.so",            0, 70),
    ("A5200",     "Atari 5200",    "a52.png",       "a5200_libretro.so",               0, 69),
    ("AMIGA",     "Amiga",         "amiga.png",     "puae_libretro.so",                0, 68),
    ("ATARIST",   "Atari ST",      "atarist.png",   "hatari_libretro.so",              0, 67),
    ("C64",       "C64",           "c64.png",       "vice_x64_libretro.so",            0, 66),
    ("DOS",       "DOS",           "dos.png",       "dosbox_pure_libretro.so",         0, 65),
    ("OPENBOR",   "OpenBOR",       "openbor.png",   "",                                6, 64),
    ("EASYRPG",   "RPG制作大师",   "easyrpg.png",   "easyrpg_libretro.so",             0, 63),
    ("SCUMMVM",   "ScummVM",       "scummvm.png",   "scummvm_libretro.so",             0, 62),
]
SYS_BY_ID = {s[0]: s for s in SYSTEMS}

SKIP_EXT = {".txt",".xml",".db",".dat",".cfg",".ini",".log",".bak",".sav",".srm",".state",".auto",".opt",".json",".csv",".tsv",".ttf",".jpg",".jpeg",".bmp",".gif",".mp4",".avi",".mkv",".pdf",".png"}
ROM_EXT = {".zip",".7z",".rar",".nes",".smc",".sfc",".fig",".swc",".md",".gen",".smd",".bin",".gba",".gbc",".gb",".psx",".cue",".chd",".pbp",".iso",".img",".nds",".n64",".z64",".v64",".pce",".sgx",".sms",".gg",".ws",".wsc",".ngp",".ngc",".col",".a26",".a52",".a78",".atr",".xex",".d64",".t64",".prg",".crt",".dsk",".adf",".adz",".ipf",".st",".stx",".msa",".dim",".m3u",".sh",".dge",".pak",".p8",".scummvm",".exe",".bat",".conf",".lua",".32x",".vb",".lnx",".lyx"}

def log(*a):
    print(*a, flush=True)

def fit_cover(path):
    try:
        im = Image.open(path)
        im.load()
        if im.mode in ("RGBA","LA") or (im.mode=="P" and "transparency" in im.info):
            im = im.convert("RGBA")
            bg = Image.new("RGBA", im.size, (24,25,30,255))
            bg.alpha_composite(im)
            im = bg.convert("RGB")
        else:
            im = im.convert("RGB")
        w,h = im.size
        s = min(300.0/w, 340.0/h)
        nw,nh = max(1,int(w*s+0.5)), max(1,int(h*s+0.5))
        im = im.resize((nw,nh), Image.LANCZOS)
        # average accent, biased away from pure black/white
        small = im.resize((8,8), Image.BOX)
        px = list(small.getdata())
        r = sum(p[0] for p in px)//len(px); g=sum(p[1] for p in px)//len(px); b=sum(p[2] for p in px)//len(px)
        # lift very dark accents
        mx=max(r,g,b)
        if mx < 48:
            r,g,b = r*3+30,g*3+30,b*3+30
            mx=max(r,g,b)
        if mx>0:
            r=min(255,r*180//mx); g=min(255,g*180//mx); b=min(255,b*180//mx)
        return im, (r<<16)|(g<<8)|b
    except Exception as e:
        return None, None

def match_cover(imgs, stem):
    p = imgs.get(stem)
    if p: return p
    p = imgs.get(stem.lower())
    if p: return p
    # prefix variants: "1942 [..]" or "1942 (...)"
    cands=[]
    for k,v in imgs.items():
        if k.startswith(stem+" ") or k.startswith(stem+"[") or k.startswith(stem+"("):
            cands.append((len(k),v))
    if cands:
        cands.sort(); return cands[0][1]
    return None

def main():
    global ROMS, OUT, SRC
    args=sys.argv[1:]
    for i,a in enumerate(args):
        if a=="--roms" and i+1<len(args): ROMS=args[i+1]
        if a=="--out" and i+1<len(args): OUT=args[i+1]
        if a=="--src" and i+1<len(args): SRC=args[i+1]
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(os.path.join(OUT,"icons"), exist_ok=True)
    log("ROMS",ROMS,"OUT",OUT,"SRC",SRC)
    if not os.path.isdir(ROMS):
        log("ERROR: ROMS not found"); return 1
    # copy icons + textures + font
    for d in ("icons","tex"):
        os.makedirs(os.path.join(OUT,d), exist_ok=True)
    for s in SYSTEMS:
        icon=s[2]
        for cand in (os.path.join(SRC,"sys",icon), os.path.join(SRC,"icons",icon)):
            if os.path.exists(cand):
                shutil.copy(cand, os.path.join(OUT,"icons",icon)); break
    for n in ("back5.png","brick_selected.png","brick_unselect.png","brick_shadow.png","brick_up_overlay.png"):
        p=os.path.join(SRC,"tex",n)
        if os.path.exists(p): shutil.copy(p, os.path.join(OUT,"tex",n))
    for n in ("font.ttf","big.ttf"):
        p=os.path.join(SRC,n)
        if os.path.exists(p): shutil.copy(p, os.path.join(OUT,n))
    # collect systems/games
    systems=[]; games=[]; pack=open(os.path.join(OUT,"covers.pack"),"wb")
    pack_off=0; total_cov=0; matched=0; t0=time.time()
    for sid,name,icon,core,ltype,prio in SYSTEMS:
        d=os.path.join(ROMS,sid)
        if not os.path.isdir(d): continue
        imgs={}
        idir=os.path.join(d,"Imgs")
        if os.path.isdir(idir):
            for f in os.listdir(idir):
                stem,ext=os.path.splitext(f)
                if ext.lower() in (".png",".jpg",".jpeg"):
                    imgs.setdefault(stem,os.path.join(idir,f))
                    imgs.setdefault(stem.lower(),os.path.join(idir,f))
        files=[]
        for f in sorted(os.listdir(d), key=lambda x: x.lower()):
            p=os.path.join(d,f)
            if not os.path.isfile(p): continue
            stem,ext=os.path.splitext(f)
            e=ext.lower()
            if e in SKIP_EXT: continue
            if sid=="PORTS":
                if e not in (".sh",".dge",".elf"): continue
            elif sid=="PICO":
                if e not in (".png",".p8"): continue
            elif e not in ROM_EXT:
                continue
            files.append((stem,f))
        if not files: continue
        sys_index=len(systems)
        first=len(games)
        for stem,f in files:
            cp=match_cover(imgs,stem)
            off=size=0; cw=ch=0; accent=0x2a3340
            if cp:
                im,accent=fit_cover(cp)
                if im is not None:
                    import io
                    buf=io.BytesIO()
                    im.save(buf,"JPEG",quality=80,optimize=True)
                    data=buf.getvalue()
                    off=pack_off; size=len(data); cw,ch=im.size
                    pack.write(data); pack_off+=len(data); total_cov+=1
            games.append({"sys":sys_index,"title":stem,"rom":os.path.join(d,f),"off":off,"size":size,"w":cw,"h":ch,"accent":accent})
        systems.append({"id":sid,"name":name,"icon":icon,"core":core,"ltype":ltype,"first":first,"count":len(games)-first,"accent":0x2a3340})
        log(f"{sid}: {len(files)} games, covers so far {total_cov}, pack {pack_off/1048576:.1f} MiB")
    pack.close()
    # write games.bin
    with open(os.path.join(OUT,"games.bin"),"wb") as f:
        f.write(b"EMBR1\0\0\0")
        f.write(struct.pack("<IIII",1,len(systems),len(games),0))
        for s in systems:
            f.write(s["id"].encode("utf-8")[:23].ljust(24,b"\0"))
            f.write(s["name"].encode("utf-8")[:63].ljust(64,b"\0"))
            f.write(s["icon"].encode("utf-8")[:63].ljust(64,b"\0"))
            f.write(struct.pack("<IIII",s["first"],s["count"],s["accent"],0))
            f.write(s["core"].encode("utf-8")[:63].ljust(64,b"\0"))
            f.write(struct.pack("<III",s["ltype"],0,0))
        for g in games:
            f.write(struct.pack("<IIIIHHII",g["sys"],0,g["off"],g["size"],g["w"],g["h"],g["accent"],0))
            f.write(g["title"].encode("utf-8")[:127].ljust(128,b"\0"))
            f.write(g["rom"].encode("utf-8")[:255].ljust(256,b"\0"))
    log(f"DONE systems={len(systems)} games={len(games)} covers={total_cov} pack={pack_off/1048576:.1f} MiB time={time.time()-t0:.0f}s")
    return 0

if __name__=="__main__":
    sys.exit(main())
