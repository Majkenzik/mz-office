#!/usr/bin/env bash
# Build the native editor locally. Only the Wayland socket and documents are
# shared with an interactive session. Tests get their own throwaway directory.
set -euo pipefail
base=$(realpath "$(dirname "$0")/..")
mode=${1:-}
initial=""
target=mz-office
testing=OFF
usage="Użycie: ./mz-office [PLIK | --test | --test-wayland | --benchmark | --gallery | --version]"
case $mode in
    --test|--test-wayland|--gallery) target=editor-test; testing=ON ;;
    --benchmark) target=editor-bench; testing=ON ;;
    --help|-h) echo "$usage"; exit 0 ;;
    --version) echo "MZ Office $(cat "$base/VERSION")"; exit 0 ;;
    "") ;;
    -*) echo "$usage" >&2; exit 2 ;;
    *) initial=$(realpath -- "$mode"); mode="" ;;
esac
if (( $# > 1 )); then echo "$usage" >&2; exit 2; fi
if [[ -n ${LO_ROOT:-} ]]; then LO_ROOT=$(realpath "$LO_ROOT"); fi
if [[ -n ${MZ_DOCUMENTS:-} ]]; then
    docs=$(realpath -m "$MZ_DOCUMENTS")
elif [[ -f "$base/CMakeLists.txt" ]]; then
    docs="$base/documents"
else
    docs="${XDG_DOCUMENTS_DIR:-$HOME/Documents}/MZ Office"
fi
cd "$base/prototype"
source ./sandbox.sh
if [[ -f "$base/CMakeLists.txt" ]]; then
    build="$base/.build/gui"
    cmake -S "$base" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DLO_ROOT="$root" -DBUILD_TESTING="$testing"
    cmake --build "$build" --target "$target" --parallel 4
else
    build="$base/libexec"
fi
if [[ ! -x "$build/$target" || ! -x "$build/pdf-edit" ]]; then
    echo "Niekompletny pakiet MZ Office." >&2
    exit 1
fi

# In the Arch 26.8.3-2 build, Writer can crash in DefaultItemInstanceManager
# during SwAutoCorrect shutdown after typing and switching documents.
sandbox+=(--setenv SVL_DISABLE_ITEM_INSTANCE_MANAGER 1
    --ro-bind "$build/pdf-edit" /pdf-edit --ro-bind "$build/$target" /app --perms 0700 --dir /run/mz
    --setenv XDG_RUNTIME_DIR /run/mz --setenv QT_QUICK_BACKEND software
    --setenv QT_FORCE_STDERR_LOGGING 1 --chdir /tmp)

bind_wayland() {
    sandbox+=(--ro-bind /usr/share/X11/xkb /usr/share/X11/xkb
        --ro-bind "$1" /run/mz/wayland-0 --setenv WAYLAND_DISPLAY wayland-0
        --setenv QT_QPA_PLATFORM wayland)
}

run_wayland_test() (
    # KWin starts the test once its private socket is listening. Give it a
    # fresh home, runtime directory and session bus, separate from Plasma.
    local session=$1
    mkdir -m700 "$session/home" "$session/run"
    bind_wayland "$session/run/mz-test"
    # --exit-with-session expects one command. Quote each argument for bash.
    printf '%q ' "${sandbox[@]}" /app > "$session/test.sh"
    env -i PATH=/usr/bin LANG=C.UTF-8 HOME="$session/home" XDG_RUNTIME_DIR="$session/run" \
        KWIN_COMPOSE=Q QT_QUICK_BACKEND=software \
        timeout --kill-after=3s 55s dbus-run-session -- kwin_wayland --virtual \
        --width 2400 --height 1800 --scale 1 --socket mz-test --no-lockscreen \
        --no-kactivities --no-global-shortcuts --exit-with-session "bash $session/test.sh"
)

if [[ $mode == --gallery ]]; then
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    timeout 45s "${sandbox[@]}" --setenv QT_QPA_PLATFORM offscreen --setenv MZ_GALLERY 1 \
        --bind "$work" /documents /app examples
    mkdir -p "$base/.build/gallery"
    cp "$work"/{home,writer,commands,sheet,pdf}.png "$base/.build/gallery/"
    echo "Zrzuty w $base/.build/gallery"
elif [[ $testing == ON ]]; then
    work=$(mktemp -d /tmp/mz-office.XXXXXXXX)
    trap 'rm -rf -- "$work"' EXIT
    for scale in 1 1.5 2; do
        mkdir -p "$work/$scale/documents"
        echo "QT_SCALE_FACTOR=$scale"
        (
            sandbox+=(--setenv QT_SCALE_FACTOR "$scale" --bind "$work/$scale/documents" /documents)
            if [[ $mode == --test-wayland ]]; then
                run_wayland_test "$work/$scale"
            else
                timeout --kill-after=3s 55s "${sandbox[@]}" --setenv QT_QPA_PLATFORM offscreen /app
            fi
        )
    done
else
    display=${WAYLAND_DISPLAY:-wayland-0}
    if [[ $display != /* ]]; then display="${XDG_RUNTIME_DIR:?}/$display"; fi
    if [[ ! -S $display ]]; then
        echo "Brak aktywnego gniazda Wayland. Użyj --test do prób bez ekranu." >&2
        exit 1
    fi
    mkdir -p -- "$docs"
    docs=$(realpath "$docs")
    if [[ $docs == / || $docs == "$HOME" || $docs == "$base" ]]; then
        echo "Wybierz osobny katalog na dokumenty." >&2
        exit 2
    fi
    bind_wayland "$display"
    sandbox+=(--bind "$docs" /documents --setenv MZ_LOCATION "$docs")
    exec python3 -I ./choose.py "$initial" "${sandbox[@]}"
fi
