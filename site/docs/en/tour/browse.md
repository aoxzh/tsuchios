# Folder browser

**Apps → 应用 → 目录** (`osctl ui screen browse`) walks the ROM cards one
folder at a time. It is not the stock file manager, and it does not leave
`Roms/`.

```text
目录                         GBA
  disc/                      文件夹
  alpha.gba
> Zelda.gba
A Open   ↑↓ Move   B Back
```

| Button | Action |
|---|---|
| Up / Down | Move. Left / right jump ten rows. |
| A on a folder | Open it. |
| A on a file | Start it. A file in a subfolder uses the system folder's core (the directory right under `Roms/`). A notes file is refused. Indexed games still go through the normal launch, including history. |
| B | Up one folder. From the system list, back to Apps. |

`APPS` and `System Volume Information` are skipped, same as the game scan.
If a folder has more than 300 names, the screen shows the first 300.

The home list stays one level deep unless **Settings → 扫描子目录** is on. That setting indexes two extra folder levels (not `Imgs`, `media`, or `saves`) on the next launch, and drops the scan cache so the new tree is actually read. Default is off, so boot stays the fast one-level scan.
