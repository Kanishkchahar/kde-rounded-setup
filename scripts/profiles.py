"""Portable looks and optional local-time switching for the installed panel."""
from datetime import datetime
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from looks import valid_preset
from master import STATE, CONFIG, PAUSED, THEME, active_theme, enabled

ROOT = Path(__file__).resolve().parents[1]
RUNTIME = Path(os.environ.get("XDG_DATA_HOME", Path.home()/".local/share"))/"kde-rounded-setup/runtime"
SCHEDULE = STATE/"schedule.json"
UNITS = CONFIG/"systemd/user"
NAME = "kde-rounded-looks"
TIMER = NAME+".timer"
SERVICE = NAME+".service"
MARKER = "# Managed by KDE Rounded Setup\n"


def validate(value):
    if not valid_preset(value) or set(value) - {
            "radius", "tooltipRadius", "accent", "glass", "transparency",
            "advanced", "motion", "sync", "blur", "windowBlur", "effect"}:
        raise ValueError("Invalid appearance profile")
    for key in ("motion", "sync", "blur", "windowBlur", "glass", "effect"):
        if key in value and type(value[key]) is not bool:
            raise ValueError("Invalid switch " + key)
    if value.get("blur") and value.get("windowBlur") is False:
        raise ValueError("Popup blur requires KWin blur")
    if "advanced" in value:
        if not isinstance(value["advanced"], dict):
            raise ValueError("Invalid window controls")
        if value["advanced"]:
            subprocess.run([sys.executable, ROOT/"scripts/effect-controls.py", "validate",
                            json.dumps(value["advanced"])], check=True)
    return value


def load_external(path):
    # Never repair, rename or execute a file selected by the user.
    if not path.is_file() or path.stat().st_size > 65536:
        raise ValueError("Select a JSON profile up to 64 KiB")
    return validate(json.loads(path.read_text(encoding="utf-8")))


def period(day, night, now):
    for value in (day, night, now):
        if not re.fullmatch(r"(?:[01][0-9]|2[0-3]):[0-5][0-9]", value):
            raise ValueError("Use 24-hour HH:MM times")
    if day == night:
        raise ValueError("Day and night must start at different times")
    daytime = day <= now < night if day < night else now >= day or now < night
    return "day" if daytime else "night"


def systemctl(*args, **kwargs):
    return subprocess.run(["systemctl", "--user", *args], timeout=12, **kwargs)


def atomic(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        staged = Path(tmp)/path.name
        staged.write_text(data)
        staged.replace(path)


def configure(day, night, light, dark):
    period(day, night, "00:00")
    if not (RUNTIME/"scripts/profiles.py").is_file():
        raise ValueError("Upgrade the installed panel before scheduling looks")
    saved = json.loads((STATE/"profiles.json").read_text())
    settings = dict(day=validate(saved[light]), night=validate(saved[dark]),
                    dayStart=day, nightStart=night, dayName=light, nightName=dark)
    def quote(path):
        return json.dumps(str(path), ensure_ascii=False).replace("%", "%%").replace("$", "$$")
    service = (MARKER + "[Unit]\nDescription=Apply a scheduled Rounded Setup look\n"
               "[Service]\nType=oneshot\nExecStart=" + quote(sys.executable) + " " +
               quote(RUNTIME/"scripts/profiles.py") + " tick\n")
    timer = (MARKER + "[Unit]\nDescription=Switch day and night looks\n[Timer]\n"
             f"OnCalendar=*-*-* {day}:00\nOnCalendar=*-*-* {night}:00\n"
             "OnStartupSec=90s\nPersistent=true\nAccuracySec=5s\n[Install]\nWantedBy=timers.target\n")
    files = {UNITS/SERVICE: service, UNITS/TIMER: timer, SCHEDULE: json.dumps(settings)}
    previous = {p: p.read_text() if p.exists() else None for p in files}
    for p in (UNITS/SERVICE, UNITS/TIMER):
        if p.is_symlink() or (previous[p] is not None and not previous[p].startswith(MARKER)):
            raise ValueError(f"Unmanaged unit {p.name}")
    try:
        for p, content in files.items():
            atomic(p, content)
        systemctl("daemon-reload", check=True)
        systemctl("enable", TIMER, check=True)
        systemctl("restart", TIMER, check=True)
    except (OSError, subprocess.SubprocessError):
        if not previous[SCHEDULE]:
            systemctl("disable", "--now", TIMER)
        for path, content in previous.items():
            if content is None:
                path.unlink(missing_ok=True)
            else:
                atomic(path, content)
        systemctl("daemon-reload")
        if previous[SCHEDULE]:
            systemctl("restart", TIMER)
        raise


def disable():
    if not SCHEDULE.exists():
        return
    for path in (UNITS/TIMER, UNITS/SERVICE):
        if path.is_symlink() or (path.exists() and not path.read_text().startswith(MARKER)):
            raise ValueError("Schedule unit was replaced")
    if (UNITS/TIMER).exists():
        systemctl("disable", "--now", TIMER, check=True)
        systemctl("stop", SERVICE, check=True)
    for path in (UNITS/TIMER, UNITS/SERVICE, SCHEDULE):
        path.unlink(missing_ok=True)
    systemctl("daemon-reload", check=True)


def tick():
    if not SCHEDULE.exists() or PAUSED.exists() or not enabled() or active_theme() != THEME:
        return
    settings = json.loads(SCHEDULE.read_text())
    key = period(settings["dayStart"], settings["nightStart"], datetime.now().strftime("%H:%M"))
    look = validate(settings[key])
    args = ["bash", ROOT/"install.sh", "--no-build-effect", "--radius", look["radius"],
            "--tooltip-radius", look.get("tooltipRadius","follow"), "--accent", look["accent"]]
    if look.get("advanced"):
        args += ["--window-settings", json.dumps(look["advanced"])]
    else:
        args.append("--theme-only")
    args += ["--transparency", str(look.get("transparency",16))] if look.get("glass") else ["--solid"]
    args.append("--keep-motion" if "motion" not in look else "--minimal-motion" if look["motion"] else "--normal-motion")
    if look.get("blur"):
        args.append("--blur")
    elif look.get("windowBlur"):
        args.append("--window-blur")
    else:
        args.append("--no-blur" if "blur" in look or "windowBlur" in look else "--keep-blur")
    subprocess.run(args, check=True)


if __name__ == "__main__":
    try:
        action = sys.argv[1]
        if action == "import":
            print(json.dumps(load_external(Path(sys.argv[2]))))
        elif action == "schedule":
            configure(*sys.argv[2:])
        elif action == "disable":
            disable()
        elif action == "tick":
            tick()
        else:
            sys.exit("Use import FILE, schedule HH:MM HH:MM DAY_NAME NIGHT_NAME, disable or tick")
    except (ValueError, OSError, KeyError, TypeError, IndexError, subprocess.SubprocessError) as exc:
        sys.exit(f"Could not process the profile ({exc})")
