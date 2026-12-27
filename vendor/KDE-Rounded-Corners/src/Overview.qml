// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick
import QtQuick.Effects

// A sibling keeps input, drag handlers and the original bindings on KWin's
// thumbnail intact. Destroying the source releases hideSource automatically.
Item {
    id: overlay
    required property Item thumbnail
    required property real corner
    required property size frameSize
    property Item highlight
    property Item nativeFrame
    readonly property bool useNative: !!nativeFrame && nativeFrame.width > 0 && nearNative && scale === 1
    x: thumbnail?.x ?? 0
    y: thumbnail?.y ?? 0
    width: thumbnail?.width ?? 0
    height: thumbnail?.height ?? 0
    visible: thumbnail?.visible ?? false
    opacity: thumbnail?.opacity ?? 0
    scale: thumbnail?.scale ?? 1
    z: thumbnail?.z ?? 0
    // Client-drawn borders shrink with the thumbnail. Keep the mask and
    // selection ring on that same curve as the window heap animates.
    readonly property real frameScale: frameSize.width > 0 && frameSize.height > 0
                                       ? Math.min(1, width / frameSize.width, height / frameSize.height)
                                       : 1
    readonly property real radius: Math.min(corner * frameScale, width / 2, height / 2)
    readonly property real dpr: Screen.devicePixelRatio
    // Present Windows can shrink even a lone card by about 1.5 percent.
    // Capture that case at native resolution. Keep reduced thumbnails small.
    readonly property bool nearNative: Math.abs(width - frameSize.width) <= frameSize.width * 0.02
                                      && Math.abs(height - frameSize.height) <= frameSize.height * 0.02
    readonly property size capture: nearNative ? frameSize : Qt.size(width, height)

    ShaderEffectSource {
        id: pixels
        anchors.fill: parent
        sourceItem: overlay.thumbnail
        // Keep hideSource bound even when a sharper frame is available.
        live: !overlay.useNative
        textureSize: Qt.size(Math.round(overlay.capture.width * overlay.dpr),
                             Math.round(overlay.capture.height * overlay.dpr))
        // KWin already scales the window into the thumbnail. At 1:1 the
        // mask pass must not blend adjacent texels a second time when the
        // heap places a delegate on a fractional pixel.
        smooth: overlay.scale !== 1
        hideSource: true
        visible: false
    }
    ShaderEffectSource {
        id: exactPixels
        anchors.fill: parent
        sourceItem: overlay.useNative ? overlay.nativeFrame : null
        textureSize: overlay.useNative ? Qt.size(Math.round(overlay.nativeFrame.width * overlay.dpr),
                                                 Math.round(overlay.nativeFrame.height * overlay.dpr)) : Qt.size(0, 0)
        smooth: false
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
        source: overlay.useNative ? exactPixels : pixels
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
