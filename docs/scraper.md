# 在线元数据刮削（可选）

TsuchiOS 默认用离线元数据（`gamelist.xml` / `<rom>.txt` / 本地截图）。在线刮削是
**可选**的：配置一个返回 JSON 的接口，启动器把结果缓存回 `gamelist.xml` 和
`media/screenshots/`，之后照旧离线读取。

## 配置

编辑 `/data/tsuchi/scraper.conf`（也可以在 设置 → 在线刮削 按 X 生成模板）：

```
# %NAME% 文件名（不含扩展名）、%CRC% 文件 CRC32、%SYSTEM% 机种 id
# %SYSTEMEID% 由下面的 system.* 映射
url=https://api.screenscraper.fr/api2/jeuInfos.php?devid=DEV&devpassword=PASS&softname=tsuchi&output=json&ssid=USER&sspassword=PASS&romnom=%NAME%&crc=%CRC%&systemeid=%SYSTEMEID%

# 可选：额外 HTTP 头
header=

# ScreenScraper 的 systemeid
system.FC=3
system.SFC=4
system.GB=9
system.GBC=10
system.GBA=12
system.MD=1
system.PS=57
```

- 没有内置账号；ScreenScraper 的 `devid/devpassword/ssid/sspassword` 需要自己申请。
- 任何其它返回 JSON 的服务也可以，只要字段是 `name/description/genre/developer/
  publisher/release/rating/players/image/video`；也支持 ScreenScraper 的
  `response.jeu.noms[].text`、`synopsis[].text`、`genres`、`developpeur`、
  `editeur`、`dates`、`note`、`joueurs`、`medias[].url` 形状。
- `image` 会下载到 `<rom目录>/media/screenshots/<名字>.<png|jpg>`；
- `video` 只写 URL 到 `gamelist.xml`，不下载；游戏详情页按 **L** 交给
  mpv/ffplay 播放（需要系统里有播放器，见 `docs/video.md`）。

## 使用

- 设置 → 在线刮削：A 刮削当前选中的游戏，X 生成配置模板。
- 游戏详情页按 **Y** 直接刮削当前游戏；成功后重新读取简介/截图。
- `osctl ui screen scrape` 也能打开这个页面。

## 测试

`tools/tests/test-scraper.sh` 用假 curl 测两种 JSON、gamelist 写入、图片落盘、
重复刮削不重复 `<game>`；不访问网络。
