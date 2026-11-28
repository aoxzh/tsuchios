# 0005 — UI screens stay in one composition root for now

## Context

`src/ui.c` is the largest module (about 3.7k lines). It contains the screen
draw functions, the event loop, the private drawing vocabulary (palette,
headers, rows, sliders, toasts), app launching and the state JSON writer.
Every screen reads and writes the shared `App` struct.

A screen-per-file split looks tidy, but most draw functions call ten to twenty
private helpers (`pal`, `page_header`, `draw_text`, `sel_row`, `draw_scrollbar`,
`fill_round`, ...) and mutate shared screen state. Extracting one screen means
either exposing that internal vocabulary as a public API or passing a context
struct through every call. Both move complexity into call sites; neither makes
a single screen independently testable without a fake canvas and a fake `App`.

The deletions already done in this cleanup (screen registry, path helpers,
power/app/core ownership) removed the duplicate *facts*. The remaining bulk is
the composition itself, which is cohesive: one event loop, one redraw policy,
one state object.

## Decision

Keep `ui.c` as the composition root until a screen can be extracted **with a
contract that earns its keep**, not just to reduce a line count. The first
candidate is a screen that (a) owns a self-contained state machine, (b) can be
driven headlessly with a small context, and (c) has its own tests.

Preconditions for the first split:

1. A small `ui_ctx` (canvas, palette, input event, screen state) exists and is
   passed explicitly; no new screen may reach into `App` for another screen's
   fields.
2. The screen has a headless test that renders a frame or drives one event
   without a real framebuffer.
3. The extracted file deletes the old code in the same commit; no wrapper
   forwarding layer.

Until then, new work goes into the owning domain module (`screens.c`,
`util.c`, `data.c`, `sysconf.c`, ...), not into another screen switch.

## Consequences

- The composition root stays large, but it is one cohesive thing with one
  event loop, not several parallel implementations of the same screen.
- The parts that *can* be shared and tested (names, paths, discovery, settings,
  persistence) have already left `ui.c`.
- A future split is a deliberate, test-first change, not a directory move.

## Addendum — the first splits

The safe seams were taken in the same cleanup: `ui_draw.c` owns the shared
drawing vocabulary, and `ui_books.c`, `ui_ssh.c`, `ui_bt.c`, `ui_net.c`,
`ui_ai.c` and `ui_info.c` own self-contained pages. `ui_internal.h` is the
subsystem-private contract, not an OS API. `tools/tests/test-screens-smoke.sh`
renders all 30 registered pages offscreen, so a moved draw function that no
longer produces a frame is caught without hardware.

Settings, themes and the game-specific pages still live in `ui.c`: their
action helpers (`theme_select`, `led_refresh`, `info_load`, the `opt_*`
family) are still shared with the event loop. They move only when those
helpers get an explicit owner, not by copying them into a new file.
