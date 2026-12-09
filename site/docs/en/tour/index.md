# Grand Tour

The launcher is one 720×720 screen at a time. A footer on the game list says
what the buttons do. Other pages put the same reminder on the last line.

```text
boot
  └─ Home (game list)
        ├─ L1 / R1     previous / next section (Recent, collections, systems)
        ├─ L2 / R2     previous / next letter
        ├─ ← →         page     ↑ ↓ one row
        ├─ A           play     X options     Y search
        ├─ B           Apps
        ├─ SELECT      random game in this list
        └─ START       Settings
```

The [tour map](map.md) is the index: every page, one line, and the button or
`osctl` command that opens it. The rest of this tour is the long version.

| If you want to… | Read |
|---|---|
| Find and start a game | [Home and games](home.md) |
| See the icon grid and the app list | [Apps](apps.md) |
| Change how the device behaves | [Settings](settings.md) |
| Sleep, shut down, or stop a game | [Power](power.md) |
| Join Wi-Fi, pair Bluetooth, or turn SSH off | [Network and SSH](network.md) |
| Change colours, icons, font, sounds | [Themes](themes.md) |
| Group games yourself | [Collections](collections.md) |
| Move saves to a computer | [Save sharing](saves.md) |
| Pause, save, or see the HUD | [In-game](ingame.md) |
| Let an agent drive the device | [Agent control](agent.md) |
| Look up a button | [Hotkeys](../hotkeys.md) |

## Language

**Settings → 语言** switches the launcher between 中文 and English. The
string table is a file (`lang/en.txt`). This guide has the same split: use the
language menu in the header.

## Two cards, one library

The launcher scans `Roms/<SYSTEM>/` on both cards. A multi-disc `.m3u`, `.cue`,
or `.gdi` hides the side files and shows one row. Covers come from the bundled
`covers.pack` or from `Imgs/<name>.png` next to the ROM.
