# 合集

合集是一个有名字的 ROM 路径列表。存的是路径，不是「第 14 款」，所以你在上面加了一款游戏、重新扫描之后，合集还在。

最多 **8** 个。它们出现在主页栏目里，位于「最近」和机种之间。**L1 / R1** 可以像切机种一样切到它们。

## 加入一款游戏

1. 停在那款游戏上。
2. **X** → **合集**。
3. 选一个合集，或新建一个（名字用键盘输入）。

同一个 ROM 可以在多个合集里。再选一次就是移出。

## Agent

```sh
osctl collections list
osctl collections add "通勤"
osctl collections toggle "通勤" "/mnt/sdcard/Roms/GBA/game.gba"
osctl collections remove "通勤" "/mnt/sdcard/Roms/GBA/game.gba"
```

`osctl games <文字>` 打印 `机种<TAB>路径`，包括机种目录下面两层里的 ROM。它跳过 `APPS`、`Imgs`、`media`、`saves`。用这条路径。猜的路径对不上。

## 收藏不是合集

收藏是游戏上的一颗星，存在 `fav.bin`。启动器同时把这些 ROM 路径写到 `fav.txt`。`osctl fav` 和局域网状态页的 `favourites` 读这份列表，不改它。**设置 → 只显示收藏** 会藏起其他游戏。应用里的 **收藏** 图标切换这个过滤。合集是你可以从栏目进入的命名列表。这是两个开关。

`osctl hide add "<ROM 路径>"` 把这款从游戏列表、最近和合集里拿掉，路径记在 `hidden.txt`。**应用 → 目录** 仍能打开这个文件。`osctl hide remove` 放回去。局域网状态页的 `hidden` 只列出路径，不能改。

## 排序

合集内部，**名称** 按字母（中文按拼音）。**最近玩** 和 **玩得最久** 用的是全库同一份历史。「最近」这个栏目不一样：它就是历史本身，新的在前，不按名称排。
