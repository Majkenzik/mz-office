#!/usr/bin/env bash
# Only temporary downloads on a clean macOS runner. No brew or sudo.
set -euo pipefail
[[ $(uname -s) == Darwin && $(uname -m) == arm64 ]]
sw_vers
xcodebuild -version
root=$(mktemp -d "${RUNNER_TEMP:?}/mz-deps.XXXXXXXX")
mounted=false
cleanup() {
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

# Qt 6.12.1, universal Qt Base. Use the same binaries on both OS versions.
qt=online/qtsdkrepository/mac_x64/desktop/qt6_6121/qt6_6121/qt.qt6.6121.clang_64
qt=$qt/6.12.1-0-202611180803qtbase-MacOS-MacOS_26-Clang-MacOS-MacOS_26-X86_64-ARM64.7z
fetch qtbase.7z e62976c77ce878b1aa04eac204a5e77eafe08cba7aae7fbf545f00b7df12978c \
    "https://ftp.fau.de/qtproject/$qt" "https://download.qt.io/$qt"
if command -v 7zz >/dev/null; then
    7zz x -bso0 "-o$root/qt" "$root/qtbase.7z"
else
    tar -xf "$root/qtbase.7z" -C "$root/qt"
fi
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
