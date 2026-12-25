"""Isolated lifecycle tests. No running Plasma, systemd or KWin required."""
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from looks import LOOKS, RADII, load_file

ROOT = Path(__file__).resolve().parents[1]


def run(*args, fail=False):
    result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True)
    assert bool(result.returncode) == fail, (args, result.stdout, result.stderr)
    if not fail:
        assert "KWin could not load it" not in result.stderr, result.stderr
    return result.stdout.strip()


def fake(name, script):
    file = home / name
    file.write_text("#!/bin/sh\n" + script + "\n")
    file.chmod(0o755)


with tempfile.TemporaryDirectory(prefix="rounded test ") as tmp:
    home = Path(tmp)
    for kind in ("DATA", "CONFIG", "STATE", "CACHE"):
        os.environ[f"XDG_{kind}_HOME"] = str(home / kind)
        (home / kind).mkdir()
    os.environ.update(HOME=tmp, PATH=tmp + ":" + os.environ["PATH"], QT_QPA_PLATFORM="offscreen",
                      DBUS_SESSION_BUS_ADDRESS="unix:path=/nonexistent", XDG_DATA_DIRS=tmp)
    fake("systemctl", "exit 1")
    fake("qdbus6", """echo "$*" >> "$XDG_CACHE_HOME/dbus-calls"
    case "$3" in
        *.loadedEffects) echo kwin4_effect_shapecorners ;;
        *.isEffectLoaded) echo "${TEST_BLUR_LOADED:-true}" ;;
        *.loadEffect) [ "$4" = blur ] && echo true ;;
        *.reconfigure) exit 0 ;;
        *) exit 1 ;;
    esac""")
    fake("plasmashell", "echo plasmashell 6.8")
    fake("plasma-apply-desktoptheme", """
        if [ "$1" = --list-themes ]; then
            echo ' * default (current theme for this Plasma session)'
        else
            [ "$1" != "$FAIL" ]
        fi""")
    # Use real KDE config tools when available, a file-backed stand-in in CI.
    if "--mock-config" in sys.argv or not all(shutil.which(tool) for tool in ("kwriteconfig6", "kreadconfig6")):
        for tool in ("kwriteconfig6", "kreadconfig6"):
            fake(tool, """python3 - "$0" "$@" <<'END'
import json,sys
from pathlib import Path
tool, *args = sys.argv[1:]
file = Path(args[1])
values = json.loads(file.read_text()) if file.exists() else {}
key = args[3] + "/" + args[5]
if tool.endswith("kreadconfig6"):
    print(values.get(key, args[-1] if "--default" in args else ""))
else:
    if args[-1] == "--delete":
        values.pop(key, None)
    else:
        values[key] = args[-1]
    file.write_text(json.dumps(values))
END""")
    styles = home / "DATA/plasma/desktoptheme"
    dest = styles / "Default-Rounded-Popups"
    state = home / "STATE/kde-rounded-setup"
    shutil.copytree(ROOT / "plasma" / dest.name, styles / "default")
    # Installed styles may inherit variants that Breeze does not ship either.
    for relative in ("solid/dialogs/background.svgz", "opaque/widgets/tooltip.svgz"):
        (styles / "default" / relative).unlink()
    size_key = ["--file", home / "CONFIG/kwinrc", "--group", "Round-Corners", "--key", "Size"]
    run("kwriteconfig6", *size_key, "17")
    blur_key = ["--file", home / "CONFIG/kwinrc", "--group", "Plugins", "--key", "blurEnabled"]
    run("kwriteconfig6", *blur_key, "false")
    assert "Rounded Corners running" in run("./install.sh", "--check")
    invalid = json.dumps(dict(activeRadius=37, inactiveRadius=999))
    run("./install.sh", "--window-settings", invalid, fail=True)
    assert not dest.exists() and not state.exists()
    for look in LOOKS.values():
        run(sys.executable, "scripts/effect-controls.py", "validate", json.dumps(look["advanced"]))
    for value in ("-1", "101", "12.5", "nope"):
        run("./install.sh", "--transparency", value, fail=True)
    assert not dest.exists() and not state.exists()
    calls = home / "CACHE/dbus-calls"
    os.environ["TEST_BLUR_LOADED"] = "false"
    run("./install.sh", "--glass")
    assert "org.kde.kwin.Effects.loadEffect blur" in calls.read_text()
    del os.environ["TEST_BLUR_LOADED"]
    calls.write_text("")
    run("./install.sh", "--glass")
    assert "org.kde.kwin.Effects.loadEffect blur" not in calls.read_text()
    if "--mock-config" not in sys.argv:
        advanced = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        advanced.update(LOOKS["Glass"]["advanced"], includePopups=True)
        run("./install.sh", "--window-settings", json.dumps(advanced), "--glass")
        applied = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        assert applied == advanced, {k: (v, applied[k]) for k, v in advanced.items() if applied[k] != v}
    for size, pixels in RADII.items():
        for accent in ("system", "blue", "neutral", "lavender", "#23a970"):
            run("./install.sh", "--radius", size, "--accent", accent, "--effect",
                "--minimal-motion", "--glass")
            assert run("kreadconfig6", *size_key) == str(pixels)
        assert b"opacity:0.84" in gzip.decompress((dest / "dialogs/background.svgz").read_bytes())
        assert run("kreadconfig6", *blur_key) == "true"
        assert ["kwinrc", "Plugins", "blurEnabled", "false"] in json.loads(
            (state / "settings.json").read_text())["values"]
        assert b"opacity:0.84" not in gzip.decompress((dest / "opaque/dialogs/background.svgz").read_bytes())
        assert b"#23a970" in gzip.decompress((dest / "widgets/tabbar.svgz").read_bytes())
        assert b"mask-topleft" in gzip.decompress((dest / "widgets/tooltip.svgz").read_bytes())
        print(size, "passed all accents")
    fake("plasma-apply-desktoptheme", """
        if [ "$1" = --list-themes ]; then
            echo ' * Default-Rounded-Popups (current theme for this Plasma session)'
        else
            [ "$1" != "$FAIL" ]
        fi""")
    run("./install.sh", "--radius", "large", "--transparency", "37")
    assert json.loads((state / "preset.json").read_text())["transparency"] == 37
    refreshed = {}
    for relative in ("widgets/plasmoidheading.svgz", "widgets/tabbar.svgz"):
        file = dest / relative
        refreshed[relative] = gzip.decompress(file.read_bytes())
        file.write_bytes(gzip.compress(b"stale artwork"))
    run(sys.executable, "scripts/sync.py", "refresh")
    for relative, expected in refreshed.items():
        assert gzip.decompress((dest / relative).read_bytes()) == expected, relative
    assert b"opacity:0.63" in gzip.decompress((dest / "dialogs/background.svgz").read_bytes())
    run(sys.executable, "scripts/effect-controls.py", "apply", invalid, fail=True)
    assert run("kreadconfig6", *size_key) == "24"
    assert len(list((state / "backups").glob("Default-Rounded-Popups.*"))) == 3
    before = (dest / "dialogs/background.svgz").read_bytes()
    os.environ["FAIL"] = dest.name
    run("./install.sh", fail=True)
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    os.environ["FAIL"] = "default"
    run("./uninstall.sh", fail=True)
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    assert (state / "settings.json").is_file()
    os.environ["FAIL"] = ""
    run("./uninstall.sh")
    assert run("kreadconfig6", *size_key) == "17"
    assert run("kreadconfig6", *blur_key) == "false"
    assert not dest.exists() and not (state / "settings.json").exists()
    for filename in ("profiles.json", "preset.json"):
        file = state / filename
        file.write_text("{")
        assert load_file(file) == {}
        assert next(state.glob(file.stem + ".damaged-*.json")).read_text() == "{"
    print("Validation, backup retention, rollback, restore and profile recovery passed")
