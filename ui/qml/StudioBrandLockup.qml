import QtQuick

// Resolution-independent canonical compact brand typography.
// Official emblem rasters/ICO and archived extended artwork are separate assets.
Item {
    id: root
    property color titleColor: "#E6EEF0"
    readonly property color subtitleColor: "#A8D7F4"
    readonly property color goldCore: "#F0B73B"
    readonly property color goldBright: "#FFE1A0"
    implicitWidth: brandSubtitle.implicitWidth
    implicitHeight: brandTitle.implicitHeight + brandSubtitle.implicitHeight + 4

    // Match the subtitle's natural horizontal extent, without shrinking it
    // or right-aligning the two labels with different left edges.
    // Recompute from native Qt font metrics for each DPI/font.
    TextMetrics {
        id: naturalTitle
        text: brandTitle.text
        font.family: brandTitle.font.family
        font.pixelSize: brandTitle.font.pixelSize
        font.weight: brandTitle.font.weight
    }
    readonly property real titleFitScale: naturalTitle.advanceWidth > 0
        ? brandSubtitle.implicitWidth / naturalTitle.advanceWidth : 1
    Column {
        anchors.fill: parent
        spacing: 1
        Text {
            id: brandTitle
            objectName: "headerBrandTitle"
            text: "RGS MasterLab"
            color: root.titleColor
            font.family: "Segoe UI"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            // Typographic optical tracking first. Residual subpixel correction
            // is based on actual rendered advance, not a hardcoded ratio.
            font.letterSpacing: Math.max(0,
                (brandSubtitle.implicitWidth - naturalTitle.advanceWidth) / text.length)
            transform: Scale {
                origin.x: 0
                xScale: brandTitle.implicitWidth > 0
                    ? brandSubtitle.implicitWidth / brandTitle.implicitWidth : 1
            }
        }
        Item {
            id: goldDivider
            objectName: "headerBrandGoldDivider"
            width: root.width
            height: 2
            // Same five-stop symmetric underlight vocabulary as AutoMatch,
            // static, gold and non-functional. The halo is behind the core.
            Rectangle {
                id: halo
                anchors.centerIn: parent
                width: parent.width
                height: 6
                radius: 3
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(root.goldCore, 0) }
                    GradientStop { position: 0.20; color: Qt.alpha(root.goldCore, 0.16) }
                    GradientStop { position: 0.50; color: Qt.alpha(root.goldCore, 0.32) }
                    GradientStop { position: 0.80; color: Qt.alpha(root.goldCore, 0.16) }
                    GradientStop { position: 1; color: Qt.alpha(root.goldCore, 0) }
                }
            }
            Rectangle {
                id: core
                anchors.fill: parent
                radius: 1
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: Qt.alpha(root.goldCore, 0) }
                    GradientStop { position: 0.22; color: Qt.alpha(root.goldCore, 0.60) }
                    GradientStop { position: 0.50; color: root.goldBright }
                    GradientStop { position: 0.78; color: Qt.alpha(root.goldCore, 0.60) }
                    GradientStop { position: 1; color: Qt.alpha(root.goldCore, 0) }
                }
            }
        }
        Text {
            id: brandSubtitle
            objectName: "headerBrandSubtitle"
            text: "Reference Guided Sound"
            color: root.subtitleColor
            font.family: "Segoe UI"
            font.pixelSize: 12
        }
    }

    function visualDiagnostics() {
        const titleEnd = brandTitle.mapToItem(root, brandTitle.implicitWidth, 0).x
        const subtitleEnd = brandSubtitle.mapToItem(root, brandSubtitle.implicitWidth, 0).x
        return { width: width, height: height, titleEnd: titleEnd,
            subtitleEnd: subtitleEnd, titleTracking: brandTitle.font.letterSpacing,
            dividerWidth: goldDivider.width, haloHeight: halo.height,
            titleText: brandTitle.text, subtitleText: brandSubtitle.text }
    }
    function verifyBrandGeometry() {
        const g = visualDiagnostics()
        return width > 0 && Math.abs(g.titleEnd - g.subtitleEnd) <= 0.5
            && Math.abs(g.subtitleEnd - width) <= 0.5
            && Math.abs(g.dividerWidth - width) <= 0.5
            && height <= 48 && core.height === 2 && halo.height > core.height
            && core.gradient.stops.length === 5 && halo.gradient.stops.length === 5
            && core.gradient.stops[0].color.a === 0 && core.gradient.stops[4].color.a === 0
            && halo.gradient.stops[0].color.a === 0 && halo.gradient.stops[4].color.a === 0
    }
}
