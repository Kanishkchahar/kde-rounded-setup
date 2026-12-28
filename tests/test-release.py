"""Inspect each package without installing it or accessing the desktop."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

stage = Path(sys.argv[1]).resolve()
version = (stage / "kde-rounded-setup/VERSION").read_text().strip()
archive = stage / f"kde-rounded-setup-{version}.tar.gz"
checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
effect = stage / "kde-rounded-setup/vendor/KDE-Rounded-Corners/src/metadata.json"
assert json.loads(effect.read_text())["KPlugin"]["Version"] == version
assert checksum in (stage / "aur/.SRCINFO").read_text()
assert checksum in (stage / "aur/PKGBUILD").read_text()
with tarfile.open(stage / f"kde-rounded-setup-{version}-kde-store.tar.gz") as kit:
    assert version in kit.extractfile("kde-store/listing.md").read().decode()
    assert len([name for name in kit.getnames() if name.endswith(".png")]) == 4
with tarfile.open(archive) as tar:
    assert not any(name.endswith(("desktop-tour.mp4", "desktop-tour.webp", ".pyc")) for name in tar.getnames())
    assert not any(name.startswith("/") or ".." in Path(name).parts for name in tar.getnames())


def extract(package, destination):
    subprocess.run(["bsdtar", "-xf", package, "-C", destination], check=True)


for suffix in (".deb", ".rpm", ".pkg.tar.zst"):
    package, = stage.glob("*" + suffix)
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        extract(package, root)
        if suffix == ".deb":
            control, = root.glob("control.tar.*")
            extract(control, root)
            assert "kwin-dev" in (root / "control").read_text()
            data, = root.glob("data.tar.*")
            extract(data, root)
        if suffix == ".pkg.tar.zst":
            assert "depend = kwin" in (root / ".PKGINFO").read_text()
        source = root / "usr/share/kde-rounded-setup/source"
        assert (source / "VERSION").read_text().strip() == version
        for original in (stage / "kde-rounded-setup").rglob("*"):
            if original.is_file():
                copy = source / original.relative_to(stage / "kde-rounded-setup")
                assert copy.read_bytes() == original.read_bytes(), copy
        assert not list(root.rglob("*.so"))
        wrapper = root / "usr/bin/kde-rounded-setup"
        assert os.access(wrapper, os.X_OK)
        output = subprocess.check_output([wrapper, "--help"], text=True)
        assert "--setup" in output and "--window-blur" in output
        subprocess.run([sys.executable, source / "scripts/check-theme.py", "--assets-only"], check=True)
        print(package.name, "contents and launcher passed")
