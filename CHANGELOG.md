# Changelog

## 1.2.0 · 2026-12-30

- Add an experimental Performance switch to skip drawing app windows hidden behind full-screen previews on KWin 6.8 Wayland. It defaults to off.
- Reuse detached corner masks across Overview, Grid View and Present Windows. Update changed window groups and avoid repeating layout scans when the opening animation settles.
- Limit intermediate Plasma blur draws to the sampled area behind the damaged part of a panel or popup.

- Redesign the main page with a surface sidebar, a larger preview and responsive controls. Reorganize all seven advanced sections, add a direct Blur shortcut and put custom focus timing under Performance.

- Sample KWin’s existing window thumbnails with a single corner shader. Skip desktop rounding behind opaque window pickers on KWin 6.8 Wayland.
- Add separate controls for desktop windows, Overview, Present Windows, Desktop Grid and animations under **Advanced settings → Performance**.

- Add opt-in Plasma-only blur for KWin 6.8 Wayland with OpenGL. Use `--plasma-blur` or choose panels and popups without application blur under **Blur**. Saved looks and schedules retain the choice.

## 1.1.0 · 2026-12-29

- Retry incomplete installations, preserve Plasma style names with spaces and verify style changes before recording success. Report partial installs in diagnostics.
- Compare focused and unfocused windows in the main preview. Use Alt+1 through Alt+3 for tabs, see when notifications share settings, and collapse gradient and extra outline controls.
- Choose **Match the demo** to load the recorded window settings. Control KWin window blur separately from popup blur.
- Check for missing build tools and Vulkan headers. Find Qt 6 D-Bus tools on Arch, Fedora and Ubuntu.
- Build smaller source archives, local distro packages, AUR submission files and a KDE Store kit. Add native and virtual desktop checks to CI. See the [compatibility matrix](docs/compatibility.md).

- Skip a scan of every managed window during moves and resizes when tiled windows use the ordinary style. Clear tile flags when settings change.
- Clip background blur to circular corners on frameless Wayland windows such as Kitty under KWin 6.8. Report support in the running effect with `--diagnose`.
- Keep near-native previews sharp at fractional scaling on KWin 6.8 with OpenGL. Test physical pixel detail and live updates in the window pickers.

- Apply a shared popup and notification style from the main panel without installing the optional applet.
- Add a popup repair action and `--repair-popups` to clear cached popup blur while keeping KWin blur and saved styles.
- Expose fullscreen rounding beside maximized and tiled modes. Show when a new session is needed for window previews.
- Skip unchanged artwork during color sync.

- Round previews in Overview and Present Windows, including fullscreen video previews. Preserve square app rules and keep fullscreen playback edge to edge.
- Reduce text blur near native thumbnail size. Check contrast and corners on a virtual KWin display.
- Keep popup blur inside the selected style’s settings. Refresh Plasma when the blur request changes and show when the rounded style is inactive.
- Recover from Breeze Global Theme resets when color sync is enabled. Preserve manual Plasma Style selections.
- Report the running plugin’s thumbnail support so upgrades that require a new session are visible.

## 1.0.0 · 2026-12-27

First versioned source release for KDE Plasma 6 on Wayland.

- Round window thumbnails in KWin 6.8 Overview while respecting window and app exceptions. Preserve KDE’s selection ring, title and icon.
- Improve popup edges, outline transparency, small-window clipping and asymmetric shadows.
- Open the settings panel at a screen-aware size. Remember its size and section, adapt navigation to compact windows and support both desktop palettes.
- Add Advanced search, visual presets, undo and redo, a larger interactive preview and separate tooltip sizes.
- Support per-app radius and primary border width, plus tiled and maximized radius overrides. Built-in styles preserve app rules.
- Import and export JSON looks, schedule optional local day and night changes, and generate a local diagnostic report.
- Add a single install or upgrade command, a shader benchmark, five display-scale checks and an isolated KWin Overview test.

### Upgrading

Run `bash install.sh --setup` from this release, then sign out and back in. The optional notification applet uses matching Plasma Workspace sources. See the [setup guide](docs/setup.md) for its separate build step.
