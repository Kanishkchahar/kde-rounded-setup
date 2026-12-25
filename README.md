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

Run `./settings.py` to preview the theme before applying it. Choose **Popup**, **Window** or **Notification** and toggle **Show before** to compare against the opening settings. Drag the preview volume slider without changing desktop audio. These samples illustrate the colors and radii. The compositor draws the final shadows, blur and squircle shape.

| Look | Corners | Accent | Window transition |
| --- | --- | --- | --- |
| Minimal | 12 px | Neutral | 180 ms |
| Glass | 24 px | System | 200 ms |
| Soft | 18 px | Lavender | 220 ms |
| Extra Rounded | 24 px | System | 200 ms |

Presets leave the window effect opt-in. Enable **Write KWin rounding settings** to apply the preset's matching window radii, squircle strength, adaptive outlines and shadows. **Reset defaults** stages medium corners, the system accent and solid popups. It clears the optional checkboxes. Select **Apply** to save or **Restore previous settings** to undo the installation.

For command-line use, choose a radius and accent when installing or reapplying the theme.

```bash
./install.sh --radius large --accent lavender --minimal-motion
./install.sh --radius large --accent '#27b095' --glass
```

| Option | Purpose |
| --- | --- |
| `--radius small\|medium\|large` | Popup radius in pixels (12, 18, 24), default medium |
| `--accent system\|lavender\|blue\|neutral\|#RRGGBB` | Widget accent, default system. Quote hex colors in the shell. |
| `--glass` | Use translucent popup and tooltip frames. Solid and opaque variants remain opaque. |
| `--minimal-motion` | Set KDE animation duration to 0.75× |
| `--normal-motion` | Set KDE animation duration to 1.0× |
| `--effect` | Set KWin corner radii and enable the effect |
| `--with-kcm` | Build and install Rounded Setup in System Settings |
| `--build-effect` | Build the bundled KWin effect and its settings module |
| `--sync-colors` | Check compatibility and refresh frames when KDE colors or Plasma and KWin binaries change |
| `--check` | Check Plasma, theme assets and KWin. Add `--with-kcm` or `--build-effect` to test CMake configuration in a temporary directory. |

The system accent and palette roles follow KDE light and dark color schemes. Custom accents apply to supported Plasma widget highlight, focus and hover roles. Glass uses 84% opacity where supported and relies on the compositor for blur. Color sync is optional. Its checks appear in `journalctl --user -u kde-rounded-colors.service`.

## System Settings

### Combined Desktop Effects dialog

Open **System Settings → Window Management → Desktop Effects**. Find **Rounded Corners (formerly ShapeCorners)** and click its sliders. **Rounded Setup** opens first. The original **Roundness**, **Shadows**, **Outlines** and **Inclusions & Exclusions** tabs remain available in the same dialog.

![Combined Rounded Corners settings on the Glass preset](screenshots/combined-settings.png)

Choose a preset or adjust **Popup corners** and click **Match window corners** to copy the size to active and inactive windows. **Show saved appearance** compares the popup and window previews. The dialog uses KDE’s **Apply**, **Reset** and **Defaults** controls across the tabs. Saving a named profile stores your draft immediately. **Restore previous setup** runs the uninstaller after confirmation.

For Wayland, build and install the combined plugin for your account with the following command. It requires the [build dependencies](#requirements), a Plasma 6 desktop and `~/.local/lib/qt6/plugins` on Qt’s plugin search path. The existing standalone module installer configures that path for future logins.

```bash
./build-effect.sh --user --test
```

This runs an isolated KDE plugin test and installs the effect, its settings module and both shaders under `~/.local` with the existing effect ID. Keep this checkout in place for the popup and profile scripts. Reopen System Settings and log out and back in to load the new effect. Rebuild after incompatible KWin updates. To remove only the user-installed bundle and return to an existing distribution plugin, run `./build-effect.sh --remove-user` and start a new session.

### Optional separate Rounded Setup panel

```bash
./install.sh --with-kcm
```

Open **System Settings → Rounded Setup**. The installer builds the module locally; see [Requirements](#requirements) for development dependencies. Adjust popup corners, accents, motion, window shape, shadows and outlines. Save profiles or restore the previous setup. Log out and back in if the module does not appear. The module invokes scripts from this repository, so keep it in place.

Enable **Write KWin rounding settings** to edit window corners and open **Show colors and advanced controls** for outline layers, opacity, gradients, palette roles, shadows and window-class rules. The standalone settings window exposes the same options under **Window effect controls**. Window changes require the compatible KWin effect described below.

For a standalone window, run `./settings.py` with PySide6 installed.

## Rounded application windows

The optional [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners) effect is included under `vendor/KDE-Rounded-Corners`. Its settings include a **Rounded Setup** tab for popup appearance and color sync.

The bundled build adds layered custom shadows and **Round menus, tooltips and notifications** in advanced controls. This option is off by default. It applies to surfaces KWin identifies as those window types. Embedded menus and app-drawn content can differ. Rebuild and install the bundled effect for these changes to take effect.

Choose the build command matching your session.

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

On Arch Linux, ECM and Vulkan headers are provided by `extra-cmake-modules` and `vulkan-headers`. Check the build prerequisites with `./install.sh --check --with-kcm --build-effect`.

Plasma 5 is unsupported. Effect compatibility depends on the installed KWin version and compositor.

For a combined build, `./install.sh --with-kcm --build-effect` installs the settings module and builds the effect. Installing the KWin binaries still requires the separate step above.

## Restore

```bash
./uninstall.sh
```

This restores the saved Plasma style and managed settings and stops color sync. It leaves any separately installed KWin binaries and settings module in place. A new session may be needed for KWin changes.

After updating an existing installation, run `./install.sh` again to rebuild the rounded theme from the saved original style. Existing restore records from older versions may include settings that those versions saved even if they were not changed.

A failed theme switch during restore keeps the rounded theme and restore record for another attempt. Damaged profile or preset files are preserved as timestamped `.damaged-*.json` files in `${XDG_STATE_HOME:-$HOME/.local/state}/kde-rounded-setup`. Valid profiles are retained.

## Validate

```bash
python3 scripts/check-theme.py
python3 scripts/test-presets.py
python3 scripts/test-install.py
python3 scripts/test-settings.py
python3 scripts/check-theme.py --preview /tmp/rounded-preview.png
```

The installation tests use isolated temporary directories and simulate desktop activation. The settings tests require PySide6. The optional preview also requires KDE KSvg. Live compositor rendering may differ.

## Credits

The Plasma theme is based on KDE Breeze. The bundled window effect is by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners). Its GPL license and upstream revision are in `vendor/KDE-Rounded-Corners`.
