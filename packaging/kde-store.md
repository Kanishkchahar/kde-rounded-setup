# Rounded Setup for KDE Plasma 6

- **Category** — KWin effects
- **Version** — 1.2.0
- **Platform** — KDE Plasma 6 on Wayland

Give your desktop rounded windows, clear focus borders and matching popups. Compare focused and unfocused windows in System Settings, set a square exception for an app, or choose **Match the demo** to try circular corners with a short focus fade.

- Adjust corners for floating, tiled, maximized and fullscreen windows.
- Keep fullscreen video edge to edge. Preview rounding in Overview and Present Windows on KWin 6.8 or later.
- Keep terminal blur inside supported circular corners on KWin 6.8.
- Save looks, export them as JSON and optionally schedule day and night changes.

**Watch the [85-second desktop tour](https://kanishkchahar.github.io/kde-rounded-setup/).**

## Installation

Download the source archive and extract it. This is a native effect that builds against your installed KWin. You need the [development packages](https://github.com/Kanishkchahar/kde-rounded-setup/blob/main/docs/setup.md#requirements). Run these commands from the extracted folder as your desktop user.

```sh
bash install.sh --check
bash install.sh --setup
```

A fresh setup disables global blur and sets the animation duration factor to 0.75. To keep both preferences, replace the second command with `bash install.sh --keep-blur --keep-motion`.

Sign out and back in, then open **System Settings → Window Management → Desktop Effects → Rounded Setup**. Separate notification styling needs an optional applet built from matching Plasma Workspace sources.

Use `bash install.sh --upgrade` to rebuild after KWin updates. Use `bash install.sh --uninstall` to restore the saved appearance and remove the user plugins. Sign out and back in after either change.

[Project and support](https://github.com/Kanishkchahar/kde-rounded-setup) · [Compatibility](https://github.com/Kanishkchahar/kde-rounded-setup/blob/main/docs/compatibility.md) · [Report a problem](https://github.com/Kanishkchahar/kde-rounded-setup/issues)

Based on KDE Breeze and [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). The bundled effect is GPL-3.0-only. The Plasma style metadata identifies its license as LGPL.
