# Changelog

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
