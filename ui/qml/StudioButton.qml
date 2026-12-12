import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: "secondary"
    property bool selected: false
    // Opt-in M17 semantic family styling. Non-limiter buttons retain the
    // historic primary/cyan and gold identities without any visual changes.
    property bool selectedFamilyAccent: false
    // Opt-in for planned M17 actions: display a faint family stroke even
    // while truly disabled; unrelated StudioButtons keep historical styling.
    property bool showDisabledAccent: false
    property string iconKind: ""
    // Optional semantic icon hue (e.g. amber Reference) without changing label text.
    property color iconStrokeColor: label.color
    property color accentColor: tone === "gold" ? "#F2B632" : "#00C8FF"
    property int minimumControlWidth: 80
    property int contentPadding: 16
    // Selector groups may keep text metrics completely stable across state changes.
    // Selected state remains visible through border/fill/accent styling.
    property bool emphasizeSelectedText: true
    // Opt-in signal identity text; disabled still uses neutral styling.
    property bool useSignalLabelColor: false
    property color signalLabelColor: accentColor

    implicitWidth: Math.max(minimumControlWidth, contentRow.implicitWidth + contentPadding * 2)
    implicitHeight: 32
    activeFocusOnTab: true
    hoverEnabled: true
    padding: 0

    contentItem: Item {
        id: wrapperItem
        Row {
            id: contentRow
            objectName: "contentRow"
            anchors.centerIn: parent
            spacing: control.iconKind.length > 0 && label.visible ? 8 : 0
            StudioIcon {
                visible: control.iconKind.length > 0
                width: visible ? 16 : 0
                height: 16
                anchors.verticalCenter: parent.verticalCenter
                kind: control.iconKind
                strokeColor: control.iconStrokeColor
                fillColor: control.iconStrokeColor
            }
            Text {
                id: label
                visible: control.text.length > 0
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font.family: "Segoe UI"
                font.pixelSize: 12
                font.weight: control.emphasizeSelectedText
                    && (control.selected || control.tone === "primary")
                    ? Font.DemiBold : Font.Normal
                color: !control.enabled ? (control.showDisabledAccent ? "#99A5B2" : "#6E7E8D")
                     : control.useSignalLabelColor ? control.signalLabelColor
                     : control.selectedFamilyAccent && control.selected ? "#F4F9FC"
                     : control.tone === "primary" ? "#F4F9FC"
                     : control.tone === "gold" && control.selected ? "#FFF4C8"
                     : control.down ? "#B8C7D9"
                     : control.hovered ? "#FFFFFF" : "#DDE6F3"
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            anchors.margins: -2
            radius: 8
            color: "transparent"
            border.width: control.activeFocus ? 2 : 0
            border.color: control.accentColor
        }
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: !control.enabled ? (control.showDisabledAccent
                     ? Qt.alpha(control.accentColor, 0.08) : "#0B141C")
                 : control.selectedFamilyAccent && control.selected
                     ? Qt.alpha(control.accentColor, 0.20)
                 : control.tone === "primary" ? (control.down ? "#073344" : control.hovered ? "#0B4154" : "#0A3443")
                 : control.tone === "gold" && control.selected ? "#3B2D08"
                 : control.selected ? "#0A3443"
                 : control.down ? "#0B151E"
                 : control.hovered ? "#132433" : "#0E1A24"
            border.width: 1
            border.color: !control.enabled
                         ? (control.showDisabledAccent
                             ? Qt.alpha(control.accentColor, 0.58) : "#22303A")
                        : control.selectedFamilyAccent && control.selected
                            ? control.accentColor
                        : control.tone === "gold" && control.selected ? "#F2B632"
                        : control.selected ? control.accentColor
                        : control.hovered ? "#3A566B" : "#2A3F4F"
            opacity: control.enabled ? 1.0 : (control.showDisabledAccent ? 0.78 : 0.4)
        }
        Rectangle {
            visible: control.selected
            anchors.fill: parent
            anchors.margins: 3
            radius: 4
            color: "transparent"
            border.width: 1
            border.color: control.accentColor
            opacity: 0.32
        }
    }
}
