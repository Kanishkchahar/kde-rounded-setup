# KDE Rounded Setup

Rounded Plasma popups and application windows with adaptive colors and subtle motion.

![Plasma 6](https://img.shields.io/badge/Plasma-6-1d99f3?style=flat-square) ![Linux](https://img.shields.io/badge/Linux-supported-45475a?style=flat-square) ![KWin](https://img.shields.io/badge/KWin-optional-6f5a8e?style=flat-square)

## Preview

| Power & Battery | Notification | Application |
| :---: | :---: | :---: |
| <img src="screenshots/power-popup-detail.png" width="240" alt="Power and Battery popup"> | <img src="screenshots/chat-notification.png" width="220" alt="Rounded notification"> | <img src="screenshots/app-window-detail.png" width="180" alt="Application window"> |

## Quick start

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
./install.sh
```

## Settings

For native **System Settings → Rounded Setup**, build and install the Plasma 6 KCM.

```bash
./install-kcm.sh
```

This requires CMake, a C++ compiler, Extra CMake Modules, and Qt 6 / KDE Frameworks 6 development packages (CoreAddons and KCMUtils). The installer uses `~/.local` and adds the plugin path to your session environment. Log out and back in for System Settings to discover it. Keep the repository in place because the module invokes its installer scripts.

To test the module immediately from a terminal

```bash
QT_PLUGIN_PATH="$HOME/.local/lib/qt6/plugins" kcmshell6 kcm_kde_rounded_setup
```

Run `./settings.py` for a graphical preview, corner and accent controls, saved profiles, compatibility status, and restoration. The settings window requires **PySide6**.

Enable **Automatically sync KDE colors** in Settings to watch `kdeglobals` with a systemd user service. Keep the repository in its installed location while syncing is enabled. Disable syncing in Settings or run `./uninstall.sh` to stop the watcher.

Per-app corner radii depend on the KWin effect. The supplied ShapeCorners settings use a global radius and do not provide per-app presets.

Optional settings

```bash
./install.sh --minimal-motion
./install.sh --effect --minimal-motion
./install.sh --radius large --accent lavender
```

- `--minimal-motion` sets KDE's global animation duration to 0.75×.
- `--effect` writes the saved KWin rounding settings. Install a compatible [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners) effect first and enable it in Desktop Effects.
- `--radius` accepts `small`, `medium` (default), or `large`.
- `--accent` accepts `system` (default), `lavender`, `blue`, or `neutral`.

The installer adapts colors to the current KDE palette and backs up existing files. Run it again after changing color schemes.

## Restore

Run `./uninstall.sh` to restore the saved Plasma style and managed settings. The removed theme is retained in the installer state directory. A new session may be needed for KWin settings to take effect.

## Check and preview

```bash
python3 scripts/check-theme.py
python3 scripts/check-theme.py --preview /tmp/rounded-preview.png
```

The first command checks Plasma compatibility and SVG frame assets. The preview additionally requires PySide6 and KDE KSvg. It renders frame geometry offscreen; live compositor colors and effects may differ. Installation validates the staged assets before activation and restores the previous theme copy if activation fails.

## Notes

The popup theme affects shared Plasma headers and tabs. Window rounding depends on the installed KWin effect and compositor. Plasma 5 is unsupported.

## Credits

Based on KDE Breeze. Window rounding by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners).
