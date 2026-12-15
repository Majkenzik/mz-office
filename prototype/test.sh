#!/usr/bin/env bash
# Offline smoke test for CachyOS / Arch Linux.
set -euo pipefail
if [[ -n ${LO_ROOT:-} ]]; then LO_ROOT=$(realpath "$LO_ROOT"); fi
cd "$(dirname "$0")"
source ./sandbox.sh

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/files"
cmake -S . -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DLO_ROOT="$root"
cmake --build "$work/build" --target roundtrip
python3 -I verify_roundtrip.py "$work/files" timeout --kill-after=3s 30s \
    "${sandbox[@]}" --ro-bind "$work/build/roundtrip" /roundtrip \
    --bind "$work/files" /work --chdir /work /roundtrip /runtime/libreoffice/program
