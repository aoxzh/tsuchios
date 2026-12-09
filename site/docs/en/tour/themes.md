# Themes

A theme is a text file. It can set colours, a background image, an icon pack,
a font, and a sound pack. It cannot change the layout. Two themes ship with
the launcher (石墨 / Graphite, and 深蓝 / Navy). 抹茶 and 樱 are examples
that include a background.

**Settings → 主题** flips the colour preset. **Settings → 图标** flips the
icon pack without changing colours: Classic, Material, Phosphor, Lucide.

`osctl themes` lists the same order the launcher uses: the two built-in
themes, then `*.txt` files, then folders that contain `theme.txt`. Each line
is `index<TAB>id<TAB>name<TAB>english<TAB>accent`. The index is what
`osctl settings set theme N` applies. It does not change the current theme.

## Theme manager

**Settings → 主题管理** (`osctl ui screen themes`):

- Scans theme folders and zips you placed on the card.
- **A** imports and applies one.
- A `store.txt` of `Name|https://...` lines lists URLs you chose to download.
- `theme-store.conf` can set `catalog=` to a JSON index. **Y** fetches that index and caches it. Entries show up as web items. **A** downloads and installs one.

There is no TsuchiOS-hosted theme shop and no search across the internet.
You point the file at a catalog you trust. The download is a zip with
`theme.txt` at the root or in one top-level folder.

## Making one

`themes/*.txt` is `key=#rrggbb` plus a few path keys (`background`, `font`,
`sound`, `icons`). The repository file `docs/themes.md` is the key list.
Drop the folder or the zip where the theme manager scans, then import it
on the device.

A broken font file is ignored. The launcher keeps the previous face rather
than drawing an empty UI.

## Boot logo

The boot animation is the TsuchiOS mark (the character 土 in a clay-coloured
tile) for about 1.5 seconds. **Settings → 开机动画** turns it off. Replacing
the logo art is a pack change, not a theme key.
