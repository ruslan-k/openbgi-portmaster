#!/bin/bash
# OpenBGI Runtime — PortMaster game launcher template.
#
# Copy this file into a port folder (one per game), rename it to the game's
# name and change GAMEDIR, PORTNAME and the gamedata path. Everything else
# stays: it follows the standard PortMaster launcher layout and mounts the
# shared OpenBGI runtime instead of shipping its own copy.

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"

get_controls

GAMEDIR=/$directory/ports/openbgi-example/
CONFDIR="$GAMEDIR/conf/"
PORTNAME="openbgi-example"

mkdir -p "$CONFDIR"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

# per-game tuning first: it decides which runtime to use
[ -f "$GAMEDIR/game.env" ] && . "$GAMEDIR/game.env"

# the runtime lives under PortMaster/runtimes/ as PortMaster expects; images
# from earlier releases sit in libs/ and are mounted instead.  With no
# OPENBGI_RUNTIME in go the newest installed one is picked, so a runtime update
# does not need the launcher edited.
runtime="${OPENBGI_RUNTIME:-openbgi_$(ls -1 "$controlfolder/runtimes" 2>/dev/null | sed -n 's/^openbgi_\([0-9.]*\)$/\1/p' | sort -V | tail -1)}"
obgi_bin=""
mounted=""
if [ -f "$controlfolder/runtimes/${runtime}/openbgi.txt" ]; then
  . "$controlfolder/runtimes/${runtime}/openbgi.txt"
  obgi_bin="$OPENBGI_BINARY"
else
  if [ ! -f "$controlfolder/libs/${runtime}.squashfs" ]; then
    if [ ! -f "$controlfolder/harbourmaster" ]; then
      pm_message "This port needs the $runtime runtime. Install it with the latest PortMaster."
      sleep 5
      exit 1
    fi
    $ESUDO $controlfolder/harbourmaster --quiet --no-check runtime_check "${runtime}.squashfs"
  fi

  obgi_dir="$HOME/openbgi"
  $ESUDO mkdir -p "$obgi_dir"
  $ESUDO umount "$obgi_dir" 2>/dev/null || true
  if ! $ESUDO mount "$controlfolder/libs/${runtime}.squashfs" "$obgi_dir"; then
    pm_message "Could not mount ${runtime}.squashfs. Reinstall the runtime with PortMaster."
    sleep 5
    exit 1
  fi
  mounted=1
  obgi_bin="$obgi_dir/openbgi"
fi

export XDG_DATA_HOME="$CONFDIR"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

# saves and per-game settings stay inside the port folder
bind_directories ~/.local/share/openbgi "$CONFDIR/openbgi"

# the mapping may be a plain .gptk or split by the analog-sticks setting
gptk="./$PORTNAME.gptk"
[ -f "$gptk.$ANALOGSTICKS" ] && gptk="$gptk.$ANALOGSTICKS"
$GPTOKEYB "$PORTNAME" -c "$gptk" &
pm_platform_helper "$obgi_bin"

"$obgi_bin" $OPENBGI_OPTS "$GAMEDIR/gamedata"

if [ -n "$mounted" ] && [ "$PM_CAN_MOUNT" != "N" ]; then
  $ESUDO umount "$obgi_dir"
fi

pm_finish
