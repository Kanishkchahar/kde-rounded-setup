# Implemented: settings by desktop element

The approved [concept](simple-settings-concept.png) is now implemented as the default native panel. These images are renders of the actual widgets, not generated mockups.

## App windows

![App windows](settings-app-windows.png)

Choose corners and shadow. **Theme** keeps the decoration's own shadow; **Off** and **Soft** use the bundled effect. App exceptions and tiled/full-screen rules stay intact. If detailed window rules also affect popups, the panel explains that they must be disabled before claiming a window-only change.

## Notifications

![Notifications](settings-notifications.png)

Choose corners and a Solid or Glass background. Notifications have their own SVG background and clipping mask; changing them does not replace menu or popup artwork.

## Menus & popups

![Menus and popups](settings-menus-popups.png)

Choose corners and background for volume, calendar, desktop menus and tooltips. Notification artwork stays unchanged.

## What happens when you use it

- Choose a tab, then a style. The preview changes without altering the desktop.
- Before shows the saved appearance; After shows your draft.
- A short change description explains what will be applied. Dots identify tabs with drafts.
- Apply changes saves the selected tab only. Other drafts stay available.
- Reset undoes the selected tab's pending changes.
- More settings contains defaults for the selected tab and the existing detailed editor.
- Custom values remain custom until you explicitly replace them.
- Closing the native panel asks before discarding pending drafts. An in-flight update is allowed to finish.

The preview is an illustration. Decoration shadows, blur and platform rendering can differ from the desktop. Glass selects 16% transparency; it does not alter global blur or animation settings.

## Loading the update

Reopen `./settings.py` for the new interface. After updating the notification applet, sign out and back in once so Plasma loads it. Independent surface Apply is unavailable while the old plugin is still mapped. Initial migration preserves existing artwork and settings.

## Verification

- Native control tests cover tab drafts, saved comparison, category-specific Apply, reset, custom values and failure rollback.
- Real notification renders cover text, image, action, critical and job layouts with an independent frame.
- A live render test changes an existing notification from rounded to square through SVG cache refresh, without changing the Plasma theme.
- The detailed editor, installation/restore paths and existing preview tests remain available.

Implementation: `SurfacePage.cpp` provides the primary panel; `surface-style.py` manages separate artwork and state; the notification patch adds a separate frame plus an artwork-refresh D-Bus method. Existing detailed controls remain under More settings.
