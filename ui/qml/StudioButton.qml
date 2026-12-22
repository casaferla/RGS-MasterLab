import QtQuick
import QtQuick.Controls

Button {
    id: control

    property string tone: "secondary"
    property bool selected: false
    // Opt-in illuminated, compact file-command face; not a selection/status light.
    property bool illuminatedImport: false
    // Action emphasis is distinct from the illuminated file-import face.
    // It remains inside the allocated button geometry, including in clipped
    // review popovers and at the minimum Product window size.
    property bool illuminatedAction: false
    property color importBright: Qt.lighter(accentColor, 1.35)
    property color importDark: Qt.darker(accentColor, 3.8)
    function verifyImportFace() {
        return illuminatedImport && importFace.visible && importFace.width <= width
            && importFace.height <= height && importGlow.visible === enabled
            && Qt.colorEqual(importFace.border.color, enabled ? (hovered && !down ? importBright : accentColor) : "#294037")
            && contentRow.implicitWidth <= width - 8 && !label.truncated
    }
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
                glowEnabled: control.illuminatedImport && control.enabled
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
                     : control.illuminatedImport ? control.importBright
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
        // Keep the entire halo inside the fixed 32px allocation.
        Rectangle {
            id: importGlow
            objectName: "importCommandGlow"
            visible: control.illuminatedImport && control.enabled
            anchors.fill: parent
            anchors.margins: 1
            radius: 7
            color: "transparent"
            border.width: 3
            border.color: Qt.alpha(control.accentColor, control.down ? 0.13 : control.hovered ? 0.38 : 0.23)
        }
        Rectangle {
            id: importFace
            objectName: "importCommandFace"
            visible: control.illuminatedImport
            anchors.fill: parent
            anchors.margins: 3
            radius: 6
            border.width: 1
            border.color: !control.enabled ? "#294037" : control.hovered && !control.down ? control.importBright : control.accentColor
            gradient: Gradient {
                GradientStop { position: 0; color: !control.enabled ? "#101B20" : Qt.tint(control.down ? "#0B141B" : "#182731", Qt.alpha(control.importDark, control.hovered ? 0.72 : 0.56)) }
                GradientStop { position: 1; color: !control.enabled ? "#0B1419" : control.down ? "#15232C" : Qt.tint("#081218", Qt.alpha(control.importDark, 0.30)) }
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: 2
                radius: 4
                color: "transparent"
                border.width: 1
                border.color: Qt.alpha(control.accentColor, control.enabled ? 0.24 : 0.06)
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: control.illuminatedImport || control.illuminatedAction ? 0 : -2
            radius: 8
            color: "transparent"
            border.width: control.activeFocus ? 2 : 0
            border.color: control.accentColor
        }
        Rectangle {
            visible: !control.illuminatedImport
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
            visible: !control.illuminatedImport && !control.illuminatedAction && control.selected
            anchors.fill: parent
            anchors.margins: 3
            radius: 4
            color: "transparent"
            border.width: 1
            border.color: control.accentColor
            opacity: 0.32
        }
        Rectangle {
            id: actionGlow
            objectName: "studioActionGlow"
            visible: control.illuminatedAction && control.enabled
            anchors.fill: parent
            anchors.margins: 1
            radius: 7
            color: "transparent"
            border.width: control.down ? 2 : 3
            border.color: Qt.alpha(control.accentColor,
                control.down ? 0.18 : control.hovered ? 0.48 : 0.28)
        }
    }
}
