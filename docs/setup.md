# Setup and troubleshooting

## Requirements

Install the development packages for your distribution and run `bash install.sh --check` from a Plasma session. Package names differ by distribution. The check runs CMake in a temporary directory and leaves your desktop settings alone.

| Component | Requirements |
| --- | --- |
| Plasma style | Bash, Python 3.9+, Plasma 6, `plasmashell`, `plasma-apply-desktoptheme`, `kreadconfig6`, `kwriteconfig6` |
| Desktop Effects panel and KWin effect | Wayland, CMake 3.20+, C++20, gettext, Extra CMake Modules, Qt 6 including D-Bus and private headers, KF6 ConfigWidgets, I18n and KCMUtils, matching KWin and KWinDBusInterface development files, epoxy, XCB and Vulkan headers |
| Live changes and master switch | `qdbus6` in your Plasma session |
| Optional color sync | systemd user session and `systemctl` |

The installer uses your existing Plasma style as a base and saves the original settings before applying changes. It installs the effect and its configuration module under `~/.local/lib/qt6/plugins` and registers that directory in `~/.config/environment.d/kde-rounded-setup.conf`. A copy of the helpers and assets lives in `~/.local/share/kde-rounded-setup/runtime`. Data, configuration, cache and state locations respect XDG overrides.

For a style-only setup, run the following commands. This skips the KWin build and the settings panel.

```bash
bash install.sh --theme-only --check
bash install.sh --theme-only --keep-blur --keep-motion
```

## Independent notification styles

The optional applet lets notifications use different backgrounds and corners from desktop popups. It also clips image previews and adjusts the timeout line. The patches were tested on Plasma 6.8.4 and can depend on the exact Plasma version.

Check `plasmashell --version` and obtain an unmodified [Plasma Workspace source tree](https://invent.kde.org/plasma/plasma-workspace) matching that version. It must contain `applets/notifications/CMakeLists.txt`. The build uses a private copy of the applet source and requires `patch`, CMake 3.24+, C++23, Qt Quick and Wayland, Plasma, PlasmaQuick, Plasma Wayland Protocols, LibNotificationManager, and the [listed Frameworks components](../notifications/CMakeLists.txt).

For an existing installation, replace the path below with the extracted Plasma Workspace directory.

```bash
bash install.sh --upgrade --notifications-source /path/to/plasma-workspace
```

For a first install, omit `--upgrade`. Sign out and back in to load the applet. Rebuild it after Plasma updates. To return to your distribution’s applet alone, run `python3 scripts/user-notifications.py --remove` and start a new session.

## Examples

| Surface | Light | Dark |
| --- | --- | --- |
| Window | [Preview](screenshots/window-light.png) | [Preview](screenshots/window-dark.png) |
| Popup | [Preview](screenshots/popup-light.png) | [Preview](screenshots/popup-dark.png) |
| Notification | [Preview](screenshots/notification-light.png) | [Preview](screenshots/notification-dark.png) |

For finer control, open Advanced settings and adjust the [outline layers](screenshots/outlines.png). Saved looks are available from the same panel.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| No Rounded Setup row | Sign out and back in. Check that `QT_PLUGIN_PATH` includes `~/.local/lib/qt6/plugins` and run `bash install.sh --check`. |
| Only the old settings tabs appear | Close System Settings completely. Check for another copy of the same KWin effect installed by a package manager. |
| A window stays square | Try a floating window. Check maximized and tiled options and app exclusions. Check whether KWin loaded the effect with `python3 scripts/compatibility.py`. |
| Corners have dark wedges | Enable **Repaint behind rounded corners** in Advanced settings. |
| The popup tabs show Preview only | Check the optional applet, the active Plasma style and `qdbus6`. You can still edit shared appearance in Advanced settings. |
| A CMake package is missing | Install the corresponding development package for your installed KWin and Qt versions. Use `CMAKE_PREFIX_PATH` for nonstandard development locations. |
| Upgrade refuses to overwrite a file | Back up the named file and check who owns it. The installer checks saved hashes before replacing managed files. |

Backups and saved looks are kept under `~/.local/state/kde-rounded-setup`. Restore and uninstall retain these records. Older installs with an unmodified Rounded Setup menu shortcut lose that shortcut automatically on upgrade. A customized launcher file is preserved.
