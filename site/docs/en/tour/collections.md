# Collections

A collection is a named list of ROM paths. Paths, not “the 14th game”, so a
rescan does not empty it when you add a ROM above it.

You can have **eight**. They show on the home rail between Recent and the
systems. **L1 / R1** move onto them like any other section.

## Add a game

1. Highlight the game.
2. **X** → **合集**.
3. Pick a collection, or create one (the name is typed on the keyboard).

The same ROM can sit in more than one collection. Choosing it again removes it.

## From an agent

```sh
osctl collections list
osctl collections add "通勤"
osctl collections toggle "通勤" "/mnt/sdcard/Roms/GBA/game.gba"
osctl collections remove "通勤" "/mnt/sdcard/Roms/GBA/game.gba"
```

`osctl games <text>` prints `system<TAB>path`, including ROMs two folders
under the system directory. It skips `APPS`, `Imgs`, `media`, and `saves`.
Use that path. A guessed path does not match.

## Favourites are separate

A favourite is a star on the game, stored in `fav.bin`. The launcher also writes those ROM paths to `fav.txt`. `osctl fav` and the LAN status field `favourites` read that list and do not change it. **Settings → 只显示收藏**
hides everything else. The Apps tile **收藏** toggles that filter. A
collection is a named list you can land on from the rail. They are not the
same switch.

`osctl hide add "<rom path>"` drops that game from the home list, Recent, and
collections. The path is stored in `hidden.txt`. **Apps → 目录** can still
open the file. `osctl hide remove` puts it back. The LAN status field
`hidden` lists the paths and cannot change them.

## Sort

Inside a collection, **名称** is alphabetical (pinyin for Chinese titles).
**最近玩** and **玩得最久** use the same history as the rest of the library.
The Recent *section* is different: it is the history itself, newest first,
and it ignores the name sort.
