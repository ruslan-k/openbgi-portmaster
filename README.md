# OpenBGI Runtime for PortMaster

Native Ethornell / Buriko General Interpreter runtime for ARM64 Linux
handhelds and PortMaster.

BGI (Buriko General Interpreter, by Ethornell) is the engine behind a long list
of Japanese visual novels. This project packages the open-source OpenBGI
reimplementation as a **runtime**: one shared binary that runs compatible games
natively on ARM64 handhelds — no Wine, no Box86/Box64, no x86 emulation — with
a handheld layer that makes text readable and clickable on small screens.

It is not a port of any particular game and ships no game data.

## What you get

- `openbgi_<version>.squashfs` — the runtime, installed by PortMaster into its
  `libs/` folder.
- A launcher template, a pad mapping and a configuration example for building
  a port of a game you own.

## Requirements

- ARM64 Linux device with a working X11 or Wayland display, 500 MB RAM,
  glibc 2.34 or newer.
- PortMaster (for the automatic install) or a shell for the manual one.
- The game's own files — bought and extracted by you.

## Install

**Through PortMaster.** A port that needs this runtime declares it as
`openbgi_<version>`; PortMaster fetches the matching `openbgi_<version>.squashfs`
from the release assets into `PortMaster/libs/`. This works once the runtime is
listed in the PortMaster catalogue; until then use the manual route below.

**As a PortMaster runtime.** Unpack `runtimes/openbgi_<version>/` from the
release into `PortMaster/runtimes/`, so the launcher finds
`PortMaster/runtimes/openbgi_<version>/openbgi.txt`. That descriptor is the same
shape as the other runtimes and exports `OPENBGI_BINARY`, `OPENBGI_GPTK` and
`OPENBGI_RUN`.

The launcher reads the port's `game.env` first and then uses the newest
`openbgi_*` it finds under `runtimes/`, so installing an updated runtime is
enough — no launcher needs editing. Set `OPENBGI_RUNTIME` in `game.env` to pin a
port to one version.

**By hand.** Copy the `.squashfs` into `PortMaster/libs/`, check it with
`sha256sum -c openbgi_<version>.squashfs.sha256`, and mount it where the port's
launcher expects it:

    mkdir -p ~/openbgi
    mount PortMaster/libs/openbgi_1.0.2.squashfs ~/openbgi    # needs a loop mount
    ~/openbgi/openbgi /path/to/game

The runtime needs no root at install time, no firmware change and no system
library edits; the mount is a loop mount of a file you own.

The engine talks to X11. On a Wayland session it runs through Xwayland, which
most PortMaster images start on demand; a session without Xwayland will not
open a window.

## Add a game

1. Copy the game folder (the one with `system.arc`, `sysprg.arc`, …) into
   `<port folder>/gamedata/`.
2. Copy `launcher-template.sh` from the runtime to `<port folder>/<name>.sh`
   and set `GAMEDIR` and `PORTNAME`.
3. Copy `openbgi.gptk` to `<port folder>/<name>.gptk`.
4. Optional: copy `game.env.example` to `<port folder>/game.env` and tune the
   text for the device.

Directory layout of such a port:

    openbgi-example/
      openbgi-example.sh     launcher (from launcher-template.sh)
      openbgi-example.gptk   pad mapping
      game.env               optional settings
      gamedata/              the game, added by the user
      conf/                  saves and settings, created on first run

The engine picks its BGI profile from the game itself, so different games can
share one runtime.

## Controls

The pad acts as a pointer, because BGI games are mouse driven:

| Button | Action |
|---|---|
| left stick / D-pad | move the pointer |
| A | left click — advance the dialogue |
| B | right click — the game's own menu |
| X | Enter |
| Y | Escape |
| L1 / R1 | Page Up / Page Down (the game decides what they do) |
| Start | Escape |
| Select | quit |

Right click does what the game says it does. In many BGI titles a right click
*inside* the text window advances the dialogue, while a right click anywhere
else brings up the system menu; the dialogue history lives in that menu, and
once it is open the Up and Down keys scroll it.

Mappings live in the `.gptk` file of the port; edit it freely.

## Small-screen text

The engine draws the game at the resolution it was made for and the platform
layer scales that to the panel. On a 640×480 screen the dialogue is then too
small — set these in `game.env` for the games that need it:

| Variable | Effect |
|---|---|
| `BGI_FONT_LOGICAL` | percent added to every requested font size (e.g. `200`) |
| `BGI_FONT_MAX_SIZE` | cap in engine pixels for the largest class (speaker names) |
| `BGI_FONT_FLOOR` | smallest size in engine pixels any text is drawn at; raises menu and caption text on a small panel |
| `BGI_FONT_BOLD` | `1` forces the synthetic bold, `strip` removes the bold the game asks for, unset or `0` keep the game's choice |
| `BGI_TEXT_OVERHANG` | `1` lets the last character of a page overhang the right limit instead of wrapping (a workaround for a title that appends its continue mark inline); off by default |
| `BGI_LINE_PITCH` | percent of the line advance, 50–200; below 100 fits more lines per page, above 100 opens them up (costs capacity) |
| `BGI_AA_LEVEL` | glyph supersampling: `-1` 1×, `0` 2×, `1` 4×, `2` 8× |
| `BGI_FONT_GOTHIC` / `BGI_FONT_MINCHO` | font files to use instead of the built-in ones |
| `BGI_FULLSCREEN` / `BGI_FS_SMOOTH` | fill the panel, keep the aspect ratio |
| `BGI_FONT_BMP_MAX` | cap in engine pixels for text drawn into an offscreen bitmap (the dialogue history); `0` = off |
| `BGI_FONT_SCALE` | percent applied to every requested size (50–300), a second knob beside `BGI_FONT_LOGICAL` |
| `BGI_TEXT_TRACKING` | extra advance per glyph, 0–8 px, to open letters that look glued |
| `BGI_KEYS_ALWAYS` | `1` keeps key input alive while the window is unfocused (automated tests) |
| `BGI_CLICK_VK` / `BGI_RCLICK_VK` | virtual key codes the port maps to a left / right click |
| `BGI_WHEEL_UP_VK` / `BGI_WHEEL_DOWN_VK` | the same for the wheel |
| `BGI_SIZE_INDEX` | pin the picture size to an entry of the mode table (0–7) |
| `BGI_MAX_W` / `BGI_MAX_H` | clamp the picture to a panel smaller than the size the game asks for |

A line stays inside its box in the tested configuration: when the last line would fall outside the text
area the engine scrolls the text layer the way the original does.

Unset variables mean upstream behaviour, which is what a game was written for.

The boot path itself is configurable too: `BGI_GAMES` points at the folder holding
the game archives, `BGI_LANG` picks the message language and `BGI_ENGINE` forces an
engine profile instead of letting the boot program choose one.

Trace and debug helpers (`BGI_TRACE*`, `BGI_*_DEBUG`, `BGI_OPSTAT`, `BGI_LOAD_TRACE`)
exist for development; a game does not need them.


## Saves and settings

Per port, in `<port folder>/conf/` (`XDG_DATA_HOME` is redirected there; the
launcher binds `~/.local/share/openbgi` to it). Removing or updating the
runtime does not touch that folder — delete the port folder to remove the saves
too.

## Update and remove

Replace `PortMaster/libs/openbgi_<new>.squashfs` and point the port launcher at
the new file name. To remove the runtime, delete the file; game folders, saves
and settings stay where they are.

## Troubleshooting

| Symptom | Cause |
|---|---|
| `no ipl._bp or system.arc here` | the launcher is not in the game folder — check `GAMEDIR` |
| black screen, then back to the menu | the display could not be opened; see `log.txt` in the port folder |
| text unreadable, built-in face | `BGI_FONT_GOTHIC` points to a missing file; leave it unset |
| pointer does not move | gptokeyb is not running or the `.gptk` file is missing |
| `engine profile … selected` then nothing | the game needs a BGI version the engine does not support yet; see the engine's `docs/dev/versions.md` |

## Verified on

- R36S (RK3326, Mali-G31, 640×480, ArchR): 60 fps, ~250–380 MB RSS depending
  on the anti-aliasing level.

Other PortMaster devices are supported in principle — there is no hard-coded
resolution and the display size is queried at start — but they have not all
been tested. That list is "confirmed", not "the only".

## Building

    scripts/build-runtime.sh 1.0.2

Pinned container (`debian:12`, glibc 2.36), refuses a binary that needs a
newer glibc, writes `dist/openbgi_<version>.squashfs` and `SHA256SUMS`. CI runs
the same script, so a build from the same commit yields the same binary; the
image itself is not byte-identical across machines (mksquashfs records the
files' timestamps and owner), so compare `openbgi` inside it rather than the
`.squashfs` hash.

Engine tree and its provenance: `engine-port/README.md`. Upstream's newer
tree (`src/`, `include/`, `docs/manual/`) is kept in the repository for
reference and for rebasing the handheld layer; the runtime does not build it.
Compatibility and its limits: `COMPATIBILITY.md`.

## Licence

The runtime is GPL-2.0-only (`LICENSE`), the bundled fonts under the SIL Open
Font License (`NOTICES`, `fonts/OFL-*.txt`). The engine is OpenBGI by Cytlan:
<https://github.com/Cytlan/openbgi>, <https://openbgi.net>. Its own README and
history are kept in `engine/openbgi/`.

This runtime is not part of the official PortMaster catalogue unless the
catalogue lists it.
