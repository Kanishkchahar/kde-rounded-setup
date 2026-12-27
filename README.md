# Rounded Setup for KDE Plasma

[![Validation](https://github.com/Kanishkchahar/kde-rounded-setup/actions/workflows/validate.yml/badge.svg)](https://github.com/Kanishkchahar/kde-rounded-setup/actions/workflows/validate.yml)
[![Release](https://img.shields.io/github/v/release/Kanishkchahar/kde-rounded-setup)](https://github.com/Kanishkchahar/kde-rounded-setup/releases/latest)

Customize app windows, Overview thumbnails, menus, tooltips and notifications from **System Settings → Window Management → Desktop Effects → Rounded Setup**.

[Install](#install) · [Watch the 12-second demo](docs/demo.mp4) · [Setup guide](docs/setup.md) · [Changelog](CHANGELOG.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/combined-settings-dark.png">
  <img src="docs/screenshots/combined-settings.png" width="760" alt="Rounded Setup with four corner styles, the radius slider and a live window preview">
</picture>

## Install

Use **Plasma 6 on Wayland**. The installer builds a native effect against your local KWin version. The full setup has been tested on Plasma 6.8.4. Overview support requires KWin 6.8 or newer and Qt Quick Effects.

[Download the latest release](https://github.com/Kanishkchahar/kde-rounded-setup/releases/latest), extract it and open a terminal beside `install.sh`. For a Git checkout, run the following first.

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
```

Run as your regular desktop user **without sudo**. The check reports [missing dependencies](docs/setup.md#requirements) and leaves your settings alone.

```bash
bash install.sh --check
bash install.sh --setup
```

On first install, the defaults are 24 px corners, 16% popup transparency, blur off and 0.75× animation duration. To keep your current blur and motion on first install, use `bash install.sh --keep-blur --keep-motion` instead of `--setup`.

**Sign out and back in once.** Open Desktop Effects, search for **Rounded Setup**, enable its checkbox and click **Apply**. Use the sliders button to customize it. There is no separate launcher.

## Choose a style

| Square | 24 px soft square |
| --- | --- |
| ![Square window preview](docs/screenshots/before.png) | ![Same preview with a rounded frame](docs/screenshots/after.png) |

- **App windows** lets you preview a radius, compare Before and After, and choose whether tiled or maximized windows stay square. Overview follows the window radius and square exceptions.
- **Notifications** and **Menus & popups** have independent live controls with the [optional notification applet](docs/setup.md#independent-notification-styles). Without it, use Advanced settings for shared popup styling.
- **Apply live** saves after a short pause. Turn it off to review changes before applying. Undo and Redo step through edits. **Restore original** reverses live edits on the current tab during this session.
- **Advanced settings** includes search, presets, an expandable preview, custom outlines, per-app rules, tooltip sizes and saved looks. The panel remembers its size and section and [adapts to narrow windows](docs/screenshots/compact.png).

<details>
<summary>See Advanced settings</summary>

![Advanced settings with presets, search, preview and popup controls](docs/screenshots/advanced.png)

[Per-app rules, profiles and scheduling](docs/setup.md#advanced-settings) · [Light and dark examples](docs/setup.md#examples)
</details>

## Update or remove

From a Git checkout, run `git pull --ff-only` first. With a downloaded archive, open the newly extracted folder. Use the same setup command to update a managed user installation while keeping your appearance and saved looks.

```bash
bash install.sh --setup
```

Rebuild after incompatible KWin upgrades. Sign out and back in after replacing or removing native plugins. Ordinary appearance changes take effect during the current session.

| Goal | Command |
| --- | --- |
| Only upgrade an existing installation | `bash install.sh --upgrade` |
| Check the running session and effect | `bash install.sh --diagnose` |
| Restore your previous appearance and keep the plugins | `bash install.sh --restore` |
| Restore and remove the user-installed plugins | `bash install.sh --uninstall` |
| Install only the Plasma style, keeping blur and motion | `bash install.sh --theme-only --keep-blur --keep-motion` |
| Show every option | `bash install.sh --help` |

[Compatibility and troubleshooting](docs/setup.md#troubleshooting) · [Build, test and benchmark](docs/development.md)

Based on KDE Breeze and [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). See the bundled effect’s [license](vendor/KDE-Rounded-Corners/LICENSE) and [upstream revision](vendor/KDE-Rounded-Corners/UPSTREAM.txt).
