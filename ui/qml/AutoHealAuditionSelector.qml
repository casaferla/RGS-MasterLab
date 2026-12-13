import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Owner-projected selector. A single manual button, not two click targets.
// No timer or optimistic audible-arm change; automatic mode belongs to
// the native paired PCM transport. This shell is not yet Product-connected.
Item {
    id: root
    implicitWidth: 250
    implicitHeight: 65
    property color accent: "#F4A340"
    property var nativeSnapshot: null
    readonly property bool valid: !!nativeSnapshot
        && typeof nativeSnapshot.ownerKey==="string" && nativeSnapshot.ownerKey.length>0
        && typeof nativeSnapshot.sessionKey==="string" && nativeSnapshot.sessionKey.length>0
        && (nativeSnapshot.arm==="with" || nativeSnapshot.arm==="without" || nativeSnapshot.arm==="unknown")
        && typeof nativeSnapshot.automatic==="boolean"
    readonly property bool automatic: valid ? nativeSnapshot.automatic : true
    readonly property string audibleArm: valid ? nativeSnapshot.arm : "unknown"
    readonly property bool manualAllowed: valid && !automatic && audibleArm!=="unknown"
        && nativeSnapshot.canToggle===true && nativeSnapshot.pending!==true
    readonly property bool modeAllowed: valid && nativeSnapshot.canMode===true
        && nativeSnapshot.pending!==true
    signal toggleRequested(string ownerKey,string sessionKey,string requestedArm)
    signal automaticRequested(string ownerKey,string sessionKey,bool automatic)

    function requestToggle() {
        if(!visible || !manualAllowed)return false
        toggleRequested(nativeSnapshot.ownerKey,nativeSnapshot.sessionKey,
            audibleArm==="with" ? "without" : "with")
        return true
    }
    function requestAutomatic() {
        if(!visible || !modeAllowed)return false
        automaticRequested(nativeSnapshot.ownerKey,nativeSnapshot.sessionKey,!automatic)
        return true
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 3
        Button {
            id: armButton
            objectName: "autoHealAuditionArmButton"
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            enabled: root.manualAllowed
            activeFocusOnTab: true
            Accessible.name: "Intervention audition: "+root.audibleArm
            onClicked: root.requestToggle()
            background: Rectangle {
                radius: 16
                color: "#101D2B"
                border.color: armButton.activeFocus ? root.accent : "#516273"
                Rectangle {
                    visible: root.audibleArm!=="unknown"
                    x: root.audibleArm==="with" ? parent.width/2 : 3
                    y: 3
                    width: Math.max(0,parent.width/2-3)
                    height: Math.max(0,parent.height-6)
                    radius: 13
                    color: root.audibleArm==="with" ? "#60401F" : "#344453"
                    border.color: root.audibleArm==="with" ? root.accent : "#8494A3"
                }
            }
            contentItem: Row {
                Label {
                    width: parent.width/2; height: parent.height
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    text: "WITHOUT"
                    font.pixelSize: 11; font.weight: Font.DemiBold
                    color: root.audibleArm==="without" ? "#FFFFFF" : "#8192A2"
                }
                Label {
                    width: parent.width/2; height: parent.height
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    text: "WITH"
                    font.pixelSize: 11; font.weight: Font.DemiBold
                    color: root.audibleArm==="with" ? root.accent : "#8192A2"
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            CheckBox {
                objectName: "autoHealAuditionAutoMode"
                text: "Auto A/B"
                checked: root.automatic
                enabled: root.modeAllowed
                nextCheckState: function() {
                    root.requestAutomatic()
                    return checkState // retain owner-projected state
                }
            }
            Item { Layout.fillWidth: true }
            Label {
                text: root.valid && root.nativeSnapshot.pending===true ? "Pending"
                    : root.audibleArm==="unknown" ? "Awaiting audio" : ""
                color: "#8A97A3"
                font.pixelSize: 10
            }
        }
    }
}
