# 词境 WordCraft

一个跑在 **Anbernic RG CubeXX**（Allwinner H700 / StockOS MOD）上的按键式单词机。
竖屏 720×720、**没有触摸屏**，所有交互只靠十字键 + A/B/X。

词库：IELTS · TOEFL 核心 120 词（6 个主题，B1–C1），配图 + 英音 + 例句 + 记忆点。

---

## 安装

把整个 `WordCraft` 文件夹放到 SD 卡的 APPS 目录，并把列表图标放到 APPS 的 `Imgs` 里：

```
/mnt/mmc/Roms/APPS/
├── WordCraft/
│   ├── WordCraft.sh          ← 启动器（StockOS 读它）
│   ├── main.py
│   ├── Imgs/WordCraft.png    ← 备用图标
│   └── wordcraft/            ← 程序本体 + 词库 + 图片 + 音频 + 字体
└── Imgs/
    └── WordCraft.png         ← StockOS 应用列表图标（240×180，透明底）
```

然后给启动器加执行权限：

```sh
chmod +x /mnt/mmc/Roms/APPS/WordCraft/WordCraft.sh
```

重启前端（或在「应用」里刷新）即可看到 **词境 / WordCraft** 图标。
StockOS 的前端按 `APPS/Imgs/<启动脚本名>.png` 找图标；`WordCraft.sh` 对应 `WordCraft.png`。

> 如果用的是本项目的 **Ember** 前端：应用列表是编译进程序的静态表。
> `src/ui.c` 的 `INSTALLED` 已加入「词境」，图标为
> `/mnt/sdcard/ember/icons/sm_wordcraft.png`；重新构建并部署 Ember 后，
> 它会出现在「应用」列表里。

> 实际运行只需要 `WordCraft.sh`、`main.py`、`Imgs/`、`wordcraft/`（约 14 MB）。
> `.cache/`（构建缓存）、`previews/`、`tools/` 是开发用的，不用拷进卡里。

> 运行日志写在 `WordCraft/log.txt`；学习进度写在 `wordcraft/userdata/progress.json`，
> 换卡拷走这个文件就能带走记录。

依赖都已经在机器上：`python3`、`Pillow`、`SDL2`（`/usr/lib`）。
`sdl2.zip` 只是万一系统缺 PySDL2 时的兜底，会自动解压到 `wordcraft/vendor/`。

> 运行时完全离线：词库、图片、发音都在本地，不联网、不注册、不上传。
> 只有开发时重新生成素材的 `tools/build_pack.py` 会联网。
> 发音走 `aplay`；从前端应用列表启动时前端会先退出并释放音频设备。

---

## 按键

| 界面 | 十字键 | A | B | X |
|---|---|---|---|---|
| 首页 | ←→ 切换标签 | 进入 | **连按两次**退出 | — |
| 答题 | ↑↓ 选选项（循环） | 确认 | 退出本组 | 重听发音 |
| 讲解 | — | 下一题 | 回首页 | 重听发音 |
| 结算 | ←→ 选按钮 | 确认 | 回首页 | — |
| 词库 | ←→ 切筛选 · ↑↓ 滚动 | 看词卡 | 返回 | — |
| 词卡 | — | 播放发音 | 回词库 | — |
| 统计 / 设置 | ↑↓ 选行 · ←→ 调值 | 确认 | 返回 | — |

**设计前提：没有触摸。** 所以：

- 每一屏底部都有一排**实体键帽图例**（`[▲▼] 选择`、`[A] 确认`…），键位不用猜；
- 选项是**单列竖排**而不是 2×2 网格 —— 一个轴、一个确认键，方向键按错也不会点歪；
- 焦点永远有**明确的视觉态**：珊瑚色描边 + 左侧色条 + 行尾箭头，不靠悬停；
- 主按钮把键帽**画在按钮里**（`开始学习 (A)`），按钮本身就是说明书；
- 设置里的可调项在选中时才露出 `‹ ›`，一眼看出「这一行可以左右改」；
- 危险操作（重置进度）要**连按两次 A**，第一次只提示不执行。

---

## 学习机制

不是「翻卡片」，是**检索练习 + 间隔重复**：

- 每题四选一，先想再看选项，答完立刻给例句和记忆点；
- SM-2 变体排期：按「忘了 / 有点难 / 记得 / 太简单」折算成 1–5 的质量分，
  再结合**答题耗时**（≤2.5 秒算熟、>9 秒算犹豫）更新间隔与难度系数；
- 间隔 ≥21 天记作「已掌握」，首页和统计页分开统计「待复习 / 新词 / 已掌握」；
- 每天先清到期复习，再用新词补到每日目标（10/20/30/40 可调）；
- 每三题插一道**听音选词**，逼耳朵也参与记忆。

---

## 开发

不需要掌机也能看界面 —— 直接渲染 PNG：

```sh
python -m wordcraft.preview     # 输出 previews/01_home.png … 10_settings.png
```

重新生成词库 / 图片 / 音频 / 字体子集（首次会下载，之后走 `.cache/`）：

```sh
python tools/build_pack.py
```

回归测试（无需掌机）：

```sh
python tests/test_wordcraft.py
```

代码结构：

```
wordcraft/
├── app.py      状态机 + 按键路由 + 渲染循环（脏标记，静止时不重绘）
├── ui.py       全部界面（纯 Pillow，可离线预览）
├── theme.py    配色、字体、Canvas 绘图原语、线描图标
├── srs.py      间隔重复排期
├── data.py     词库加载、进度读写（原子写）、队列生成
├── input.py    evdev 直读手柄（含长按连发）
├── display.py  SDL2 全屏 + 流式纹理
├── audio.py    aplay 播放（不阻塞主循环）
└── assets/     字体子集（各 ~377KB）、SFX
```

**性能**：背景、图片、字体全部缓存；静止时零重绘，只在状态变化时渲染一帧；
渲染循环 12ms 轮询一次输入。

自动化调试可用两个环境变量：

- `WORDCRAFT_INPUT_DEVICE=/dev/input/eventN`：改读指定的 evdev 设备（例如 uinput 虚拟手柄）；
- `WORDCRAFT_FRAME_DIR=/tmp/frames`：把每次真正上屏的帧另存为 PNG，便于离屏比对。

---

## 词库与授权

- 词条释义、例句、配图、英音来自 **[Word Atlas](https://github.com/designfuchen/word-atlas)**
  （内容 CC BY 4.0，代码 MIT），已按 CEFR 级别筛选出雅思/托福常用词。
- 界面与程序代码：MIT。
- 字体：Noto Sans SC 子集（SIL OFL 1.1）+ DejaVu Sans（国际音标）。

> 词库是离线的，装好就能用，不联网、不注册、不上传任何数据。
