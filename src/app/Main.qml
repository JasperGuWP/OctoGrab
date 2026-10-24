import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root

    width: 1280
    height: 800
    visible: true
    title: qsTr("OctoGrab")

    Label {
        anchors.centerIn: parent
        text: qsTr("OctoGrab")
        font.pixelSize: 24
    }
}
