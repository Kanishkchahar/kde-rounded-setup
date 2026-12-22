# KDE Rounded Setup

**GitHub repository name** `kde-rounded-setup`

**Description** Rounded KDE Plasma popups and application windows with adaptive colors and a portable Plasma 6 installer.

## Previews

| Plasma notification | Application window | Browser window |
| --- | --- | --- |
| ![Plasma notification](screenshots/plasma-notification.png) | ![Application window](screenshots/window-corner.png) | ![Browser window](screenshots/browser-corner.png) |

Personal rounded Plasma popups and KWin application-window settings.

## Power and battery

![Power and battery popup and tray highlight](screenshots/power-battery.png)

## Compatibility

The popup style targets **Plasma 6** on Linux. The installer uses KDE commands and XDG paths without requiring a particular distribution. Plasma 5 and other desktop environments are unsupported.

Window rounding requires a compatible external KWin effect. The original setup used [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners), packaged on Arch as `kwin-effect-rounded-corners-git`. Check the upstream project for your KWin version and Wayland or X11 support. The effect is not bundled.

## Install

Run `./install.sh` to install and select the popup theme. The installer adapts its header and tab colors to your current KDE color scheme. Run it again after changing color schemes.

After installing a compatible rounding effect, run `./install.sh --effect` to also write the saved KWin settings. Enable the effect under System Settings → Window Management → Desktop Effects. The saved settings target the original ShapeCorners effect and may vary across releases.

No administrator privileges are required for this installer. Existing theme and configuration files are backed up with timestamps.

## Restore

Select your previous Plasma Style in System Settings and disable the rounding effect under Desktop Effects. Restore individual settings from the timestamped backups beside the original files if needed.

## Notes

The style modifies shared Plasma SVGs, so headers and tabs change across Plasma widgets. Popup appearance depends on compositor and Plasma behavior. Application-window rounding and popup styling are separate.

## Credits

The style derives from KDE Breeze. Window rounding is provided by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners).
