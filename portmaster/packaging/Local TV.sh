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
if [ -n "${sdl_controllerconfig:-}" ]; then
  export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
fi

# Build LD_LIBRARY_PATH: primary bundled media libs + per-subsystem fallbacks ONLY when missing on host CFW
has_sys_lib() {
  local soname="$1"
  for d in /usr/lib /usr/lib64 /lib /lib64 /usr/lib/aarch64-linux-gnu /lib/aarch64-linux-gnu; do
    [ -e "$d/$soname" ] && return 0
  done
  return 1
}

LOCALTV_LD_PATH="$GAMEDIR/libs.${DEVICE_ARCH}"
FALLBACK_ROOT="$GAMEDIR/libs.${DEVICE_ARCH}/fallback"

add_fallback_if_missing() {
  local group="$1"
  shift
  local dir="$FALLBACK_ROOT/$group"
  [ -d "$dir" ] || return 0
  for probe in "$@"; do
    if ! has_sys_lib "$probe"; then
      LOCALTV_LD_PATH="${LOCALTV_LD_PATH}:${dir}"
      return 0
    fi
  done
}

add_fallback_if_missing wayland libwayland-egl.so.1 libwayland-client.so.0 libwayland-cursor.so.0
add_fallback_if_missing x11 libX11.so.6 libXext.so.6 libxcb.so.1
add_fallback_if_missing gl libGL.so.1
add_fallback_if_missing pulse libpulse.so.0
add_fallback_if_missing pipewire libpipewire-0.3.so.0
add_fallback_if_missing systemd libsystemd.so.0
add_fallback_if_missing vulkan libvulkan.so.1
add_fallback_if_missing zlib libz.so.1

if [ -d "$FALLBACK_ROOT/xcb-ext" ]; then
  for f in "$FALLBACK_ROOT/xcb-ext"/*.so*; do
    [ -f "$f" ] || continue
    if ! has_sys_lib "$(basename "$f")"; then
      LOCALTV_LD_PATH="${LOCALTV_LD_PATH}:$FALLBACK_ROOT/xcb-ext"
      break
    fi
  done
fi

export LD_LIBRARY_PATH="${LOCALTV_LD_PATH}${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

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
    export SDL_KMSDRM_REQUIRE_DRM_MASTER="${SDL_KMSDRM_REQUIRE_DRM_MASTER:-0}"
    export SDL_KMSDRM_FIRST="${SDL_KMSDRM_FIRST:-DSI-2}"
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
