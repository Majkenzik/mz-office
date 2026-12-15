#!/usr/bin/env bash
# Verify what was packaged, independently of the build directory.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -z ${LO_ROOT:-} && -d .build/runtime ]]; then
    export LO_ROOT="$PWD/.build/runtime"
fi
prefix="mz-office-$(cat VERSION)"
mkdir -p .build
work=$(mktemp -d "$PWD/.build/check-release.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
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
"$binary/mz-office" --test
"$binary/mz-office" --test-wayland
XDG_DATA_HOME="$work/desktop" "$binary/tools/desktop.sh"
desktop-file-validate "$work/desktop/applications/mz-office.desktop"
python3 -I "$code/tests/ooxml.py" create "$work/Import.docx"
"$code/tests/launch.sh" "$binary/mz-office" "$work/Import.docx"
"$code/prototype/test.sh"
"$code/mz-office" --test
echo "PASS — archiwa, strona, sumy SHA-256, aplikacja, skrót, import i czysty build ze źródeł."
