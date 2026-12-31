"""Check the synthetic displays, Spectacle recordings and second PipeWire reader."""

import json
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image


COLORS = ((52, 189, 225), (239, 131, 41))
TARGETS = ("screen-left", "screen-right", "window-right")
# Expected fraction occupied by each test window on a 960x640 output.
AREAS = {"Overview": (0.23, 0.40), "GridView": (0.04, 0.14),
         "Expose": (0.45, 0.56), "ExposeAll": (0.45, 0.56), "closed": (0.49, 0.54)}


def check(condition, message):
    if not condition:
        raise SystemExit(message)


def measure(frame, side, name, bounds):
    # Allow for lossy encoding and small amounts of matching UI accent color.
    pixels = frame.astype(np.int16)
    areas = [(np.abs(pixels - rgb).max(axis=2) < 40).mean() for rgb in COLORS]
    area = areas[side]
    check(bounds[0] <= area <= bounds[1], f"{name}: window coverage out of range at {area:.1%}")
    check(areas[1 - side] < 0.02, f"{name}: unexpected window from other output")
    red, green, blue = pixels.transpose(2, 0, 1)
    stripe = np.where((red > 200) & (green > 195) & (blue < 80))[1]
    return area, round(stripe.mean()) if stripe.size else None


def snapshot(path, phase):
    with Image.open(path) as image:
        check(image.size == (1920, 640), f"{path.name}: wrong output layout")
        screens = np.hsplit(np.asarray(image.convert("RGB"))[::4, ::4], 2)
    areas = []
    for side, frame in enumerate(screens):
        tag = f"{path.name} output {side}"
        area, marker = measure(frame, side, tag, AREAS[phase])
        check(marker is not None, f"{tag}: missing stripe")
        areas.append(area)
    return np.array(areas)


def samples(data, target, source):
    side = int(target.endswith("right"))
    bounds = (0.90, 0.99) if target.startswith("window") else (0.04, 0.58)
    frames = np.frombuffer(data, dtype=np.uint8).reshape(-1, 80, 120, 3)
    return [measure(frame, side, f"{target} {source} frame {i}", bounds)
            for i, frame in enumerate(frames)]


def check_recording(root, target):
    path = root / f"{target}.webm"
    info = json.loads(subprocess.check_output([
        "ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
        "stream=width,height:frame=pts_time", "-of", "json", path]))
    stream, = info["streams"]
    screen = target.startswith("screen")
    size = (960, 640) if screen else (740, 450)
    check((stream["width"], stream["height"]) == size, f"{target}: wrong capture size")
    times = np.array([float(f["pts_time"]) for f in info["frames"]])
    check(len(times) > 1 and times[-1] - times[0] >= 11.2, f"{target}: recording cut short")
    gap = np.diff(times).max()
    check(gap < 0.5, f"{target}: recording gap of {gap:.3f}s")
    data = subprocess.check_output([
        "ffmpeg", "-v", "error", "-xerror", "-i", path, "-vf", "scale=120:80:flags=neighbor",
        "-fps_mode", "passthrough", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
    results = samples(data, target, "recording")
    check(len(times) == len(results), f"{target}: frame count mismatch")
    # Compression can hide the narrow stripe in individual Grid frames.
    changed = times[0]
    previous = None
    for time, (_, marker) in zip(times, results):
        check(time - changed < 0.5, f"{target}: stripe stopped near {time:.3f}s")
        if marker is not None and marker != previous:
            previous, changed = marker, time
    if screen:
        for part in np.array_split([area for area, _ in results], 2):
            check(part.min() < 0.14 and part[-1] > 0.45, f"{target}: missing Grid or return")
    viewed = samples((root / f"{target}.raw").read_bytes(), target, "viewer")
    check(len(viewed) == 100 and len({x for _, x in viewed if x is not None}) >= 10,
          f"{target}: incomplete or stale viewer stream")
    print(f"{target}: {len(times)} recorded frames, {len(viewed)} viewer frames, "
          f"longest recording interval {gap * 1000:.0f} ms")


def main(root):
    log = (root / "kwin.log").read_text(errors="replace")
    check("No QSGTexture" not in log, "KWin reported missing preview textures")
    probes = [line.split() for line in log.splitlines() if line.startswith("RoundedProbe ")]
    check(len(probes) == len(TARGETS) * 8, f"Expected 24 picker cycles, got {len(probes)}")
    for i, row in enumerate(probes):
        enabled = (i // 4) % 2 == 1
        check(int(row[3]) == 2, f"Expected two preview masks in cycle {i + 1}")
        check((int(row[-1]) > 0) == enabled, f"Unexpected clipping in cycle {i + 1}")
    snapshot(root / "base.png", "closed")
    for target in TARGETS:
        for phase in AREAS:
            off, on = [snapshot(root / f"{target}-{state}-{phase}.png", phase)
                       for state in ("false", "true")]
            check(np.max(np.abs(off - on)) < 0.02, f"{target} {phase}: window coverage changed")
        check_recording(root, target)
    print("Passed 24 picker cycles with clipping off and on, 31 dual-output snapshots")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
