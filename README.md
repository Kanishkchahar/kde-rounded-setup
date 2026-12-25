<h1 align="center">KDE Rounded Setup</h1>

<p align="center">Match the corners of Plasma 6 popups and application windows.<br>Choose a preset, then fine-tune the radius, shadows and outlines in Desktop Effects.</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="#desktop-effects">Desktop Effects</a> ·
  <a href="#presets">Presets</a> ·
  <a href="#installation-options">Installation options</a> ·
  <a href="#restore">Restore</a>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="screenshots/window-dark.png">
    <img src="screenshots/window-light.png" width="32%" alt="Minimal window preview with 12 px corners">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="screenshots/popup-dark.png">
    <img src="screenshots/popup-light.png" width="32%" alt="Soft volume popup preview with 18 px corners">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="screenshots/notification-dark.png">
    <img src="screenshots/notification-light.png" width="32%" alt="Glass notification preview with 24 px corners">
  </picture>
</p>
<p align="center"><em>Settings previews from left to right · Minimal · Soft · Glass</em></p>

## Quick start

Run these commands as your regular desktop user on KDE Plasma 6. You need Python 3, `plasma-apply-desktoptheme`, `kreadconfig6` and `kwriteconfig6`.

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
./install.sh --check
```

| Goal | Command |
| --- | --- |
| Preview the presets before applying anything | `./settings.py` with PySide6 installed |
| Round Plasma popups and tooltips | `./install.sh` |
| Match window corners using an existing compatible Rounded Corners effect | `./install.sh --effect` |
| Add the combined settings dialog and bundled effect | [Install the combined plugin](#install-the-combined-plugin) |

The default install copies your current Plasma style, applies 18 px popup corners and keeps your system accent. It saves your previous style and the settings it changes for [restoration](#restore). Application windows require the KWin effect.

## Desktop Effects

Go to **System Settings → Window Management → Desktop Effects**. Search for **Rounded Corners (formerly ShapeCorners)**, enable it and click the **sliders** on the right.

The bundled plugin opens on **Rounded Setup**. If you only see the original effect tabs, [install the combined plugin](#install-the-combined-plugin).

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="screenshots/combined-settings-dark.png">
    <img src="screenshots/combined-settings.png" width="700" alt="Rounded Setup in KDE Desktop Effects with Glass selected, both previews at 24 px and the original window controls in adjacent tabs">
  </picture>
</p>

1. Choose a preset or select **Popup corners** and click **Match window corners**.
2. Toggle **Show saved appearance** to compare your changes with the saved settings.
3. Open **Roundness** to adjust active and inactive windows separately or change how tiled, maximized and fullscreen windows behave.
4. Click **Apply** to save across all five tabs. **Reset** discards pending changes. **Defaults** loads the default values for review.

**Save as…** stores a named profile immediately, even before you apply it. **Inclusions & Exclusions** lets you make exceptions for individual window classes.

<details>
<summary>See the Shadows and Outlines controls</summary>

| Shadows | Outlines |
| :---: | :---: |
| [![Active and inactive shadow controls in Breeze Dark](screenshots/shadows.png)](screenshots/shadows.png) | [![Primary outline thickness, transparency and palette controls in Breeze Light](screenshots/outlines.png)](screenshots/outlines.png) |

Use **Shadows** to choose native decoration shadows or custom shadows. **Outlines** supports primary, secondary and outer layers with palette colors, opacity and gradients.

</details>

### Install the combined plugin

On **Wayland**, install the [build dependencies](#build-requirements) first.

```bash
./install.sh --check --build-effect
./build-effect.sh --user --test
```

The build tests the dialog in a temporary home directory and installs the effect, settings module and shaders for your account. It leaves distribution files intact.

KDE needs `~/.local/lib/qt6/plugins` on its plugin search path. The [optional System Settings panel](#other-settings-interfaces) installer configures this path for future logins. Keep the checkout in place because the dialog uses its scripts.

**Log out and back in** to load the new effect. Open [Desktop Effects](#desktop-effects) and apply your preferred look. Rebuild the plugin after incompatible KWin updates.

## Presets

| Preset | Corner radius | Accent | Window transition |
| --- | ---: | --- | ---: |
| Minimal | 12 px | Neutral | 180 ms |
| Soft | 18 px | Lavender | 220 ms |
| Glass | 24 px | System | 200 ms |
| Extra Rounded | 24 px | System | 200 ms |

**Glass** starts at 16% transparency (84% opacity) where supported and enables KWin blur, saving your previous blur setting for restoration. Blur requires compositor support. Solid and opaque variants stay opaque. **Extra Rounded** uses the same radius with a stronger squircle shape and solid popup backgrounds.

The **system** accent follows KDE’s palette. Custom colors apply to supported Plasma highlight, hover and focus elements. Live shadows and curves depend on KWin.

To extend rounding beyond regular windows, enable **Round menus, tooltips and notifications** in the bundled effect. This is off by default. KWin can only round surfaces it recognizes as separate windows.

## Installation options

### Popup transparency

Enable **Glass popups and tooltips** in the Rounded Setup dialog, then adjust
**Popup transparency** from **0%** (solid) to **100%** (transparent background).
Text, buttons and the rounded outline remain visible. The preview updates while
you drag; click **Apply** to save. Profiles and automatic color refreshes retain
your percentage. The standalone app and optional settings panel have the same
control. Opaque compositor variants stay solid.

### Command line

For large corners and a custom accent, quote the hex color so the shell passes it to the installer.

```bash
./install.sh --radius large --accent '#27b095' --glass
```

<details>
<summary>All installer options</summary>

| Option | What it changes |
| --- | --- |
| `--radius small\|medium\|large` | Sets 12, 18 or 24 px popup corners. The default is medium. |
| `--accent system\|lavender\|blue\|neutral\|#RRGGBB` | Chooses the Plasma widget accent. |
| `--glass` | Enables translucent popup and tooltip frames where supported (16% transparency). |
| `--transparency 0..100` | Sets background transparency as a whole percentage and enables Glass. For example: `./install.sh --transparency 40`. |
| `--minimal-motion` / `--normal-motion` | Sets KDE’s global animation duration factor to 0.75× or 1.0×. |
| `--effect` | Enables a compatible installed KWin effect and sets both window radii. |
| `--sync-colors` | Enables a systemd user watcher for palette changes and compatibility checks after Plasma or KWin updates. |
| `--with-kcm` | Builds and installs a separate Rounded Setup panel in System Settings. |
| `--build-effect` | Builds the bundled KWin effect. Installation is a separate step. |
| `--check` | Checks commands, Plasma, theme assets and KWin status without applying changes. Add a build option to check its CMake dependencies. |

</details>

### Notification corners and timeout line

Plasma 6.8 embeds notification QML inside its applet plugin. Theme SVGs alone
cannot clip full-bleed image previews or reposition the timeout indicator.
The optional notification patch clips every popup's content to the theme mask
and anchors a one-pixel timeout line directly over the header divider.
It covers text, image, action, critical and job notification layouts; critical
notifications retain their existing urgency indicator and timeout behavior.

Use an **unmodified Plasma workspace source tree matching your installed version**:

```bash
./build-notifications.sh /path/to/plasma-workspace --user
```

This builds only the notification applet against installed libraries and installs
it under `~/.local/lib/qt6/plugins`. It requires ECM, Plasma Wayland Protocols,
Qt and KDE development packages. `CMAKE_PREFIX_PATH` can point to local build
dependencies. The patch is validated against Plasma 6.8.4. Rebuild after Plasma
updates. Restart Plasma Shell or log out and back in to load it.

To remove the override and return to the distribution applet:

```bash
python3 scripts/user-notifications.py --remove
```

Restart Plasma Shell again after removal. To check a built applet with PySide6
and GPU access, run `scripts/test-notifications.py /path/to/applet.so VARIANT`
for `image`, `text`, `actions`, `critical`, and `job`.

### Other settings interfaces

- **Standalone window** — Run `./settings.py` with PySide6 installed. Switch between **Popup**, **Window** and **Notification** and toggle **Show before**. The preview slider leaves desktop audio unchanged.
- **Optional System Settings panel** — Run `./install.sh --with-kcm` to apply the theme and install **System Settings → Rounded Setup**. Start a new session if the panel does not appear.

In either interface, enable **Write KWin rounding settings** to apply window changes. Open **Window effect controls** in the standalone app or **Show colors and advanced controls** in the separate panel.

### Build requirements

The native settings panel requires CMake, a C++ compiler, Extra CMake Modules (ECM), Qt 6 and KDE Frameworks development packages. The effect also needs matching KWin development files, epoxy, XCB and Vulkan headers. On Arch Linux, ECM and the Vulkan headers come from `extra-cmake-modules` and `vulkan-headers`.

```bash
./install.sh --check --with-kcm --build-effect
```

<details>
<summary>Manual builds and X11 installation</summary>

Choose the command for your session. The per-user installer and combined dialog test target Wayland.

```bash
./build-effect.sh          # Wayland
./build-effect.sh --x11    # X11
```

For a system-wide installation, first check whether your distribution manages the same plugin. Avoid overwriting package-managed files. For an unmanaged installation with the default `/usr` prefix, run the following commands.

```bash
sudo cmake --install "${XDG_CACHE_HOME:-$HOME/.cache}/kde-rounded-setup/kwin-effect-build"
./install.sh --effect
```

The build script also accepts `--prefix PATH` and `--install`. Running `./install.sh --with-kcm --build-effect` installs the separate settings panel and builds the effect. Install the effect binaries separately.

</details>

## Restore

Choose **Restore previous setup** in the combined dialog or use the uninstall script.

```bash
./uninstall.sh
```

This restores the saved Plasma style and managed settings and stops color sync. Separately installed plugins remain available. If a theme switch fails, the installer keeps the restore record so you can retry.

To return to the distribution plugin, remove the user-installed effect separately.

```bash
./build-effect.sh --remove-user
```

Log out and back in after removing the effect.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Popups are rounded but apps are square | Run `./install.sh --check` inside your Plasma session. Verify that Rounded Corners is enabled and try a floating window. |
| The sliders open only the original tabs | Check the user plugin path, install the combined build and start a new session. |
| Colors stopped refreshing | Read the watcher log with `journalctl --user -u kde-rounded-colors.service`. |
| A profile disappeared | Look for timestamped `.damaged-*.json` backups in `${XDG_STATE_HOME:-$HOME/.local/state}/kde-rounded-setup`. Valid profiles are retained. |

After updating the checkout, reapply your preferred installer options to rebuild the theme from the saved original style. Older restore records may include settings saved by earlier versions.

<details>
<summary>Validation and preview commands</summary>

```bash
python3 scripts/check-theme.py
python3 scripts/test-presets.py
python3 scripts/test-install.py
python3 scripts/test-settings.py
python3 scripts/check-theme.py --preview /tmp/rounded-preview.png
```

Installation tests simulate desktop activation in temporary directories. The settings tests require PySide6. The optional frame preview also requires KDE KSvg.

</details>

## Credits

The Plasma theme builds on KDE Breeze. The bundled effect is based on [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). Its GPL license and upstream revision are in [the vendor directory](vendor/KDE-Rounded-Corners).
