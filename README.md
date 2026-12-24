<h1 align="center">KDE Rounded Setup</h1>

<p align="center">Rounded Plasma popups and application windows for KDE Plasma 6.</p>
<p align="center">System colors · Optional KWin rounding · Native settings</p>

<p align="center"><a href="#quick-start">Quick start</a> · <a href="#system-settings">Settings</a> · <a href="#rounded-application-windows">Window rounding</a> · <a href="#restore">Restore</a></p>

## Preview

| Power & Battery | Notification | Application |
| :---: | :---: | :---: |
| <img src="screenshots/power-popup-detail.png" width="240" alt="Power and Battery popup"> | <img src="screenshots/chat-notification.png" width="220" alt="Rounded notification"> | <img src="screenshots/app-window-detail.png" width="180" alt="Rounded application window"> |

## Quick start

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
./install.sh --check
./install.sh
```

The default install copies the current Plasma style and enlarges the corners of its popup backgrounds, headers and footers. The installer saves the previous style and any settings it changes for restoration. Run the commands as your regular desktop user.

## Customize

Choose a preset when installing or reapplying the theme.

```bash
./install.sh --radius large --accent lavender --minimal-motion
```

| Option | Purpose |
| --- | --- |
| `--radius small\|medium\|large` | Popup corner size, default medium |
| `--accent system\|lavender\|blue\|neutral` | Accent, default system |
| `--minimal-motion` | Set KDE animation duration to 0.75× |
| `--normal-motion` | Set KDE animation duration to 1.0× |
| `--effect` | Set KWin corner radii and enable the effect |
| `--with-kcm` | Build and install Rounded Setup in System Settings |
| `--build-effect` | Build the bundled KWin effect and its settings module |
| `--sync-colors` | Enable the optional systemd user color watcher |
| `--check` | Report command availability without changing settings |

## System Settings

```bash
./install.sh --with-kcm
```

Open **System Settings → Rounded Setup**. The installer builds the module locally; see [Requirements](#requirements) for development dependencies. Adjust popup corners, accents, motion, window shape, shadows and outlines. Save profiles or restore the previous setup. Log out and back in if the module does not appear. The module invokes scripts from this repository, so keep it in place.

Enable **Write KWin rounding settings** to edit window corners and open **Show colors and advanced controls** for outline layers, opacity, gradients, palette roles, shadows and window-class rules. The standalone settings window exposes the same options under **Window effect controls**. Window changes require the compatible KWin effect described below.

For a standalone window, run `./settings.py` with PySide6 installed.

## Rounded application windows

The optional [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners) effect is included under `vendor/KDE-Rounded-Corners`. Its settings include a **Rounded Setup** tab for popup appearance and color sync.

Build the effect (choose the command matching your session)

```bash
./build-effect.sh          # Wayland
./build-effect.sh --x11    # X11 alternative
```

Install the build into the matching KWin prefix. For the default `/usr` prefix

```bash
sudo cmake --install "${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build"
./install.sh --effect
```

Log out and back in if KWin does not discover the effect. Check **System Settings → Desktop Effects → Rounded Corners**. Avoid installing over a distribution-managed copy of the same plugin. The build script accepts `--prefix PATH` and `--install` for other installation arrangements.

## Requirements

- Linux with KDE Plasma 6, Python 3 and KDE configuration tools
- For the native settings module, CMake, a C++ compiler, ECM, Qt 6 and KDE Frameworks development packages
- For the effect build, matching KWin development files, Qt 6, KDE Frameworks, ECM, epoxy, XCB and Vulkan headers

Plasma 5 is unsupported. Effect compatibility depends on the installed KWin version and compositor.

For a combined build, `./install.sh --with-kcm --build-effect` installs the settings module and builds the effect. Installing the KWin binaries still requires the separate step above.

## Restore

```bash
./uninstall.sh
```

This restores the saved Plasma style and managed settings and stops color sync. It leaves any separately installed KWin binaries and settings module in place. A new session may be needed for KWin changes.

After updating an existing installation, run `./install.sh` again to rebuild the rounded theme from the saved original style. Existing restore records from older versions may include settings that those versions saved even if they were not changed.

## Validate

```bash
python3 scripts/check-theme.py
python3 scripts/check-theme.py --preview /tmp/rounded-preview.png
```

The optional preview requires PySide6 and KDE KSvg. Live compositor rendering may differ.

## Credits

The Plasma theme is based on KDE Breeze. The bundled window effect is by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners). Its GPL license and upstream revision are in `vendor/KDE-Rounded-Corners`.
