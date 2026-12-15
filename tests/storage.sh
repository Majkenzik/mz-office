#!/usr/bin/env bash
# No system-wide changes. The test only fills its own 1 MiB tmpfs.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
g++ -std=c++17 -Wall -Wextra -fPIC -Ieditor tests/storage.cpp editor/FileStore.cpp \
    -o "$tmp/check" $(pkg-config --cflags --libs Qt6Core libarchive)
python3 -I tests/ooxml.py create "$tmp/original"
python3 -I - "$tmp" <<'PY'
from pathlib import Path
import sys
import zipfile

root = Path(sys.argv[1])
with zipfile.ZipFile(root / "original") as src, zipfile.ZipFile(root / "updated", "x") as dest:
    for item in src.infolist():
        data = src.read(item)
        if item.filename == "word/document.xml":
            data = data.replace(b"Raport", b"Raport 2")
        dest.writestr(item, data)
PY

timeout --kill-after=2s 15s bwrap --unshare-all --die-with-parent --clearenv \
    --ro-bind /usr/lib /usr/lib --symlink usr/lib /lib --symlink usr/lib /lib64 \
    --ro-bind "$tmp/check" /app --ro-bind "$tmp/original" /original --ro-bind "$tmp/updated" /updated \
    --tmpfs /tmp --dev /dev --proc /proc --size 1048576 --tmpfs /documents \
    --setenv QT_FORCE_STDERR_LOGGING 1 --setenv LANG C.UTF-8 --chdir /tmp /app
