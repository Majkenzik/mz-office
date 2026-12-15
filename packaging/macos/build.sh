#!/usr/bin/env bash
# Development bundle, ad-hoc signed with App Sandbox. No release credentials.
set -euo pipefail
[[ $(uname -s) == Darwin && $(uname -m) == arm64 ]]
cd "$(dirname "$0")/../.."
build=$1
shift
[[ $build = /* && ! -e "$build/MZ Office.app" ]] || {
    echo 'Supply an absolute build directory without a previous bundle.' >&2
    exit 2
}
qt=$CMAKE_PREFIX_PATH
[[ -x "$qt/bin/macdeployqt" && -d "$LO_APP/Contents/Frameworks" ]]
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DLOK_INCLUDE_DIR="$LOK_INCLUDE_DIR" "$@"
cmake --build "$build" --parallel 3 --target mz-office
app="$build/MZ Office.app"
exe="$app/Contents/MacOS/MZ Office"
plutil -lint "$app/Contents/Info.plist"
test -x "$exe"
"$qt/bin/macdeployqt" "$app" -qmldir="$PWD/editor" -always-overwrite -verbose=1
mkdir -p "$app/Contents/Helpers"
ditto "$LO_APP" "$app/Contents/Helpers/LibreOffice.app"
codesign --force --timestamp=none --sign - --entitlements packaging/macos/App.entitlements "$app"
codesign --verify --strict "$app"
codesign -d --entitlements - "$app"
otool -L "$exe"
du -sh "$app"
