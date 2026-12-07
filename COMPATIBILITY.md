# Compatibility

## Engine profiles

OpenBGI implements BGI (Ethornell) versions 1.58 to 1.669 and picks the profile
from the game itself; the runtime does not pin a version and does not need one.
The list of implemented versions lives in the engine tree,
`engine/openbgi/docs/dev/versions.md`.

The handheld layer is platform code (font request, text layout, display,
input); it does not change any VM opcode. With the environment unset the engine
behaves as upstream.

## Architectures

- aarch64 (arm64) Linux: built and released.
- Other targets the engine supports (x86-64 Linux, macOS, Haiku, Windows,
  WebAssembly) are upstream work and are not part of this runtime's release
  assets.

## Verified

| Device | SoC / GPU | Display | Result |
|---|---|---|---|
| R36S | RK3326 / Mali-G31 | 640×480 @ 59.9 | dialogue rendering, speaker names, save/load menu, long replies |

Verified means: a BGI 1.647 title ran end to end through 200+ consecutive
dialogue frames with the small-screen adaptation on, with no clipping, no
overlap and no text lost.

## Known limits

- **Dialogue history** has not been verified on a real title: the upstream
  contract is that the mouse wheel opens it, the engine delivers the wheel
  event, and the reference title does not react to it. Treat the history
  panel as unverified until a title with a reachable backlog is tested.
- **Speaker names** are capped by the bitmap the game reserves for them (46 px
  in a 1280×960 frame). They stay readable but smaller than the body text.
- **Movies** are disabled in the release build.
- Only one title has been run end to end. Other BGI titles are expected to
  work — the engine's profiles cover them — but "expected" is not "verified".
- The handheld layer scales the frame to the panel with a box filter; on
  panels whose aspect ratio differs from the game's, the image is letterboxed
  rather than stretched.

## Reporting

If a title does not start, the engine says why on stderr and in the port's
`log.txt`: a missing game file, an unsupported BGI version, or a display that
could not be opened. Attach that line to a report.
