import QtQuick
import QtQuick.Controls

// Shared removal affordance, not a command owner. The caller supplies
// capability, visibility, accessible scope and the acknowledged action.
Button {
    id: control
    property string removalHint: ""
    implicitWidth: 24
    implicitHeight: 24
    width: 24
    height: 24
    activeFocusOnTab: true
    hoverEnabled: true
    padding: 0
    background: Rectangle {
        radius: 3
        color: control.hovered || control.activeFocus ? "#26394A" : "transparent"
    }
    contentItem: Item {
        StudioIcon {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: 1.5
            anchors.verticalCenterOffset: 1.5
            width: 15
            height: 15
            kind: "remove-dsp"
            strokeColor: !control.enabled ? "#607181" : control.hovered ? "#F27683" : "#A6B2BF"
        }
    }
    ToolTip.text: removalHint
    ToolTip.visible: removalHint.length > 0 && hovered && dwell.ready
    ToolTip.delay: 0
    StudioTooltipDwell {
        id: dwell
        anchors.fill: parent
        canShow: control.removalHint.length > 0
    }
}
