# Example game folder

A filled-in port folder for one BGI-compatible game, so a porter does not have
to work the layout out from the template:

    OpenBGI Example.sh      launcher — same file as launcher-template.sh
    openbgi-example.gptk    pad to keyboard/mouse mapping
    port.json               PortMaster metadata (edit title, porter, desc, image)
    gameinfo.xml            frontend entry (edit name and description)
    game.env                per-game engine settings, sourced by the launcher
    gamedata/               the user's own game files — never shipped
    conf/                   per-game settings and saves, created at first run

`cover.png` and `screenshot.png` are referenced by `port.json` and
`gameinfo.xml` and are not included here.

To turn this into a real port: rename the folder, the `.sh` file, the `.gptk`
file and `PORTNAME` inside the launcher, fill in `port.json` and `gameinfo.xml`,
and drop the game files into `gamedata/`. Nothing in the launcher or in the
runtime is game specific, so the runtime keeps working for every other port.

`port.json` follows the layout PortMaster ports use: `version`, `name`, `items`
(the files the zip contains), `items_opt`, and `attr` with `title`, `porter`,
`desc`, `inst`, `genres`, `image`, `rtr`, `runtime`, `arch` and `min_glibc`.
