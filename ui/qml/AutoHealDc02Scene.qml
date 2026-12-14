import QtQuick
import QtQuick.Controls

// The native shell draws the fixed header and reserves the trash slot.
// Keep the two authenticated body reference sizes at logical pixel size.
// Between reference sizes use the largest that fits; smaller views show
// an explicit unavailable state rather than a scaled or clipped plate.
Item {
    id: root
    readonly property bool extendedFits: width>=491 && height>=276
    readonly property bool compactFits: width>=393 && height>=118
    readonly property string variant: extendedFits ? "511x326" : compactFits ? "413x168" : ""
    readonly property bool ready: variant.length>0 && body.status===Image.Ready
    readonly property real referenceWidth: body.width
    readonly property real referenceHeight: body.height
    Image {
        id: body
        objectName: "autoHealDc02Body"
        anchors.centerIn: parent
        width: root.extendedFits ? 491 : root.compactFits ? 393 : 0
        height: root.extendedFits ? 276 : root.compactFits ? 118 : 0
        sourceSize.width: width
        sourceSize.height: height
        fillMode: Image.Pad
        source: root.variant==="511x326" ? "qrc:/rgsml/autoheal/v2/DC-02_511x326_body.svg"
            : root.variant==="413x168" ? "qrc:/rgsml/autoheal/v2/DC-02_413x168_body.svg" : ""
        visible: root.ready
        Accessible.name: "Constant subtraction within the authorized source scope"
    }
    Label {
        anchors.centerIn: parent
        width: Math.max(0,parent.width-8)
        text: root.variant.length ? "Diagram unavailable" : "Insufficient diagram space"
        visible: !root.ready
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: "#8194A8"
        font.pixelSize: 12
    }
}
