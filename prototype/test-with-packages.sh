#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
temp=$(mktemp -d)
trap 'rm -rf -- "$temp"' EXIT
./prepare.sh "$temp/runtime"
LO_ROOT="$temp/runtime" ./test.sh
