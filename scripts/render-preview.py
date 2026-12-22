#!/usr/bin/env python3
"""Render Plasma FrameSvg assets offscreen with KDE's KSvg renderer."""
import os
from pathlib import Path
import sys
import tempfile

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")
from PySide6.QtCore import QTimer, QUrl
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtGui import QGuiApplication

theme = Path(sys.argv[1])
output = Path(sys.argv[2])
output.parent.mkdir(parents=True, exist_ok=True)
app = QGuiApplication([])
engine = QQmlApplicationEngine()
# URL encoding also handles spaces and punctuation in repository paths.
dialog = str(theme / "dialogs/background.svgz")
heading = str(theme / "widgets/plasmoidheading.svgz")
tabs = str(theme / "widgets/tabbar.svgz")
qml = """
import QtQuick
import QtQuick.Window
import org.kde.ksvg as KSvg
Window {
    width: 660; height: 300; visible: true; color: "#18181c"
    Item {
        id: scene
        anchors.fill: parent
        KSvg.FrameSvgItem {
            x: 24; y: 24; width: 290; height: 250
            imagePath: DIALOG
        }
        KSvg.FrameSvgItem {
            x: 24; y: 24; width: 290; height: 52
            imagePath: HEADING; prefix: "header"
        }
        KSvg.FrameSvgItem {
            x: 350; y: 32; width: 280; height: 52
            imagePath: HEADING; prefix: "header"
            enabledBorders: KSvg.FrameSvg.TopBorder | KSvg.FrameSvg.BottomBorder
        }
        KSvg.FrameSvgItem {
            x: 350; y: 110; width: 130; height: 38
            imagePath: TABS; prefix: "north-active-tab"
        }
    }
    Component.onCompleted: timer.start()
    Timer {
        id: timer; interval: 900
        onTriggered: scene.grabToImage(function(result) {
            result.saveToFile(OUTPUT); Qt.quit()
        })
    }
}
"""
import json
for key, value in (("DIALOG", dialog), ("HEADING", heading), ("TABS", tabs), ("OUTPUT", str(output))):
    qml = qml.replace(key, json.dumps(value))
with tempfile.TemporaryDirectory() as temp:
    file = Path(temp) / "Preview.qml"
    file.write_text(qml)
    engine.load(QUrl.fromLocalFile(str(file)))
    if not engine.rootObjects():
        sys.exit("Could not load KSvg preview.")
    QTimer.singleShot(10000, app.quit)
    app.exec()
if not output.exists():
    sys.exit("Preview rendering timed out.")
print("Preview:", output)
