# OpenBGI Runtime for PortMaster

Shared runtime that lets PortMaster ports run games built on the Ethornell /
Buriko General Interpreter (BGI) natively on ARM64 handhelds — no Wine, no
Box86/Box64, no x86 emulation.

The runtime is one `openbgi_<version>.squashfs` file. PortMaster installs it
into its `libs/` folder; every port that uses it mounts it and runs
`openbgi <game folder>`. Nothing of this is game specific: the engine profiles
it ships cover the BGI versions the upstream OpenBGI supports, and a game is
just a folder the user provides.

## What the user supplies

The runtime ships no game data. A game is the folder the original installer
creates (`system.arc`, `sysprg.arc`, …), a `.zip` of that folder, or a plain
`.iso` of the game disc. Saves and settings stay in the port folder.

## Adding a game to a port

1. Copy the game's files into `<port folder>/gamedata/`.
2. Copy `launcher-template.sh` to `<port folder>/<portname>.sh` and set
   `GAMEDIR`, `PORTNAME` at the top.
3. Copy `openbgi.gptk` to `<port folder>/<portname>.gptk` (and `.gptk.1`,
   `.gptk.2` if the mapping should follow the analog-sticks setting).
4. Optional per-game tuning: `cp game.env.example <port folder>/game.env`.

The launcher mounts the runtime at `$HOME/openbgi`, keeps
`XDG_DATA_HOME` inside the port's `conf/`, and unmounts on exit.

## Small-screen text adaptation

The engine draws the game at its own resolution (often 1280×960) and the
platform layer scales that to the panel. On a 640×480 handheld the text is
then too small to read, so the runtime exposes the adaptation as environment
variables — set them in `game.env` for the games that need them, leave them
unset otherwise:

| Variable | Effect |
|---|---|
| `BGI_FONT_LOGICAL` | percent added to the size every script asks for (e.g. `200`) |
| `BGI_FONT_MAX_SIZE` | ceiling in engine pixels for the largest script class (speaker names) |
| `BGI_FONT_FLOOR` | smallest size in engine pixels any text is drawn at; raises menu and caption text on a small panel |
| `BGI_FONT_BOLD` | `1` forces the synthetic bold, `strip` removes the bold the game asks for, unset or `0` keep the game's choice |
| `BGI_TEXT_OVERHANG` | `1` lets the last character of a page overhang the right limit instead of wrapping (a workaround for a title that appends its continue mark inline); off by default |
| `BGI_FONT_BMP_MAX` | ceiling in engine pixels for blocks of text a game lays out into its own bitmap (dialogue history, some menus and choice lists); `0` disables it; pick the largest value at which the game's own wrapped lines still fit their box — a line that overflows sideways is capped by the game, not wrapped again |
| `BGI_LINE_PITCH` | percent of the line advance, 50–200; below 100 fits more lines per page, above 100 opens them up (costs capacity) |
| `BGI_AA_LEVEL` | glyph supersampling: `-1` 1×, `0` 2×, `1` 4×, `2` 8× |
| `BGI_FONT_GOTHIC` / `BGI_FONT_MINCHO` | font files to use instead of the built-in ones |
| `BGI_CURSOR_FILE` | `x,y` that overrides where a synthetic click lands; leave unset on a handheld, the real pointer is used |
| `BGI_FULLSCREEN` | `1` fills the panel, keeping the aspect ratio |

Text never leaves its box: when a line does not fit the text area the engine
scrolls the text layer the way the original does, so the last line stays
inside the window and the sentence is not cut.

## Verified on

- R36S (RK3326, Mali-G31, 640×480, ArchR): 640×480 fullscreen, 60 fps,
  ~250–380 MB RSS depending on the anti-aliasing level.

Other PortMaster devices are supported in principle — the runtime has no
hard-coded resolution and asks the display for its size — but they have not
all been tested. Treat the list above as "confirmed", not as "the only".

## Building

    scripts/build-runtime.sh 1.0.2

Runs in a pinned container (`debian:12`, glibc 2.36), refuses a binary that
needs a newer glibc, and writes `dist/openbgi_<version>.squashfs` plus
`SHA256SUMS`.

## Controls

`openbgi.gptk` maps the pad to a pointer and a few keys: left stick or D-pad
moves the pointer, A clicks, B is the right click, L1/R1 page the dialogue
history, Start is Escape, Select quits. Adjust it per game if the game uses
different keys.

## Licences

OpenBGI is GPL-2.0-only; see `LICENSE` and `NOTICES`. The bundled fonts are
BIZ UD (SIL Open Font License), see `fonts/OFL-*.txt`. Upstream:
<https://github.com/Cytlan/openbgi>.

This runtime is not part of the official PortMaster catalogue unless the
catalogue lists it.

## Example game folder

`example-game/` is a filled-in port folder — launcher, `.gptk`, `port.json`,
`gameinfo.xml`, `game.env` — with the game-specific parts marked. Copy it,
rename the folder and the `.sh`, and drop the user's files into `gamedata/`.
