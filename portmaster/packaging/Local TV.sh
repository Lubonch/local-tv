#!/bin/bash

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

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"

get_controls

GAMEDIR="/$directory/ports/localtv"
cd "$GAMEDIR" || exit 1

> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

export DEVICE_ARCH="${DEVICE_ARCH:-aarch64}"
export LOCALTV_BASE_DIR="$GAMEDIR"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"

# Preserve Wayland multi-output driver on ROCKNIX / dual-screen handhelds when active
if [ -n "${WAYLAND_DISPLAY:-}" ] && [ -z "${SDL_VIDEODRIVER:-}" ]; then
  export SDL_VIDEODRIVER="wayland"
fi

# CFW-specific hints for dual-screen RG DS devices (overridable in config.ini)
case "${CFW_NAME:-}" in
  ROCKNIX*|rocknix*)
    export SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0
    ;;
  BananaOS*|BanaLinux*|banana*|bana*)
    # BananaOS handles display topology natively; allow auto-detection unless overridden
    ;;
esac

BINARY="$GAMEDIR/localtv.${DEVICE_ARCH}"
if [ ! -x "$BINARY" ]; then
  chmod +x "$BINARY" 2>/dev/null || true
fi

"$BINARY" --config "$GAMEDIR/config.ini"
EXIT_CODE=$?

if command -v pm_finish >/dev/null 2>&1; then
  pm_finish
fi

exit "$EXIT_CODE"
