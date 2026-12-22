import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

KCM.SimpleKCM {
    id: page
    property var savedProfiles: kcm.profiles()
    function advancedValues() {
        return {"inactiveRadius": inactiveRadius.value, "squircle": squircle.checked,
            "squircleness": squircleAmount.value / 100, "duration": duration.value,
            "outline": outline.value / 100, "inactiveOutline": inactiveOutline.value / 100,
            "nativeShadows": nativeShadows.checked, "shadow": shadow.value,
            "inactiveShadow": inactiveShadow.value, "skipTiled": tiled.checked,
            "skipMaximized": maximized.checked, "skipFullscreen": fullscreen.checked}
    }
    function loadAdvanced(v) {
        if (!v) return
        if (v.inactiveRadius !== undefined) inactiveRadius.value = v.inactiveRadius
        if (v.squircle !== undefined) squircle.checked = v.squircle
        if (v.squircleness !== undefined) squircleAmount.value = Math.round(v.squircleness * 100)
        if (v.duration !== undefined) duration.value = v.duration
        if (v.outline !== undefined) outline.value = Math.round(v.outline * 100)
        if (v.inactiveOutline !== undefined) inactiveOutline.value = Math.round(v.inactiveOutline * 100)
        if (v.nativeShadows !== undefined) nativeShadows.checked = v.nativeShadows
        if (v.shadow !== undefined) shadow.value = v.shadow
        if (v.inactiveShadow !== undefined) inactiveShadow.value = v.inactiveShadow
        if (v.skipTiled !== undefined) tiled.checked = v.skipTiled
        if (v.skipMaximized !== undefined) maximized.checked = v.skipMaximized
        if (v.skipFullscreen !== undefined) fullscreen.checked = v.skipFullscreen
    }
    Connections {
        target: kcm
        function onProfilesChanged() { page.savedProfiles = kcm.profiles() }
    }
    ColumnLayout {
        spacing: 14
        width: parent.width
        Controls.Label {
            text: i18n("Rounded appearance")
            font.bold: true
            font.pointSize: 18
        }
        Controls.Label {
            text: i18n("Adjust Plasma popup corners and accent colors.")
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Rectangle {
            id: preview
            Layout.fillWidth: true
            Layout.preferredHeight: 90
            radius: [12, 18, 20][radiusBox.currentIndex]
            color: Kirigami.Theme.backgroundColor
            border.color: Kirigami.Theme.disabledTextColor
            Rectangle {
                x: 12; y: 12; width: 70; height: 18; radius: 8
                color: ["#9985bb", "#c4a7e7", "#64a0eb", "#969696"][accentBox.currentIndex]
            }
            Controls.Label { x: 12; y: 40; text: i18n("Popup preview") }
        }
        Controls.Label { text: i18n("Corner size") }
        Controls.ComboBox {
            id: radiusBox
            model: ["small", "medium", "large"]
            currentIndex: 1
        }
        Controls.Label { text: i18n("Accent") }
        Controls.ComboBox {
            id: accentBox
            model: ["system", "lavender", "blue", "neutral"]
        }
        Controls.CheckBox { id: motion; text: i18n("Subtle motion") }
        Controls.CheckBox { id: effect; text: i18n("Write KWin rounding settings") }
        Controls.CheckBox { id: sync; text: i18n("Automatically sync KDE colors") }
        Controls.GroupBox {
            title: i18n("Window effect")
            Layout.fillWidth: true
            enabled: effect.checked
            ColumnLayout {
                anchors.fill: parent
                Controls.CheckBox { id: squircle; text: i18n("Use squircle corners") }
                Controls.SpinBox { id: squircleAmount; from: 0; to: 100; stepSize: 5; editable: true; enabled: squircle.checked
                    textFromValue: function(v) { return v + "%" } }
                Controls.Label { text: i18n("Inactive corner radius (px)") }
                Controls.SpinBox { id: inactiveRadius; from: 0; to: 100; editable: true }
                Controls.Label { text: i18n("Window transition (ms)") }
                Controls.SpinBox { id: duration; from: 0; to: 2000; stepSize: 25; editable: true }
                Controls.Label { text: i18n("Active outline (hundredths of a pixel)") }
                Controls.SpinBox { id: outline; from: 0; to: 2000; stepSize: 25; editable: true }
                Controls.Label { text: i18n("Inactive outline (hundredths of a pixel)") }
                Controls.SpinBox { id: inactiveOutline; from: 0; to: 2000; stepSize: 25; editable: true }
                Controls.CheckBox { id: nativeShadows; text: i18n("Use native decoration shadows") }
                Controls.Label { text: i18n("Active shadow size"); enabled: !nativeShadows.checked }
                Controls.SpinBox { id: shadow; from: 0; to: 200; editable: true; enabled: !nativeShadows.checked }
                Controls.Label { text: i18n("Inactive shadow size"); enabled: !nativeShadows.checked }
                Controls.SpinBox { id: inactiveShadow; from: 0; to: 200; editable: true; enabled: !nativeShadows.checked }
                Controls.CheckBox { id: tiled; text: i18n("Skip tiled windows") }
                Controls.CheckBox { id: maximized; text: i18n("Skip maximized windows") }
                Controls.CheckBox { id: fullscreen; text: i18n("Skip fullscreen windows") }
            }
        }
        RowLayout {
            Controls.ComboBox {
                id: profiles
                model: Object.keys(page.savedProfiles)
                Layout.fillWidth: true
            }
            Controls.Button {
                text: i18n("Load profile")
                enabled: profiles.currentIndex >= 0
                onClicked: {
                    const v = page.savedProfiles[profiles.currentText]
                    radiusBox.currentIndex = Math.max(0, radiusBox.model.indexOf(v.radius))
                    accentBox.currentIndex = Math.max(0, accentBox.model.indexOf(v.accent))
                    motion.checked = !!v.motion
                    effect.checked = !!v.effect
                    sync.checked = !!v.sync
                    page.loadAdvanced(v.advanced)
                }
            }
            Controls.Button { text: i18n("Save profile"); onClicked: saveDialog.open() }
        }
        RowLayout {
            Controls.Button {
                text: i18n("Apply")
                enabled: !kcm.busy
                onClicked: kcm.apply(radiusBox.currentText, accentBox.currentText, motion.checked, effect.checked, sync.checked, page.advancedValues())
            }
            Controls.Button {
                text: i18n("Restore previous settings")
                enabled: !kcm.busy
                onClicked: confirm.open()
            }
            Controls.Button {
                text: i18n("Check compatibility")
                enabled: !kcm.busy
                onClicked: kcm.check()
            }
        }
        Controls.Label { text: kcm.message; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    }
    Controls.Dialog {
        id: saveDialog
        title: i18n("Save profile")
        standardButtons: Controls.Dialog.Save | Controls.Dialog.Cancel
        Controls.TextField { id: profileName; placeholderText: i18n("Profile name") }
        onAccepted: kcm.saveProfile(profileName.text, {
            "radius": radiusBox.currentText, "accent": accentBox.currentText,
            "motion": motion.checked, "effect": effect.checked, "sync": sync.checked,
            "advanced": page.advancedValues()
        })
    }
    Controls.Dialog {
        id: confirm
        title: i18n("Restore previous settings?")
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        onAccepted: kcm.restore()
    }
    Component.onCompleted: {
        const saved = kcm.savedPreset()
        if (saved.radius) radiusBox.currentIndex = Math.max(0, radiusBox.model.indexOf(saved.radius))
        if (saved.accent) accentBox.currentIndex = Math.max(0, accentBox.model.indexOf(saved.accent))
        sync.checked = kcm.syncActive()
        motion.checked = kcm.subtleMotion()
        effect.checked = kcm.effectEnabled()
        page.loadAdvanced(kcm.effectSettings())
    }
}
