// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick

// A sibling keeps input, drag handlers and the original bindings on KWin's
// thumbnail intact. Destroying the source releases hideSource automatically.
Item {
    id: overlay
    property Item thumbnail: null
    property real corner: 0
    property size frameSize: Qt.size(0, 0)
    property Item highlight
    property Item nativeFrame
    readonly property bool useNative: !!nativeFrame && nativeFrame.width > 0 && nearNative && scale === 1
    property vector4d frameUV: Qt.vector4d(0, 0, 1, 1)
    property size sourceSize: Qt.size(0, 0)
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
    // Snap near-native samples to texel centers. Filter reduced cards normally.
    readonly property bool nearNative: Math.abs(width - frameSize.width) <= frameSize.width * 0.02
                                      && Math.abs(height - frameSize.height) <= frameSize.height * 0.02
    // Only hide the stock node. No consumer samples this source, so Qt
    // never needs to render the item subtree into a layer texture.
    ShaderEffectSource {
        sourceItem: overlay.thumbnail
        live: false
        hideSource: true
        visible: false
    }
    // Only fractional, near-native cards can need a pixel-grid correction.
    ShaderEffectSource {
        id: exactPixels
        sourceItem: overlay.useNative ? overlay.nativeFrame : null
        textureSize: overlay.useNative ? Qt.size(Math.round(overlay.nativeFrame.width * overlay.dpr),
                                                 Math.round(overlay.nativeFrame.height * overlay.dpr)) : Qt.size(0, 0)
        smooth: false
        hideSource: true
        visible: false
    }
    ShaderEffect {
        anchors.fill: parent
        property var source: overlay.useNative ? exactPixels : overlay.thumbnail
        property real radius: overlay.radius
        property real nearest: overlay.nearNative && overlay.scale === 1 ? 1 : 0
        property real dpr: overlay.dpr
        property size extent: Qt.size(width, height)
        property vector4d frameUV: overlay.useNative ? Qt.vector4d(0, 0, 1, 1) : overlay.frameUV
        property size pixels: overlay.useNative ? exactPixels.textureSize : Qt.size(Math.round(overlay.sourceSize.width * dpr),
                                      Math.round(overlay.sourceSize.height * dpr))
        fragmentShader: "qrc:/rounded/PreviewMask.frag.qsb"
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
