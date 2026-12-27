// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Effects

// A sibling keeps input, drag handlers and the original bindings on KWin's
// thumbnail intact. Destroying the source releases hideSource automatically.
Item {
    id: overlay
    required property Item thumbnail
    required property real corner
    property Item highlight
    x: thumbnail?.x ?? 0
    y: thumbnail?.y ?? 0
    width: thumbnail?.width ?? 0
    height: thumbnail?.height ?? 0
    visible: thumbnail?.visible ?? false
    opacity: thumbnail?.opacity ?? 0
    scale: thumbnail?.scale ?? 1
    z: thumbnail?.z ?? 0
    readonly property real radius: Math.min(corner, width / 2, height / 2)

    ShaderEffectSource {
        id: pixels
        anchors.fill: parent
        sourceItem: overlay.thumbnail
        hideSource: true
        visible: false
    }
    Rectangle {
        id: mask
        anchors.fill: parent
        radius: overlay.radius
        layer.enabled: true
        visible: false
        antialiasing: true
    }
    MultiEffect {
        anchors.fill: parent
        source: pixels
        maskEnabled: true
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1
        maskSource: mask
    }
    // The native selection ring extends beyond the captured frame.
    Rectangle {
        visible: overlay.highlight?.visible ?? false
        anchors.fill: parent
        anchors.margins: -border.width
        color: "transparent"
        radius: overlay.radius + border.width
        border.width: overlay.highlight?.border.width ?? 0
        border.color: overlay.highlight?.border.color ?? "transparent"
    }
}
