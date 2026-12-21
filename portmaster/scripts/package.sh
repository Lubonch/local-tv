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

# 5. Bundle non-core shared libraries in libs.<arch>/ (excluding glibc, GPU/DRM/GBM/EGL/GLES, ALSA, and CFW-patched SDL2).
# Optional host-CFW subsystems (Wayland, X11, desktop GL, PulseAudio, PipeWire, systemd, Vulkan, zlib)
# are placed in libs.<arch>/fallback/<group>/ so Local TV.sh only activates them when absent on the host CFW
# (e.g., BananaOS lacks Wayland/X11/GL/Pulse/systemd, while ROCKNIX provides native Wayland/Pulse).
# Every bundled library is dereferenced with `cp -L` into a single regular ELF file at its SONAME
# (zero symlinks — FAT32/exFAT SD cards cannot store symlinks).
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

  # Hard-excluded core system, GPU/Mesa/EGL/GLES, DRM/GBM, ALSA, udev/dbus, and CFW-patched SDL2 libraries
  HARD_EXCLUDE_REGEX='^(linux-vdso|ld-linux|libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|libresolv\.so|libutil\.so|libgcc_s\.so|libstdc\+\+\.so|libSDL2|libEGL|libGLES|libdrm|libgbm|libasound|libudev|libdbus)'

  fallback_group_for() {
    local soname="$1"
    case "$soname" in
      libwayland-*.so*) echo "wayland" ;;
      libX11*.so*|libXext.so*|libxcb.so*|libXau.so*|libXdmcp.so*) echo "x11" ;;
      libxcb-*.so*) echo "xcb-ext" ;;
      libGL.so*|libGLX.so*|libGLdispatch.so*) echo "gl" ;;
      libpulse*.so*) echo "pulse" ;;
      libpipewire*.so*) echo "pipewire" ;;
      libsystemd.so*) echo "systemd" ;;
      libvulkan.so*) echo "vulkan" ;;
      libz.so*) echo "zlib" ;;
      *) echo "" ;;
    esac
  }

  find_lib() {
    local name="$1"
    for d in "${SEARCH_DIRS[@]}"; do
      if [[ -e "$d/$name" ]]; then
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
  MISSING_LIBS=()
  QUEUE=()
  while IFS= read -r dep; do
    [[ -n "$dep" ]] && QUEUE+=("$dep")
  done < <(get_needed "$PORT_DIR/localtv.${ARCH}")

  BUNDLED_COUNT=0
  FALLBACK_COUNT=0
  IDX=0
  while [[ $IDX -lt ${#QUEUE[@]} ]]; do
    SONAME="${QUEUE[$IDX]}"
    IDX=$((IDX + 1))
    if [[ -n "${VISITED[$SONAME]+x}" ]]; then
      continue
    fi
    VISITED["$SONAME"]=1
    if [[ "$SONAME" =~ $HARD_EXCLUDE_REGEX ]]; then
      continue
    fi
    if SRC_PATH="$(find_lib "$SONAME")"; then
      GROUP="$(fallback_group_for "$SONAME")"
      if [[ -n "$GROUP" ]]; then
        DST_DIR="$PORT_DIR/libs.${ARCH}/fallback/$GROUP"
        mkdir -p "$DST_DIR"
        DST_PATH="$DST_DIR/$SONAME"
        FALLBACK_COUNT=$((FALLBACK_COUNT + 1))
      else
        DST_PATH="$PORT_DIR/libs.${ARCH}/$SONAME"
      fi
      # Dereference symlinks (-L) and copy regular bytes so FAT32/exFAT SD cards never see symlink stubs
      cp -L --remove-destination "$SRC_PATH" "$DST_PATH"
      chmod 644 "$DST_PATH"
      BUNDLED_COUNT=$((BUNDLED_COUNT + 1))
      while IFS= read -r subdep; do
        if [[ -n "$subdep" && -z "${VISITED[$subdep]+x}" ]]; then
          QUEUE+=("$subdep")
        fi
      done < <(get_needed "$DST_PATH")
    else
      MISSING_LIBS+=("$SONAME")
    fi
  done
  echo "Bundled $BUNDLED_COUNT shared libraries into localtv/libs.${ARCH}/ ($FALLBACK_COUNT in fallback groups)"

  if [[ ${#MISSING_LIBS[@]} -gt 0 ]]; then
    echo "ERROR: Unresolved DT_NEEDED shared libraries: ${MISSING_LIBS[*]}" >&2
    exit 1
  fi

  # Copy upstream copyright/license notices for bundled Debian packages when present
  for doc_pkg in libmpv1 libmpv2 libavcodec58 libavformat58 libavutil56 libswscale5 libswresample3 libcurl4 libfreetype6 libpng16-16 fonts-dejavu-core; do
    if [[ -f "${DOC_DIR}/${doc_pkg}/copyright" ]]; then
      cp -L "${DOC_DIR}/${doc_pkg}/copyright" "$PORT_DIR/licenses/LICENSE.${doc_pkg}"
    elif [[ -f "/usr/share/doc/${doc_pkg}/copyright" ]]; then
      cp -L "/usr/share/doc/${doc_pkg}/copyright" "$PORT_DIR/licenses/LICENSE.${doc_pkg}"
    fi
  done
fi

# 5b. Staging verification gate (zero symlinks, valid non-trivial ELF files, full DT_NEEDED closure)
STAGING_SYMLINKS="$(find "$PKG_ROOT" -type l)"
if [[ -n "$STAGING_SYMLINKS" ]]; then
  echo "ERROR: Symlinks detected in staging directory (forbidden on FAT32/exFAT):" >&2
  echo "$STAGING_SYMLINKS" >&2
  exit 1
fi

if command -v python3 >/dev/null 2>&1; then
  python3 - "$PKG_ROOT" "$ARCH" "$BUNDLE_LIBS" <<'PY'
import os, re, struct, sys

pkg_root, arch, bundle_libs = sys.argv[1], sys.argv[2], sys.argv[3]
port_dir = os.path.join(pkg_root, "localtv")
libs_dir = os.path.join(port_dir, f"libs.{arch}")
binary_path = os.path.join(port_dir, f"localtv.{arch}")

HARD_EXCLUDE_RE = re.compile(
    r'^(linux-vdso|ld-linux|libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|'
    r'libresolv\.so|libutil\.so|libgcc_s\.so|libstdc\+\+\.so|libSDL2|libEGL|libGLES|'
    r'libdrm|libgbm|libasound|libudev|libdbus)'
)

def parse_elf_info(path):
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 64 or data[:4] != b"\x7fELF":
        raise SystemExit(f"ERROR: Not a valid ELF file: {path} ({len(data)} bytes)")
    ei_class = data[4]
    if ei_class != 2:
        raise SystemExit(f"ERROR: Expected 64-bit ELF, got class={ei_class}: {path}")
    e_machine = struct.unpack_from("<H", data, 18)[0]
    if arch == "aarch64" and e_machine != 183:
        raise SystemExit(f"ERROR: Expected EM_AARCH64 (183), got e_machine={e_machine}: {path}")
    e_shoff = struct.unpack_from("<Q", data, 40)[0]
    e_shentsize, e_shnum = struct.unpack_from("<HH", data, 58)
    dyn_off = dyn_sz = dynstr_off = 0
    for i in range(e_shnum):
        sh = e_shoff + i * e_shentsize
        sh_type = struct.unpack_from("<I", data, sh + 4)[0]
        sh_offset, sh_size = struct.unpack_from("<QQ", data, sh + 24)
        sh_link = struct.unpack_from("<I", data, sh + 40)[0]
        if sh_type == 6:  # SHT_DYNAMIC
            dyn_off, dyn_sz = sh_offset, sh_size
            str_sh = e_shoff + sh_link * e_shentsize
            dynstr_off, _ = struct.unpack_from("<QQ", data, str_sh + 24)
            break
    needed = []
    if dyn_off:
        pos = dyn_off
        while pos + 16 <= dyn_off + dyn_sz:
            tag, val = struct.unpack_from("<qQ", data, pos)
            pos += 16
            if tag == 0:
                break
            if tag == 1:  # DT_NEEDED
                end = data.index(b"\x00", dynstr_off + val)
                needed.append(data[dynstr_off + val:end].decode("utf-8", "replace"))
    return len(data), needed

# Walk entire staging tree: forbid any symlinks
for dirpath, dirnames, filenames in os.walk(pkg_root, followlinks=False):
    for name in dirnames + filenames:
        full = os.path.join(dirpath, name)
        if os.path.islink(full):
            raise SystemExit(f"ERROR: Symlink in staging dir: {full}")

_, bin_needed = parse_elf_info(binary_path)

if bundle_libs == "1":
    bundled_map = {}
    all_needed = set(bin_needed)
    for dirpath, _, filenames in os.walk(libs_dir, followlinks=False):
        for fn in sorted(filenames):
            full = os.path.join(dirpath, fn)
            if os.path.islink(full) or not os.path.isfile(full):
                raise SystemExit(f"ERROR: Non-regular file in libs.{arch}: {full}")
            size, deps = parse_elf_info(full)
            if size < 1024:
                raise SystemExit(f"ERROR: Suspiciously small ELF ({size} bytes): {full}")
            if fn in bundled_map:
                raise SystemExit(f"ERROR: Duplicate bundled SONAME {fn}: {bundled_map[fn]} and {full}")
            bundled_map[fn] = full
            all_needed.update(deps)

    unresolved = sorted(
        dep for dep in all_needed
        if dep not in bundled_map and not HARD_EXCLUDE_RE.match(dep)
    )
    if unresolved:
        raise SystemExit(f"ERROR: Unresolved DT_NEEDED dependencies in staging dir: {unresolved}")

    unreferenced = sorted(fn for fn in bundled_map if fn not in all_needed)
    if unreferenced:
        raise SystemExit(f"ERROR: Unreferenced/redundant libraries in libs.{arch}: {unreferenced}")

    print(f"Staging ELF & DT_NEEDED verification OK: {len(bundled_map)} regular ELF libs, 0 symlinks, 0 unresolved deps")
PY
fi

# 6. Build zip archive + sha256 checksum (never pass -y; all staged entries are regular files)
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
    for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
        dirnames.sort()
        filenames.sort()
        for fn in filenames:
            full = os.path.join(dirpath, fn)
            if os.path.islink(full):
                raise SystemExit(f"Refusing to archive symlink: {full}")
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
  python3 - "$ZIP_PATH" "$ARCH" "$BUNDLE_LIBS" <<'PY'
import json, stat, struct, sys, zipfile

zip_path, arch, bundle_libs = sys.argv[1], sys.argv[2], sys.argv[3]
with zipfile.ZipFile(zip_path, 'r') as zf:
    infos = zf.infolist()
    names = {zi.filename for zi in infos}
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

    # Assert zero symlinks in archive and valid ELF headers for every bundled .so*
    lib_prefix = f"localtv/libs.{arch}/"
    lib_count = 0
    for zi in infos:
        unix_mode = (zi.external_attr >> 16) & 0xFFFF
        if stat.S_ISLNK(unix_mode):
            raise SystemExit(f"Symlink entry forbidden in PortMaster zip: {zi.filename}")
        if zi.filename.startswith(lib_prefix) and not zi.is_dir():
            if zi.file_size < 1024:
                raise SystemExit(f"Bundled library too small ({zi.file_size} bytes): {zi.filename}")
            with zf.open(zi, 'r') as fp:
                magic = fp.read(4)
            if magic != b"\x7fELF":
                raise SystemExit(f"Bundled library is not an ELF binary (magic={magic!r}): {zi.filename}")
            lib_count += 1

    if bundle_libs == "1" and lib_count == 0:
        raise SystemExit(f"Expected bundled libraries in {lib_prefix}, found 0")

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

    print(f"Verified package OK: {zip_path} ({len(names)} entries, {lib_count} ELF libs, 0 symlinks, screenshot {w}x{h}, min_glibc=2.31)")
PY
else
  echo "Created package: $ZIP_PATH (run python3 verification on host)"
fi
