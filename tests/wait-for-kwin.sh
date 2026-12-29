#!/usr/bin/env bash
# Sourced only by the private virtual sessions. Cold GPU startup can outlast
# a fixed delay, particularly on CI and after clearing the shader cache.
for attempt in {1..100}; do
    kill -0 "$pid"
    if [[ $(qdbus6 org.kde.KWin /Effects org.kde.kwin.Effects.isEffectLoaded kwin4_effect_shapecorners 2>/dev/null || true) == true ]]; then
        return 0
    fi
    sleep 0.1
done
echo "Timed out waiting for the virtual KWin effect" >&2
exit 1
