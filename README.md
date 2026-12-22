# KDE Rounded Setup

Rounded KDE Plasma popups and application windows with adaptive colors and a portable Plasma 6 installer.

## Previews

<p align="center">
  <img src="screenshots/power-battery.png" width="320" alt="Rounded Power and Battery popup">
</p>

<p align="center">
  <img src="screenshots/plasma-notification.png" width="300" alt="Rounded notification header">
</p>

<p align="center">
  <img src="screenshots/window-corner.png" width="150" alt="Rounded application titlebar corner">
  &nbsp;&nbsp;
  <img src="screenshots/browser-corner.png" width="150" alt="Rounded browser titlebar corner">
</p>

*Popup and titlebar details, isolated on transparent backgrounds.*

## Compatibility

The popup style targets **Plasma 6** on Linux. The installer uses KDE commands and XDG paths without requiring a particular distribution. Plasma 5 and other desktop environments are unsupported.

Window rounding requires a compatible external KWin effect. The original setup used [KDE Rounded Corners](https://github.com/matinlotfali/KDE-Rounded-Corners), packaged on Arch as `kwin-effect-rounded-corners-git`. Check the upstream project for your KWin version and Wayland or X11 support. The effect is not bundled.

## Install

Run `./install.sh` to install and select the popup theme. The installer adapts its header and tab colors to your current KDE color scheme. Run it again after changing color schemes.

After installing a compatible rounding effect, run `./install.sh --effect` to also write the saved KWin settings. Enable the effect under System Settings → Window Management → Desktop Effects. The saved settings target the original ShapeCorners effect and may vary across releases.

For quicker, subtler desktop transitions, use `./install.sh --minimal-motion`. Combine it with `--effect` if desired. This optional setting changes the global KDE animation duration to 0.75× and backs up `kdeglobals`.

Popup content uses 12 px horizontal margins to keep notification text and controls away from the rounded edges.

No administrator privileges are required for this installer. Existing theme and configuration files are backed up with timestamps.

## Restore

Select your previous Plasma Style in System Settings and disable the rounding effect under Desktop Effects. Restore individual settings from the timestamped backups beside the original files if needed.

## Notes

The style modifies shared Plasma SVGs, so headers and tabs change across Plasma widgets. Popup appearance depends on compositor and Plasma behavior. Application-window rounding and popup styling are separate.

## Credits

The style derives from KDE Breeze. Window rounding is provided by [KDE Rounded Corners contributors](https://github.com/matinlotfali/KDE-Rounded-Corners).
