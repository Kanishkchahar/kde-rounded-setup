"""Manage the optional systemd user path watcher."""
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent.parent
runtime = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local/share")) / "kde-rounded-setup/runtime"
if (runtime / "scripts/sync.py").is_file():
    root = runtime
config = Path(os.environ.get("XDG_CONFIG_HOME", Path.home() / ".config"))
units = config / "systemd/user"
name = "kde-rounded-colors"

def systemctl(*args, check=True, capture_output=False):
    return subprocess.run(["systemctl", "--user", *args], check=check,
                          capture_output=capture_output, text=True)

def quote(value):
    return '"' + str(value).replace("\\", "\\\\").replace('"', '\\"').replace('%', '%%') + '"'

if sys.argv[1] == "enable":
    units.mkdir(parents=True, exist_ok=True)
    service_unit = (
        "[Unit]\nDescription=Refresh KDE Rounded colors\n[Service]\nType=oneshot\nExecStart="
        + quote(sys.executable) + " " + quote(root / "scripts/sync.py") + " watch\n")
    binaries = [shutil.which(cmd) for cmd in ("plasmashell", "kwin_wayland", "kwin_x11")]
    watch = "".join("PathChanged=" + path.replace("%", "%%") + "\n" for path in binaries if path)
    for path in (config / "plasmarc", config / "kdedefaults/package"):
        watch += "PathChanged=" + str(path).replace("%", "%%") + "\n"
    path_unit = (
        "[Unit]\nDescription=Watch KDE color settings\n[Path]\nPathChanged="
        + str(config / "kdeglobals").replace("%", "%%") + "\n" + watch + "Unit=" + name
        + ".service\n[Install]\nWantedBy=default.target\n")
    path_name = name + ".path"
    enabled = systemctl("is-enabled", path_name, check=False, capture_output=True).stdout.strip()
    active = systemctl("is-active", "--quiet", path_name, check=False).returncode == 0
    with tempfile.TemporaryDirectory(dir=units) as directory:
        backup = Path(directory)
        updated = []
        enable_attempted = False
        try:
            for filename, contents in ((name + ".service", service_unit), (path_name, path_unit)):
                target = units / filename
                if target.exists() or target.is_symlink():
                    shutil.copy2(target, backup / filename, follow_symlinks=False)
                staged = backup / (filename + ".new")
                staged.write_text(contents)
                staged.replace(target)
                updated.append(filename)
            systemctl("daemon-reload")
            enable_attempted = True
            systemctl("enable", path_name)
            systemctl("restart", path_name)
            subprocess.run([sys.executable, root / "scripts/sync.py", "remember"], check=True)
        except (OSError, subprocess.CalledProcessError) as error:
            if enable_attempted:
                if not active:
                    systemctl("stop", path_name, check=False)
                if enabled != "enabled":
                    systemctl("disable", path_name, check=False)
            for filename in updated:
                original = backup / filename
                if original.exists() or original.is_symlink():
                    original.replace(units / filename)
                else:
                    (units / filename).unlink(missing_ok=True)
            if updated:
                systemctl("daemon-reload", check=False)
            if enable_attempted and enabled == "enabled-runtime":
                systemctl("enable", "--runtime", path_name, check=False)
            if enable_attempted and active:
                systemctl("restart", path_name, check=False)
            sys.exit(f"Could not enable color sync. {error}")
elif sys.argv[1] == "disable":
    if (units / (name + ".path")).exists():
        systemctl("disable", "--now", name + ".path")
else:
    sys.exit("Use enable or disable.")
