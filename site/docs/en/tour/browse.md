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
| A on a file | Start it when that exact path is already in the game list. The library scan only indexes files sitting in the system folder, so a ROM inside a subfolder is visible here but will say it is not in the list. |
| B | Up one folder. From the system list, back to Apps. |

`APPS` and `System Volume Information` are skipped, same as the game scan.
If a folder has more than 300 names, the screen shows the first 300.

The same tree is on the LAN page at `/library`. That page is read-only.
