# Grand Tour

TsuchiOS renders one focused 720×720 screen at a time, with keycap button prompts anchored along the bottom of every page so you never have to guess what a button does.

```text
Boot
  └─ Home (Game list)
        ├─ L1 / R1     Previous / next section (Recent, collections, systems)
        ├─ L2 / R2     Previous / next letter
        ├─ ← →         Page up / down     ↑ ↓ Move one row
        ├─ A           Play               X Game options     Y Search
        ├─ B           Apps grid
        ├─ SELECT      Random game in current list
        └─ START       Settings
```

If you just want a quick cheat sheet of every screen and its `osctl` command, jump straight to the [Tour map](map.md). Otherwise, pick a topic below:

| What you want to do | Page |
|---|---|
| Browse, search, and launch games | [Home and games](home.md) |
| Explore the Apps grid and built-in tools | [Apps](apps.md) |
| Customize device behavior and options | [Settings](settings.md) |
| Manage sleep, shutdown, and power hotkeys | [Power](power.md) |
| Set up Wi-Fi, Bluetooth, and SSH | [Network and SSH](network.md) |
| Switch colors, icon packs, fonts, and themes | [Themes](themes.md) |
| Organize games into custom lists | [Collections](collections.md) |
| Transfer saves over your local network | [Save sharing](saves.md) |
| Use the pause menu, save states, and HUD | [In-game](ingame.md) |
| Control the handheld from an AI agent | [Agent control](agent.md) |
| Look up button bindings | [Hotkeys](../hotkeys.md) |

## Language

Switch the launcher between Chinese and English anytime under **Settings → Appearance → Language**. The English translation table lives in `lang/en.txt`. You can switch this documentation site the same way using the language selector in the top bar.

## Two cards, one unified library

TsuchiOS scans `Roms/<SYSTEM>/` across both TF1 and TF2 automatically. Multi-disc playlists (`.m3u`, `.cue`, `.gdi`) hide their track/bin side files so each game appears as a single clean entry. Box art loads from `covers.pack` or per-ROM `Imgs/<name>.png` images.
