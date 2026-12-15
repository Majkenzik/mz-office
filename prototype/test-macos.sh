#!/usr/bin/env bash
# The signed .app needs a separate App Sandbox test. This is the CLI probe.
set -euo pipefail
if [[ $(uname -s) != Darwin || $(uname -m) != arm64 ]]; then
    echo "Wymagany jest macOS na Apple Silicon." >&2
    exit 2
fi
cd "$(dirname "$0")"
work=$(mktemp -d "${TMPDIR:-/tmp}/mz-lok.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/files" "$work/profile" "$work/tmp"
app=${LO_APP:-/Applications/LibreOffice.app}
program="$app/Contents/Frameworks"
if [[ ! -f "$program/libsofficeapp.dylib" && ! -f "$program/libmergedlo.dylib" ]]; then
    echo "Brak bibliotek LibreOfficeKit w $program" >&2
    exit 1
fi
cmake -S . -B "$work/build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DLOK_INCLUDE_DIR="${LOK_INCLUDE_DIR:?Podaj katalog z nagłówkami LibreOfficeKit}"
cmake --build "$work/build" --target roundtrip
file "$work/build/roundtrip"
otool -L "$work/build/roundtrip"
# Restrict network access to the engine during this test. Never read a user's profile.
HOME="$work/profile" TMPDIR="$work/tmp" SAL_USE_VCLPLUGIN=svp LANG=en_US.UTF-8 \
    python3 -I verify_roundtrip.py "$work/files" /usr/bin/sandbox-exec \
    -p '(version 1)(allow default)(deny network*)' "$work/build/roundtrip" "$program"
