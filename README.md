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

Run these commands as your regular desktop user on KDE Plasma 6. You need Python 3, `plasma-apply-desktoptheme`, `kreadconfig6`, `kwriteconfig6`, and the [effect build dependencies](#build-requirements). The default installation builds the bundled Wayland effect; no AUR Rounded Corners package is needed.

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
./install.sh --check
./install.sh
```

| Goal | Command |
| --- | --- |
| Open the combined settings panel after installation | `./settings.py` |
| Install and enable rounded windows, Glass popups and tooltips | `./install.sh` |
| Apply only the popup theme | `./install.sh --theme-only` |
| Match window corners using an existing compatible Rounded Corners effect | `./install.sh --no-build-effect` |
| Add the combined settings dialog and bundled effect | [Install the combined plugin](#install-the-combined-plugin) |

The default install copies your current Plasma style, applies the Glass appearance with 24 px popup and window corners, 16% popup transparency, system accent, and lightweight window settings. Blur is disabled, matching the captured desktop setup; global animation duration is 0.75×. It saves your previous style and the settings it changes for [restoration](#restore). The bundled window effect is built, installed for your account, and enabled automatically. Log out and back in after installation to load it. Use `--solid --theme-only` for solid popups without changing window settings.

## Desktop Effects

Go to **System Settings → Window Management → Desktop Effects**. Search for **Rounded Setup**, enable it and click the **sliders** on the right.

The bundled plugin opens on **Looks**. If you only see the original effect tabs, [install the combined plugin](#install-the-combined-plugin).

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="screenshots/combined-settings-dark.png">
    <img src="screenshots/combined-settings.png" width="700" alt="Unified Rounded Setup panel with sidebar navigation, persistent window and popup previews, comparison and change review">
  </picture>
</p>

1. Choose a preset or select **Popup corners** and click **Match window corners**.
2. Toggle **Show saved appearance** to compare your changes with the saved settings.
3. Open **Window corners** to adjust active and inactive windows separately or change how tiled, maximized and fullscreen windows behave.
4. Click **Apply** to save across all sections. **Reset** discards pending changes. **Defaults** loads the default values for review.

**Save as…** stores a named profile immediately, even before you apply it. **App rules** lets you make exceptions for individual window classes.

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

KDE needs `~/.local/lib/qt6/plugins` on its plugin search path. The user-effect installer configures this path for future logins. Keep the checkout in place because the dialog uses its scripts.

**Log out and back in** to load the new effect. Open [Desktop Effects](#desktop-effects) and apply your preferred look. Rebuild the plugin after incompatible KWin updates.

### Replace the Arch AUR package with this repository

The bundled source builds a complete effect and its settings dialog; it does not
require `kwin-effect-rounded-corners-git` at runtime. Both use the same plugin ID
and `Round-Corners` settings, so your saved appearance carries over.

1. Install the build dependencies listed below, then build, test and install:

   ```bash
   ./build-effect.sh --user --test
   ```

2. Run `./install.sh` to apply the defaults. It also builds and installs the
   effect and configures its plugin path for future logins.
3. After the user installation succeeds, remove only the old package:

   ```bash
   sudo pacman -R kwin-effect-rounded-corners-git
   ```

4. Log out and back in, then reopen System Settings. The effect appears as
   **Rounded Setup**, and uses this repository's build.

Keep this checkout in place: the combined dialog uses its setup scripts. Rebuild
after incompatible KWin updates. Do not remove the user-local effect unless you
also intend to remove rounded application windows. Removing the AUR package does
not delete the user-local plugin, shaders, or saved appearance settings.

## Presets

| Preset | Corner radius | Accent | Window transition |
| --- | ---: | --- | ---: |
| Minimal | 12 px | Neutral | 180 ms |
| Soft | 18 px | Lavender | 220 ms |
| Glass (default) | 24 px | System | Disabled |
| Extra Rounded | 24 px | System | 200 ms |

**Glass** starts at 16% transparency (84% opacity) where supported with blur disabled by default. Use `--blur` to enable it; the previous blur setting is saved for restoration. Blur requires compositor support. Solid and opaque variants stay opaque. **Extra Rounded** uses the same radius with a stronger squircle shape and solid popup backgrounds.

The **system** accent follows KDE’s palette. Custom colors apply to supported Plasma highlight, hover and focus elements. Live shadows and curves depend on KWin.

To extend rounding beyond regular windows, enable **Round menus, tooltips and notifications** in the bundled effect. This is off by default. KWin can only round surfaces it recognizes as separate windows.

## Installation options

### Captured default setup

`profiles/default.json` contains the captured window controls and appearance:
24 px squircle corners, 16% Glass transparency, native shadows, no extra outlines
or focus transition, blur off, and 0.75× desktop animation duration. The installer
loads its complete window settings; the shared Glass preset uses this same file.
Existing saved profiles are retained. Run `./install.sh` to apply the defaults.
This captures the rounding setup, not unrelated desktop settings or wallpaper.

### Lighter rounded window effect

The window effect source is bundled in `vendor/KDE-Rounded-Corners`. To enable
rounding with fewer extra effects, use:

```bash
./install.sh --radius large --lightweight-effect
```

This applies 24 px popup and window corners through the normal installer. The
default [lightweight profile](profiles/lightweight-effect.json) uses native
shadows, zero custom shadow sizes, no outline layers, and no focus-transition
animation. It also disables `MarkWindowsTranslucent`, avoiding the effect's
forced repaint of content behind rounded windows. The default installation sets global animation duration to 0.75×; use
`--keep-motion` to preserve it. Applying only the lightweight JSON leaves it unchanged. These are settings changes, not a replacement shader.

The profile overrides those fields in `--window-settings` regardless of argument
order; radius and other settings are retained. Explicit `--window-settings` are respected unless `--lightweight-effect` is also
passed. Use `--theme-only` to leave window settings unchanged and `--solid` for
opaque popups. With no options, `./install.sh` uses Glass and lightweight rounding.

For an already installed theme, apply only the window adjustments while keeping
your current radii and popup appearance:

```bash
python3 scripts/effect-controls.py apply "$(cat profiles/lightweight-effect.json)"
```

Changed settings use the existing restore record; `./uninstall.sh` restores the
saved setup. Performance still needs to be checked on your hardware. Test window
dragging, Overview, and overlapping window corners. If corner rendering leaves
artifacts, re-enable **Mark rounded windows translucent** in the effect controls
(or apply `'{"markTranslucent":true}'` with `effect-controls.py`). This may restore
some rendering cost. Applying another appearance preset can replace these settings.

### Popup transparency

Enable **Glass popups and tooltips** in the Rounded Setup dialog, then adjust
**Popup transparency** from **0%** (solid) to **100%** (transparent background).
Text, buttons and the rounded outline remain visible. The preview updates while
you drag; click **Apply** to save. Profiles and automatic color refreshes retain
your percentage. The same panel opens from Desktop Effects or `./settings.py`. Opaque compositor variants stay solid.

### Command line

For large corners and a custom accent, quote the hex color so the shell passes it to the installer.

```bash
./install.sh --radius large --accent '#27b095' --glass
```

<details>
<summary>All installer options</summary>

| Option | What it changes |
| --- | --- |
| `--radius small\|medium\|large` | Sets 12, 18 or 24 px popup corners. The default is large. |
| `--accent system\|lavender\|blue\|neutral\|#RRGGBB` | Chooses the Plasma widget accent. |
| `--blur` / `--no-blur` / `--keep-blur` | Enable, disable (default), or preserve blur. |
| `--keep-motion` | Preserve the current desktop animation duration. |
| `--solid` | Uses solid popup backgrounds instead of the default Glass appearance. |
| `--theme-only` | Skips the effect build/install and leaves window effect settings unchanged. |
| `--glass` | Enables translucent popup and tooltip frames where supported (16% transparency). |
| `--transparency 0..100` | Sets background transparency as a whole percentage and enables Glass. For example: `./install.sh --transparency 40`. |
| `--minimal-motion` / `--normal-motion` | Sets KDE’s global animation duration factor to 0.75× or 1.0×. |
| `--lightweight-effect` | Enables rounding with the optional lightweight window settings described above. |
| `--effect` | Enables a compatible installed KWin effect and sets both window radii. |
| `--sync-colors` | Enables a systemd user watcher for palette changes and compatibility checks after Plasma or KWin updates. |
| `--with-kcm` | Compatibility alias for installing the bundled effect and its combined panel. |
| `--build-effect` | Builds and installs the bundled KWin effect for your account (default unless `--theme-only`). |
| `--no-build-effect` | Applies settings using an already installed effect, without compiling or installing it. |
| `--check` | Checks commands, Plasma, theme assets and KWin status without applying changes. Checks the default effect build dependencies too; use `--theme-only --check` for a popup-only setup. |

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

### One settings panel

Open **Desktop Effects → Rounded Setup → sliders**, or run `./settings.py`.
Both open the same native panel, with a sidebar and one Apply/Reset/Defaults workflow:

- **Looks**: one-click styles, popup roundness, color and see-through amount.
- **Corners**: Square, A little round, Rounded or Very rounded; match background windows with one checkbox.
- **Shadows**: desktop theme, none, soft or strong.
- **Borders**: none, thin, medium or thick; choose your desktop accent or a color.
- **Apps**: choose an open app and keep it square; remove exceptions with one button.
- **Speed**: lightweight setup, instant/quick/gentle focus changes and quicker desktop animations.
- **Saved looks**: save a look or use one you saved earlier.

Detailed controls remain under **Advanced options**, collapsed by default. Choosing
Custom opens the relevant details. Simple controls edit the same native settings;
opening the panel does not overwrite custom values.

**Use the lightweight setup** keeps your corners and popup appearance while
turning off extra borders, custom shadows, and focus animations. Click Apply to save.
Blur uses KDE's global blur effect. The shared live preview stays visible on every page; compositor-specific rendering still needs checking on your desktop.

#### Preview before applying

The shared preview responds to all native controls without changing your desktop.
It illustrates focused/unfocused radii, squircle strength, native/custom shadows,
shadow colors and opacity, all three outline layers, palette colors, gradients,
popup accent, transparency, and blur. Controls for unused layers remain collapsed.

Open **More options** for focus, window type, app-rule and zoom controls.

- Choose **Floating**, **Tiled**, **Maximized**, or **Fullscreen** to check rounding
  and outline exceptions. Choose a normal window, dialog, menu, tooltip, or notification.
- Enter a sample app class or title to evaluate inclusion/exclusion rules. The sample
  does not change any real app; exclusions take priority.
- **Play focus** replays the selected focus-transition duration. **Try animation**
  illustrates the desktop animation speed factor. These demos stop automatically.
- **Show before** switches the entire scene to saved settings without discarding edits.
- **What will change?** lists every pending value beside its saved value, including
  settings with no direct visual effect, such as background repaint and color sync.
- **Detail scale** enlarges corners and outlines for inspection. Editing focused or
  unfocused controls automatically selects the corresponding sample when appropriate.

This is an illustration, not a second compositor: blur, decoration shadows, animation
curves and surface detection can differ in the live desktop. Disabled layers do not
appear until enabled. Background repaint and color synchronization are explained in
the preview summary rather than simulated as changes to your system. Only **Apply**
changes desktop appearance; **Save this look…** stores a named profile immediately.

Installing the combined effect retires this project's older duplicate sidebar panel,
backing up its plugin and launcher under `~/.local/state/kde-rounded-setup/retired-panel-*`.
Your appearance and saved profiles are retained. Close and reopen System Settings
for the old sidebar entry to disappear. `install-kcm.sh` now installs this same
combined panel, so it no longer creates a second interface.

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

The build script also accepts `--prefix PATH` and `--install`. Running `./install.sh --with-kcm` installs the same combined panel and bundled user-local effect. Settings dialogs apply appearance changes without rebuilding the plugin.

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
