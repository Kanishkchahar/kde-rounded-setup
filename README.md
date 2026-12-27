# ![Rounded Setup for KDE Plasma 6 on Wayland](docs/images/rounded-setup.svg)

**Rounded corners for KDE Plasma 6 on Wayland.** Pick a window shape, drag the radius slider and press **Meta+W** to see the result in Overview. Adjust menus, tooltips and notifications from the same panel.

[Install](#install) · [Gallery](#window-corners) · [Advanced settings](#advanced-settings) · [Demo](docs/demo.mp4) · [Restore](#restore-or-uninstall) · [Setup guide](docs/setup.md)

![A file manager with a thin rose outline, a translucent download notification and a volume popup against a violet mountain landscape](docs/images/desktop.png)

Rounded Setup lives in **System Settings → Window Management → Desktop Effects**. The KWin effect shapes windows and thumbnails in Overview and Present Windows. The Plasma style handles menus, tooltips and popups.

## Install

Run the [installer](install.sh) as your regular desktop user, **without sudo**. Start with a check for [build dependencies](docs/setup.md#requirements). It leaves your desktop settings alone.

```sh
git clone https://github.com/Kanishkchahar/kde-rounded-setup.git
cd kde-rounded-setup
bash install.sh --check
```

You can also [download the latest release](https://github.com/Kanishkchahar/kde-rounded-setup/releases/latest), extract it and run the check from the folder containing `install.sh`.

> [!IMPORTANT]
> The first install saves your previous appearance and applies **24 px corners** to normal, tiled and maximized app windows, with **16% popup transparency**, **blur off** and **0.75× animation duration**. Fullscreen windows stay square so video reaches every screen edge. To keep your current blur and animation speed, use `bash install.sh --keep-blur --keep-motion` in place of the command below.

```sh
bash install.sh --setup
```

**Sign out and back in once.** Open **Desktop Effects**, search for **Rounded Setup**, enable the checkbox and click **Apply**. Click the sliders button beside the effect to open its settings.

<details>
<summary>Compatibility and optional components</summary>

The installer builds the effect against your local KWin version. The full setup has been tested on Plasma 6.8.4.

| Feature | What you need |
| --- | --- |
| Windows and settings panel | Plasma 6 on Wayland and [matching development packages](docs/setup.md#requirements) |
| Overview and Present Windows | KWin 6.8 or newer and Qt Quick Effects |
| Separate notification and popup styles | [Optional notification applet](docs/setup.md#independent-notification-styles) built from matching Plasma Workspace sources |
| Scheduled looks and color sync | A systemd user session |

For the Plasma style alone, run `bash install.sh --theme-only --keep-blur --keep-motion`. This skips the native effect and settings panel.

</details>

## Window corners

![Four corner presets shown in rose, lavender, blue and peach. Square at 0 px, Small curve at 12 px, Soft square and Circular at 24 px.](docs/images/corners.svg)

Open **App windows** and try **Soft square** and **Circular** at the same radius. Soft square keeps more of the window near each corner. Circular draws a continuous arc.

| Square · 0 px | Circular · 24 px |
| --- | --- |
| ![File manager preview with square corners](docs/images/square.png) | ![The same file manager with circular corners and a thin rose outline](docs/images/rounded.png) |
| Choose **Square** for straight edges. To keep just one app square, add it under **App rules**. | Choose **Circular** for a thin rim. Under **Borders**, pick a custom color for the outline. |

Use **Before** and **After** to compare changes. **Apply live** saves after a short pause. Turn it off to preview edits before applying them. **Undo** and **Redo** step through edits, and **Restore original** reverses live changes on the current tab while the panel is open.

| App windows · [Light](docs/screenshots/combined-settings.png) | Advanced settings · [Compact](docs/screenshots/compact.png) |
| --- | --- |
| ![App windows tab with four corner presets, a radius slider and a live preview](docs/screenshots/combined-settings-dark.png) | ![Advanced settings with a search box, style presets and a shared window and popup preview](docs/screenshots/advanced.png) |
| Choose a radius and set maximized, tiled and fullscreen rounding separately. Leave **Round fullscreen windows** off for edge-to-edge video. | Search for a setting or choose a section. **Expand** opens a larger preview. The panel remembers its size and section. |

## Menus and notifications

On a standard install, open **Menus & popups**, adjust the preview and choose [**Apply shared style**](docs/screenshots/shared.png). Notifications follow that style. Saving briefly reloads the Plasma style. Slider movements only update the preview.

The [optional notification applet](docs/setup.md#independent-notification-styles) unlocks separate live controls. For example, you can pair solid notifications with translucent popups.

| Notifications · [Light](docs/screenshots/notification-light.png) | Menus & popups · [Light](docs/screenshots/popup-light.png) |
| --- | --- |
| ![Solid download notification with small rounded corners and a progress bar](docs/screenshots/notification-dark.png) | ![Translucent calendar and volume popups with round corners](docs/screenshots/popup-dark.png) |
| Choose **Small** and **Solid** for a compact notification with an opaque background. | Choose **Round** and **Glass**, then adjust transparency. Tooltips can follow the popup radius or use a separate size. |

[Watch the 12-second demo](docs/demo.mp4) · [Browse light and dark examples](docs/setup.md#examples)

<details>
<summary>About the previews</summary>

The desktop illustration combines the panel’s Files, notification and volume previews on one landscape. The window comparison uses a custom rose outline. The settings screenshots show the native panel with sample content. The separate notification example uses the optional applet.

</details>

## Advanced settings

**Give one app its own radius.** Open **App rules**, select a running app or enter its app ID, set the radius and primary border width, then click **Set rule → Apply**. Built-in styles preserve your app rules.

**Check the window previews.** Try **Meta+W** for Overview, **Meta+F9** for windows on this desktop or **Meta+F10** for all desktops. These are KDE’s default shortcuts. A fullscreen video fills the screen during playback and gets rounded corners in the picker. App exclusions and square app rules still apply.

**Schedule day and night looks.** Save two looks under **Saved looks**, open **Day and night** and choose local start times. The timer uses copies of the saved looks. Save the schedule again after editing them. You can also [import or export a look](docs/setup.md#profiles-and-automation) as JSON.

## Update

From a Git checkout, update the source and rebuild with the same setup command. Existing managed installations keep their appearance and saved looks. Use `bash install.sh --upgrade` to require an existing installation.

```sh
git pull --ff-only
bash install.sh --setup
```

With a release archive, run `bash install.sh --setup` from the newly extracted folder. Rebuild after incompatible KWin updates. Sign out and back in after replacing or removing native plugins.

## Health checks

If the launcher or clipboard has colored corners, choose **Menus & popups → Repair popup corners** or run `bash install.sh --repair-popups`. This activates **Default Rounded Popups**, reloads the style and disables its blur request. KWin blur and saved radii stay unchanged.

If another Plasma style is active, the same button reads **Activate rounded style**. With [color sync](docs/setup.md#profiles-and-automation) enabled, Rounded Setup restores the style automatically after a reset to Breeze. You can still select another Plasma style manually.

Run `bash install.sh --diagnose` to check the desktop version, loaded effect and optional helpers. On supported KWin versions, `thumbnailSupport` lists `overview` and `windowview`. If it reports an older plugin, sign out and back in once. You can also open **Saved looks → Advanced options → Diagnostic report** in the panel.

[Troubleshooting](docs/setup.md#troubleshooting) · [Build and benchmark](docs/development.md) · [CI results](https://github.com/Kanishkchahar/kde-rounded-setup/actions/workflows/validate.yml) · [Changelog](CHANGELOG.md)

## Restore or uninstall

| Goal | Command |
| --- | --- |
| Restore your previous appearance and keep the plugins | `bash install.sh --restore` |
| Restore your appearance and remove the user-installed plugins | `bash install.sh --uninstall` |

Backups and saved looks remain in `~/.local/state/kde-rounded-setup` by default. Run `bash install.sh --help` for all installer options.

---

Built on KDE Breeze and [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). [Effect license](vendor/KDE-Rounded-Corners/LICENSE) · [Upstream revision](vendor/KDE-Rounded-Corners/UPSTREAM.txt)
