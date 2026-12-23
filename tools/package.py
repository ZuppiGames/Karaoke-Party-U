# SPDX-License-Identifier: GPL-2.0-or-later
"""Stage the SD card files and write the release zip and its SHA-256."""
import hashlib
from pathlib import Path
import shutil
import zipfile

ROOT = Path(__file__).resolve().parent.parent
STAGE = ROOT / "out" / "stage"
APP = STAGE / "wiiu" / "apps" / "karaoke-party-u"

shutil.rmtree(STAGE, ignore_errors=True)
APP.mkdir(parents=True)
(STAGE / "songs").mkdir()
shutil.copyfile(ROOT / "docs" / "songs.md", STAGE / "songs" / "README.txt")
shutil.copyfile(ROOT / "out" / "karaoke-party-u.wuhb", APP / "karaoke-party-u.wuhb")
for name in (ROOT / "assets" / "theme").iterdir():
    shutil.copyfile(name, APP / name.name)
for name in ("DejaVuSans-Bold.ttf", "japanese.ttf"):
    shutil.copyfile(ROOT / "assets" / "font" / name, APP / name)
shutil.copytree(ROOT / "assets" / "lang", APP / "lang")
# User documents, readable on a computer. They link to each other by name.
(APP / "docs").mkdir()
for name in ("README.md", "QUICK-START.md", "USER-GUIDE.md", "TROUBLESHOOTING.md",
             "CONTRIBUTING.md", "THIRD-PARTY-IMPACT.md", "RELEASE-NOTES.md"):
    shutil.copyfile(ROOT / name, APP / "docs" / name)
shutil.copyfile(ROOT / "tools" / "nas_index.py", APP / "docs" / "nas_index.py")
shutil.copytree(ROOT / "docs" / "screenshots", APP / "docs" / "screenshots")
# In the zip the README sits beside the screenshots folder, not above "docs".
readme = APP / "docs" / "README.md"
readme.write_bytes(readme.read_bytes().replace(b"(docs/screenshots/", b"(screenshots/"))
# The game loads its own art by these names.
for name in ("stage", "wordmark", "icon256"):
    shutil.copyfile(ROOT / "assets" / "branding" / f"{name}.png", APP / f"zuppi-{name}.png")
licences = APP / "licenses"
shutil.copytree(ROOT / "third_party" / "licenses", licences)
for name in ("LICENSE", "COPYRIGHT.md", "THIRD-PARTY-NOTICES.md", "USDX-CREDITS.txt"):
    shutil.copyfile(ROOT / name, licences / name)
shutil.copyfile(ROOT / "assets" / "font" / "LICENSE", licences / "DejaVu.txt")
shutil.copyfile(ROOT / "assets" / "font" / "OFL-MPLUS1p.txt", licences / "MPLUS1p-OFL.txt")
shutil.copyfile(ROOT / "assets" / "branding" / "LICENSE.md", licences / "branding.md")

archive = ROOT / "out" / "karaoke-party-u.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
    for path in sorted(STAGE.rglob("*")):
        # A fixed date: build times and time zones stay out of the release.
        name = path.relative_to(STAGE).as_posix() + ("/" if path.is_dir() else "")
        info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
        info.external_attr = (0o40755 << 16 | 0x10) if path.is_dir() else 0o100644 << 16
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, b"" if path.is_dir() else path.read_bytes())
digest = hashlib.sha256(archive.read_bytes()).hexdigest()
(ROOT / "out" / "SHA256SUMS").write_text(f"{digest}  {archive.name}\n", newline="\n")
print(archive, digest)
