#!/usr/bin/env bash
# Only temporary downloads on a clean macOS runner. No brew or sudo.
set -euo pipefail
[[ $(uname -s) == Darwin && $(uname -m) == arm64 ]]
sw_vers
xcodebuild -version
root=$(mktemp -d "${RUNNER_TEMP:?}/mz-deps.XXXXXXXX")
mounted=false
marker=
cleanup() {
    if [[ -n $marker ]]; then rm -f -- "$marker"; fi
    if $mounted; then hdiutil detach "$root/volume" -quiet || return; fi
    rm -rf -- "$root"
}
trap cleanup EXIT
mkdir -p "$root/volume" "$root/qt" "$root/include/LibreOfficeKit"
fetch() {
    local output=$1 digest=$2 url
    shift 2
    for url in "$@"; do
        if curl -q --proto '=https' -fsSL --connect-timeout 12 --max-time 150 --retry 1 \
                --output "$root/$output" "$url"; then
            printf '%s  %s\n' "$digest" "$root/$output" | shasum -a 256 -c - || exit 1
            return
        fi
    done
    echo "Download failed: $output" >&2
    exit 1
}

# Pin the same universal Qt binaries for both Apple Silicon runners.
qt=online/qtsdkrepository/mac_x64/desktop/qt6_6121/qt6_6121/qt.qt6.6121
while read -r hash name; do
    tag=""
    if [[ $name == qtshadertools ]]; then tag=.addons.qtshadertools; fi
    part="$qt$tag.clang_64/6.12.1-0-202611180803$name-MacOS-MacOS_26-Clang-MacOS-MacOS_26-X86_64-ARM64.7z"
    fetch "$name.7z" "$hash" "https://ftp.fau.de/qtproject/$part" "https://download.qt.io/$part"
    if command -v 7zz >/dev/null; then
        7zz x -y -bso0 "-o$root/qt" "$root/$name.7z" </dev/null
    else
        tar -xf "$root/$name.7z" -C "$root/qt" </dev/null
    fi
done <<'QT_MODULES'
e62976c77ce878b1aa04eac204a5e77eafe08cba7aae7fbf545f00b7df12978c  qtbase
08f53c1a370e2f86f9bc5f7c6b4987b385069f1573fc20555208b54040415106  qtdeclarative
ea786535052c13deea2a54124572df363a5c29d4de0908995f13ce2130df3860  qtsvg
d60e2e4791fdbaba2a0484c946e4ac8645caec71182252739f93b064ad1ede54  qtshadertools
QT_MODULES
# These optional database plugins reference external client libraries.
# Exclude them from the disposable SDK before deployment, keeping SQLite.
mkdir -p "$root/unused"
for driver in odbc psql mimer; do
    plugin="$root/qt/plugins/sqldrivers/libqsql$driver.dylib"
    if [[ -f $plugin ]]; then mv "$plugin" "$root/unused/"; fi
done
printf '[Paths]\nPrefix=..\n' > "$root/qt/bin/qt.conf"

# Tag libreoffice-26.8.3.1-macfix1. Only the public headers used by this probe.
headers=https://raw.githubusercontent.com/LibreOffice/core/082986e0cae7a351ff1aec9515dba3c453aec5c0/include/LibreOfficeKit
while read -r hash file; do
    fetch "include/LibreOfficeKit/$file" "$hash" "$headers/$file"
done <<'HEADERS'
b64561b8b1a19c7d06d91d52c821c68cf2fcbf0206d1cf0b742b4b0889c8cae4  LibreOfficeKit.h
33e8b2ae6f520308d5394133d59e6f3d55711940b07ed0597ad7c8230ad306f1  LibreOfficeKit.hxx
a3847b35aa4c10fa40324f7e941200868854418b039cef4a81b53c457a5f0a52  LibreOfficeKitEnums.h
8c31a6d734081d7e55ce9b7de25bf65474b6e348c1f378331c68cde6c90067a2  LibreOfficeKitInit.h
62534a5f692c327b0be1b6c0331ca160347e815f6f702cf3faf6a5cea44d6464  LibreOfficeKitTypes.h
HEADERS

dmg=26.8.3/mac/aarch64/LibreOffice_26.8.3_MacOS_aarch64.dmg
fetch office.dmg 66524a2350123ab7dfd48c76be86f3e8e371fb2e2acb606cd0e734e9aa455454 \
    "https://download.documentfoundation.org/libreoffice/stable/$dmg" \
    "https://ftp.fau.de/tdf/libreoffice/stable/$dmg" \
    "https://downloadarchive.documentfoundation.org/libreoffice/old/$dmg"
hdiutil attach "$root/office.dmg" -readonly -nobrowse -mountpoint "$root/volume" -quiet
mounted=true
export LO_APP="$root/volume/LibreOffice.app"
export CMAKE_PREFIX_PATH="$root/qt" LOK_INCLUDE_DIR="$root/include"
cat "$LO_APP/Contents/Resources/versionrc" || true
find "$LO_APP/Contents" \( -name 'libsofficeapp*' -o -name 'libmergedlo*' -o -name '*pdfium*' \) -exec file {} \;
./prototype/test-macos.sh

# Use a private static build for ZIP verification, with only system zlib.
fetch archive.tar.xz d68068e74beee3a0ec0dd04aee9037d5757fcc651591a6dcf1b6d542fb15a703 \
    https://www.libarchive.org/downloads/libarchive-3.8.5.tar.xz
tar -xf "$root/archive.tar.xz" -C "$root"
cmake -S "$root/libarchive-3.8.5" -B "$root/archive" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
    -DENABLE_TEST=OFF -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF \
    -DENABLE_LIBB2=OFF -DENABLE_LZ4=OFF -DENABLE_LZMA=OFF -DENABLE_ZSTD=OFF -DENABLE_OPENSSL=OFF \
    -DENABLE_ICONV=OFF -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF -DENABLE_PCREPOSIX=OFF \
    -DENABLE_PCRE2POSIX=OFF -DENABLE_BZip2=OFF -DENABLE_ZLIB=ON > "$root/config.log" \
    || { tail -50 "$root/config.log"; exit 1; }
cmake --build "$root/archive" --target archive_static --parallel 3 > "$root/compile.log" \
    || { tail -20 "$root/compile.log"; exit 1; }
archive="$root/archive/libarchive/libarchive.a"
test -s "$archive"
./packaging/macos/build.sh "$root/build" -DBUILD_TESTING=ON \
    -DLibArchive_INCLUDE_DIR="$root/libarchive-3.8.5/libarchive" -DLibArchive_LIBRARY="$archive"

# No access to the build-time Qt tree or mounted LibreOffice during the test.
hdiutil detach "$root/volume" -quiet
mounted=false
mv "$root/qt" "$root/qt-disabled"
unset CMAKE_PREFIX_PATH LO_APP LOK_INCLUDE_DIR
marker=$(mktemp "$HOME/.mz-apptest.XXXXXXXX")
printf 'Unrelated synthetic file\n' > "$marker"
test -s "$marker"
export QT_FORCE_STDERR_LOGGING=1 QT_QUICK_BACKEND=software LANG=en_US.UTF-8
python3 -I - "$root/build/MZ Office.app/Contents/MacOS/MZ Office" "$marker" <<'PY'
import subprocess
import sys
for attempt in (1, 2):
    print(f"Studio launch {attempt}", flush=True)
    subprocess.run([sys.argv[1], "--self-test", sys.argv[2]], check=True, timeout=150)
    print(f"PASS Studio process {attempt} exited normally", flush=True)
PY
