import QtQuick

// Native raster derivative of the PO's archived 1536x864 badge, not a
// reconstructed font. Original typography and luminous gold separator
// remain in the image. Keep the existing independent 40px app emblem.
Item {
    id: root
    implicitWidth: 164
    implicitHeight: 40
    Accessible.role: Accessible.StaticText
    Accessible.name: "RGS MasterLab — Reference Guided Sound"

    Image {
        id: wordmark
        objectName: "headerBrandWordmarkImage"
        anchors.fill: parent
        source: "qrc:/qt/qml/Rgsml/Ui/resources/RGS_MasterLab_Wordmark_3x.png"
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        asynchronous: false
    }

    function visualDiagnostics() {
        return { width: width, height: height,
            raster: [wordmark.sourceSize.width, wordmark.sourceSize.height],
            painted: [wordmark.paintedWidth, wordmark.paintedHeight],
            ready: wordmark.status === Image.Ready,
            source: String(wordmark.source) }
    }
    function verifyBrandGeometry() {
        return wordmark.status === Image.Ready
            && wordmark.sourceSize.width === 492 && wordmark.sourceSize.height === 120
            && Math.abs(width - 164) <= 0.5 && Math.abs(height - 40) <= 0.5
            && Math.abs(wordmark.paintedWidth - width) <= 0.5
            && Math.abs(wordmark.paintedHeight - height) <= 0.5
    }
}
