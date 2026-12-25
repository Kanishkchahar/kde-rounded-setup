# Simple settings concept

![Three proposed settings screens](simple-settings-concept.png)

Original design proposal. The [implemented panel and actual screenshots](simple-settings-implemented.md) are now available. This concept image was generated with the built-in imagegen tool.

## The main change

Organize settings by **what changes on the desktop**, rather than by effects such as shadows, borders or performance. Show one selected screen at a time; the image places all three beside each other for comparison.

| Screen | What the preview shows | Everyday controls |
| --- | --- | --- |
| App windows | A file manager window | Corners: Square / Soft / Round. Shadow: Off / Soft. |
| Notifications | A download-complete alert | Corners: Square / Soft / Round. Background: Solid / Glass. |
| Menus & popups | Volume and calendar | Corners: Square / Soft / Round. Background: Solid / Glass. |

## Interaction

1. Choose the thing you want to change.
2. Click a simple visual choice. The corresponding preview updates immediately.
3. Switch between Before and After to compare saved settings with the proposed change.
4. Read the scope beside Apply, for example “Changes notifications only”.
5. Apply changes to the selected category.

Keep the preview large, controls visible, and the footer fixed. No pixel values, gradient editors, palette roles or animation timing in the everyday interface. Use desktop colors automatically.

When something changes, briefly highlight the relevant edge or background and show a short sentence such as “Notification corners: Soft → Round”. The generated image shows the visual direction; this change sentence belongs in the implementation.

Reset should undo pending edits in the selected category. Restoring recommended defaults is a separate, explicitly labelled action in an optional secondary menu. Apply should be disabled when nothing has changed. Switching tabs retains drafts; each tab marks unsaved changes. Closing with unapplied changes offers to keep editing or discard them.

Detailed customization and app exceptions can remain in an optional “More settings…” entry, outside the main workflow. Saved looks and performance choices should not occupy main navigation. Preserve existing custom settings unless the user explicitly selects a replacement.

## Implementation requirements

- This is a proposed separation of behavior, not just new labels. Notifications and other Plasma popups currently share appearance settings; they must be separated before claiming “notifications only”.
- Verify the styling paths for notification backgrounds, volume OSD, calendar and menus. State explicitly wherever a shared theme asset prevents independent styling.
- Category-specific Apply must write only that category's values and must not silently change global blur or desktop animation speed.
- A window shadow choice must genuinely match its label; do not present custom effect shadow disabling as removal of every decoration shadow if the decoration still draws one.
- Preview must show the selected category, use its real draft values, and compare against its saved baseline. Label compositor approximations honestly.
- Existing customized values should display “Custom” without silently snapping to a preset.
- Retain compact-window scrolling, keyboard navigation, accessible labels, and light/dark theme support.

## Files

- [Concept image](simple-settings-concept.png)
- [Generation prompt](simple-settings-image-prompt.txt)
