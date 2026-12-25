import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

KCM.SimpleKCM {
    id: page
    property var savedProfiles: kcm.profiles()
    property var effectFields: kcm.effectFields()
    function advancedValues() {
        const values = {"activeRadius": activeRadius.value, "inactiveRadius": inactiveRadius.value, "squircle": squircle.checked,
            "squircleness": squircleAmount.value / 100, "duration": duration.value,
            "outline": outline.value / 100, "inactiveOutline": inactiveOutline.value / 100,
            "nativeShadows": nativeShadows.checked, "shadow": shadow.value,
            "inactiveShadow": inactiveShadow.value, "skipTiled": tiled.checked,
            "skipMaximized": maximized.checked, "skipFullscreen": fullscreen.checked}
        for (let i = 0; i < extraFields.count; ++i) {
            const item = extraFields.itemAt(i)
            if (item && item.currentValue !== undefined) values[item.field.name] = item.currentValue
        }
        return values
    }
    function loadAdvanced(v) {
        if (!v) return
        if (v.activeRadius !== undefined) activeRadius.value = v.activeRadius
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
        for (let i = 0; i < extraFields.count; ++i) {
            const item = extraFields.itemAt(i)
            if (item && v[item.field.name] !== undefined) item.currentValue = v[item.field.name]
        }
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
            radius: [12, 18, 24][radiusBox.currentIndex]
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
            onActivated: {
                const px = [12, 18, 24][currentIndex]
                activeRadius.value = px
                inactiveRadius.value = px
            }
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
                Controls.Label { text: i18n("Active corner radius (px)") }
                Controls.SpinBox { id: activeRadius; from: 0; to: 100; editable: true }
                Controls.Label { text: i18n("Inactive corner radius (px)") }
                Controls.SpinBox { id: inactiveRadius; from: 0; to: 100; editable: true }
                Controls.Label { text: i18n("Window transition (ms)") }
                Controls.SpinBox { id: duration; from: 0; to: 2000; stepSize: 25; editable: true }
                Controls.Label { text: i18n("Active outline (px)") }
                Controls.SpinBox {
                    id: outline; from: 0; to: 2000; stepSize: 25; editable: true
                    textFromValue: function(v) { return (v / 100).toFixed(2) }
                    valueFromText: function(t) { return Math.round(Number(t) * 100) }
                }
                Controls.Label { text: i18n("Inactive outline (px)") }
                Controls.SpinBox {
                    id: inactiveOutline; from: 0; to: 2000; stepSize: 25; editable: true
                    textFromValue: function(v) { return (v / 100).toFixed(2) }
                    valueFromText: function(t) { return Math.round(Number(t) * 100) }
                }
                Controls.CheckBox { id: nativeShadows; text: i18n("Use native decoration shadows") }
                Controls.Label { text: i18n("Active shadow size"); enabled: !nativeShadows.checked }
                Controls.SpinBox { id: shadow; from: 0; to: 200; editable: true; enabled: !nativeShadows.checked }
                Controls.Label { text: i18n("Inactive shadow size"); enabled: !nativeShadows.checked }
                Controls.SpinBox { id: inactiveShadow; from: 0; to: 200; editable: true; enabled: !nativeShadows.checked }
                Controls.CheckBox { id: tiled; text: i18n("Skip tiled windows") }
                Controls.CheckBox { id: maximized; text: i18n("Skip maximized windows") }
                Controls.CheckBox { id: fullscreen; text: i18n("Skip fullscreen windows") }
                Controls.CheckBox { id: showAdvanced; text: i18n("Show colors and advanced controls") }
                Repeater {
                    id: extraFields
                    model: page.effectFields
                    delegate: ColumnLayout {
                        required property var modelData
                        property var field: modelData
                        property var currentValue
                        visible: showAdvanced.checked
                        Layout.fillWidth: true
                        Controls.CheckBox {
                            visible: parent.field.kind === "bool"
                            text: parent.field.label
                            checked: !!parent.currentValue
                            onToggled: parent.currentValue = checked
                        }
                        Controls.Label {
                            visible: parent.field.kind !== "bool"
                            text: parent.field.label
                        }
                        Controls.SpinBox {
                            visible: parent.field.kind === "int" || parent.field.kind === "decimal"
                            from: 0
                            to: parent.field.kind === "decimal" ? parent.field.maximum * 100 : (parent.field.maximum || 0)
                            value: Math.round((parent.currentValue || 0) * (parent.field.kind === "decimal" ? 100 : 1))
                            editable: true
                            textFromValue: function(v) { return parent.field.kind === "decimal" ? (v / 100).toFixed(2) : String(v) }
                            valueFromText: function(t) { return Math.round(Number(t) * (parent.field.kind === "decimal" ? 100 : 1)) }
                            onValueModified: parent.currentValue = value / (parent.field.kind === "decimal" ? 100 : 1)
                        }
                        Controls.TextField {
                            visible: parent.field.kind === "color"
                            text: parent.currentValue || "#000000"
                            placeholderText: "#RRGGBB"
                            onEditingFinished: {
                                if (/^#[0-9a-fA-F]{6}$/.test(text)) parent.currentValue = text
                                else text = parent.currentValue || "#000000"
                            }
                        }
                        Controls.TextField {
                            visible: parent.field.kind === "text"
                            text: parent.currentValue || ""
                            onEditingFinished: parent.currentValue = text
                        }
                        Controls.ComboBox {
                            visible: parent.field.kind === "role"
                            model: ["Window text", "Button", "Light", "Midlight", "Dark", "Mid",
                                "Text", "Bright text", "Button text", "Base", "Window", "Shadow",
                                "Highlight", "Highlighted text", "Link", "Visited link",
                                "Alternate base", "No role", "Tooltip base", "Tooltip text", "Placeholder text"]
                            currentIndex: parent.currentValue === undefined ? 0 : parent.currentValue
                            onActivated: parent.currentValue = currentIndex
                        }
                    }
                }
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
            Controls.Button {
                text: i18n("Delete")
                enabled: profiles.currentIndex >= 0
                onClicked: kcm.deleteProfile(profiles.currentText)
            }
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
