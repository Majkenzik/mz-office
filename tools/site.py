"""Create a self-contained download site for the two local archives."""

from pathlib import Path
import shutil
import sys
import zipfile

out = Path(sys.argv[1]).resolve()
site = out / "site"
site.mkdir()
shutil.copytree("site/images", site / "images")
for name in ("style.css", "main.js"):
    shutil.copyfile(Path("site") / name, site / name)
version = Path("VERSION").read_text().strip()
binary = f"mz-office-{version}-linux-x86_64.tar.zst"
source = f"mz-office-{version}-source.tar.zst"
downloads = site / "downloads"
downloads.mkdir()
for name in (binary, source, "SHA256SUMS"):
    shutil.copyfile(out / name, downloads / name)
content = Path("site/index.html").read_text()
if f"<span data-version>{version}</span>" not in content:
    sys.exit("Nieaktualna wersja na stronie")
start = content.index("<!-- release-links -->")
end = content.index("<!-- end-release-links -->") + len("<!-- end-release-links -->")
content = content[:start] + f"""<div class="links">
            <a class="pill primary" href="downloads/{binary}" download>Pobierz pakiet ↓</a>
            <a href="downloads/{source}" download>Kod źródłowy</a>
            <a href="downloads/SHA256SUMS" download>SHA-256</a>
          </div>""" + content[end:]
(site / "index.html").write_text(content)

# Put index.html at the archive root for upload to a static hosting service.
with zipfile.ZipFile(out / f"mz-office-{version}-site.zip", "w") as archive:
    for path in sorted(site.rglob("*")):
        if path.is_file():
            item = zipfile.ZipInfo(path.relative_to(site).as_posix())
            item.external_attr = 0o100644 << 16
            archive.writestr(item, path.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
