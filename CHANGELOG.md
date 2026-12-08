# Changelog

## 1.1.13

- the launcher template and the example launcher read `game.env` before they choose
  the runtime: a per-game `OPENBGI_RUNTIME` used to be ignored because the variable
  was read first and the file sourced later.
- with no runtime named, the launcher picks the newest `openbgi_*` installed under
  `PortMaster/runtimes`, so a runtime update no longer needs every launcher edited.

## 1.1.12

- `OS_CursorSetPos` translates client coordinates to root ones in windowed mode,
  matching the client-relative coordinates `OS_CursorGetPos` returns.  Fullscreen
  was already correct and is unchanged.

## 1.1.11

- a click always asks the server for the pointer instead of taking the 50 ms
  cache the hover poll lives on, so a press right after a move lands where the
  pointer is; a warp drops the cache as well.
- `OS_CursorGetPos` no longer subtracts the client origin from coordinates that
  are already client relative - harmless in fullscreen, wrong for a window that
  does not sit at (0,0).

## 1.1.10

- `BGI_FONT_BOLD` keeps its old meaning: unset and `0` leave the game's choice
  alone, `1` forces the emboldening, and the new value `strip` removes it.  The
  three-state form released in 1.1.9 changed what an existing `0` did.
- the last-character overhang is now behind `BGI_TEXT_OVERHANG` and off by
  default.  The wrap upstream draws is what every other title expects; the
  overhang stays a per-game workaround for a title that appends its continue
  mark inline.
- the pointer position comes from one `XQueryPointer` against the game window,
  cached for 50 ms: the two round trips per query, the root-to-window
  translation and the extra queries from the hover poll are gone.

## 1.1.9

- the runtime's own switches and test fixtures no longer carry the name of a
  particular title: `--repair-progress`, `--chapter-menu` and neutral function
  and temporary-directory names.  The engine profile table keeps the product
  id it has always matched on; that is compatibility data, not a preference.

## 1.1.8

- the last character of a laid-out string may overhang the right limit.  The
  page-continue mark is appended right after the text; wrapping it onto a line
  of its own added a line, pushed the block past the text area and made the
  engine scroll, which cut the first line of the page.

## Unreleased

- `BGI_LINE_PITCH` accepts 50..200 now: above 100 it opens the line spacing up,
  which a game whose own line height leaves glyphs touching needs; a dialogue
  body of 15 px with a 2 px gap reads as one block.

- documentation: `BGI_FONT_BMP_MAX` also governs how wide a wrapped line turns
  out, because the game wraps by its own metrics and then clips to the bitmap.
  Too high a ceiling loses the tail of every long record; the tested title needs
  `32` on a 640x480 panel (dialogue body 16 px, name plate 15 px).

## 1.1.5

- a synthetic click now uses the pointer the X server reports, translated into
  window coordinates, instead of trusting a position cached from events. Xwayland
  delivers no motion here, so the cache stayed at the last event and every click
  landed there; the on-screen buttons below the dialogue could not be reached.
  `BGI_CURSOR_FILE` still overrides the position for host-driven automation.

## 1.1.2

- `BGI_FONT_BMP_MAX` values below 8 are ignored instead of bypassing the
  bitmap-height fit rule
- the documentation says the ceiling can also affect menus and choice lists, not
  only the dialogue history

## 1.1.1

- the ceiling from 1.1.0 applies only to blocks of bitmap text (a destination at
  least three lines tall); a single-line plate is sized for its glyph and keeps
  its size, so speaker names are not shrunk by it

## 1.1.0

- `BGI_FONT_BMP_MAX`: caps the size of text a game lays out into a bitmap of its
  own (`Text_DrawToBitmap`, i.e. dialogue history and some menus). Those screens
  reserve a line box themselves; a cell taller than that box is covered by the
  next thing the game draws, which shows up as lines reduced to a thin sliver.
  The knob is applied only on that path — windowed dialogue text is unchanged —
  and `0` restores the previous behaviour.
- the trace helpers used to isolate the defect were removed again

## 1.0.7

- the package carries `example-game/`, a filled-in port folder (launcher, `.gptk`,
  `port.json`, `gameinfo.xml`, `game.env`) to copy for a new title
- `portmaster/example-game/` in the repository shows the same files

The engine binary is unchanged from 1.0.2.

## 1.0.6

- `SHA256SUMS` covers the files that ship as release assets — the squashfs image
  and the runtime tarball. 1.0.5 also listed the two files inside that tarball,
  which are not separate assets, so `sha256sum -c` reported them as missing

The engine binary is unchanged from 1.0.2.

## 1.0.5

- `SHA256SUMS` lists the runtime binary and the descriptor with paths relative
  to `dist/`, so `sha256sum -c` works from the unpacked release; 1.0.4 wrote
  the absolute build path there and those two lines could not be checked

The engine binary is unchanged from 1.0.2.

## 1.0.4

- the build emits the runtime in the layout PortMaster sources from launchers:
  `runtimes/openbgi_<version>/openbgi.aarch64` with an `openbgi.txt` descriptor
  exporting `OPENBGI_BINARY`, `OPENBGI_GPTK` and `OPENBGI_RUN`, the same shape as
  the other runtimes under `PortMaster/runtimes`
- the launcher sources that descriptor when it is installed and only falls back
  to mounting the `libs/*.squashfs` image of earlier releases, so both installs
  keep working
- `SHA256SUMS` now also covers the runtime binary and the descriptor

The engine binary is unchanged from 1.0.2.

## 1.0.3

- the launcher template mounts the runtime version it was written against and
  accepts `OPENBGI_RUNTIME` to point at another build, instead of pinning the
  name of the first release
- README: manual installation is the documented route until the runtime is
  listed in the PortMaster catalogue; added the Xwayland requirement, the note
  that the pointer is driven by the pad, and the real behaviour of a right click
- README controls: a right click inside the text window advances the dialogue,
  a right click elsewhere opens the game's menu; the dialogue history lives in
  that menu and scrolls with Up and Down. The previous table credited L1 / R1
  with paging the history, which no title has been seen to do
- CI rejects game data by file type (`*.arc`, `*.gdb`, `*.bp`, `*.wav`,
  `*.ogg`, `*.mp3`) instead of matching the title of the reference workload,
  which had put that title into a public file

Known limitation, recorded in COMPATIBILITY.md: in the reference workload the
newest record is partly outside the history panel when it opens, and the panel's
own down control closes the history at that boundary instead of scrolling, so the
last record cannot be read in full there.

Documentation and packaging only: the engine binary is unchanged from 1.0.2.

## 1.0.2

- a wheel step is delivered through the engine's key handlers (`key_down` /
  `key_up` with the wheel keys `0x0e` / `0x0f`) instead of only setting the
  key state: before, the handler nobody registers was called and `OS_KeyState`
  was updated, so a game polling key presses never saw the wheel at all
- `SetKey` stays as well, so a game reading `OS_KeyState` directly still sees
  the wheel as held for the length of the event

No title has been observed opening its dialogue history on the wheel yet; the
delivery path is fixed, the games' own bindings are not.
## 1.0.1

Fixes from an independent review of 1.0.0, plus one root cause found while
chasing the dialogue history.

- the text layer is scrolled only for a glyph that is about to be drawn, so
  text still waiting its reveal delay no longer shifts under the reader
- a synthetic right click sends `Button3` instead of `Button1`
- the wheel feeds the engine's own wheel keys (`0x0e` / `0x0f`) as well as the
  platform handler; before, only a handler nobody registers was called, so no
  wheel step ever reached a game
- `BGI_WHEEL_UP_VK` / `BGI_WHEEL_DOWN_VK`: a pad button can stand in for the
  wheel
- the launcher stops when the runtime cannot be mounted instead of starting a
  game without an engine
- the launcher passes `OPENBGI_OPTS` to the engine and accepts a plain
  `.gptk` as well as the per-analog-sticks variants
- CI publishes the per-file `.sha256` next to `SHA256SUMS`

Still open, unchanged by this release: the dialogue history has not been
observed opening on a real title (see `COMPATIBILITY.md`).

## 1.0.0

First release of the runtime as a PortMaster package.

- One shared ARM64 build of OpenBGI, installed into `PortMaster/libs` as
  `openbgi_1.0.0.squashfs`; a port mounts it and runs `openbgi <game folder>`.
- Handheld layer, all of it opt-in through the environment:
  - `BGI_FONT_LOGICAL` scales every requested font size once, at the point a
    script asks for it, so the size the game lays out with is the size it gets.
  - `BGI_FONT_MAX_SIZE` caps the largest class (speaker names) to the height of
    the bitmap the game lays them into — the top of a name is no longer cut.
  - a glyph is never taller than the bitmap it is drawn into.
  - `BGI_LINE_PITCH` tightens the line advance so more lines fit a small panel.
  - a line that would fall below the text area scrolls the text layer instead
    of being cut.
  - `BGI_FULLSCREEN` / `BGI_FS_SMOOTH` scale the game frame to the panel.
  - `BGI_CURSOR_FILE`, `BGI_KEYS_ALWAYS`, `BGI_CLICK_VK`, `BGI_RCLICK_VK` give
    a mouse-driven game a pointer and clicks without a mouse.
- Unset variables mean upstream behaviour; no game is special-cased, no
  resolution is hard-coded.
- Launcher template, pad mapping (`openbgi.gptk`), per-game settings example.
- Reproducible build in a pinned `debian:12` container; the binary is identical
  to the one CI produces from the same commit; the script refuses a build that
  needs a newer glibc than 2.36.
- Verified on R36S (RK3326, Mali-G31, 640×480): dialogue text 15–19 px, speaker
  names 8–9 px, no line leaves the window.

### Known limits

- The speaker-name bitmap the game fixes at 46 px in its own 1280×960 frame is
  what caps the name size; names are readable but smaller than the body.
- Movies are disabled in this build.
- Only one game has been run end to end so far; other BGI titles are expected
  to work but are not verified.
