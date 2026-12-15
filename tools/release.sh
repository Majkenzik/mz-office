#!/usr/bin/env bash
# Build into a fresh staging directory. Never include a user's work directory,
# caches, git configuration, unpacked LibreOffice or a previously built site.
set -euo pipefail
if [[ -n ${LO_ROOT:-} ]]; then LO_ROOT=$(realpath "$LO_ROOT"); fi
cd "$(dirname "$0")/.."
project=$PWD
version=$(cat VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $(uname -m) == x86_64 ]]
prefix="mz-office-$version"
mkdir -p .build dist
stage=$(mktemp -d "$project/.build/pack.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
cd prototype
source ./sandbox.sh
cd "$project"

build=$project/.build/release
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DLO_ROOT="$root" \
    -DBUILD_TESTING=ON "-DCMAKE_CXX_FLAGS=-ffile-prefix-map=$project=."
cmake --build "$build" --parallel 4
bin="$prefix-linux-x86_64"
sourceName="$prefix-source"
mkdir -p "$stage/$bin"/{assets,libexec,prototype,tools} "$stage/$sourceName" "$stage/out"
cp -a LICENSE VERSION packaging/README.md THIRD_PARTY.md CHANGELOG.md SECURITY.md mz-office "$stage/$bin/"
cp -a assets/icon.svg "$stage/$bin/assets/"
cp -a tools/desktop.sh "$stage/$bin/tools/"
cp -a prototype/{prepare.sh,editor.sh,sandbox.sh,choose.py} "$stage/$bin/prototype/"
cp -a "$build"/{mz-office,pdf-edit,editor-test,editor-bench} "$stage/$bin/libexec/"
strip --strip-unneeded "$stage/$bin/libexec/"*
cp -a .gitignore .dockerignore .github docs packaging CMakeLists.txt VERSION LICENSE README.md THIRD_PARTY.md CHANGELOG.md \
    CONTRIBUTING.md SECURITY.md assets editor mz-office prototype site tests tools "$stage/$sourceName/"
find "$stage/$sourceName" -name __pycache__ -type d -prune -exec rm -rf -- {} +
if find "$stage/$sourceName" -type l -print | grep .; then
    echo "Nieoczekiwane dowiązanie w źródłach." >&2; exit 1
fi

for name in "$bin" "$sourceName"; do
    tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner \
        --zstd -C "$stage" -cf "$stage/out/$name.tar.zst" "$name"
done
(
    cd "$stage/out"
    sha256sum ./*.tar.zst > SHA256SUMS
    sha256sum --check SHA256SUMS
)
python3 -I tools/site.py "$stage/out"
(
    cd "$stage/out"
    sha256sum ./*.zip >> SHA256SUMS
)
# Swap in the whole site so that old downloads and obsolete assets cannot
# accidentally be published. Keep the previous tree outside the public files.
if [[ -e dist/site || -L dist/site ]]; then
    previous=$(mktemp -d .build/previous-site.XXXXXXXX)
    mv -- dist/site "$previous/site"
    echo "Poprzednia wersja strony w $previous/site/."
fi
mv -- "$stage/out/site" dist/site
cp -a "$stage/out/." dist/
echo "Pakiet i źródła w dist/. Strona do publikacji w dist/site/."
