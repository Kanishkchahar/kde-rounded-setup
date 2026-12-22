# KDE Rounded Setup

Rounded Plasma popups and application windows with adaptive colors and subtle motion.

<p align="center">
  <img src="screenshots/power-popup-detail.png" width="280" alt="Power and Battery popup">
  &nbsp;&nbsp;
  <img src="screenshots/chat-notification.png" width="280" alt="Rounded notification">
  &nbsp;&nbsp;
  <img src="screenshots/plasma-notification.png" width="240" alt="Rounded Plasma notification">
</p>
<p align="center">
  <img src="screenshots/app-window-detail.png" width="120" alt="Application corner">
  &nbsp;&nbsp;
  <img src="screenshots/browser-corner.png" width="120" alt="Browser corner">
</p>

## Install

For **KDE Plasma 6** on Linux.

```bash
./install.sh
```

Optional settings

```bash
./install.sh --minimal-motion
./install.sh --effect --minimal-motion
```

- `--minimal-motion` sets KDE's global animation duration to 0.75×.
- `--effect` writes the saved KWin rounding settings. Install a compatible [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners) effect first and enable it in Desktop Effects.

The installer adapts colors to the current KDE palette and backs up existing files. Run it again after changing color schemes.

## Restore

Select your previous Plasma Style and disable Rounded Corners in System Settings. Backups are saved alongside the original files.

## Notes

The popup theme affects shared Plasma headers and tabs. Window rounding depends on the installed KWin effect and compositor. Plasma 5 is unsupported.

## Credits

Based on KDE Breeze. Window rounding by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners).
