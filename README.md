# [![Rounded Setup for KDE Plasma 6 on Wayland — watch the 85-second desktop tour](docs/images/tour-cover.svg)](https://kanishkchahar.github.io/kde-rounded-setup/)

**Rounded Setup** lets you style app windows, Plasma popups and Overview previews from one panel in KDE System Settings. Round your terminal, highlight the focused window and keep fullscreen video edge to edge.

[Install](#install) · [Match the demo](#match-the-demo) · [Customize](#customize) · [Troubleshoot](#troubleshoot) · [Update or remove](#update-or-remove)

[![Animated excerpts from a live Plasma session showing window corners and popup transitions](docs/images/desktop-tour.webp)](https://kanishkchahar.github.io/kde-rounded-setup/)

**[Watch the full tour](https://kanishkchahar.github.io/kde-rounded-setup/)** · [Download MP4](https://github.com/Kanishkchahar/kde-rounded-setup/raw/refs/heads/main/docs/desktop-tour.mp4) · 1:25 · 1440p60 · 46 MB · 15 chapters · Silent with captions

<details>
<summary>Tour highlights and timestamps</summary>

| Time | What to watch |
| --- | --- |
| **[0:06](https://kanishkchahar.github.io/kde-rounded-setup/#t=6.509)** | Kitty moves over Dolphin. Follow the top corner as the terminal grows wider. |
| **[0:15](https://kanishkchahar.github.io/kde-rounded-setup/#t=15.028)** | Dolphin maximizes and returns to its original shape. Tiling keeps both outlines visible. |
| **[0:31](https://kanishkchahar.github.io/kde-rounded-setup/#t=30.978)** | Compare Overview with Present Windows on one desktop and across all desktops. |
| **[0:44](https://kanishkchahar.github.io/kde-rounded-setup/#t=43.908)** | Look at the launcher, clipboard, expanding KRunner results and a notification. |
| **[1:01](https://kanishkchahar.github.io/kde-rounded-setup/#t=60.639)** | The mpv test pattern fills the display. The outline returns when the player leaves fullscreen. |

Recorded on Plasma 6.8.4 on Wayland. Follow the animated guides to see where each curve meets the window edge. [Match the demo](#match-the-demo) lists the exact settings.

</details>

## Install

Use a **Plasma 6 Wayland session** and run the installer as your desktop user, without `sudo`. The effect builds against your installed KWin. Check the [development packages](docs/setup.md#requirements) first.

[Download the latest release](https://github.com/Kanishkchahar/kde-rounded-setup/releases/latest) for the source archive or an Arch, Fedora or Ubuntu package. See the [package instructions](docs/setup.md#distribution-packages) and [tested versions](docs/compatibility.md). The steps below use the source tree.

### 1. Check your system

```sh
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
bash install.sh --check
```

The check leaves your desktop settings untouched. If you downloaded a [release archive](https://github.com/Kanishkchahar/kde-rounded-setup/releases/latest), extract it and run the check in the folder containing `install.sh`.

### 2. Choose one install command

| Goal | Command |
| --- | --- |
| Install the full effect and settings panel | `bash install.sh --setup` |
| Keep your existing blur and global animation speed on first install | `bash install.sh --keep-blur --keep-motion` |
| Apply only the Plasma style, without building the effect or the panel | `bash install.sh --theme-only --keep-blur --keep-motion` |

> [!IMPORTANT]
> On a fresh install, `--setup` saves your previous appearance, turns off KWin blur and sets KDE’s animation duration to 0.75×. Run `--setup` on its own. To preserve your current blur and motion settings on first install, choose the second command instead.

### 3. Open the panel

After a full install, **sign out and back in**. Go to **System Settings → Window Management → Desktop Effects**, search for **Rounded Setup**, enable it and click **Apply**. Use the sliders icon beside the effect to open its settings.

Try **App windows → Circular**, then move the radius slider. Press **Meta + W** to compare the window with its Overview preview.

<a id="window-corners"></a>

## Match the demo

Choose **Advanced settings → Looks → Match the demo**, review the preview and click **Apply**. The preset turns on KWin blur for windows, keeps popup blur off and preserves app rules, color sync and desktop animation speed. Kitty’s own background still needs the settings below.

![Square, small curve, soft square and circular corner profiles](docs/images/corners.svg)

| Setting | Fresh install | Recorded desktop |
| --- | --- | --- |
| App windows | Soft square, 24 px | Circular, 20 px |
| Active and inactive borders | 3 px each | 3 px each |
| Outline opacity, active / inactive | 100% / 80% | 90% / 55% |
| Focus transition | Instant | 180 ms |
| Tiled windows | Rounded with outlines | Rounded with outlines |
| Maximized windows | Rounded without outlines | Square without outlines |
| Fullscreen windows | Square without outlines | Square without outlines |
| KWin blur | Off | On |

Under **Borders**, choose the palette highlight for both states. The effect uses the color scheme the app shares with KWin and falls back to KDE’s palette. An app’s private color scheme can differ from its outline.

<details>
<summary><strong>Get the blurred Kitty background from the video</strong></summary>

Enable **Blur** in Desktop Effects. On KWin 6.8 Wayland, use circular corners and a frameless Kitty window. Add these lines to your Kitty configuration if you want the same translucent background.

```conf
background_opacity 0.92
background_blur 1
hide_window_decorations yes
```

Rounded Setup leaves Kitty’s configuration alone. [Check terminal blur support](docs/setup.md#terminal-blur).

</details>

<a id="advanced-settings"></a>

## Customize

### Windows and app rules

Choose **App windows**, **Notifications** or **Menus & popups** in the sidebar or the compact menu. The preview above the controls updates as you edit. Use **Alt+1**, **Alt+2** and **Alt+3** to switch between surfaces.

| [App windows](docs/screenshots/combined-settings.png) | [Advanced settings](docs/screenshots/compact.png) |
| --- | --- |
| ![Corner presets, radius controls and a live window preview](docs/screenshots/combined-settings-dark.png) | ![Advanced settings with search and a shared window and popup preview](docs/screenshots/advanced.png) |

- **Keep one app square.** In **App rules**, select the running app, set its radius to 0 px and choose **Set rule → Apply**. A square rule also keeps that app’s preview square.
- **Compare changes.** Turn off **Apply live**, then use **Before** and **After** to compare your edits before saving.
- **Switch looks automatically.** Save two looks, then [schedule them](docs/setup.md#profiles-and-automation) under **Day and night**. Scheduling requires a systemd user session. Save the schedule again after editing a look.

### Menus and notifications

| [Menus & popups](docs/screenshots/popup-light.png) | [Notifications](docs/screenshots/notification-light.png) |
| --- | --- |
| ![Translucent calendar and volume popups with rounded corners](docs/screenshots/popup-dark.png) | ![A solid notification with a smaller radius and a progress bar](docs/screenshots/notification-dark.png) |

Choose **Menus & popups → Apply shared style** to update popups and notifications together. Plasma briefly reloads the style. The default glass style uses 16% transparency. Tooltips can follow the popup radius or use their own size.

For solid notifications alongside translucent menus, build the [optional notification applet](docs/setup.md#independent-notification-styles) from Plasma Workspace sources matching your installed version.

[Light and dark examples](docs/setup.md#examples) · [Settings panel video](https://kanishkchahar.github.io/kde-rounded-setup/demo.mp4) · [Advanced controls](docs/setup.md#advanced-settings)

### Blur only Plasma

On **KWin 6.8 Wayland with OpenGL**, open [**Blur settings**](docs/screenshots/blur.png) on the main page or choose **Advanced settings → Blur**. Check **Blur Plasma panels and popups**, clear **Allow blur in applications**, then click **Apply**. The panel, launcher, system tray popups and notifications can show frosted backgrounds while Kitty stays transparent and sharp.

This mode switches off KDE’s global Blur effect and uses Rounded Setup’s built-in filter. For a fresh install, use `bash install.sh --plasma-blur --keep-motion`. [See the blur options and upgrade steps](docs/setup.md#plasma-only-blur).

### Window previews

Rounded previews require **KWin 6.8 or newer on Wayland**. In [**Advanced settings → Performance**](docs/screenshots/performance.png), choose which views to round. You can keep the desktop rounded and switch off just Overview previews, or keep previews rounded with desktop rounding off.

On KWin 6.8 Wayland, **Skip windows hidden behind previews (experimental)** can reduce rendering work when the preview covers the whole screen. It starts off and works independently of the five rounding switches. [How to test it](docs/setup.md#windows-and-overview).

Try KDE’s default shortcuts.

| Shortcut | View |
| --- | --- |
| <kbd>Meta</kbd> + <kbd>W</kbd> | Overview |
| <kbd>Meta</kbd> + <kbd>F9</kbd> | Present Windows on the current desktop |
| <kbd>Meta</kbd> + <kbd>F10</kbd> | Present Windows on all desktops |

A fullscreen player can have a rounded preview while playback stays square. Small previews lose detail as they shrink. See [how scaling and app exceptions work](docs/setup.md#windows-and-overview).

<a id="health-checks"></a>

## Troubleshoot

Run `bash install.sh --diagnose` to see the loaded effect, active style and supported preview modes.

| Symptom | What to check |
| --- | --- |
| First setup stopped after installing the plugin | If `setupIncomplete` is true, fix the reported error and rerun the original install command. [Recovery instructions](docs/setup.md#troubleshooting) |
| Colored patches outside the launcher or clipboard | Run `bash install.sh --repair-popups`. It activates **Default Rounded Popups** and clears the popup blur request while keeping KWin blur and saved radii. |
| Terminal blur spills past the corners | Check for `blurRadiusSupport: true` and a loaded Blur effect. Sign out and back in if you just upgraded. |
| Window previews stay square | Look for `overview` and `windowview` in `thumbnailSupport`. Check the app’s rule and any exclusions. |
| Video has rounded corners in fullscreen | Turn off **Window states → Fullscreen windows**. Maximized windows have a separate setting. |

[Full troubleshooting guide](docs/setup.md#troubleshooting) · [Build, test and benchmark](docs/development.md) · [CI results](https://github.com/Kanishkchahar/kde-rounded-setup/actions/workflows/validate.yml)

<a id="update"></a>

## Update or remove

From an existing Git checkout, rebuild after updating the source or installing an incompatible KWin update.

```sh
git pull --ff-only
bash install.sh --upgrade
```

An upgrade preserves the managed installation’s appearance and saved looks. Sign out and back in after replacing or removing native plugins.

<a id="restore-or-uninstall"></a>

| Goal | Command |
| --- | --- |
| Restore your previous appearance and keep the plugins | `bash install.sh --restore` |
| Restore your appearance and remove the user-installed plugins | `bash install.sh --uninstall` |

Backups and saved looks remain in `~/.local/state/kde-rounded-setup` by default. Run `bash install.sh --help` for all options.

---

Built on KDE Breeze and [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). [Effect license](vendor/KDE-Rounded-Corners/LICENSE) · [Upstream revision](vendor/KDE-Rounded-Corners/UPSTREAM.txt) · [Changelog](CHANGELOG.md)
