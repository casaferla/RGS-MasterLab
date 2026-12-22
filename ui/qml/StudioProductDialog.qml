import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Shared Product chrome; caller owns modal state, actions and native authority.
Dialog {
    id: control
    property color accentColor: "#00C8FF"
    padding: 14
    background: Rectangle {
        objectName: "studioProductDialogBackground"
        radius: 7
        color: "#0F1820"
        border.width: 1
        border.color: Qt.alpha(control.accentColor, 0.72)
    }
    header: Rectangle {
        objectName: "studioProductDialogHeader"
        implicitHeight: 36
        color: "#13222F"
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            spacing: 8
            Rectangle {
                objectName: "studioProductDialogAccent"
                Layout.preferredWidth: 3
                Layout.preferredHeight: 18
                radius: 1
                color: control.accentColor
            }
            Label {
                Layout.fillWidth: true
                text: control.title.toUpperCase()
                color: control.accentColor
                font.family: "Segoe UI"
                font.pixelSize: 11
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
        }
    }
}
