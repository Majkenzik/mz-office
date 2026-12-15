#!/usr/bin/env bash
# Optional online preparation. pacman only prints the local dependency plan.
set -euo pipefail
target=${1:-"$(dirname "$0")/../.build/runtime"}
if [[ -e "$target" ]]; then
    echo "Katalog już istnieje: $target" >&2
    exit 2
fi
mkdir -p "$(dirname "$target")"
temp=$(mktemp -d "$(dirname "$target")/.prepare.XXXXXXXX")
trap 'rm -rf -- "$temp"' EXIT
mkdir "$temp/root"
pacman -Sp --print-format '%n %h %l' extra/libreoffice-fresh extra/libreoffice-fresh-sdk \
    > "$temp/packages"

while read -r name digest url; do
    echo "Pakiet: ${url##*/}"
    archive=${PACKAGE_CACHE:-/var/cache/pacman/pkg}/${url##*/}
    if [[ ! -f $archive ]]; then
        archive="$temp/package"
        curl -q --proto '=https' -fsSL --retry 2 --max-time 300 -o "$archive" "$url"
    fi
    printf '%s  %s\n' "$digest" "$archive" | sha256sum --check --quiet
    paths=(usr/lib)
    case $name in
        libreoffice-fresh) paths+=(etc/libreoffice) ;;
        libreoffice-fresh-sdk) paths=(usr/include/LibreOfficeKit) ;;
        liblangtag|libexttextcat) paths+=("usr/share/$name") ;;
    esac
    bsdtar -xf "$archive" -C "$temp/root" "${paths[@]}"
done < "$temp/packages"

mv -T "$temp/root" "$target"
