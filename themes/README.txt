TsuchiOS launcher themes
========================

Every .txt file in this folder (except README.txt and store.txt) is a colour
theme, listed after the two built-in ones (石墨 Graphite, 深蓝 Navy) in file
name order. A folder containing theme.txt is also a theme (that is what an
imported zip becomes). Up to 24 themes are loaded in total.

Theme packages can be managed from Settings → Theme manager:
  - a .zip in this folder with theme.txt at the root or inside one folder;
    A imports it into this folder and applies it;
  - store.txt lines "Name|https://.../theme.zip" show a download row (the
    launcher fetches the zip only when you press A);
  - an online catalog: put "catalog=https://.../themes.json" in
    <config>/theme-store.conf (or themes/theme-store.conf), then Y fetches it
    into <config>/theme-catalog.json. The JSON is
    {"themes":[{"name","author","version","url","image"}]} (or {"entries":...}).
    Each entry gets a WEB row; A downloads that zip and imports it. Y re-fetches;
    without a cached catalog the list works exactly as before.

One "key=value" per line; # starts a comment. Colours are #rrggbb. Any key
you leave out keeps its Graphite value, so a theme can be a handful of lines.

  name         theme name in Chinese (default: the file name)
  name_en      theme name in English (default: name)

  text         main text
  dim          secondary text, inactive icons
  accent       selection, highlights, progress bars
  accent2      second highlight (the "favorites only" tag)

  bg_top       background gradient, top
  bg_bottom    background gradient, bottom
  glow         soft highlight at the top of the screen

  tile_top     app tiles, top of the gradient
  tile_bottom  app tiles, bottom
  card_top     placeholder card for games without cover art, top
  card_bottom  placeholder card, bottom

  background   a PNG/JPG in this folder (file name only), drawn behind
               everything, scaled to cover the screen and darkened toward
               bg_bottom so text stays readable
  font         a TTF in this folder (file name only, or an absolute path).
               Leave it out for the launcher's normal font. A bad file is
               logged and the current font stays.
  sound        a sound-pack folder under <card>/tsuchi/sfx/ (e.g. "soft").
               It must contain nav/confirm/back/error.wav; leave it out for
               the default pack. A missing pack falls back to the default.
  icons        icon pack chosen with the theme: classic, material,
               phosphor or lucide (the user can still change it after)

Keep text readable on bg_top/bg_bottom: the launcher draws on a 720x720 LCD
with no backlight tricks, so contrast matters more than on a phone.
