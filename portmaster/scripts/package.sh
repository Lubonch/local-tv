#!/usr/bin/env bash
set -euo pipefail

# Packages a compiled Local TV binary into a ready-to-install PortMaster .zip + .sha256
# Works for both native builds and cross-compiled aarch64 builds (using readelf NEEDED resolution).
# Usage:
#   portmaster/scripts/package.sh --binary <path> --arch aarch64 --version <ver> --out-dir <dir> \
#     [--bundle-libs 1|0] [--lib-search-dirs "/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu"]

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PORTMASTER_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_ROOT="$(cd "$PORTMASTER_DIR/.." && pwd)"

BINARY=""
ARCH="aarch64"
VERSION="dev"
OUT_DIR="$PORTMASTER_DIR/dist"
BUNDLE_LIBS="1"
LIB_SEARCH_DIRS=""
DOC_DIR="/usr/share/doc"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --binary) BINARY="$2"; shift 2 ;;
    --arch) ARCH="$2"; shift 2 ;;
    --version) VERSION="$2"; shift 2 ;;
    --out-dir) OUT_DIR="$2"; shift 2 ;;
    --bundle-libs) BUNDLE_LIBS="$2"; shift 2 ;;
    --lib-search-dirs) LIB_SEARCH_DIRS="$2"; shift 2 ;;
    --doc-dir) DOC_DIR="$2"; shift 2 ;;
    *) echo "Unknown arg: $1" >&2; exit 1 ;;
  esac
done

if [[ -z "$BINARY" || ! -f "$BINARY" ]]; then
  echo "Error: --binary path missing or not found: $BINARY" >&2
  exit 1
fi

STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "$STAGE_DIR"' EXIT

PKG_ROOT="$STAGE_DIR/pkg"
PORT_DIR="$PKG_ROOT/localtv"
mkdir -p "$PORT_DIR/libs.${ARCH}" "$PORT_DIR/licenses" "$PORT_DIR/channels" "$PORT_DIR/fonts"

# 1. Launch script (ensure LF line endings and executable bit)
cp "$PORTMASTER_DIR/packaging/Local TV.sh" "$PKG_ROOT/Local TV.sh"
sed -i 's/\r$//' "$PKG_ROOT/Local TV.sh"
chmod +x "$PKG_ROOT/Local TV.sh"

# 2. Metadata, config template, screenshot, channel README
cp "$PORTMASTER_DIR/packaging/localtv/port.json" "$PORT_DIR/port.json"
cp "$PORTMASTER_DIR/packaging/localtv/gameinfo.xml" "$PORT_DIR/gameinfo.xml"
cp "$PORTMASTER_DIR/packaging/localtv/screenshot.png" "$PORT_DIR/screenshot.png"
cp "$PORTMASTER_DIR/packaging/localtv/config.ini" "$PORT_DIR/config.ini"
cp "$PORTMASTER_DIR/packaging/localtv/localtv.gptk" "$PORT_DIR/localtv.gptk"
cp "$PORTMASTER_DIR/packaging/localtv/channels/README.txt" "$PORT_DIR/channels/README.txt"
cp "$REPO_ROOT/LICENSE" "$PORT_DIR/licenses/LICENSE.localtv"

# 3. Binary
cp "$BINARY" "$PORT_DIR/localtv.${ARCH}"
chmod +x "$PORT_DIR/localtv.${ARCH}"

# 4. Bundled UI font (DejaVu Sans Bold) so minimal Buildroot CFWs like BananaOS always render UTF-8 text
for font_candidate in \
  /usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf \
  /usr/share/fonts/TTF/DejaVuSans-Bold.ttf \
  /usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf; do
  if [[ -f "$font_candidate" ]]; then
    cp "$font_candidate" "$PORT_DIR/fonts/DejaVuSans-Bold.ttf"
    break
  fi
done

# 5. Bundle non-core shared libraries in libs.<arch>/ (excluding glibc, GPU/DRM/Wayland/X11, and CFW-patched SDL2)
if [[ "$BUNDLE_LIBS" == "1" ]]; then
  if [[ -z "$LIB_SEARCH_DIRS" ]]; then
    LIB_SEARCH_DIRS="/usr/lib/aarch64-linux-gnu:/lib/aarch64-linux-gnu:/usr/lib:/lib"
  fi

  IFS=':' read -r -a BASE_DIRS <<< "$LIB_SEARCH_DIRS"
  SEARCH_DIRS=()
  for d in "${BASE_DIRS[@]}"; do
    [[ -d "$d" ]] && SEARCH_DIRS+=("$d")
    for sub in blas lapack pulseaudio samba; do
      [[ -d "$d/$sub" ]] && SEARCH_DIRS+=("$d/$sub")
    done
  done

  EXCLUDE_REGEX='^(linux-vdso|ld-linux|libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|libresolv\.so|libutil\.so|libgcc_s\.so|libstdc\+\+\.so|libSDL2|libGL|libEGL|libGLES|libdrm|libgbm|libwayland|libX11|libXext|libXau|libXdmcp|libxcb|libasound|libpulse|libpipewire|libudev|libdbus|libsystemd|libvulkan)'

  find_lib() {
    local name="$1"
    for d in "${SEARCH_DIRS[@]}"; do
      if [[ -f "$d/$name" ]]; then
        echo "$d/$name"
        return 0
      fi
    done
    return 1
  }

  get_needed() {
    readelf -d "$1" 2>/dev/null | sed -n 's/.*(NEEDED).*Shared library: \[\(.*\)\].*/\1/p'
  }

  declare -A VISITED=()
  QUEUE=()
  while IFS= read -r dep; do
    [[ -n "$dep" ]] && QUEUE+=("$dep")
  done < <(get_needed "$PORT_DIR/localtv.${ARCH}")

  BUNDLED_COUNT=0
  IDX=0
  while [[ $IDX -lt ${#QUEUE[@]} ]]; do
    SONAME="${QUEUE[$IDX]}"
    IDX=$((IDX + 1))
    if [[ -n "${VISITED[$SONAME]+x}" ]]; then
      continue
    fi
    VISITED["$SONAME"]=1
    if [[ "$SONAME" =~ $EXCLUDE_REGEX ]]; then
      continue
    fi
    if SRC_PATH="$(find_lib "$SONAME")"; then
      DST_PATH="$PORT_DIR/libs.${ARCH}/$SONAME"
      cp -L "$SRC_PATH" "$DST_PATH"
      chmod 644 "$DST_PATH"
      BUNDLED_COUNT=$((BUNDLED_COUNT + 1))
      while IFS= read -r subdep; do
        if [[ -n "$subdep" && -z "${VISITED[$subdep]+x}" ]]; then
          QUEUE+=("$subdep")
        fi
      done < <(get_needed "$DST_PATH")
    fi
  done
  echo "Bundled $BUNDLED_COUNT shared libraries into localtv/libs.${ARCH}/"

  # Copy upstream copyright/license notices for bundled Debian packages when present
  for doc_pkg in libmpv1 libmpv2 libavcodec58 libavformat58 libavutil56 libswscale5 libswresample3 libcurl4 libfreetype6 libpng16-16 fonts-dejavu-core; do
    if [[ -f "${DOC_DIR}/${doc_pkg}/copyright" ]]; then
      cp "${DOC_DIR}/${doc_pkg}/copyright" "$PORT_DIR/licenses/LICENSE.${doc_pkg}"
    elif [[ -f "/usr/share/doc/${doc_pkg}/copyright" ]]; then
      cp "/usr/share/doc/${doc_pkg}/copyright" "$PORT_DIR/licenses/LICENSE.${doc_pkg}"
    fi
  done
fi

# 6. Build zip archive + sha256 checksum
mkdir -p "$OUT_DIR"
CLEAN_VERSION="${VERSION#v}"
ZIP_NAME="local-tv-portmaster-${CLEAN_VERSION}-${ARCH}.zip"
ZIP_PATH="$OUT_DIR/$ZIP_NAME"
rm -f "$ZIP_PATH" "${ZIP_PATH}.sha256"

if command -v zip >/dev/null 2>&1; then
  (cd "$PKG_ROOT" && zip -q -r -9 "$ZIP_PATH" "Local TV.sh" "localtv")
elif command -v python3 >/dev/null 2>&1; then
  python3 - "$PKG_ROOT" "$ZIP_PATH" <<'PY'
import os, sys, zipfile
root, out_zip = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out_zip, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        filenames.sort()
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            rel = os.path.relpath(full, root)
            zi = zipfile.ZipInfo.from_file(full, rel)
            st = os.stat(full)
            zi.external_attr = (st.st_mode & 0xFFFF) << 16
            with open(full, 'rb') as fp:
                zf.writestr(zi, fp.read(), compress_type=zipfile.ZIP_DEFLATED)
PY
else
  echo "Error: neither zip nor python3 is installed to create archive" >&2
  exit 1
fi

(cd "$OUT_DIR" && sha256sum "$ZIP_NAME" > "${ZIP_NAME}.sha256")

# 7. Package integrity verification (runs automatically when python3 is available)
if command -v python3 >/dev/null 2>&1; then
  python3 - "$ZIP_PATH" "$ARCH" <<'PY'
import json, struct, sys, zipfile

zip_path, arch = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(zip_path, 'r') as zf:
    names = set(zf.namelist())
    required = [
        "Local TV.sh",
        f"localtv/localtv.{arch}",
        "localtv/port.json",
        "localtv/gameinfo.xml",
        "localtv/screenshot.png",
        "localtv/config.ini",
        "localtv/channels/README.txt",
        "localtv/licenses/LICENSE.localtv",
    ]
    missing = [r for r in required if r not in names]
    if missing:
        raise SystemExit(f"Missing required entries in package: {missing}")

    sh_bytes = zf.read("Local TV.sh")
    if b"\r\n" in sh_bytes:
        raise SystemExit("Local TV.sh contains CRLF line endings; PortMaster requires LF")

    port_json = json.loads(zf.read("localtv/port.json").decode("utf-8"))
    if port_json.get("attr", {}).get("min_glibc") != "2.31":
        raise SystemExit(f"Unexpected min_glibc in port.json: {port_json.get('attr', {}).get('min_glibc')}")
    if arch not in port_json.get("attr", {}).get("arch", []):
        raise SystemExit(f"Arch {arch} missing in port.json")

    png = zf.read("localtv/screenshot.png")
    if png[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("screenshot.png is not a valid PNG")
    w, h = struct.unpack(">II", png[16:24])
    if (w, h) != (640, 480):
        raise SystemExit(f"screenshot.png must be 640x480, got {w}x{h}")

    print(f"Verified package OK: {zip_path} ({len(names)} entries, screenshot {w}x{h}, min_glibc=2.31)")
PY
else
  echo "Created package: $ZIP_PATH (run python3 verification on host)"
fi
