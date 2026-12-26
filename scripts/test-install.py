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
    fake("cmake", """echo "$*" >> "$XDG_CACHE_HOME/build-calls"
        [ "${TEST_BUILD_FAIL:-0}" = 0 ] || exit 1
        if [ "$1" = --build ]; then
            mkdir -p "$2/bin/kwin/effects/configs" "$2/bin/kwin/effects/plugins" "$2/src/shaders"
            for target in bin/kwin/effects/configs/kwin_shapecorners_config.so bin/kwin/effects/plugins/kwin4_effect_shapecorners.so src/shaders/shapecorners.frag src/shaders/shapecorners_core.frag; do
                echo test-artifact > "$2/$target"
            done
        fi
        exit 0""")
    fake("systemctl", """
        case "$2" in
            is-enabled) if [ -f "$HOME/watcher-enabled" ]; then echo enabled; else exit 1; fi ;;
            is-active) [ -f "$HOME/watcher-active" ] ;;
            daemon-reload) [ "${TEST_WATCHER_FAIL:-}" != reload ] ;;
            enable) touch "$HOME/watcher-enabled" ;;
            restart)
                if [ "${TEST_WATCHER_FAIL:-}" = restart ] && [ ! -f "$HOME/watcher-failed-once" ]; then
                    touch "$HOME/watcher-failed-once"
                    rm -f "$HOME/watcher-active"
                    exit 1
                fi
                touch "$HOME/watcher-active" ;;
            stop) rm -f "$HOME/watcher-active" ;;
            disable) rm -f "$HOME/watcher-enabled" "$HOME/watcher-active" ;;
        esac""")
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
            current=$(cat "$HOME/active-style" 2>/dev/null || echo default)
            echo " * $current (current theme for this Plasma session)"
        else
            [ "$1" != "$FAIL" ] && printf '%s' "$1" > "$HOME/active-style"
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
    build_calls = home / "CACHE/build-calls"
    assert "vendor/KDE-Rounded-Corners" in build_calls.read_text()
    assert "--build" not in build_calls.read_text()
    assert not (home / ".local/lib/qt6/plugins").exists()
    build_calls.write_text("")
    os.environ["TEST_BUILD_FAIL"] = "1"
    run("./install.sh", fail=True)
    assert not dest.exists() and not state.exists()
    assert not (home / "CONFIG/environment.d/kde-rounded-setup.conf").exists()
    del os.environ["TEST_BUILD_FAIL"]
    invalid = json.dumps(dict(activeRadius=37, inactiveRadius=999))
    run("./install.sh", "--window-settings", invalid, fail=True)
    assert not dest.exists() and not state.exists()
    for look in LOOKS.values():
        run(sys.executable, "scripts/effect-controls.py", "validate", json.dumps(look["advanced"]))
    for value in ("-1", "101", "12.5", "nope"):
        run("./install.sh", "--transparency", value, fail=True)
    assert not dest.exists() and not state.exists()
    watcher = home / "CONFIG/systemd/user"
    for failure in ("reload", "restart"):
        os.environ["TEST_WATCHER_FAIL"] = failure
        run("./install.sh", "--no-build-effect", "--blur", "--sync-colors", fail=True)
        assert (home / "active-style").read_text() == "default"
        assert not dest.exists() and not any(state.glob("*.json"))
        assert not list(watcher.glob("kde-rounded-colors.*"))
        assert not (home / "watcher-enabled").exists() and not (home / "watcher-active").exists()
        assert run("kreadconfig6", *size_key) == "17"
        assert run("kreadconfig6", *blur_key) == "false"
        assert run("kreadconfig6", "--file", home / "CONFIG/kdeglobals", "--group", "KDE",
                   "--key", "AnimationDurationFactor", "--default", "unset") == "unset"
    del os.environ["TEST_WATCHER_FAIL"]
    calls = home / "CACHE/dbus-calls"
    os.environ["TEST_BLUR_LOADED"] = "false"
    old_plugin = home / ".local/lib/qt6/plugins/plasma/kcms/systemsettings/kcm_kde_rounded_setup.so"
    old_desktop = home / "DATA/applications/kcm_kde_rounded_setup.desktop"
    for old in (old_plugin, old_desktop):
        old.parent.mkdir(parents=True, exist_ok=True)
        old.write_text("legacy panel")
    run("./install.sh")
    assert not old_plugin.exists() and not old_desktop.exists()
    retired = list(state.glob("retired-panel-*"))
    assert len(retired) == 1
    assert (retired[0] / old_plugin.name).read_text() == "legacy panel"
    assert (retired[0] / old_desktop.name).read_text() == "legacy panel"
    assert "--build" in build_calls.read_text()
    manifest = json.loads((state / "user-effect.json").read_text())
    assert len(manifest) == 4 and all(Path(path).is_file() for path in manifest)
    plugin_config = home / "CONFIG/environment.d/kde-rounded-setup.conf"
    assert str(home / ".local/lib/qt6/plugins") in plugin_config.read_text()
    build_calls.write_text("")
    run("./install.sh", "--no-build-effect")
    assert not build_calls.read_text()
    assert run("kreadconfig6", *size_key) == "24"
    assert run("kreadconfig6", "--file", home / "CONFIG/kwinrc", "--group", "Plugins",
               "--key", "kwin4_effect_shapecornersEnabled") == "true"
    defaults = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
    assert defaults["markTranslucent"] is True
    light = json.loads((ROOT / "profiles/lightweight-effect.json").read_text())
    assert all(defaults[key] == value for key, value in light.items())
    assert defaults == json.loads((ROOT / "profiles/default.json").read_text())["advanced"]
    assert run("kreadconfig6", *blur_key) == "false"
    assert run("kreadconfig6", "--file", home / "CONFIG/kdeglobals", "--group", "KDE",
               "--key", "AnimationDurationFactor") == "0.75"
    assert "org.kde.kwin.Effects.loadEffect blur" not in calls.read_text()
    run("./install.sh", "--blur")
    assert json.loads((state / "preset.json").read_text())["finish"] == "glass"
    assert "org.kde.kwin.Effects.loadEffect blur" in calls.read_text()
    del os.environ["TEST_BLUR_LOADED"]
    calls.write_text("")
    run("./install.sh", "--glass", "--blur")
    assert "org.kde.kwin.Effects.loadEffect blur" not in calls.read_text()
    if "--mock-config" not in sys.argv:
        advanced = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        advanced.update(LOOKS["Glass"]["advanced"], includePopups=True)
        run("./install.sh", "--window-settings", json.dumps(advanced), "--glass")
        applied = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        assert applied == advanced, {k: (v, applied[k]) for k, v in advanced.items() if applied[k] != v}
    # The lightweight mode keeps requested radii, wins conflicting options in
    # either argument order, and records every changed field for restoration.
    lightweight = json.loads((ROOT / "profiles/lightweight-effect.json").read_text())
    requested = json.dumps(dict(activeRadius=29, inactiveRadius=27, shadow=90, markTranslucent=False))
    shadow_key = ["--file", home / "CONFIG/kwinrc", "--group", "Round-Corners", "--key", "ShadowSize"]
    run("kwriteconfig6", *shadow_key, "40")
    for args in (("--lightweight-effect", "--window-settings", requested),
                 ("--window-settings", requested, "--lightweight-effect")):
        run("./install.sh", *args)
        applied = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        assert applied["markTranslucent"] is True
        assert all(applied[key] == value for key, value in lightweight.items())
        assert applied["activeRadius"] == 29 and applied["inactiveRadius"] == 27
        assert "shadow" not in applied and run("kreadconfig6", *shadow_key) == "40"
    schema = json.loads(run(sys.executable, "scripts/effect-controls.py", "schema"))
    saved_lightweight = [row for row in json.loads((state / "settings.json").read_text())["values"]
                         if row[1] == "Round-Corners" and row[2] in {schema[k] for k in lightweight}]
    assert len(saved_lightweight) == len(lightweight)
    run("./install.sh", "--radius", "large", "--lightweight-effect")
    assert run("kreadconfig6", *size_key) == "24"
    build_calls.write_text("")
    window_before = (home / "CONFIG/kwinrc").read_bytes()
    run("./install.sh", "--solid", "--theme-only", "--keep-blur", "--keep-motion")
    assert not build_calls.read_text()
    assert (home / "CONFIG/kwinrc").read_bytes() == window_before
    assert json.loads((state / "preset.json").read_text())["finish"] == "solid"
    for size, pixels in RADII.items():
        for accent in ("system", "blue", "neutral", "lavender", "#23a970"):
            run("./install.sh", "--radius", size, "--accent", accent, "--effect",
                "--minimal-motion", "--glass", "--blur")
            assert run("kreadconfig6", *size_key) == str(pixels)
        assert b"opacity:0.84" in gzip.decompress((dest / "dialogs/background.svgz").read_bytes())
        assert run("kreadconfig6", *blur_key) == "true"
        assert ["kwinrc", "Plugins", "blurEnabled", "false"] in json.loads(
            (state / "settings.json").read_text())["values"]
        assert b"opacity:0.84" not in gzip.decompress((dest / "opaque/dialogs/background.svgz").read_bytes())
        assert b"#23a970" in gzip.decompress((dest / "widgets/tabbar.svgz").read_bytes())
        assert b"mask-topleft" in gzip.decompress((dest / "widgets/tooltip.svgz").read_bytes())
        print(size, "passed all accents")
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
    surface_record = state / "surfaces.json"
    saved_surfaces = json.loads(surface_record.read_text())
    saved_surfaces["notifications"]["radius"] = "square"
    surface_record.write_text(json.dumps(saved_surfaces))
    originals = {name: (state / name).read_bytes() for name in ("settings.json", "preset.json", "surfaces.json")}
    run(sys.executable, "scripts/sync-service.py", "enable")
    previous_unit = (watcher / "kde-rounded-colors.service")
    previous_unit.write_text(previous_unit.read_text() + "\n# customized\n")
    unit_contents = previous_unit.read_bytes()
    (home / "watcher-failed-once").unlink()
    os.environ["TEST_WATCHER_FAIL"] = "restart"
    run("./install.sh", "--no-build-effect", "--radius", "small", "--sync-colors", fail=True)
    del os.environ["TEST_WATCHER_FAIL"]
    assert (home / "active-style").read_text() == dest.name
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    assert all((state / name).read_bytes() == contents for name, contents in originals.items())
    assert previous_unit.read_bytes() == unit_contents
    assert (home / "watcher-enabled").exists() and (home / "watcher-active").exists()
    assert run("kreadconfig6", *size_key) == "24"
    os.environ["FAIL"] = dest.name
    run("./install.sh", fail=True)
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    os.environ["FAIL"] = "default"
    run("./uninstall.sh", fail=True)
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    assert (state / "settings.json").is_file()
    assert surface_record.read_bytes() == originals["surfaces.json"]
    os.environ["FAIL"] = ""
    run("./uninstall.sh")
    assert run("kreadconfig6", *size_key) == "17"
    assert run("kreadconfig6", *blur_key) == "false"
    for filename, group, key, old in saved_lightweight:
        restored = run("kreadconfig6", "--file", home / "CONFIG" / filename,
                       "--group", group, "--key", key, "--default", "__MISSING__")
        assert restored == ("__MISSING__" if old is None else old), (key, old, restored)
    assert not dest.exists() and not (state / "settings.json").exists()
    assert not surface_record.exists()
    # Simulate surface settings left behind by an older uninstall script.
    surface_record.write_bytes(originals["surfaces.json"])
    run("./install.sh", "--theme-only", "--radius", "small")
    reapplied = json.loads(surface_record.read_text())
    assert reapplied["popups"]["radius"] == "small"
    assert reapplied["notifications"]["radius"] == "large"
    run("./uninstall.sh")
    profiles = state / "profiles.json"
    profiles.write_text(json.dumps({"Old look": {"radius": "small", "accent": "system", "advanced": {
        "activeRadius": 12, "shadow": 30, "nativeShadows": False, "inactiveShadowColor": "#000000"}}}))
    assert load_file(profiles)["Old look"]["advanced"] == {"activeRadius": 12}
    for filename in ("profiles.json", "preset.json"):
        file = state / filename
        file.write_text("{")
        assert load_file(file) == {}
        assert next(state.glob(file.stem + ".damaged-*.json")).read_text() == "{"
    print("Validation, backup retention, rollback, restore and profile recovery passed")
