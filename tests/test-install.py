"""Isolated lifecycle tests. No running Plasma, systemd or KWin required."""
import hashlib
import gzip
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from looks import LOOKS, RADII, load_file

ROOT = Path(__file__).resolve().parents[1]


def run(*args, fail=False):
    if args[0] == "./install.sh":
        args = ("bash", *args)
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
    os.environ.update(HOME=tmp, XDG_SESSION_TYPE="wayland", PATH=tmp + ":" + os.environ["PATH"], QT_QPA_PLATFORM="offscreen",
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
    if [ "$2" = /ShapeCornersEffect ]; then
        if [ -z "$3" ]; then
            echo 'method QString org.kde.kwin.ShapeCorners.WindowManager.get_window_titles()'
            if [ -z "$OLD_EFFECT" ]; then echo 'method QStringList org.kde.kwin.ShapeCorners.WindowManager.thumbnailEffects()'; fi
        elif { [ "$3" = org.kde.kwin.ShapeCorners.WindowManager.supportsBlurRadius ] || [ "$3" = org.kde.kwin.ShapeCorners.WindowManager.supportsPlasmaBlur ]; } && [ -z "$OLD_EFFECT" ]; then
            echo true
        elif [ "$3" = org.kde.kwin.ShapeCorners.WindowManager.thumbnailEffects ]; then
            echo overview
            echo windowview
        else exit 1; fi
        exit 0
    fi
    case "$3" in
        *.loadedEffects) echo kwin4_effect_shapecorners ;;
        *.isEffectLoaded)
            if [ "$4" = kwin4_effect_shapecorners ]; then
                [ -e "$HOME/effect-off" ] && echo false || echo true
            else echo "${TEST_BLUR_LOADED:-true}"; fi ;;
        *.unloadEffect) [ "$4" != kwin4_effect_shapecorners ] || touch "$HOME/effect-off" ;;
        *.loadEffect)
            if [ "$4" = kwin4_effect_shapecorners ]; then rm -f "$HOME/effect-off"; fi
            echo true ;;
        *.reconfigure|*.reconfigureEffect) exit 0 ;;
        *) exit 1 ;;
    esac""")
    fake("msgfmt", "exit 0")
    fake("plasmashell", "echo plasmashell 6.8")
    fake("plasma-apply-desktoptheme", """
        if [ "$1" = --list-themes ]; then
            current=$(cat "$HOME/active-style" 2>/dev/null || echo default)
            echo " * $current (current theme for this Plasma session)"
        else
            echo "$1" >> "$HOME/style-calls"
            if [ "$1" = "$IGNORE_STYLE" ]; then exit 0; fi
            if [ "$1" = "$FAIL_ONCE" ] && [ ! -e "$HOME/style-failed" ]; then
                touch "$HOME/style-failed"
                exit 1
            fi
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
if file.name == "plasmarc" and args[3] == "BlurBehindEffect":
    import configparser
    data = configparser.ConfigParser(interpolation=None)
    data.optionxform = str
    data.read(file)
    if tool.endswith("kreadconfig6"):
        print(data.get(args[3], args[5], fallback=args[-1]))
    else:
        if not data.has_section(args[3]):
            data.add_section(args[3])
        data.set(args[3], args[5], args[-1])
        with file.open("w") as stream:
            data.write(stream)
    sys.exit(0)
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
    shutil.copytree(ROOT / "assets/plasma" / dest.name, styles / "default")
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
    run("./install.sh", "--upgrade", fail=True)
    run("./install.sh", "--notifications-source", tmp, fail=True)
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
    # The previous style can have whitespace. Unknown listings must not be
    # reinterpreted as Breeze, even when Breeze happens to be installed.
    current = home / "active-style"
    current.write_text("")
    run("./install.sh", "--theme-only", fail=True)
    assert not dest.exists() and not (state / "settings.json").exists()
    current.write_text("My Plasma Style")
    shutil.copytree(styles / "default", styles / current.read_text())
    run("./install.sh", "--theme-only", "--keep-motion", "--keep-blur")
    assert json.loads((state / "settings.json").read_text())["theme"] == "My Plasma Style"
    os.environ["IGNORE_STYLE"] = "My Plasma Style"
    run("./install.sh", "--restore", fail=True)
    assert current.read_text() == dest.name and (state / "settings.json").exists()
    del os.environ["IGNORE_STYLE"]
    run("./install.sh", "--restore")
    assert current.read_text() == "My Plasma Style"
    current.write_text("default")
    calls = home / "CACHE/dbus-calls"
    os.environ["TEST_BLUR_LOADED"] = "false"
    old_plugin = home / ".local/lib/qt6/plugins/plasma/kcms/systemsettings/kcm_kde_rounded_setup.so"
    old_desktop = home / "DATA/applications/kcm_kde_rounded_setup.desktop"
    for old in (old_plugin, old_desktop):
        old.parent.mkdir(parents=True, exist_ok=True)
        old.write_text("legacy panel")
    build = home / "CACHE/kde-rounded-setup/kwin-effect-build"
    cmake_files = build / "CMakeFiles"
    cmake_files.mkdir(parents=True)
    cache = build / "CMakeCache.txt"
    old_source = home / "old checkout/vendor/KDE-Rounded-Corners"
    cache.write_text(f"CMAKE_HOME_DIRECTORY:INTERNAL={old_source}\n")
    run("./install.sh", "--setup", "--solid", fail=True)
    os.environ["FAIL"] = dest.name
    run("./install.sh", "--setup", fail=True)
    del os.environ["FAIL"]
    assert (state / "user-effect.json").exists() and not dest.exists()
    assert not (state / "settings.json").exists()
    assert json.loads(run("./install.sh", "--diagnose"))["setupIncomplete"]
    os.environ["IGNORE_STYLE"] = dest.name
    run("./install.sh", "--setup", fail=True)
    assert current.read_text() == "default" and not dest.exists()
    del os.environ["IGNORE_STYLE"]
    run("./install.sh", "--upgrade", fail=True)
    run("./install.sh", "--setup")
    theme_blur = ["--file", dest / "plasmarc", "--group", "BlurBehindEffect", "--key", "enabled"]
    assert run("kreadconfig6", *theme_blur) == "false"
    assert "defaultWallpaperTheme" in (dest / "plasmarc").read_text()
    report = json.loads(run("./install.sh", "--diagnose"))
    assert not report["setupIncomplete"]
    assert report["paused"] is False and report["roundedTheme"] is True
    assert report["popupBlurRequested"] is False
    assert report["blurRadiusSupport"] is True
    assert report["thumbnailSupport"] == ["overview", "windowview"]
    os.environ["OLD_EFFECT"] = "1"
    old_report = json.loads(run("./install.sh", "--diagnose"))
    assert "Sign out" in old_report["thumbnailSupport"]
    assert old_report["blurRadiusSupport"] is None
    assert json.loads(run(sys.executable, "scripts/surface-style.py", "read"))["needsRelogin"]
    del os.environ["OLD_EFFECT"]
    for flag in ("DisableRoundTile", "DisableRoundMaximize"):
        assert run("kreadconfig6", *size_key[:-1], flag) == "false"
    assert run("kreadconfig6", *size_key[:-1], "DisableRoundFullScreen") == "true"
    assert not cache.exists() and not cmake_files.exists()
    assert not old_plugin.exists() and not old_desktop.exists()
    retired = list(state.glob("retired-panel-*"))
    assert len(retired) == 1
    assert (retired[0] / old_plugin.name).read_text() == "legacy panel"
    assert (retired[0] / old_desktop.name).read_text() == "legacy panel"
    assert "--build" in build_calls.read_text()
    manifest = json.loads((state / "user-effect.json").read_text())
    assert all(Path(path).is_file() for path in manifest)
    runtime = home / "DATA/kde-rounded-setup/runtime"
    assert str(runtime / "scripts/surface-style.py") in manifest
    launcher = home / "DATA/applications/rounded-setup.desktop"
    assert not launcher.exists() and str(launcher) not in manifest
    surface = runtime / "scripts/surface-style.py"
    view = json.loads(run(sys.executable, surface, "read"))
    assert view["shared"] and view["canRepair"] and not view["available"] and not view["needsRelogin"]
    edited = dict(view["popups"], radius="small", transparency=27)
    run(sys.executable, surface, "apply-shared", "notifications", json.dumps(edited), fail=True)
    run(sys.executable, surface, "apply", "popups", json.dumps(edited), fail=True)
    shared = [sys.executable, surface, "apply-shared", "popups"]
    protected = [dest / "dialogs/rounded-notification.svgz", state / "preset.json", home / "CONFIG/kwinrc"]
    before = {f: f.read_bytes() for f in protected}
    art = dest / "dialogs/background.svgz"
    old = art.read_bytes()
    os.environ["FAIL"] = "default"
    run(*shared, json.dumps(edited), fail=True)
    del os.environ["FAIL"]
    os.environ["FAIL_ONCE"] = dest.name
    run(*shared, json.dumps(edited), fail=True)
    del os.environ["FAIL_ONCE"]
    assert (home/"style-failed").exists() and (home/"active-style").read_text() == dest.name
    assert art.read_bytes() == old and json.loads((state/"surfaces.json").read_text())["popups"] == view["popups"]
    run(*shared, json.dumps(edited))
    assert b"opacity:0.73" in gzip.decompress(art.read_bytes())
    assert json.loads((state/"surfaces.json").read_text()) == {"popups": edited, "notifications": view["notifications"]}
    run(*shared, json.dumps(view["popups"]))
    assert all(f.read_bytes() == b for f,b in before.items())
    print("Manual shared popup edits and rollback passed")
    # Simulate a prior version with a managed launcher and a separate restore script.
    old_restore = runtime / "uninstall.sh"
    old_profile = runtime / "profiles/default.json"
    old_profile.parent.mkdir()
    old_manifest = manifest.copy()
    for old in (launcher, old_restore, old_profile):
        old.write_text("old version")
        old_manifest[str(old)] = hashlib.sha256(old.read_bytes()).hexdigest()
    (state / "user-effect.json").write_text(json.dumps(old_manifest))
    assert "Theme assets passed" in run(runtime / "install.sh", "--check", "--no-build-effect")
    assert json.loads(run(sys.executable, runtime / "scripts/surface-style.py", "read"))["windowsLive"] is True
    originals = {file: file.read_bytes() for file in (home / "CONFIG/kwinrc", state / "surfaces.json",
                                                     state / "preset.json", state / "settings.json")}
    run("./install.sh", "--setup")
    assert not launcher.exists() and not old_restore.exists() and not old_profile.exists()
    assert json.loads((state / "user-effect.json").read_text()) == manifest
    launcher.write_text("custom launcher")
    (state / "user-effect.json").write_text(json.dumps(old_manifest))
    run("./install.sh", "--upgrade")
    assert launcher.read_text() == "custom launcher"
    assert all(file.read_bytes() == original for file, original in originals.items())
    assert not (home / "watcher-enabled").exists()
    plugin_config = home / "CONFIG/environment.d/kde-rounded-setup.conf"
    assert str(home / ".local/lib/qt6/plugins") in plugin_config.read_text()
    assert str(plugin_config) in manifest
    build_calls.write_text("")
    run("./install.sh", "--no-build-effect")
    assert not build_calls.read_text()
    assert run("kreadconfig6", *size_key) == "24"
    assert run("kreadconfig6", "--file", home / "CONFIG/kwinrc", "--group", "Plugins",
               "--key", "kwin4_effect_shapecornersEnabled") == "true"
    defaults = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
    assert defaults["markTranslucent"] is True
    assert defaults["outline"] == defaults["inactiveOutline"] == 3
    assert defaults["activePrimaryRole"] == defaults["inactivePrimaryRole"] == 12
    assert defaults["activePrimaryAlpha"] == 255 and defaults["inactivePrimaryAlpha"] == 204
    assert not defaults["skipTileOutline"] and defaults["skipFullOutline"] and defaults["skipMaxOutline"]
    assert defaults == json.loads((ROOT / "assets/profiles/default.json").read_text())["advanced"]
    assert run("kreadconfig6", *blur_key) == "false"
    assert run("kreadconfig6", "--file", home / "CONFIG/kdeglobals", "--group", "KDE",
               "--key", "AnimationDurationFactor") == "0.75"
    assert "org.kde.kwin.Effects.loadEffect blur" not in calls.read_text()
    scope = [*size_key[:-1], "PlasmaOnlyBlur"]
    os.environ["OLD_EFFECT"] = "1"
    run("./install.sh", "--theme-only", "--plasma-blur", "--keep-motion", fail=True)
    del os.environ["OLD_EFFECT"]
    assert run("kreadconfig6", *theme_blur) == "false"
    run("./install.sh", "--theme-only", "--plasma-blur", "--keep-motion")
    assert run("kreadconfig6", *scope) == run("kreadconfig6", *theme_blur) == "true"
    assert run("kreadconfig6", *blur_key) == "false"
    assert "reconfigureEffect kwin4_effect_shapecorners" in calls.read_text()
    report = json.loads(run("./install.sh", "--diagnose"))
    assert report["plasmaBlurSupport"] and report["plasmaOnlyBlur"]
    run("./install.sh", "--theme-only", "--keep-blur", "--keep-motion")
    assert run("kreadconfig6", *scope) == run("kreadconfig6", *theme_blur) == "true"
    run("./install.sh", "--theme-only", "--window-blur", "--keep-motion")
    assert run("kreadconfig6", *scope) == "false"
    assert run("kreadconfig6", *theme_blur) == "false"
    assert run("kreadconfig6", *blur_key) == "true"
    cmake_files.mkdir()
    cache.write_text(f"CMAKE_HOME_DIRECTORY:INTERNAL={ROOT / 'vendor/KDE-Rounded-Corners'}\n")
    style_calls = home / "style-calls"
    style_calls.write_text("")
    run("./install.sh", "--blur")
    assert run("kreadconfig6", *theme_blur) == "true"
    assert style_calls.read_text().splitlines() == ["default", dest.name]
    style_calls.write_text("")
    run("./install.sh", "--theme-only", "--keep-blur", "--keep-motion")
    assert run("kreadconfig6", *theme_blur) == "true"
    assert style_calls.read_text().splitlines() == [dest.name]
    style_calls.write_text("")
    run("./install.sh", "--theme-only", "--no-blur", "--keep-motion")
    assert run("kreadconfig6", *theme_blur) == "false"
    assert style_calls.read_text().splitlines() == ["default", dest.name]
    run("./install.sh", "--blur")
    protected = [home / "CONFIG/kwinrc", home / "CONFIG/kdeglobals", state / "preset.json", state / "surfaces.json"]
    before = {f: f.read_bytes() for f in protected}
    style = home / "active-style"
    style.write_text("another-theme")
    old_config = (dest / "plasmarc").read_bytes()
    os.environ["FAIL"] = dest.name
    run(runtime / "install.sh", "--repair-popups", fail=True)
    del os.environ["FAIL"]
    assert style.read_text() == "another-theme" and (dest / "plasmarc").read_bytes() == old_config
    run(runtime / "install.sh", "--repair-popups")
    assert style.read_text() == dest.name and run("kreadconfig6", *theme_blur) == "false"
    style_calls.write_text("")
    run("./install.sh", "--repair-popups")
    assert style_calls.read_text().splitlines() == ["default", dest.name]
    assert all(f.read_bytes() == b for f,b in before.items())
    print("Popup repair, activation and settings preservation passed")
    assert cache.is_file() and cmake_files.is_dir()
    assert json.loads((state / "preset.json").read_text())["finish"] == "glass"
    assert "org.kde.kwin.Effects.loadEffect blur" in calls.read_text()
    del os.environ["TEST_BLUR_LOADED"]
    calls.write_text("")
    run("./install.sh", "--glass", "--blur")
    assert "org.kde.kwin.Effects.loadEffect blur" not in calls.read_text()
    if "--mock-config" not in sys.argv:
        advanced = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        advanced.update(LOOKS["Glass"]["advanced"], includePopups=True)
        run("./install.sh", "--window-settings", json.dumps(advanced), "--glass", "--blur")
        applied = json.loads(run(sys.executable, "scripts/effect-controls.py", "read"))
        assert applied == advanced, {k: (v, applied[k]) for k, v in advanced.items() if applied[k] != v}
    # The Desktop Effects checkbox and panel both preserve the active look.
    master = runtime / "scripts/master.py"
    plugin = ["--file", home / "CONFIG/kwinrc", "--group", "Plugins", "--key", "kwin4_effect_shapecornersEnabled"]
    motion = ["--file", home / "CONFIG/kdeglobals", "--group", "KDE", "--key", "AnimationDurationFactor"]
    before_pause = {f: (state / f).read_bytes() for f in ("settings.json", "preset.json", "surfaces.json")}
    radius_before = run("kreadconfig6", *size_key)
    run(sys.executable, master, "off")
    run("./install.sh", "--repair-popups", fail=True)
    assert (home / "active-style").read_text() == "default"
    assert run("kreadconfig6", *plugin) == run("kreadconfig6", *blur_key) == "false"
    assert run("kreadconfig6", *motion, "--default", "unset") == "unset"
    run(sys.executable, master, "sync")
    run(sys.executable, "scripts/effect-controls.py", "apply", '{"activeRadius":73}', fail=True)
    assert run("kreadconfig6", *size_key) == radius_before
    assert all((state / f).read_bytes() == data for f, data in before_pause.items())
    os.environ["FAIL"] = dest.name
    run(sys.executable, master, "on", fail=True)
    del os.environ["FAIL"]
    assert (state / "paused.json").exists() and run("kreadconfig6", *plugin) == "false"
    run(sys.executable, master, "on")
    assert (home / "active-style").read_text() == dest.name and not (state / "paused.json").exists()
    assert run("kreadconfig6", *blur_key) == "true" and run("kreadconfig6", *motion) == "0.75"
    run("kwriteconfig6", *plugin, "false")
    run(sys.executable, master, "sync")
    run("kwriteconfig6", *motion, "0.42")
    (home / "active-style").write_text("another-theme")
    run("kwriteconfig6", *plugin, "--delete")
    run(sys.executable, master, "sync")
    assert (home / "active-style").read_text() == "another-theme"
    assert run("kreadconfig6", *motion) == "0.42"
    (home / "active-style").write_text(dest.name)
    print("Master switch, activation rollback and independent KDE changes passed")
    # The lightweight mode keeps requested radii, wins conflicting options in
    # either argument order, and records every changed field for restoration.
    lightweight = json.loads((ROOT / "assets/profiles/lightweight-effect.json").read_text())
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
    stamps = {p: p.stat().st_mtime_ns for p in dest.rglob("*.svg*")}
    run(sys.executable, "scripts/sync.py", "refresh")
    assert all(p.stat().st_mtime_ns == stamp for p, stamp in stamps.items())
    # Breeze Global Theme drops the local override while writing its defaults.
    # A manual style choice must win, even after another global change.
    sync = runtime / "scripts/sync.py"
    style = home / "active-style"
    kde = home / "CONFIG/kdedefaults"
    kde.mkdir(exist_ok=True)
    package = kde / "package"
    run("kwriteconfig6", "--file", kde / "plasmarc", "--group", "Theme", "--key", "name", "default")
    run(sys.executable, sync, "remember")
    style.write_text("default")
    package.write_text("org.kde.breezedark.desktop")
    assert not json.loads(run("./install.sh", "--diagnose"))["roundedTheme"]
    run(sys.executable, sync, "watch")
    assert style.read_text() == dest.name
    style.write_text("default")
    run(sys.executable, sync, "watch")
    assert style.read_text() == "default"
    package.write_text("org.kde.breeze.desktop")
    run(sys.executable, sync, "watch")
    assert style.read_text() == "default"
    style.write_text(dest.name)
    run(sys.executable, sync, "remember")
    style.write_text("another-theme")
    package.write_text("custom")
    run(sys.executable, sync, "watch")
    assert style.read_text() == "another-theme"
    style.write_text(dest.name)
    run(sys.executable, sync, "remember")
    (state / "paused.json").write_text("{}")
    style.write_text("default")
    package.write_text("org.kde.breezedark.desktop")
    run(sys.executable, sync, "watch")
    assert style.read_text() == "default"
    (state / "paused.json").unlink()
    style.write_text(dest.name)
    print("Global theme recovery, manual Plasma styles and pause passed")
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
    assert str(runtime / "scripts/sync.py") in previous_unit.read_text()
    assert " watch" in previous_unit.read_text()
    paths = (watcher / "kde-rounded-colors.path").read_text()
    assert str(package) in paths and str(home / "CONFIG/plasmarc") in paths
    assert (state / "rounded-style-active").read_text() == str(package.stat().st_mtime_ns)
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
    run("./install.sh", "--restore", fail=True)
    assert before == (dest / "dialogs/background.svgz").read_bytes()
    assert (state / "settings.json").is_file()
    assert surface_record.read_bytes() == originals["surfaces.json"]
    os.environ["FAIL"] = ""
    run("./install.sh", "--restore")
    assert run("kreadconfig6", *size_key) == "17"
    assert run("kreadconfig6", *blur_key) == "false"
    for filename, group, key, old in saved_lightweight:
        restored = run("kreadconfig6", "--file", home / "CONFIG" / filename,
                       "--group", group, "--key", key, "--default", "__MISSING__")
        assert restored == ("__MISSING__" if old is None else old), (key, old, restored)
    assert not dest.exists() and not (state / "settings.json").exists()
    assert not surface_record.exists() and not (state / "rounded-style-active").exists()
    assert "updated" in run("./install.sh", "--setup")
    assert not dest.exists() and not (state / "settings.json").exists()
    # Simulate surface settings left behind by an older uninstall script.
    surface_record.write_bytes(originals["surfaces.json"])
    run("./install.sh", "--theme-only", "--radius", "small")
    reapplied = json.loads(surface_record.read_text())
    assert reapplied["popups"]["radius"] == "small"
    assert reapplied["notifications"]["radius"] == "large"
    run("./install.sh", "--restore")
    profiles = state / "profiles.json"
    profiles.write_text(json.dumps({"Old look": {"radius": "small", "accent": "system", "advanced": {
        "activeRadius": 12, "shadow": 30, "nativeShadows": False, "inactiveShadowColor": "#000000"}}}))
    assert load_file(profiles)["Old look"]["advanced"] == {"activeRadius": 12}
    for filename in ("profiles.json", "preset.json"):
        file = state / filename
        file.write_text("{")
        assert load_file(file) == {}
        assert next(state.glob(file.stem + ".damaged-*.json")).read_text() == "{"
    removed = run("./install.sh", "--uninstall")
    assert "finish unloading" in removed and "to load" not in removed
    assert not any(Path(path).exists() for path in manifest)
    print("Validation, backup retention, rollback, restore and profile recovery passed")
