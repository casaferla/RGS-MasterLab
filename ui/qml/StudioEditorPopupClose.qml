import QtQuick
import QtQuick.Controls

Button {
    text: "×"
    implicitWidth: 25
    implicitHeight: 22
    padding: 0
    contentItem: Text {
        text: "×"
        font.family: "Segoe UI"
        font.pixelSize: 14
        color: "#DDE6F3"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        color: "#142B3C"
        radius: 4
        border.color: "#33526B"
    }
}
