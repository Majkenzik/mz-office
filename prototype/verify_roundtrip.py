"""Drive a fresh engine process for each operation on synthetic documents only."""

import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile


HERE = Path(__file__).resolve().parent
TESTS = HERE.parent / "tests"


def digest(path):
    return hashlib.sha256(path.read_bytes()).digest()


def check_package(path, member):
    with zipfile.ZipFile(path) as archive:
        if archive.testzip() is not None or not archive.read(member):
            raise ValueError(f"Bad package: {path}")


def check_script(script, *args):
    subprocess.run([sys.executable, "-I", TESTS / script, *args], check=True, timeout=15)


def verify(work, command):
    if not command or not work.is_dir() or any(work.iterdir()):
        raise ValueError("An empty work directory and test command are required")
    for fixture in ("sample.fodt", "sample.fods"):
        shutil.copyfile(HERE / fixture, work / fixture)

    def run(*args, refusal=False):
        result = subprocess.run([*command, *args], cwd=work, timeout=40,
                                stderr=subprocess.PIPE if refusal else None)
        if refusal:
            if result.returncode != 2 or b"output already exists" not in result.stderr:
                raise RuntimeError(f"Overwrite was not refused: {args}")
        else:
            result.check_returncode()

    def unchanged(name, expected):
        if digest(work / name) != expected:
            raise ValueError(f"Source changed: {name}")

    prefix = "Zażółć gęślą jaźń – "
    for ext, member in [("odt", "content.xml"), ("docx", "word/document.xml")]:
        original, copy = f"Źródło testowe.{ext}", f"Kopia.{ext}"
        run("sample.fodt", original)
        before = digest(work / original)
        run(original, copy, prefix)
        check_package(work / copy, member)
        run(copy, f"{ext}.txt")
        text = (work / f"{ext}.txt").read_text(encoding="utf-8-sig")
        if text != prefix + "Plan na środę\nŁódź, godzina 15.30\n":
            raise ValueError(f"Unexpected text after reopen: {text!r}")
        run(original, original, prefix, refusal=True)
        unchanged(original, before)
        print(f"PASS {ext} — edycja, zmiana obrazu, zapis, ponowne otwarcie i ochrona źródła", flush=True)

    for ext, member in [("ods", "content.xml"), ("xlsx", "xl/worksheets/sheet1.xml")]:
        original = f"Źródło testowe.{ext}"
        run("sample.fods", original)
        source = original
        protected = {}
        for value in ("7", "9"):
            protected[source] = digest(work / source)
            copy = f"Plan {value}.{ext}"
            run(source, copy, value)
            check_package(work / copy, member)
            export = f"{ext}-{value}.fods"
            run(copy, export)
            check_script("check_sheet.py", work / export, value)
            source = copy
        for path, before in protected.items():
            unchanged(path, before)
        print(f"PASS {ext} — A1, SUM, data, drugi arkusz i ochrona źródeł", flush=True)

    check_script("ooxml.py", "create", work / "external.docx")
    before = digest(work / "external.docx")
    run("external.docx", "first.docx", "2. ")
    run("first.docx", "second.docx", "Wersja ")
    check_script("ooxml.py", "check", work / "second.docx")
    unchanged("external.docx", before)
    print("PASS docx — dwie edycje, tabela, nagłówek i pogrubienie w niezależnej próbce")


if __name__ == "__main__":
    verify(Path(sys.argv[1]).resolve(), sys.argv[2:])
