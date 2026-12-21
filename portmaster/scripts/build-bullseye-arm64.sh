#!/usr/bin/env bash
set -euo pipefail

# Builds, tests, and packages Local TV for PortMaster ARM64 inside Debian Bullseye (glibc 2.31)
# using an extracted Debian Bullseye arm64 sysroot + native aarch64-linux-gnu cross-compiler.
# Works reliably on any x86_64 Docker host (no QEMU emulation or foreign postinst needed).
# Usage:
#   portmaster/scripts/build-bullseye-arm64.sh [version] [out_dir]

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
VERSION="${1:-1.0.0}"
OUT_DIR="${2:-$REPO_ROOT/portmaster/dist}"

mkdir -p "$OUT_DIR"

docker run --rm \
  -v "$REPO_ROOT:/work:ro" \
  -v "$OUT_DIR:/out" \
  -e "LOCALTV_VERSION=$VERSION" \
  debian:bullseye bash -euo pipefail -c '
    export DEBIAN_FRONTEND=noninteractive
    cat > /etc/apt/sources.list <<SOURCES
deb http://archive.debian.org/debian bullseye main
deb http://archive.debian.org/debian-security bullseye-security main
SOURCES
    echo "Acquire::Check-Valid-Until \"false\";" > /etc/apt/apt.conf.d/99no-check-valid-until

    apt-get update -qq
    apt-get install -y --no-install-recommends \
      build-essential cmake pkg-config python3 zip binutils ca-certificates \
      g++-aarch64-linux-gnu binutils-aarch64-linux-gnu fonts-dejavu-core

    echo "=== Bullseye glibc baseline ==="
    ldd --version | sed -n "1p"

    cp -a /work/portmaster /tmp/portmaster
    cp -a /work/LICENSE /tmp/LICENSE

    echo "=== 1. Run unit tests natively on Debian Bullseye (GCC 10 / glibc 2.31) ==="
    cmake -S /tmp/portmaster -B /tmp/build-tests \
      -DCMAKE_BUILD_TYPE=Release \
      -DLOCALTV_BUILD_APP=OFF \
      -DLOCALTV_BUILD_TESTS=ON
    cmake --build /tmp/build-tests -j"$(nproc)"
    ctest --test-dir /tmp/build-tests --output-on-failure

    echo "=== 2. Build clean Debian Bullseye ARM64 sysroot (no foreign postinst) ==="
    mkdir -p /tmp/arm64-apt/lists/partial /tmp/arm64-apt/archives/partial /arm64-sysroot
    touch /tmp/arm64-apt/status
    APT_ARM64_OPTS=(
      -o APT::Architecture=arm64
      -o APT::Architectures::=arm64
      -o Dir::State=/tmp/arm64-apt
      -o Dir::State::status=/tmp/arm64-apt/status
      -o Dir::Cache=/tmp/arm64-apt
      -o Dir::Etc::sourcelist=/etc/apt/sources.list
      -o Dir::Etc::sourceparts=-
      -o Acquire::Check-Valid-Until=false
    )
    apt-get "${APT_ARM64_OPTS[@]}" update -qq
    apt-get "${APT_ARM64_OPTS[@]}" install -y --download-only --no-install-recommends \
      libc6-dev libstdc++-10-dev \
      libsdl2-dev libmpv-dev libfreetype6-dev libpng-dev \
      libcurl4-openssl-dev libgles2-mesa-dev

    for deb in /tmp/arm64-apt/archives/*.deb; do
      dpkg-deb -x "$deb" /arm64-sysroot
    done

    # Convert absolute symlinks inside /arm64-sysroot into sysroot-relative symlinks
    python3 - /arm64-sysroot <<PY
import os, sys
root = os.path.abspath(sys.argv[1])
for dirpath, dirnames, filenames in os.walk(root):
    for name in filenames + dirnames:
        full = os.path.join(dirpath, name)
        if os.path.islink(full):
            target = os.readlink(full)
            if target.startswith("/"):
                new_target = os.path.relpath(os.path.join(root, target.lstrip("/")), dirpath)
                os.unlink(full)
                os.symlink(new_target, full)
PY

    echo "=== 3. Cross-compile ARM64 (aarch64) binary against Debian Bullseye arm64 sysroot ==="
    cat > /tmp/toolchain-aarch64.cmake <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_SYSROOT /arm64-sysroot)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_FIND_ROOT_PATH /arm64-sysroot)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
EOF

    export PKG_CONFIG_SYSROOT_DIR="/arm64-sysroot"
    export PKG_CONFIG_LIBDIR="/arm64-sysroot/usr/lib/aarch64-linux-gnu/pkgconfig:/arm64-sysroot/usr/share/pkgconfig"
    export PKG_CONFIG_PATH=""

    cmake -S /tmp/portmaster -B /tmp/build-arm64 \
      -DCMAKE_TOOLCHAIN_FILE=/tmp/toolchain-aarch64.cmake \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath-link,/arm64-sysroot/lib/aarch64-linux-gnu -Wl,-rpath-link,/arm64-sysroot/usr/lib/aarch64-linux-gnu -Wl,-rpath-link,/arm64-sysroot/usr/lib/aarch64-linux-gnu/pulseaudio -Wl,-rpath-link,/arm64-sysroot/usr/lib/aarch64-linux-gnu/blas -Wl,-rpath-link,/arm64-sysroot/usr/lib/aarch64-linux-gnu/lapack -Wl,-rpath-link,/arm64-sysroot/usr/lib/aarch64-linux-gnu/samba" \
      -DLOCALTV_BUILD_APP=ON \
      -DLOCALTV_BUILD_TESTS=OFF
    cmake --build /tmp/build-arm64 -j"$(nproc)"

    echo "=== 4. Verify ELF architecture (AArch64) and max GLIBC symbol version (<= 2.31) ==="
    readelf -h /tmp/build-arm64/localtv | grep -E "Class:|Machine:"
    MAX_GLIBC=$(readelf -V /tmp/build-arm64/localtv | grep -oE "GLIBC_[0-9]+\.[0-9]+" | sed "s/GLIBC_//" | sort -V | tail -n 1 || true)
    echo "Max required GLIBC symbol version: ${MAX_GLIBC:-none}"
    if [[ -n "$MAX_GLIBC" ]]; then
      HIGHEST=$(printf "%s\n2.31\n" "$MAX_GLIBC" | sort -V | tail -n 1)
      if [[ "$HIGHEST" != "2.31" ]]; then
        echo "ERROR: Binary requires GLIBC_${MAX_GLIBC} > 2.31" >&2
        exit 1
      fi
    fi

    echo "=== 5. Package ready-to-install PortMaster ARM64 zip ==="
    bash /tmp/portmaster/scripts/package.sh \
      --binary /tmp/build-arm64/localtv \
      --arch aarch64 \
      --version "$LOCALTV_VERSION" \
      --out-dir /out \
      --bundle-libs 1 \
      --lib-search-dirs "/arm64-sysroot/usr/lib/aarch64-linux-gnu:/arm64-sysroot/lib/aarch64-linux-gnu" \
      --doc-dir "/arm64-sysroot/usr/share/doc"
  '

CLEAN_VERSION="${VERSION#v}"
ZIP_PATH="$OUT_DIR/local-tv-portmaster-${CLEAN_VERSION}-aarch64.zip"

if command -v python3 >/dev/null 2>&1; then
  python3 - "$ZIP_PATH" <<'PY'
import json, os, re, stat, struct, sys, zipfile

zip_path = sys.argv[1]
HARD_EXCLUDE_RE = re.compile(
    r'^(linux-vdso|ld-linux|libc\.so|libm\.so|libdl\.so|libpthread\.so|librt\.so|'
    r'libresolv\.so|libutil\.so|libgcc_s\.so|libstdc\+\+\.so|libSDL2|libEGL|libGLES|'
    r'libdrm|libgbm|libasound|libudev|libdbus)'
)

def parse_dt_needed(data, name):
    if len(data) < 64 or data[:4] != b"\x7fELF":
        raise SystemExit(f"Not a valid ELF binary in zip: {name} ({len(data)} bytes)")
    if data[4] != 2:
        raise SystemExit(f"Expected 64-bit ELF in zip: {name}")
    e_machine = struct.unpack_from("<H", data, 18)[0]
    if e_machine != 183:
        raise SystemExit(f"Expected EM_AARCH64 (183) in zip, got {e_machine}: {name}")
    e_shoff = struct.unpack_from("<Q", data, 40)[0]
    e_shentsize, e_shnum = struct.unpack_from("<HH", data, 58)
    dyn_off = dyn_sz = dynstr_off = 0
    for i in range(e_shnum):
        sh = e_shoff + i * e_shentsize
        sh_type = struct.unpack_from("<I", data, sh + 4)[0]
        sh_offset, sh_size = struct.unpack_from("<QQ", data, sh + 24)
        sh_link = struct.unpack_from("<I", data, sh + 40)[0]
        if sh_type == 6:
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
            if tag == 1:
                end = data.index(b"\x00", dynstr_off + val)
                needed.append(data[dynstr_off + val:end].decode("utf-8", "replace"))
    return needed

with zipfile.ZipFile(zip_path, 'r') as zf:
    infos = zf.infolist()
    names = {zi.filename for zi in infos}
    required = [
        "Local TV.sh",
        "localtv/localtv.aarch64",
        "localtv/port.json",
        "localtv/gameinfo.xml",
        "localtv/screenshot.png",
        "localtv/config.ini",
        "localtv/channels/README.txt",
        "localtv/licenses/LICENSE.localtv",
        "localtv/fonts/DejaVuSans-Bold.ttf",
    ]
    missing = [r for r in required if r not in names]
    if missing:
        raise SystemExit(f"Missing required entries in package: {missing}")

    if b"\r\n" in zf.read("Local TV.sh"):
        raise SystemExit("Local TV.sh contains CRLF line endings")

    port_json = json.loads(zf.read("localtv/port.json").decode("utf-8"))
    if port_json.get("attr", {}).get("min_glibc") != "2.31":
        raise SystemExit("min_glibc in port.json must be 2.31")

    png = zf.read("localtv/screenshot.png")
    w, h = struct.unpack(">II", png[16:24])
    if (w, h) != (640, 480):
        raise SystemExit(f"screenshot.png must be 640x480, got {w}x{h}")

    bundled_sonames = {}
    all_needed = set(parse_dt_needed(zf.read("localtv/localtv.aarch64"), "localtv/localtv.aarch64"))
    for zi in infos:
        unix_mode = (zi.external_attr >> 16) & 0xFFFF
        if stat.S_ISLNK(unix_mode):
            raise SystemExit(f"Symlink entry forbidden in zip (breaks FAT32/exFAT): {zi.filename}")
        if zi.filename.startswith("localtv/libs.aarch64/") and not zi.is_dir():
            if zi.file_size < 1024:
                raise SystemExit(f"Bundled library too small ({zi.file_size} bytes): {zi.filename}")
            blob = zf.read(zi.filename)
            deps = parse_dt_needed(blob, zi.filename)
            soname = os.path.basename(zi.filename)
            if soname in bundled_sonames:
                raise SystemExit(f"Duplicate SONAME in zip: {soname}")
            bundled_sonames[soname] = zi.filename
            all_needed.update(deps)

    if not any("libmpv" in s for s in bundled_sonames):
        raise SystemExit("libmpv missing from localtv/libs.aarch64/")

    unresolved = sorted(
        dep for dep in all_needed
        if dep not in bundled_sonames and not HARD_EXCLUDE_RE.match(dep)
    )
    if unresolved:
        raise SystemExit(f"Unresolved DT_NEEDED dependencies in zip: {unresolved}")

    licenses = [n for n in names if n.startswith("localtv/licenses/") and not n.endswith("/")]
    print(f"Host verification OK: {zip_path} ({len(names)} entries, {len(bundled_sonames)} regular ARM64 ELF libs, 0 symlinks, 0 unresolved deps, {len(licenses)} licenses, screenshot {w}x{h})")
PY
fi
