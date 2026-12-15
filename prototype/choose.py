"""Run the isolated window and relay only local files selected in KDE.

The window sends fixed verbs over stdout. It cannot specify a host path or
command. The directory shared read-only with the window holds one temporary
copy at a time. No document is passed through a network service.
"""

import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

IMAGES = {".png", ".jpeg", ".jpg"}
EXTENSIONS = {".odt", ".docx", ".ods", ".xlsx", ".pdf"}


def stage(source, directory, image=False):
    path = Path(source)
    if not path.is_absolute() or path.suffix.lower() not in (IMAGES if image else EXTENSIONS):
        raise ValueError("Wybierz lokalny plik ODT, DOCX, ODS, XLSX lub PDF.")
    if not stat.S_ISREG(path.stat().st_mode):
        raise ValueError("Wybierz zwykły plik.")
    # Use a hidden name until the full stream is present.
    tmp = directory / ".incoming"
    try:
        with path.open("rb") as src, tmp.open("xb") as dest:
            shutil.copyfileobj(src, dest, length=256 * 1024)
        for previous in directory.iterdir():
            if previous != tmp:
                previous.unlink()
        tmp.rename(directory / ("image" + path.suffix.lower() if image else path.name.lstrip(".")))
    finally:
        tmp.unlink(missing_ok=True)


def choose(directory, action):
    pattern = "*.pdf *.PDF" if action == b"MZ-PDF\n" else "*.odt *.docx *.ods *.xlsx *.pdf *.ODT *.DOCX *.ODS *.XLSX *.PDF"
    image = action == b"MZ-IMAGE\n"
    if image:
        pattern = "*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG"
    result = subprocess.run(
        ["kdialog", "--title", "MZ Office — otwórz kopię", "--getopenfilename",
         str(Path.home()), pattern + ("|Obrazy" if image else "|Dokumenty")],
        stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, check=False,
    )
    if result.returncode:
        return b"N"
    path = os.fsdecode(result.stdout.removesuffix(b"\n"))
    stage(path, directory, image)
    return b"Y"


def run(initial, command):
    with tempfile.TemporaryDirectory(prefix="mz-picker-", dir="/tmp") as work:
        shared = Path(work)
        command += ["--ro-bind", work, "/import"]
        if shutil.which("kdialog"):
            command += ["--setenv", "MZ_PICKER", "1"]
        command += ["/app"]
        if initial:
            stage(initial, shared)
            command.append("--import")
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as window:
            for line in window.stdout:
                if line not in (b"MZ-OPEN\n", b"MZ-PDF\n", b"MZ-IMAGE\n"):
                    continue
                try:
                    status = choose(shared, line)
                except (ValueError, OSError):
                    status = b"E"
                try:
                    window.stdin.write(status)
                    window.stdin.flush()
                except BrokenPipeError:
                    break
            return window.wait()


if __name__ == "__main__":
    try:
        sys.exit(run(sys.argv[1], sys.argv[2:]))
    except (ValueError, OSError) as exc:
        sys.exit(f"MZ Office — {exc}")
