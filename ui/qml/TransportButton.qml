import QtQuick
import QtQuick.Controls

// Circular bevelled command face. Keep native Button dispatch.
Button {
    id: control
    property string iconKind: "play"
    property bool primary: false
    property bool compact: false
    property color accentColor: "#00C8FF"
    property bool useWorkspaceAccent: false
    property color accentBright: "#66DCFF"
    property color accentDark: "#20566B"
    property int diameterOverride: 0
    property int glyphOverride: 0
    readonly property int resolvedControlSize: diameterOverride > 0 ? diameterOverride
        : compact ? (primary ? 36 : 28) : (primary ? 56 : 44)
    readonly property int resolvedIconSize: glyphOverride > 0 ? glyphOverride
        : compact ? (primary ? 18 : 14) : (primary ? 24 : 18)
    readonly property int focusHaloExtra: 0
    implicitWidth: resolvedControlSize
    implicitHeight: resolvedControlSize
    activeFocusOnTab: true
    hoverEnabled: true
    padding: 0

    contentItem: Item {
        implicitWidth: control.resolvedIconSize
        implicitHeight: control.resolvedIconSize
        StudioIcon {
            objectName: "transportCommandGlyph"
            width: control.resolvedIconSize
            height: width
            anchors.centerIn: parent
            kind: control.iconKind
            strokeWidth: control.primary ? 1.6 : 1.8
            strokeColor: !control.enabled ? "#65717C" : control.down ? "#B8C7D9" : "#F4F7FA"
            fillColor: strokeColor
        }
    }
    background: Item {
        Rectangle {
            objectName: "transportCommandRim"
            anchors.fill: parent
            radius: Math.min(width, height) / 2
            gradient: Gradient {
                GradientStop { position: 0; color: !control.enabled ? "#17232D" : control.down ? "#0B141B" : "#425663" }
                GradientStop { position: 0.60; color: "#101A22" }
                GradientStop { position: 1; color: "#04080C" }
            }
            border.color: "#0A1117"
        }
        Rectangle {
            objectName: "transportCommandFace"
            anchors.fill: parent
            anchors.margins: control.primary ? 5 : 3
            radius: Math.min(width, height) / 2
            gradient: Gradient {
                GradientStop { position: 0; color: !control.enabled ? "#1A252E" : control.down ? "#15232D" : "#536773" }
                GradientStop { position: 0.26; color: !control.enabled ? "#131D24" : control.down ? "#233440" : "#3C505E" }
                GradientStop { position: 0.70; color: "#1C2D39" }
                GradientStop { position: 1; color: control.down ? "#344955" : "#0B141B" }
            }
            border.width: 1
            border.color: !control.enabled ? "#26343E"
                : control.primary ? (control.hovered ? control.accentBright : control.accentColor)
                : control.hovered ? control.accentColor : "#324A5B"
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: control.primary ? 8 : 5
            radius: Math.min(width,height) / 2
            color: control.useWorkspaceAccent && control.primary && control.enabled
                ? Qt.alpha(control.accentColor, control.down ? 0.04 : 0.10) : "transparent"
            border.width: 1
            border.color: control.enabled && control.primary ? control.accentDark : "#263844"
            opacity: control.enabled ? 0.88 : 0.55
        }
        Rectangle {
            objectName: "transportCommandFocusRing"
            anchors.fill: parent
            anchors.margins: 1
            radius: Math.min(width,height) / 2
            color: "transparent"
            visible: control.enabled && control.activeFocus
            border.width: 2
            border.color: control.accentColor
        }
    }
}
