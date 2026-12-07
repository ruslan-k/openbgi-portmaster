# Changelog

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
