#!/usr/bin/env bash
# Offline smoke test for CachyOS / Arch Linux.
set -euo pipefail
if [[ -n ${LO_ROOT:-} ]]; then LO_ROOT=$(realpath "$LO_ROOT"); fi
cd "$(dirname "$0")"
source ./sandbox.sh

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cp sample.fodt sample.fods ../tests/check_sheet.py ../tests/ooxml.py "$work/"
g++ -std=c++17 -fPIC -Wall -Wextra -isystem "$root/usr/include" roundtrip.cpp \
    -o "$work/roundtrip" $(pkg-config --cflags --libs Qt6Gui) -ldl

run_step() {
    timeout 30s "${sandbox[@]}" --bind "$work" /work --chdir /work \
        ./roundtrip /runtime/libreoffice/program "$@"
}

cd "$work"
prefix='Zażółć gęślą jaźń – '
printf '%sPlan na środę\nŁódź, godzina 15.30\n' "$prefix" > expected.txt
for format in odt docx; do
    original="Źródło testowe.$format"
    copy="Kopia.$format"
    run_step sample.fodt "$original"
    sha256sum "$original" > original.sha256

    run_step "$original" "$copy" "$prefix"
    # Check that the copy is a package of the requested type.
    part=content.xml
    if [[ $format == docx ]]; then part=word/document.xml; fi
    bsdtar -tf "$copy" | grep -Fx "$part" >/dev/null

    run_step "$copy" "$format.txt"
    # Ignore an optional UTF-8 byte order mark in Writer's text export.
    sed '1s/^\xEF\xBB\xBF//' "$format.txt" | diff -u expected.txt -

    status=0
    run_step "$original" "$original" "$prefix" 2> refusal.log || status=$?
    if [[ $status != 2 ]] || ! grep -q 'output already exists' refusal.log; then
        cat refusal.log >&2
        echo "Błąd testu ochrony oryginału" >&2
        exit 1
    fi
    sha256sum --check original.sha256
    echo "PASS $format — edycja, zmiana obrazu, zapis kopii, odczyt i ochrona źródła"
done

for format in ods xlsx; do
    original="Źródło testowe.$format"
    first="Plan 7.$format"
    second="Plan 9.$format"
    run_step sample.fods "$original"
    sha256sum "$original" > sheet.sha256
    run_step "$original" "$first" 7
    sha256sum "$first" >> sheet.sha256
    run_step "$first" "$second" 9

    part=content.xml
    if [[ $format == xlsx ]]; then part=xl/worksheets/sheet1.xml; fi
    for value in 7 9; do
        copy="Plan $value.$format"
        bsdtar -tf "$copy" | grep -Fx "$part" >/dev/null
        run_step "$copy" "$format-$value.fods"
        python3 check_sheet.py "$format-$value.fods" "$value"
    done
    sha256sum --check sheet.sha256
    echo "PASS $format — dwie zmiany A1, przeliczenie SUM, data, drugi arkusz i ochrona źródeł"
done

python3 ooxml.py create external.docx
run_step external.docx first.docx '2. '
run_step first.docx second.docx 'Wersja '
python3 ooxml.py check second.docx
echo "PASS docx — dwie edycje, tabela, nagłówek i pogrubienie w niezależnej próbce"
