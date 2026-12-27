#!/usr/bin/env bash
# Offscreen per-frame shader cost. GPU busy counters include all running processes.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -f -- "$work/benchmark" "$work"/card*.samples; rmdir "$work"' EXIT
c++ -std=c++20 -O2 -Wall -Wextra -Werror tests/test_shader.cpp -o "$work/benchmark" $(pkg-config --cflags --libs egl glesv2)
"$work/benchmark" vendor/KDE-Rounded-Corners/src/shaders --benchmark &
pid=$!
ticks=0
while kill -0 "$pid" 2>/dev/null; do
    for counter in /sys/class/drm/card*/device/gpu_busy_percent; do
        [[ -r "$counter" ]] || continue
        card="${counter%/device/*}"
        cat "$counter" >> "$work/${card##*/}.samples" || true
    done
    if (( ticks % 10 == 0 )) && command -v nvidia-smi >/dev/null; then
        nvidia-smi --query-gpu=utilization.gpu --format=csv,noheader,nounits 2>/dev/null |
            awk '/^[0-9]+$/{print $1}' >> "$work/card-NVIDIA.samples" || true
    fi
    ticks=$((ticks+1))
    sleep .02
done
wait "$pid"
for sample in "$work"/card*.samples; do
    [[ -s "$sample" ]] || continue
    awk -v name="$(basename "$sample" .samples)" '{s+=$1} END {printf "%s mean device busy %.1f%% (%d samples, system-wide)\n",name,s/NR,NR}' "$sample"
done
