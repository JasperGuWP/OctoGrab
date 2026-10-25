import QtQuick
import QtQuick.Controls
import OctoGrab.UI

ApplicationWindow {
    id: root

    width: 1280
    height: 800
    visible: true
    title: qsTr("OctoGrab")
    color: Theme.canvasDefault

    Label {
        anchors.centerIn: parent
        text: qsTr("OctoGrab")
        color: Theme.fgDefault
        font.family: Theme.fontFamilyUi
        font.pixelSize: Theme.fontSizeDisplay
        font.weight: Theme.fontWeightRegular
        font.contextFontMerging: true
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.lineHeightDisplay
    }
}
