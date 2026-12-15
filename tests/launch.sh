#!/usr/bin/env bash
# Native import smoke test, isolated from the user's session.
set -euo pipefail
app=$(realpath "${1:-./mz-office}")
sample=$(realpath "${2:?Podaj ścieżkę do testowego dokumentu.}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
mkdir -m700 "$tmp/runtime" "$tmp/home" "$tmp/workspace"
file="$tmp/Łódź i Gdańsk.${sample##*.}"
cp -- "$sample" "$file"
sha256sum "$file" > "$tmp/before"
cat > "$tmp/close.js" <<'JS'
function check(w) {
    if (w.caption && w.caption.includes("Łódź i Gdańsk") && w.caption.includes("MZ Office"))
        w.closeWindow()
}
workspace.windowAdded.connect(check)
workspace.windowList().forEach(check)
JS
cat > "$tmp/start" <<'START'
#!/usr/bin/env bash
set -euo pipefail
idx=$(qdbus6 org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "$CHECK/close.js" mz-launch-test)
qdbus6 org.kde.KWin "/Scripting/Script$idx" org.kde.kwin.Script.run
exec "$APP" "$FILE"
START
chmod +x "$tmp/start"
env -i PATH=/usr/bin LANG=C.UTF-8 HOME="$tmp/home" XDG_RUNTIME_DIR="$tmp/runtime" \
    CHECK="$tmp" APP="$app" FILE="$file" MZ_DOCUMENTS="$tmp/workspace" LO_ROOT="${LO_ROOT:-}" \
    KWIN_COMPOSE=Q QT_QUICK_BACKEND=software timeout --kill-after=3s 45s dbus-run-session -- kwin_wayland \
    --virtual --width 1800 --height 1350 --scale 1 --socket mz-develop --no-lockscreen --no-kactivities \
    --no-global-shortcuts --exit-with-session "$tmp/start"
sha256sum --check "$tmp/before"
test -z "$(ls -A "$tmp/workspace")"
