# Rounded Setup for KDE Plasma

Adjust window corners, outlines and Plasma popups in **System Settings → Window Management → Desktop Effects → Rounded Setup**. Use the checkbox to turn the effect off or the sliders button to customize it. There is no separate application launcher.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/combined-settings-dark.png">
  <img src="docs/screenshots/combined-settings.png" width="760" alt="Rounded Setup with four visual corner presets, a radius slider and a before and after preview">
</picture>

## Install

The full setup targets **KDE Plasma 6 on Wayland**. It builds the plugin against the KWin version on your computer. Tested on Plasma 6.8.4. Other versions depend on compatible KWin development files.

### 1. Get the source

[Download the ZIP](https://github.com/Kanishkchahar/kde-rounded-setup/archive/refs/heads/main.zip), extract it and open a terminal in the folder containing `install.sh`. If you prefer Git, run these commands instead.

```bash
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
```

### 2. Check your system

Run the installer as your regular desktop user, **without `sudo`**. This check leaves your appearance unchanged.

```bash
bash install.sh --check
```

You’ll need Python 3.9+, Plasma tools, CMake, a C++20 compiler, Extra CMake Modules, and matching Qt 6, KDE Frameworks 6 and KWin development packages. If the check fails, install the [missing dependencies](docs/setup.md#requirements) and run it again.

### 3. Install

The default look uses 24 px corners and 16% popup transparency. It disables blur and sets KDE’s animation duration to 0.75×.

```bash
bash install.sh
```

To keep your current blur and animation speed, use `bash install.sh --keep-blur --keep-motion` in place of the command above. For separate notification and popup controls, follow the [optional applet instructions](docs/setup.md#independent-notification-styles).

### 4. Enable and customize

Sign out and back in once. Open **System Settings → Window Management → Desktop Effects** and search for **Rounded Setup**. If the checkbox is clear, select it and click **Apply**. Click the sliders button to open the panel.

## Customize

- **Apply live** saves edits after a short pause. Turn it off to preview changes and apply each tab manually.
- **Before** shows the starting look in live mode or your last saved look in manual mode. **Restore original** undoes live edits on the current tab while the panel is open.
- **Advanced settings** opens saved looks, per-app rules, outlines, and shared Plasma appearance controls.
- **Off** temporarily restores the previous desktop appearance. Turn it back on to resume the saved look. When using the Desktop Effects checkbox, click KDE’s **Apply**.

Independent live controls for **Notifications** and **Menus & popups** need the [optional notification applet](docs/setup.md#independent-notification-styles). Without it, those two tabs provide previews. Window controls work independently.

## Update or remove

Run these commands from the project folder. For upgrades, download and extract the latest ZIP or run `git pull --ff-only` in your clone first. You can delete the source folder after installation.

| Goal | Command |
| --- | --- |
| Upgrade the effect and panel without changing your look | `bash install.sh --upgrade` |
| Restore your previous appearance and keep the plugins | `bash install.sh --restore` |
| Restore and remove the user-installed plugins | `bash install.sh --uninstall` |
| Install only the Plasma style, keeping blur and motion | `bash install.sh --theme-only --keep-blur --keep-motion` |
| See all options | `bash install.sh --help` |

Rebuild after incompatible KWin updates. Sign out and back in after replacing or removing native plugins. Normal settings changes work in the current session.

[Setup and troubleshooting](docs/setup.md) · [Development and packaging](docs/development.md)

Based on KDE Breeze and [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). See the bundled effect’s [license](vendor/KDE-Rounded-Corners/LICENSE) and [upstream revision](vendor/KDE-Rounded-Corners/UPSTREAM.txt).
