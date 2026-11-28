# 主题包与在线目录

## 目录

- 主题根目录：`<assets>/themes/`
  - 内置：石墨、深蓝（编译进启动器）
  - 本地文件：`<themes>/*.txt`（`theme.txt` 格式，见 `themes/README.txt`）
  - 文件夹主题：`<themes>/<名字>/theme.txt`（背景/字体相对该目录）
  - 主题包：`<themes>/*.zip` / `*.tsutheme`，A 导入到 `<themes>/<包名>/` 并立即应用
- 上限 24 个主题；`README.txt` / `store.txt` 不会被当成主题。

## 配置

`<config>/theme-store.conf`（或 `<assets>/themes/theme-store.conf`）：

```
catalog=https://example.com/tsuchi-themes.json
```

只有 `catalog=` 这一项是给在线目录用的。`store.txt` 的 `名字|https://...zip`
仍然可用，两者可以同时存在。

## 在线目录 JSON

```json
{
  "themes": [
    {
      "name": "Neon Nights",
      "author": "kim",
      "version": "1.2",
      "description": "pink glow",
      "url": "https://example.com/neon.zip",
      "image": "https://example.com/neon.png"
    }
  ]
}
```

- 顶层键也可以是 `entries` / `items`；没有名字时用 zip 文件名。
- `url` 必须是 `http://` 或 `https://`；其它（`file://`、相对路径）会被忽略。
- `image` 目前只解析并保留，列表里不下载预览图。

## 使用

- 设置 → **主题管理** / 应用列表 → 主题管理 / `osctl ui screen themes`
- **Y**：按 `catalog=` 拉取 JSON，写入 `<config>/theme-catalog.json` 缓存；
  下载失败时保留旧缓存。
- 目录条目以 **WEB** 行显示 `作者 · 版本`；**A** 下载 zip 到
  `<themes>/<安全包名>.zip`，走原来的导入逻辑（zip-slip / 符号链接 / 缺
  `theme.txt` 都会被拒绝），成功后应用。
- 缓存存在时，离线也能看到目录条目；此时 A 会尝试下载，失败只提示，不改主题。

## 测试

`tools/tests/test-themes.sh`：

- 主机：zip 导入、坏包/zip-slip/符号链接拒绝、store 行解析、目录 JSON
  解析（含 XSS/转义/空名字/`file://` 过滤）、假 curl 拉取 + 缓存 + 再读；
- qemu：主题管理页列出 3 主题 + 1 zip + 1 store + 2 目录条目并截图。
