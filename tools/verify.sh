#!/usr/bin/env bash
# Verify what was packaged, independently of the build directory.
set -euo pipefail
cd "$(dirname "$0")/.."
if (( $# > 1 )) || [[ -n ${1:-} && $1 != --parallel ]]; then
    echo "Użycie: ./tools/verify.sh [--parallel]" >&2
    exit 2
fi
if [[ -z ${LO_ROOT:-} && -d .build/runtime ]]; then
    export LO_ROOT="$PWD/.build/runtime"
fi
prefix="mz-office-$(cat VERSION)"
mkdir -p .build
work=$(mktemp -d "$PWD/.build/check-release.XXXXXXXX")
# Tests run in child processes. Do not remove the unpacked applications
# while a sibling test is still using them, including on failure.
trap 'wait; rm -rf -- "$work"' EXIT
for directory in dist dist/site/downloads; do
    (cd "$directory"; sha256sum --check SHA256SUMS)
done
mkdir "$work/site"
bsdtar -xf "dist/$prefix-site.zip" -C "$work/site"
diff -qr -- dist/site "$work/site"
for file in index.html style.css main.js images/{commands,home,pdf,sheet,writer}.png images/icon.svg; do
    cmp -- "dist/site/$file" "$work/site/$file"
done
(cd "$work/site/downloads"; sha256sum --check SHA256SUMS)
for variant in linux-x86_64 source; do
    archive="dist/$prefix-$variant.tar.zst"
    if tar -tf "$archive" | grep -E '/(documents|\.git|\.build|\.mz-recovery|\.mz-backup|dist)/' > "$work/unexpected"; then
        cat "$work/unexpected" >&2
        exit 1
    fi
    tar -xf "$archive" -C "$work"
done

binary="$work/$prefix-linux-x86_64"
code="$work/$prefix-source"
if LC_ALL=C grep -aFl -- "$PWD/" "$binary"/libexec/*; then
    echo "W paczce wykryto lokalną ścieżkę kompilacji." >&2
    exit 1
fi
python3 -I "$code/tests/picker.py"
"$code/tests/storage.sh"
"$binary/mz-office" --version
XDG_DATA_HOME="$work/desktop" "$binary/tools/desktop.sh"
desktop-file-validate "$work/desktop/applications/mz-office.desktop"
python3 -I "$code/tests/ooxml.py" create "$work/Import.docx"
"$code/tests/launch.sh" "$binary/mz-office" "$work/Import.docx"
"$code/prototype/test.sh"
if [[ ${1:-} == --parallel ]]; then
    # Each invocation uses a separate documents directory and engine profile.
    # Join every child and report results in a consistent order.
    "$binary/mz-office" --test > "$work/binary.log" 2>&1 & binary_pid=$!
    "$binary/mz-office" --test-wayland > "$work/wayland.log" 2>&1 & wayland_pid=$!
    "$code/mz-office" --test > "$work/source.log" 2>&1 & source_pid=$!
    status=0
    wait "$binary_pid" || status=1
    wait "$wayland_pid" || status=1
    wait "$source_pid" || status=1
    cat "$work/binary.log" "$work/wayland.log" "$work/source.log"
    if (( status )); then exit 1; fi
else
    "$binary/mz-office" --test
    "$binary/mz-office" --test-wayland
    "$code/mz-office" --test
fi
echo "PASS — archiwa, strona, sumy SHA-256, aplikacja, skrót, import i czysty build ze źródeł."
