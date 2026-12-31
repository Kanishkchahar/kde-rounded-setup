"""Time private KWin picker shortcuts using the profiling build's monotonic clock."""

import os
from pathlib import Path
from statistics import median
import subprocess
import sys
import time

from PySide6.QtCore import QCoreApplication
from PySide6.QtDBus import QDBusConnection, QDBusMessage


PICKERS = ("Overview", "Grid View", "ExposeAll")


def invoke(bus, name):
    message = QDBusMessage.createMethodCall(
        "org.kde.kglobalaccel", "/component/kwin", "org.kde.kglobalaccel.Component", "invokeShortcut")
    message.setArguments([name])
    sent = time.monotonic_ns() // 1000
    reply = bus.call(message)
    if reply.type() != QDBusMessage.ReplyMessage:
        raise SystemExit(reply.errorMessage())
    time.sleep(0.65)
    return sent


def measure(bus, log, name, count, enabled):
    opened = invoke(bus, name)
    closed = invoke(bus, name)
    lines = log.readlines()
    probes = [line.split() for line in lines if line.startswith("RoundedProbe ")]
    timings = [line.split() for line in lines if line.startswith("RoundedTiming ")]
    if len(probes) != 1 or len(timings) != 1 or any("No QSGTexture" in line for line in lines):
        raise SystemExit(f"{name}: expected one complete cycle with valid textures. "
                         f"Rebuild with ROUNDED_PROFILE_PREVIEWS=ON. Log tail: {lines[-5:]}")
    probe = probes[0]
    first, discovery, cards = map(int, probe[1:4])
    clipped = int(probe[-1])
    if cards != count or (clipped > 0) != enabled:
        raise SystemExit(f"{name}: unexpected mask or clipped draw count: {probe}")
    active, inactive, resumed = map(int, timings[0][1:])
    if not (first > 0 and opened <= active < active + first < closed <= inactive <= resumed):
        raise SystemExit(f"{name}: missing or out-of-order timestamps")
    return (active - opened, first, active + first - opened, inactive - closed,
            resumed - closed, discovery, clipped)


def main(count, repeats):
    if (os.environ.get("WAYLAND_DISPLAY") != "preview-bench"
            or Path(os.environ["XDG_RUNTIME_DIR"]) != Path.home() / "run"):
        raise SystemExit("Run inside tests/profile-previews.sh")
    app = QCoreApplication([])
    bus = QDBusConnection.sessionBus()
    initial = os.environ.get("ROUNDED_PROFILE_FIRST", "off")
    if initial not in ("off", "on"):
        raise SystemExit("ROUNDED_PROFILE_FIRST must be off or on")
    first = initial == "on"
    pair = (first, not first)
    results = {(name, enabled): [] for name in PICKERS for enabled in (False, True)}
    print("trial shortcut skip activation_us first_us open_us deactivate_us return_us discovery_us clipped_draws")
    with (Path.home() / "log").open(errors="replace") as log:
        # Warm each picker once, then reverse the order of each successive pair.
        for trial in range(repeats + 1):
            order = (first,) if trial == 0 else (pair if trial % 2 else pair[::-1])
            for enabled in order:
                subprocess.run(["kwriteconfig6", "--file", "kwinrc", "--group", "Round-Corners",
                                "--key", "SkipCoveredWindows", "--type", "bool", str(enabled).lower()], check=True)
                subprocess.run(["qdbus6", "org.kde.KWin", "/Effects",
                                "org.kde.kwin.Effects.reconfigureEffect", "kwin4_effect_shapecorners"], check=True)
                time.sleep(0.25)
                for name in PICKERS:
                    row = measure(bus, log, name, count, enabled)
                    print(trial, name.replace(" ", ""), int(enabled), *row, flush=True)
                    if trial:
                        results[name, enabled].append(row)
    for (name, enabled), rows in results.items():
        print("median", name.replace(" ", ""), int(enabled), *(median(col) for col in zip(*rows)))


if __name__ == "__main__":
    main(int(sys.argv[1]), int(sys.argv[2]))
