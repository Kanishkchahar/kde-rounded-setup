# Development

The root `install.sh` is the entry point for users. The scripts it calls keep build steps, settings changes and rollback separate.

| Directory | Contents |
| --- | --- |
| `assets/` | Plasma fallback frames and JSON presets |
| `vendor/KDE-Rounded-Corners/src/` | KWin effect, shaders and native settings in `kcm/` |
| `notifications/` | Optional applet build and ordered Plasma Workspace patches |
| `scripts/` | Build helpers, installation, state management, live updates and packaging |
| `tests/` | Isolated installer tests and native rendering and interaction tests |

## Validate

Run from the repository root. The lifecycle test creates a temporary home and simulates Plasma, KWin and systemd. It uses the installed KDE config tools when available. Add `--mock-config` to exercise the fallback used in CI.

```bash
python3 scripts/check-theme.py --assets-only
python3 tests/test-presets.py
python3 tests/test-profiles.py
python3 tests/test-install.py
QT_QPA_PLATFORM=offscreen bash scripts/build-effect.sh --test
```

The native suite requires the full development environment. For extra SVG pixel checks, install PySide6 and run `python3 tests/test-presets.py --render`. The optional applet tests are described in [test-notifications.py](../tests/test-notifications.py). The [validation workflow](https://github.com/Kanishkchahar/kde-rounded-setup/blob/main/.github/workflows/validate.yml) also checks rendered shader output using EGL and OpenGL ES.

### Desktop integration and performance

The native suite exercises the settings panel at 100%, 125%, 150%, 175% and 200% scale. Run these additional tests separately on a desktop with the appropriate dependencies.

```bash
bash tests/test-overview.sh
# The second argument sets the scale of the temporary output.
bash tests/test-overview.sh "${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build" 1.5
bash tests/test-kitty-blur.sh
bash scripts/benchmark.sh
```

The Overview test uses the build from `scripts/build-effect.sh` or accepts a build directory as its first argument. It needs KWin 6.8, Qt Shader Tools at build time, D-Bus, qdbus6, Spectacle, PySide6, Pillow and OpenGL. The test starts a virtual Wayland compositor with its own home and session bus. It checks fullscreen video edges before and after switching views, measures one-pixel stripe contrast near native size, and tests rounded and square previews in Overview and both desktop scopes of Present Windows. Captures are local to the temporary session. Scales of 1.25, 1.5, 1.75 and 2 also require `kscreen-doctor`. An asymmetric marker changes color while Overview stays open to catch stale or flipped captures.

The QSB fragment shader reads KWin’s thumbnail texture directly and masks only the corners. A hidden, unsampled source suppresses the stock image while preserving input. KWin still creates its own thumbnail textures. On KWin 6.8 the normal window shader is bypassed only on outputs fully covered by a visible, opaque picker. An uncovered output keeps its normal paint path.

A pool holds up to 64 detached QML masks. Preparation and trimming run in batches of four while no fullscreen effect is active. Closing a picker clears the source and highlight bindings and disconnects window callbacks. Masks with native captures are destroyed. An asynchronous heap change schedules a scan of the affected cells, including their separately parented content. The first scan, screen additions and desktop changes still visit the scene roots.

The [GNOME extension discussion](https://www.reddit.com/r/gnome/comments/1ys39y6/rounded_window_corners_native_rounded_corners/) suggested testing fractional scales separately. [KWin 6.8.4’s thumbnail source](https://github.com/KDE/kwin/blob/v6.8.4/src/scripting/windowthumbnailitem.cpp#L103-L149) aligns the logical bounds before scaling. A fractional window can then have a thumbnail texture wider than its native frame. On the 6.8 OpenGL path, `NativePreview.cpp` snaps the frame edges to physical pixels first and uses KWin’s scene renderer. It updates on damage and releases the extra texture when the preview shrinks or the picker closes. Recheck the private renderer API and run the scale tests before enabling this path on later KWin releases.

The Kitty test takes the same build and scale arguments. It also requires Kitty and `kwriteconfig6`. It places a translucent terminal over stripes in a private session, checks that blur removes the stripes inside the terminal and preserves them outside all four corners, then tests a square app rule, restoring rounding and unloading the effect. At 100% scale it also checks the outline width and color, then places two terminals side by side and verifies that removing a square tile override restores both sets of rounded corners.

The Plasma-only blur test paints a small patch behind a panel and compares the result with a full redraw. The compositor limits each intermediate blur draw to the area sampled by the next pass. It includes the bilinear filter footprint and rounds outward on each texture’s texel grid. `test_blur_passes` checks these bounds at five scales, including odd dimensions and single-pixel damage.

The benchmark in `scripts/benchmark.sh` requires a C++20 compiler, pkg-config, EGL and GLESv2 development libraries. It compares baseline and rounded draws offscreen, reporting median and 95th percentile times. GPU busy counters include the entire system during the synthetic load. They do not measure normal desktop utilization or Overview performance.

### Profile the window pickers

Use a separate Release build on KWin 6.8 Wayland. The probe is off in regular builds. These commands use a virtual 1280 × 800 display, a private D-Bus session and a temporary home.

```bash
source scripts/build-paths.sh
build=$(mktemp -d)
cmake -S vendor/KDE-Rounded-Corners -B "$build" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_SHARED_LIBS=ON \
  -DROUNDED_SETUP_ROOT="$PWD" -DROUNDED_PROFILE_PREVIEWS=ON
cmake --build "$build" --parallel 3
bash tests/profile-previews.sh "$build" 12 3
```

The second and third arguments select the number of static windows and repetitions. The default matrix runs Overview, Present Windows across desktops and Grid View with both rendering paths, desktop windows only, previews only and neither. Pass `both`, `windows`, `previews` or `neither` as a fourth argument to start a fresh session for just one mode. Alternate modes in separate runs when comparing cold starts. To test a four-desktop layout with all static windows on the initial desktop, run the following loop.

```bash
for count in 5 12 25 50; do
  ROUNDED_PROFILE_DESKTOPS=4 bash tests/profile-previews.sh "$build" "$count" 4 both
done
```

Run `bash tests/profile-previews.sh "$build" 5 2 compare` to check the experimental optimization with both rounding paths enabled. This cycles through off, on and off again. The test requires a positive clipped draw count for each picker only in the middle run. Use `covered` to run just the enabled case.

KWin 6.8's transformed screen pass draws the underlying windows before the Quick scene overlay. For a ready, opaque picker covering the output, Rounded Setup passes an empty device region to the remaining draw callbacks for normal windows. KWin’s OpenGL renderer can then return before collecting geometry. The check is scoped to the screen’s render target and viewport. Thumbnail captures and other render targets must keep their original regions.

| Column | Measurement |
| --- | --- |
| `first_us` | Time from KWin activating the picker to the first scene frame callback |
| `discovery_us` | Cumulative elapsed time in preview discovery and attachment over the open and close cycle |
| `cards`, `pooled_cards` | Masks attached and the subset supplied by the idle pool |
| `attach_us` | Time spent creating or reusing and binding masks, included in discovery |
| `items_visited`, `unchanged_cards` | Items visited during discovery and existing cards skipped without new property writes |
| `native_captures`, `native_allocations` | Fractional-scale captures and texture allocation attempts |
| `redirected_draws` | Calls to the normal window shader path while the picker is active |
| `clipped_draws` | Normal window draws passed downstream with an empty region behind an opaque picker |
| `frames_300ms`, `max_gap_us` | Scene frame callbacks in the first 300 ms and their longest interval, excluding initial latency |

The first callback can precede the first fully laid out frame. The counters exclude GPU completion and presentation times. They cannot establish a per-frame GPU cost or a physical display refresh rate. Compare timing distributions across repeated runs, and inspect GPU passes separately in RenderDoc.

### Measure opening and closing latency

Rebuild the profiling target above after changing `tests/PreviewProbe.h`. The `latency` mode uses PySide6 with QtDBus and QtQml, plus the `org.kde.layershell` QML module for a desktop surface. It runs a private KWin instance with one virtual 2560 × 1440 output and four desktops. Run the sessions sequentially to avoid overlapping workloads.

```bash
for size in 1280x800 400x250; do
  for first in on off; do
    ROUNDED_PROFILE_FIRST="$first" ROUNDED_PROFILE_SIZE="$size" \
      bash tests/profile-previews.sh "$build" 5 6 latency
  done
done
```

Each session opens Overview, Desktop Grid and Present Windows across all desktops. Trial zero warms up all three and is excluded from the medians. Only Overview runs first in a fresh compositor. Each subsequent trial measures both states of **Skip windows hidden behind previews** and reverses their order on the next trial. The default window size is 1280 × 800. The test fails if the preview mask count differs from the window count, the clipped draws disagree with the switch, a texture is missing or the event order is invalid.

The sender timestamps each shortcut on the same Linux monotonic clock used by the test plugin. Times are in microseconds.

| Column | Interval |
| --- | --- |
| `activation_us` | Opening shortcut to KWin activating the picker |
| `first_us` | Activation to the first scene callback |
| `open_us` | Opening shortcut to that first callback |
| `deactivate_us` | Closing shortcut to KWin deactivating the picker |
| `return_us` | Closing shortcut to the first scene callback after deactivation, including the closing animation |

Use the same endpoint when comparing switch settings. The opening measurement captures initial response. The return measurement includes the entire close transition. Both stop at compositor callbacks, before physical presentation.

### Test preview stability during capture

Run `bash tests/test-preview-stability.sh "$build"` with the profiling build above. The test needs KWin 6.8 with OpenGL, Spectacle with WebM recording, PipeWire tools, WirePlumber, FFmpeg, NumPy and Pillow. The C++ helper also needs Qt 6 Widgets, KWaylandClient, LayerShellQt, KPipeWire with DMA-BUF support and PipeWire development files.

The script starts a private Wayland session with two 960 × 640 virtual outputs, four desktops, a temporary home and separate D-Bus and PipeWire instances. Each output shows a distinct window with a moving yellow stripe. Spectacle records each screen and then one window. A second local PipeWire reader samples 100 frames from each stream while the optimization is enabled. The script removes the synthetic recordings on exit.

For each target the test opens and closes Overview, Grid View and both scopes of Present Windows with `SkipCoveredWindows` off and on. It expects two preview masks per cycle and clipped draws only when enabled. It compares window coverage in settled snapshots, checks every decoded frame for missing or misplaced content and fails on recording gaps or a stationary stripe lasting at least half a second. Brief flicker between captured frames can escape detection. Physical outputs and screen sharing through a desktop portal need separate testing.

### Local observations on 29 December 2026

On KWin 6.8.4 and Qt 6.12.1, the 12-window probe counted 12 rounded cards per Overview opening. The original effect made 300–480 normal window shader draws during each repeat open and close cycle. The updated effect made zero while the opaque picker covered the virtual output. This count excludes KWin’s own scene rendering.

The following ranges cover repeat Overview openings with both paths enabled. The first opening of each process is excluded. Each row compares equal numbers of trials with the same probe and virtual output.

| Repeat openings per build | Original first callback | Updated first callback | Original discovery per cycle | Updated discovery per cycle |
| --- | ---: | ---: | ---: | ---: |
| 2, four-mode run | 47–54 ms | 32–35 ms | 2.63–3.95 ms | 1.34–1.39 ms |
| 4, both paths only | 78–107 ms | 32–38 ms | 3.62–5.36 ms | 1.08–1.24 ms |

These small samples varied with system load. One updated Grid View opening still took 74 ms. In three alternating pairs of new sessions, the first Overview callback took 145–151 ms with both paths disabled and 157–160 ms with both enabled. The virtual session logged missing QSG texture warnings in all four modes, including with both paths disabled. Pixel tests checked the cards separately.

The synchronized 1280 × 720 shader test on an NVIDIA GeForce RTX 5060 Laptop GPU measured a median of 0.0175 ms for a baseline draw and 0.0185 ms for a rounded draw. This isolates the window shader. It excludes compositing, framebuffer redirection and the Qt Quick preview scene.

### Preview mask reuse

We compared `ca66619` with the mask pool and targeted heap scans on a 1280 × 800 virtual output. All windows were on the first of four desktops, with both rounding paths enabled. Each build ran four cycles per picker at 5, 12, 25 and 50 windows, then six more per picker at 25 and 50 windows in fresh sessions. The table shows medians in milliseconds after excluding each picker's first cycle per session. This gives 22 samples per picker per build, weighted toward the larger window counts.

| Picker | Discovery before | Discovery after | First callback before | First callback after |
| --- | ---: | ---: | ---: | ---: |
| Overview | 2.55 | 1.83 | 50.75 | 54.78 |
| Desktop Grid | 3.00 | 2.00 | 54.10 | 52.06 |
| Present Windows | 2.08 | 1.28 | 45.30 | 39.08 |

Across all 84 updated cycles, the pool supplied 2,370 of 2,454 masks. Every cycle attached the expected number of masks. Discovery excludes idle preparation. Both builds logged missing texture warnings, and the first callback varied between runs. The median number of callbacks within 300 ms stayed at 16 across all repeat samples. These runs show less work during discovery but do not establish smoother presentation or an improvement in Overview startup.

### Covered windows test on 30 December 2026

On KWin 6.8.4 with the Radeon 780M, a separate timing effect observed the release build from later in the draw chain. It checked that normal window callbacks still arrived and that their device regions were empty only in the enabled case. A virtual 2560 × 1440 output simulated 165.005 Hz. We alternated the switch with five static windows, four desktops and 225 ms animations. Each size had 24 matched comparisons across the three pickers, opening and closing. Results below pool frames after excluding the first three frames of each animation. Render time spans CPU submission through the latest recorded completion, including overlapping GPU work.

| Window size | Median off | Median on | Over 6.06 ms off | Over 6.06 ms on |
| --- | ---: | ---: | ---: | ---: |
| 400 × 250 | 3.32 ms | 3.25 ms | 1.1% | 0.4% |
| 1280 × 800 | 4.85 ms | 3.85 ms | 7.8% | 2.9% |

Median render time improved in all 24 large-window comparisons. The first completed opening frame took 39.5 ms with the switch off and 40.2 ms with it on. In a separate visual test, 94 frames rendered identically when the downstream observer restored the normal windows and repainted the same frame. All 12 settled screenshot pairs also matched.

In a 1600 × 900 nested Wayland session on the physical display, the default path issued zero covered normal window draws in either mode. When the test observer required composition in the nested session, median large-window render time fell from 6.56 to 5.10 ms. The benefit depends on KWin actually drawing the windows behind the picker. Neither test establishes a native desktop frame rate.

### Shortcut timings on 1 January 2027

On Arch with KWin 6.8.4 and Qt 6.12.1, two [latency sessions](#measure-opening-and-closing-latency) used five 1280 × 800 windows and opposite starting settings for **Skip windows hidden behind previews**. The first Overview request reached a scene callback in 153.5 ms with the switch off and 145.5 ms with it on. Each setting had only one first opening. Preview discovery and attachment over those entire cycles took 0.51 and 0.54 ms respectively. The source of the remaining delay is unresolved.

The table summarizes 12 matched repeat trials per picker. Each delta is the median of individual on minus off differences. A negative value means a shorter interval with the switch on.

| View | Median open off | Median open on | Paired open delta | Paired return delta | Faster returns with switch on |
| --- | ---: | ---: | ---: | ---: | ---: |
| Overview | 28.33 ms | 28.74 ms | +0.29 ms | −2.93 ms | 6 of 12 |
| Desktop Grid | 27.91 ms | 27.54 ms | −0.18 ms | +2.93 ms | 5 of 12 |
| Present Windows | 14.58 ms | 14.21 ms | +0.49 ms | −5.81 ms | 7 of 12 |

Two more sessions repeated the same design with five 400 × 250 windows. Enabling the switch delayed the first callback in 9 of 12 Overview pairs (median change +2.50 ms) and 8 of 12 Desktop Grid pairs (+2.11 ms). Present Windows changed by +0.58 ms. The small-window results warrant checking on a physical display before changing the default.

Return times include the closing animation and varied in both directions by over 30 ms in individual pairs. This test found no consistent reduction in shortcut latency. It measures a different interval from the render time of frames during motion.

## Package

```bash
bash scripts/package.sh
```

This writes `~/.cache/kde-rounded-setup/kde-rounded-setup.tar.gz` or accepts an output path as the first argument. The archive includes the working sources, tests, documentation and licenses. It excludes Git metadata, Python caches and local build directories. Extract it on the target computer and use the same [installation steps](../README.md#install).

For a distribution build, `bash scripts/build-effect.sh --prefix /usr` configures and builds without installing. Stage the CMake installation under a packaging directory with `DESTDIR`. The user installer is independent of that system packaging path.

## Local release build

Set the version in `VERSION` and update the changelog and [compatibility matrix](compatibility.md). Run the tests above. On an Arch build machine with base-devel, Go, Python, libarchive and zstd, build the package generator and run the release script as a regular user.

```bash
go install github.com/goreleaser/nfpm/v2/cmd/nfpm@v2.43.4
PATH="$(go env GOPATH)/bin:$PATH" bash scripts/release.sh
cd "dist/v$(cat VERSION)"
sha256sum -c SHA256SUMS
```

The release script creates the source tarball, Arch package, AUR submission files, DEB, RPM, KDE Store materials and checksums. It stages files in a temporary directory, checks each package against the same source tree and runs the launcher help and asset validator after extraction. The default output directory is versioned. An optional first argument overrides that directory.

The source archive excludes the large desktop tour, animation and streaming page. The packaged README links to the online player through a local poster. The same version and source contents must be used when generating the AUR checksum and the release download. The AUR archive contains a PKGBUILD and .SRCINFO targeting the corresponding GitHub release URL. That URL will only resolve once the matching source archive is published. To test offline, place the matching source archive alongside the PKGBUILD before running makepkg.

The KDE Store kit contains the listing and original screenshots. Pair it with the matching source archive for manual submission. Check license and attribution details before distribution. The [validation workflow](https://github.com/Kanishkchahar/kde-rounded-setup/blob/main/.github/workflows/validate.yml) builds artifacts after the portable and native jobs pass. It has read-only repository access and performs no publishing.
