# Engine tree and its provenance

`engine/openbgi` is a fork of upstream OpenBGI (GPL-2.0-only,
<https://github.com/Cytlan/openbgi>) plus the handheld compatibility layer
described below. It is the engine the release runtime is built from.

    base:   0cd224b ("Move version history to CHANGELOG and link release installers")
    tree:   engine/openbgi  (src/, inc/, Makefile, tests/, tools/)

`patches/` holds the layer as a git series against that base, applied in file
order: 0001 is the original handheld layer, 0002-0004 add the ceiling for text a
game lays out into its own bitmap. The tree is what gets built.

## What the layer changes

All of it is opt-in through the environment: with nothing set the engine
behaves as upstream.

| Area | Files | Change |
|---|---|---|
| text size | `src/gfx/font.c` | `FontScale_Env` — `BGI_FONT_LOGICAL` scales every requested size once, at the point a script asks for it, so the handle the game reads back carries the same size it lays out with; `BGI_FONT_MAX_SIZE` caps the largest class (speaker names) to the height of the bitmap the game lays them into |
| glyph fit | `src/gfx/text/layout.c` | a glyph is never taller than the bitmap it is drawn into — the top of a name is not cut any more |
| line pitch | `src/gfx/window/window_text.c` | `BGI_LINE_PITCH` (50–200 %) scales the line advance: below 100 it tightens so more lines fit, above 100 it opens the lines up; `BGI_FONT_BOLD` decides whether a game's synthetic bold is forced, stripped or left alone |
| long replies | `src/wait/wait_text.c` | when a glyph would fall below the text area, the layer is scrolled by the engine's own `Window_Scroll`, so the last line stays inside the window instead of being cut |
| display | `src/os/posix/window.c`, `src/sys/display.c` | `BGI_FULLSCREEN` / `BGI_FS_SMOOTH`: scale the game frame to the panel, box filter by default |
| input | `src/sys/input.c`, `src/os/posix/events.c` | `BGI_CURSOR_FILE` puts a virtual pointer where a file says, `BGI_KEYS_ALWAYS` keeps key handling on when the game has no keyboard focus, `BGI_CLICK_VK` / `BGI_RCLICK_VK` synthesise clicks — a handheld has no mouse |

## Why not upstream directly

Upstream draws at the resolution the game was made for and expects a mouse and
a desktop-sized window. On a 640×480 handheld that leaves the dialogue too
small to read and no way to click it. The layer above is the minimum that
makes the same engine usable there; nothing in it knows about a particular
game, path or resolution.
