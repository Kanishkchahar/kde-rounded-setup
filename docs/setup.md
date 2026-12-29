# Setup and troubleshooting

## Requirements

Install the development packages for your distribution and run `bash install.sh --check` from a Plasma session. Package names differ by distribution. The check runs CMake in a temporary directory and leaves your desktop settings alone.

| Component | Requirements |
| --- | --- |
| Plasma style | Bash, Python 3.9+, Plasma 6, `plasmashell`, `plasma-apply-desktoptheme`, `kreadconfig6`, `kwriteconfig6` |
| Desktop Effects panel and KWin effect | Wayland, CMake 3.20+, C++20, gettext, Extra CMake Modules, Qt 6 including D-Bus, Quick and private headers, KF6 ConfigWidgets, I18n and KCMUtils, matching KWin and KWinDBusInterface development files, epoxy, XCB and Vulkan headers |
| Live changes and master switch | `qdbus6` in your Plasma session |
| Overview and Present Windows | KWin 6.8+ on Wayland, Qt Shader Tools at build time |
| Optional color sync and scheduled looks | systemd user session and `systemctl` |

The installer uses your existing Plasma style as a base and saves the original settings before applying changes. It installs the effect and its configuration module under `~/.local/lib/qt6/plugins` and registers that directory in `~/.config/environment.d/kde-rounded-setup.conf`. A copy of the helpers and assets lives in `~/.local/share/kde-rounded-setup/runtime`. Data, configuration, cache and state locations respect XDG overrides.

For a style-only setup, run the following commands. This skips the KWin build and the settings panel.

```bash
bash install.sh --theme-only --check
bash install.sh --theme-only --keep-blur --keep-motion
```

The rounded style disables its own blur request by default. This keeps the translucent launcher and clipboard clean at the corners even if KDE enables global blur later. Use `--keep-blur` to keep KWin blur for other apps. It also preserves an explicit blur choice already saved in the rounded style. If you opt into `--blur`, Plasma can blur outside the curved frame. When the popup blur setting changes, the installer briefly switches to Breeze and back so Plasma reloads it.

## Distribution packages

The Arch, Fedora and Ubuntu packages include the source and a `kde-rounded-setup` command. Install the matching package from a release directory. Each user then builds the effect for their desktop with the commands below. [Check the tested versions](compatibility.md).

| Distribution | Local package command |
| --- | --- |
| Arch Linux | `sudo pacman -U ./kde-rounded-setup-1.2.0-1-any.pkg.tar.zst` |
| Fedora 45 | `sudo dnf install ./kde-rounded-setup-1.2.0-1.noarch.rpm` |
| Ubuntu 26.04 | `sudo apt install ./kde-rounded-setup_1.2.0-1_all.deb` |

Run these commands **as your desktop user**. The first setup changes global blur and animation speed. Use `kde-rounded-setup --keep-blur --keep-motion` instead of the second command to preserve both.

```sh
kde-rounded-setup --check
kde-rounded-setup --setup
```

Sign out and back in. After package or KWin updates, run `kde-rounded-setup --upgrade` and start a new session. Before removing the system package, run `kde-rounded-setup --uninstall` for every user who installed the effect. The package manager only owns the shared source and launcher.

### Building directly from source

For a full build on an existing Plasma 6 desktop, install the development dependencies for your distribution. The package commands above already request these dependencies. The optional notification applet has [additional requirements](#independent-notification-styles).

**Arch Linux**

```sh
sudo pacman -Syu --needed base-devel cmake extra-cmake-modules kwin qt6-base qt6-declarative qt6-shadertools qt6-tools kconfigwidgets kcmutils ki18n libepoxy libxcb vulkan-headers python
```

**Fedora 45** — [KWin development package](https://packages.fedoraproject.org/pkgs/kwin/kwin-devel/index.html)

```sh
sudo dnf install gcc-c++ make cmake gettext pkgconf-pkg-config extra-cmake-modules kwin-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel qt6-qtshadertools-devel qt6-qttools kf6-kconfigwidgets-devel kf6-ki18n-devel kf6-kcmutils-devel libepoxy-devel libdrm-devel libxcb-devel vulkan-headers python3
```

**Ubuntu 26.04** — [KWin development package](https://packages.ubuntu.com/resolute/kwin-dev)

```sh
sudo apt update
sudo apt install build-essential cmake pkg-config gettext extra-cmake-modules kwin-dev qt6-base-private-dev qt6-declarative-dev qt6-shadertools-dev qdbus-qt6 libkf6configwidgets-dev libkf6i18n-dev libkf6kcmutils-dev libepoxy-dev libdrm-dev libxcb1-dev libvulkan-dev python3
```

Then run `bash install.sh --check` from the extracted source. The installer can locate Qt 6 D-Bus tools named `qdbus6`, `qdbus-qt6` or `/usr/lib/qt6/bin/qdbus`.

## Plasma-only blur

For an existing installation, run `bash install.sh --setup` to update the effect, then sign out and back in. In [**Advanced settings → Blur**](screenshots/blur.png), choose which surfaces can request blur and click **Apply**. For a fresh install, the flags below select the same modes. Add `--keep-motion` to preserve your animation speed.

| Blur Plasma panels and popups | Allow blur in applications | Installer flag | Renderer |
| --- | --- | --- | --- |
| On | Off | `--plasma-blur` | Rounded Setup |
| On | On | `--blur` | KDE Blur |
| Off | On | `--window-blur` | KDE Blur |
| Off | Off | `--no-blur` | Off |

The built-in filter requires the Rounded Setup effect on KWin 6.8 Wayland with OpenGL (before 6.8.80). It handles the panel, launcher, widget popups, tooltips, notifications, on-screen displays and KRunner when they request blur. Keep transparency enabled to see the background. Plasma supplies each mask. Ordinary apps can still use transparency, even when they request blur. Kitty’s settings stay unchanged.

The filter uses a fixed strength, reuses buffers per surface and output, and skips blur passes for ordinary apps. Savings depend on which windows previously requested blur. KDE’s global Blur strength slider applies only to KDE Blur. Manually turning KDE Blur back on lets apps request blur again and suspends the built-in filter.

Run `bash install.sh --diagnose`. For Plasma-only mode, expect `plasmaBlurSupport`, `plasmaOnlyBlur` and `popupBlurRequested` to be true and `blurLoaded` to be `"false"` (KDE’s global effect). If the plugin cannot report support, check that the updated effect is running. Use `--keep-blur` to retain the current choice when updating the style.

## Terminal blur

To enable blur for windows and keep it off for popups, select **Allow blur in applications** (called **Enable KWin blur for windows** on older builds) and clear **Blur Plasma panels and popups**. The installer option is `--window-blur`.

On KWin 6.8 Wayland, the effect matches the blur mask to circular corners on frameless windows that request blur. Existing native frame radii and squircle shapes are left alone. In Kitty, enable `background_blur 1` with `background_opacity` below 1 and `hide_window_decorations yes`. Enable Blur in KDE Desktop Effects. The installer leaves Kitty's configuration alone.

After upgrading, sign out and back in. Run `bash install.sh --diagnose` and check that `blurRadiusSupport` is `true` and `blurLoaded` is `"true"`. A null support value means the running plugin could not report this feature, for example because an older build is still loaded.

## Independent notification styles

The standard install shares one style. Choose **Menus & popups → Apply shared style** to save it. A brief switch to Breeze lets Plasma reload the artwork. The Notifications tab previews the shared style. Edits there are temporary until the optional applet is installed.

The optional applet lets notifications use different backgrounds and corners from desktop popups. It also clips image previews and adjusts the timeout line. The patches were tested on Plasma 6.8.4 and can depend on the exact Plasma version.

Check `plasmashell --version` and obtain an unmodified [Plasma Workspace source tree](https://invent.kde.org/plasma/plasma-workspace) matching that version. It must contain `applets/notifications/CMakeLists.txt`. The build uses a private copy of the applet source and requires `patch`, CMake 3.24+, C++23, Qt Quick and Wayland, Plasma, PlasmaQuick, Plasma Wayland Protocols, LibNotificationManager, and the [listed Frameworks components](../notifications/CMakeLists.txt).

For an existing installation, replace the path below with the extracted Plasma Workspace directory.

```bash
bash install.sh --upgrade --notifications-source /path/to/plasma-workspace
```

For a first install, omit `--upgrade`. Sign out and back in to load the applet. Rebuild it after Plasma updates. To return to your distribution’s applet alone, run `python3 scripts/user-notifications.py --remove` and start a new session.

## Advanced settings

Open **Desktop Effects → Rounded Setup → Advanced settings**. Choose a section across the top, search for a setting, or use the section picker in the [compact layout](screenshots/compact.png). Use **Preview** to show or hide the preview, or **Expand** to see it at full size. Choose **Apply** to save appearance edits.

| Section | What you can change |
| --- | --- |
| [Looks](screenshots/advanced.png) | Try a preset and adjust popup corners, tooltips and highlights. |
| Corners | Match focused and unfocused windows or set separate sizes for each state. |
| Borders | Set a shared border style or edit individual outline layers. |
| App rules | Set a radius or border for one app and manage square exceptions. |
| [Performance](screenshots/performance.png) | Choose where to round windows and adjust focus timing. |
| Saved looks | Save, import, export or schedule a look. |
| [Blur](screenshots/blur.png) | Adjust popup transparency and choose which surfaces can request blur. You can also go directly here from **Blur settings** on the main page. |

### Windows and Overview

Open **Performance → Where to apply rounding** to see all five switches. All are on by default and saved with your looks.

| Switch | What turning it off does |
| --- | --- |
| Windows on the desktop | Skips desktop corner and outline rendering. Preview settings and Plasma blur stay independent. |
| Overview previews | Leaves the main Overview cards to KWin. |
| Present Windows previews | Leaves both current-desktop and all-desktop cards to KWin. |
| Desktop Grid previews | Leaves the Grid View cards to KWin, even when Overview rounding is on. |
| During window and preview animations | Skips rounding on transformed windows, applies focus changes immediately and waits for picker entry to settle before rounding cards. |

The corresponding keys in the `[Round-Corners]` group of `kwinrc` are `RoundNormalWindows`, `RoundOverviewPreviews`, `RoundPresentWindows`, `RoundDesktopGrid` and `RoundDuringAnimations`. App rules and exclusions still apply.

On KWin 6.8 Wayland with OpenGL, **Performance → Skip windows hidden behind previews (experimental)** controls `SkipCoveredWindows`. It defaults to off. When an opaque Overview, Desktop Grid or Present Windows view fills an output, the effect can skip drawing normal app windows underneath it. The previews themselves stay live. This works independently of rounding and blur.

To compare, open several large windows and try each view with the switch off. Turn it on, click **Apply** and repeat with the same windows. Check opening, closing, live content and any other monitors. If you notice missing content or flickering, switch it off and click **Apply** again. After upgrading the plugin, sign out and back in once before testing.

- Under **Corners**, choose circular or soft square corners, then adjust the radius. The maximized and tiled controls can inherit the normal radius or use a different one. Disable the option to keep those windows square before setting overrides.
- Floating and tiled windows have a 3 px outline by default. Focused windows use the full app highlight. Other windows use the theme’s inactive highlight at 80% opacity. Maximized and fullscreen windows stay borderless. The effect reads the color scheme the app shares with KWin and falls back to KDE’s palette. Apps with private themes, including many terminals, may use different colors inside the window.
- Under **Borders**, choose the primary border and open **More controls** for opacity, gradients and additional layers. Open **Secondary and outer outlines** for the extra layers. **Color and angle** collapses gradient controls without turning off the gradient. Use `--lightweight-effect` for a borderless installation.
- Under **App rules**, choose an open app or enter its Wayland app ID or XWayland class, set a radius or primary border width, then click **Set rule** and **Apply**. IDs match complete class tokens, ignoring case. A zero radius means square. Inherited fields use the normal settings. A square exception takes priority, followed by a specific window-state radius and then the app radius.
- With KDE’s default shortcuts, use **Meta+W** for Overview and **Meta+F9** or **Meta+F10** for Present Windows. Main previews scale the normal corner radius with the window so the mask follows app-drawn borders. This also rounds previews of maximized, tiled or fullscreen windows that are square on the desktop. A square app rule or an exclusion also keeps its preview square. It uses a circular mask and leaves the small desktop strip and the app’s own content alone. The thumbnail integration depends on KWin’s private QML layout. If a future version changes that layout, ordinary window rounding works independently.
- On KWin 6.8 with OpenGL and fractional display scaling, Rounded Setup automatically renders previews within 2% of their original size on the display’s pixel grid. This keeps fine text sharp in the main preview. Smaller thumbnails still lose some detail as they shrink. If the extra render is unavailable, the picker uses KWin’s usual preview.
- Qt, GTK and Electron apps may draw their own opaque backgrounds, shadows or title bars inside the window. Use a per-app exception for a double edge. A compositor effect cannot repaint controls inside an app.

### Profiles and automation

1. Adjust the window and shared popup settings, then use **Saved looks → Save this look**. To restore one, choose **Use this look** and **Apply**.
2. **Export current** writes a JSON file. **Import** validates a file up to 64 KiB and loads it for review. Check app IDs before sharing. Independent notification applet styling stays local.
3. To switch automatically, save two different looks. Open **Day and night**, select both looks and local start times, enable switching and save. Saving the schedule takes effect separately from Apply. The systemd user timer uses snapshots, so save the schedule again after editing a look. Disable the switch and save to stop the timer.

With **Sync KDE colors** enabled, the watcher remembers when **Default Rounded Popups** is active. If applying a Global Theme clears that selection and restores the default Breeze style, the watcher reapplies your rounded style with the new colors. It respects manual Plasma Style choices and pauses while Rounded Setup is off.

The optional color watcher also reacts to changes in the Plasma and KWin binaries. It runs a compatibility check before refreshing popup assets. It does not rebuild a native plugin. Run `bash install.sh --check` and `bash install.sh --setup` from an updated source tree after incompatible desktop upgrades.

## Examples

| Surface | Light | Dark |
| --- | --- | --- |
| Window | [Preview](screenshots/window-light.png) | [Preview](screenshots/window-dark.png) |
| Popup | [Preview](screenshots/popup-light.png) | [Preview](screenshots/popup-dark.png) |
| Notification | [Preview](screenshots/notification-light.png) | [Preview](screenshots/notification-dark.png) |

For finer control, open Advanced settings and adjust the [outline layers](screenshots/outlines.png). Saved looks are available from the same panel.

## Troubleshooting

If a first installation stops after writing the plugin, `--diagnose` reports `setupIncomplete: true`. Retry the original command after fixing the error. A retry with `--setup` applies first-install defaults. Use `--uninstall` to remove the partial installation. For an incomplete installation from an older release that has no pending marker, run `bash install.sh --keep-blur --keep-motion` to apply the theme and default window settings explicitly.

If the active style cannot be identified, the installer stops. Check `LC_ALL=C plasma-apply-desktoptheme --list-themes` from your Plasma session. Select a valid style in System Settings and retry.

Open **Advanced settings → Saved looks → Manage looks and diagnose problems → Diagnostic report** or run `bash install.sh --diagnose`. This local report includes versions, effect status and enabled helpers. It omits window titles, app names and home paths. A running effect may still be the previous build until the next login.

| Symptom | What to check |
| --- | --- |
| No Rounded Setup row | Sign out and back in. Check that `QT_PLUGIN_PATH` includes `~/.local/lib/qt6/plugins` and run `bash install.sh --check`. |
| Only the old settings tabs appear | Close System Settings completely. Check for another copy of the same KWin effect installed by a package manager. |
| Fullscreen video has rounded edges | Turn off **App windows → Window states → Fullscreen windows**. This also covers browser video. Maximized windows have a separate setting. |
| A window stays square | Try a floating window. Check maximized and tiled options and app exclusions. Check whether KWin loaded the effect with `python3 scripts/compatibility.py`. |
| Overview thumbnails stay square | After installing, start a fresh session. Check KWin 6.8+, the Performance switches, the normal radius, app rules and exclusions. Test a floating app first. |
| Corners have dark wedges | Enable **Repaint behind rounded corners** in Advanced settings. |
| The launcher or clipboard shows colored corners | Choose **Menus & popups → Repair popup corners** or run `bash install.sh --repair-popups`. This reloads the rounded style and sets `popupBlurRequested` to false while preserving KWin blur. |
| The popup tabs show Preview only | Use **Menus & popups → Activate rounded style** if another style is active. For a shared install, edit **Menus & popups**. If you installed the optional applet, start a new session and check `qdbus6`. |
| A CMake package is missing | Install the corresponding development package for your installed KWin and Qt versions. Use `CMAKE_PREFIX_PATH` for nonstandard development locations. |
| Upgrade refuses to overwrite a file | Back up the named file and check who owns it. The installer checks saved hashes before replacing managed files. |

Backups and saved looks are kept under `~/.local/state/kde-rounded-setup`. Restore and uninstall retain these records. Older installs with an unmodified Rounded Setup menu shortcut lose that shortcut automatically on upgrade. A customized launcher file is preserved.
