import QtQuick
// Fixed graph replacement: shares the EQ/Spectrum footprint.
Rectangle {
    id: root
    objectName: "dynamicEqActivityCompanion"
    property var activityViewModel: null
    property var bandViewModel: null
    radius: 6
    color: "#0E1F2E"
    border.color: "#345771"
    border.width: 1
    DynamicEqActivityHistoryGraph {
        anchors.fill: parent
        anchors.margins: 5
        activityViewModel: root.activityViewModel
        bandViewModel: root.bandViewModel
    }
}
