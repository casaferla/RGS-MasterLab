import QtQuick
import QtQuick.Controls

// Dedicated two-instance workspace selector. Selection is owned by Main,
// never toggled locally. Static relief means engaged, not audio processing.
Button {
    id: control
    property bool selected: false
    property string subtitle: ""
    property string iconKind: ""
    property color accentColor: "#00C8FF"
    property color accentBright: "#65E4FF"
    property color accentDark: "#106079"
    implicitWidth: 186
    implicitHeight: 42
    padding: 0
    topInset: 0
    bottomInset: 0
    leftInset: 0
    rightInset: 0
    activeFocusOnTab: true
    hoverEnabled: true
    Accessible.description: selected ? "Active workspace" : "Available workspace"
    function verifyFace() {
        return !titleLabel.truncated && !subtitleLabel.truncated
            && titleLabel.implicitWidth <= titleLabel.width + 0.5
            && subtitleLabel.implicitWidth <= subtitleLabel.width + 0.5
            && workspaceGlyph.visible && workspaceGlyph.kind === iconKind
            && workspaceGlyph.width === 30 && workspaceGlyph.height === 30
            && engagedRail.visible === selected && face.width === width
            && face.height === height && subtitleLabel.visible
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            radius: 8
            color: "transparent"
            border.width: control.activeFocus ? 2 : 1
            border.color: Qt.alpha(control.accentColor,
                control.activeFocus ? 1 : control.selected ? 0.32 : 0)
        }
        Rectangle {
            id: face
            anchors.fill: parent
            radius: 6
            border.width: control.selected ? 2 : 1
            border.color: control.selected ? control.accentColor
                : control.hovered ? Qt.alpha(control.accentColor, 0.65) : "#314552"
            gradient: Gradient {
                GradientStop { position: 0; color: control.selected
                    ? Qt.tint("#12212B", Qt.alpha(control.accentDark, control.down ? 0.28 : 0.72))
                    : control.hovered ? "#1B2C38" : "#182731" }
                GradientStop { position: 1; color: control.selected
                    ? Qt.tint("#081218", Qt.alpha(control.accentDark, 0.36)) : "#0A151C" }
            }
        }
        Rectangle {
            id: engagedRail
            visible: control.selected
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 4
            height: 2
            radius: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(control.accentColor, 0) }
                GradientStop { position: 0.5; color: control.accentBright }
                GradientStop { position: 1; color: Qt.alpha(control.accentColor, 0) }
            }
        }
    }
    contentItem: Item {
        StudioIcon {
            id: workspaceGlyph
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            objectName: control.objectName + "Glyph"
            width: 30; height: 30
            kind: control.iconKind
            strokeColor: control.selected ? control.accentBright : Qt.alpha(control.accentColor, 0.66)
            strokeWidth: 1.5
            glowEnabled: control.selected
        }
        Column {
            anchors.left: workspaceGlyph.right
            anchors.leftMargin: 8
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1
            Text {
                id: titleLabel
                width: parent.width
                text: control.text
                font.family: "Segoe UI"
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: control.selected ? "#F4F9FC" : "#B2C1CD"
                elide: Text.ElideRight
            }
            Text {
                id: subtitleLabel
                width: parent.width
                text: control.subtitle
                font.family: "Segoe UI"
                font.pixelSize: 10
                color: control.selected ? control.accentBright : "#8496A5"
                elide: Text.ElideRight
            }
        }
    }
}
