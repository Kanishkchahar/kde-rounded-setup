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

Optional settings

```bash
./install.sh --minimal-motion
./install.sh --glass
./install.sh --effect --minimal-motion
```

- `--glass` enables KWin blur for the translucent popup style. Blur availability depends on the compositor.
- `--minimal-motion` sets KDE's global animation duration to 0.75×.
- `--effect` writes the saved KWin rounding settings. Install a compatible [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners) effect first and enable it in Desktop Effects.

The installer adapts colors to the current KDE palette and backs up existing files. Run it again after changing color schemes.

## Restore

Select your previous Plasma Style and disable Rounded Corners in System Settings. Backups are saved alongside the original files.

## Notes

The popup theme affects shared Plasma headers and tabs. Window rounding depends on the installed KWin effect and compositor. Plasma 5 is unsupported.

## Credits

Based on KDE Breeze. Window rounding by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners).
