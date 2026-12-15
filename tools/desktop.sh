#!/usr/bin/env bash
# Optional user-only desktop shortcut. Does not change file associations.
set -euo pipefail
root=$(realpath "$(dirname "$0")/..")
dest=${XDG_DATA_HOME:-"$HOME/.local/share"}/applications
mkdir -p "$dest"
target="$dest/mz-office.desktop"
if [[ -e "$target" || -L "$target" ]]; then
    echo "Skrót już istnieje w $target" >&2
    exit 1
fi
python3 -I - "$root" "$target" <<'PY'
from pathlib import Path
import sys

root = Path(sys.argv[1])
if any(c in str(root) for c in '\n\r'):
    raise ValueError("Invalid directory")
path = str(root / "mz-office").replace("%", "%%")
for char in ['\\', '"', '`', '$']:
    path = path.replace(char, '\\' + char)
path = path.replace('\\', '\\\\')
icon = str(root / "assets/icon.svg").replace('\\', '\\\\')
with open(sys.argv[2], "x") as target:
    target.write(f"""[Desktop Entry]
Type=Application
Name=MZ Office
Comment=Dokumenty, arkusze i PDF
Exec="{path}" %f
Icon={icon}
Terminal=false
Categories=Office;WordProcessor;Spreadsheet;Viewer;
MimeType=application/vnd.oasis.opendocument.text;application/vnd.oasis.opendocument.spreadsheet;application/vnd.openxmlformats-officedocument.wordprocessingml.document;application/vnd.openxmlformats-officedocument.spreadsheetml.sheet;application/pdf;
""")
PY
echo "$target"
