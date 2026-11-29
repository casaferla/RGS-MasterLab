import QtQuick
// Fixed inspector replacement: shares the filter/Dynamics footprint.
Rectangle {
    id: root
    objectName: "dynamicEqActivityCompanion"
    property var activityViewModel: null
    radius: 6
    color: "#0E1F2E"
    border.color: "#345771"
    border.width: 1
    DynamicEqActivityHistoryGraph {
        anchors.fill: parent
        anchors.margins: 5
        activityViewModel: root.activityViewModel
    }
}
