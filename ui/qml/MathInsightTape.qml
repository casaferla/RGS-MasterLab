import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property real breath: 0.45
    // Actual layout readout; projected alternative uses the same fixed
    // navigation allocation, not an invented observation or motor event.
    function viewportMetrics() {
        const navBudget = navigation.Layout.preferredHeight + tapeLayout.spacing
        const without = flick.height + (navigation.visible ? navBudget : 0)
        return JSON.stringify({ width: flick.width, height: flick.height,
            navigation: navigation.visible, withoutNavigationHeight: without,
            withNavigationHeight: without-navBudget, navigationBudget: navBudget })
    }
    property string primaryKey: ""
    property bool contextAvailable: false
    property color accent: "#F4A340"
    property color secondary: "#8A97A3"
    // Optional AH-02 native snapshot map. When absent, the legacy v1.5
    // fallback path remains unchanged for compatibility; when present,
    // values are displayed only through the validated schema projection.
    property var projection: null
    readonly property bool hasProjection: projection !== null && typeof projection === "object"
        && typeof projection.schemaId === "string" && projection.schemaId.length > 0
    readonly property string projectedKey: hasProjection ? projection.schemaId : primaryKey
    readonly property string projectedState: hasProjection
        && typeof projection.state === "string" ? projection.state : ""
    function projectionParametersValid() {
        if (!hasProjection) return true
        const p = projection.parameters
        if (p === undefined || p === null || !Array.isArray(p)) return false
        if (projectedState === "observation_pending" || projectedState === "unavailable")
            return p.length === 0
        if (p.length === 0) return false
        for (let i = 0; i < p.length; ++i) {
            const row = p[i]
            if (!row || typeof row.name !== "string" || row.name.length === 0
                || typeof row.unit !== "string" || row.unit.length === 0 || row.unit === "none"
                || typeof row.value !== "number" || !Number.isFinite(row.value)
                || row.finite === false) return false
        }
        return true
    }
    readonly property bool projectionValid: !hasProjection || (projectionParametersValid()
        && !(projection.repairApplied === true && projectedState !== "applied")
        && !(projectedState === "applied" && projection.repairApplied !== true))
    readonly property bool projectionReady: hasProjection
        && projectedState !== "unavailable" && projectionValid
    readonly property bool projectionPending: projectedState === "observation_pending"
    readonly property string primaryAsset: !hasProjection
        ? (primaryKey === "DH-01" ? "../resources/autoheal/v1.5/DH-01.svg"
            : primaryKey === "DC-01" ? "../resources/autoheal/v1.5/DC-01.svg" : "")
        : !projectionReady ? ""
        : projection.schemaId === "DH-01" ? "../resources/autoheal/v1.5/DH-01.svg"
        : projection.schemaId === "DC-01" ? "../resources/autoheal/v1.5/DC-01.svg" : ""
    readonly property bool diagramExpected: hasProjection
        ? projectionReady && primaryAsset.length > 0 : primaryKey.length > 0
    readonly property bool contextRequested: contextAvailable
        && projectedKey === "DC-01" && !(hasProjection && projectionPending)
    readonly property int pageCount: projectedKey.length === 0 ? 0 : (contextRequested ? 2 : 1)
    property int currentPage: 0
    property bool initialized: false
    readonly property string currentKey: pageCount === 0 ? ""
        : (contextRequested && currentPage === 0 ? "DC-03" : projectedKey)
    function stateLabel(state) {
        switch (state) {
        case "observation_pending": return "PENDING · NO DATA"
        case "observation_ready": return "OBSERVATION ONLY"
        case "detected": return "DETECTED"
        case "proposed": return "PROPOSED"
        case "review_only": return "REVIEW ONLY"
        case "applied": return "APPLIED INTERVENTION"
        case "verification": return "VERIFICATION"
        case "bypassed": return "BYPASS"
        case "historical": return "HISTORICAL"
        case "review_vetoed": return "REVIEW VETOED"
        case "review_restored": return "REVIEW RESTORED · NOT RE-EXECUTED"
        case "rejected": return "REJECTED"
        case "abstained": return "SAFETY HOLD"
        case "unavailable": return "UNAVAILABLE"
        default: return "UNAVAILABLE"
        }
    }
    function formatNumber(value) {
        if (!Number.isFinite(value)) return "—"
        if (Number.isInteger(value)) return String(value)
        const magnitude = Math.abs(value)
        if (magnitude !== 0 && (magnitude >= 1e6 || magnitude < 1e-4))
            return value.toExponential(4)
        return Number(value.toPrecision(6)).toString()
    }
    function projectionParametersText() {
        if (!hasProjection) return ""
        if (!projectionValid) return "Invalid native parameter"
        if (projectedState === "observation_pending") return "No measured value"
        if (!projectionReady) return "Unavailable"
        if (projection.parameters.length === 0) return ""
        const parts = []
        for (let i = 0; i < projection.parameters.length; ++i) {
            const row = projection.parameters[i]
            const prefix = row.channel && row.channel.length ? row.channel + " " : ""
            parts.push(prefix + row.name + "=" + formatNumber(row.value) + " " + row.unit)
        }
        return parts.join(" · ")
    }
    function unavailableText() {
        if (pageCount === 0) return "No current mathematical operation"
        if (hasProjection && !projectionValid) return "Unavailable · invalid native parameter"
        if (hasProjection && projectedState === "unavailable") return "Unavailable"
        if (hasProjection && projectionReady && primaryAsset.length === 0)
            return "Unavailable · schema not admitted"
        return "Diagram unavailable"
    }
    readonly property string projectionBadge: hasProjection
        ? (!projectionValid ? "UNAVAILABLE · INVALID PARAMETER" : stateLabel(projectedState)) : ""
    readonly property string projectionDetail: projectionParametersText()
    function goToPage(index, animate) {
        const next = Math.max(0, Math.min(pageCount - 1, index))
        currentPage = next
        scrollAnimation.stop()
        flick.cancelFlick()
        const target = next * flick.width
        if (animate && Math.abs(flick.contentX-target)>0.5) {
            scrollAnimation.from = flick.contentX
            scrollAnimation.to = target
            scrollAnimation.start()
        } else flick.contentX = target
    }
    function resetTape() {
        if (initialized) goToPage(0, false)
    }
    onPrimaryKeyChanged: resetTape()
    onProjectionChanged: resetTape()
    onContextAvailableChanged: resetTape()
    Component.onCompleted: { initialized = true; resetTape() }
    function verifyLayout() {
        const ok = flick.width > 0 && flick.height > 0
            && currentPage >= 0 && currentPage < Math.max(1,pageCount)
            && Math.abs(primary.width-flick.width)<0.5
            && Math.abs(context.width-flick.width)<0.5
            && navigation.visible === (pageCount > 1)
            && (!hasProjection || (insightMeta.x >= -0.5
                && insightMeta.x + insightMeta.width <= width + 0.5
                && insightMeta.y >= -0.5
                && insightMeta.y + insightMeta.height <= height + 0.5
                && insightMeta.height > 0
                && parametersLabel.x >= insightMeta.x - 0.5
                && parametersLabel.x + parametersLabel.width <= insightMeta.x + insightMeta.width + 0.5))
        return ok
    }

    ColumnLayout {
        id: tapeLayout
        anchors.fill: parent
        spacing: 2
        Flickable {
            id: flick
            objectName: "autoHealMathInsightViewport"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 18
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: Math.max(1,root.pageCount)*width
            contentHeight: height
            interactive: root.pageCount > 1
            onWidthChanged: {
                if (root.initialized) root.goToPage(root.currentPage,false)
            }
            onDragStarted: scrollAnimation.stop()
            onMovementEnded: {
                if (width > 0 && !scrollAnimation.running)
                    root.goToPage(Math.round(contentX/width),true)
            }
            NumberAnimation {
                id: scrollAnimation
                target: flick
                property: "contentX"
                duration: 180
                easing.type: Easing.OutCubic
            }
            WheelHandler {
                target: null
                enabled: root.pageCount > 1
                onWheel: function(event) {
                    const d = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y
                    if (d !== 0) root.goToPage(root.currentPage+(d<0?1:-1),true)
                    event.accepted = true
                }
            }
            // Stable native witness object names. A new interpretation enters
            // from the left; the existing measurement slides to the right.
            Image {
                id: primary
                objectName: "autoHealMathInsightDiagram"
                property real slot: root.contextRequested ? 1 : 0
                Behavior on slot {
                    enabled: root.initialized && root.contextRequested
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                x: slot*flick.width
                y: 0
                width: flick.width
                height: flick.height
                clip: true
                fillMode: Image.PreserveAspectFit
                sourceSize.width: Math.max(1, Math.ceil(width))
                sourceSize.height: Math.max(1, Math.ceil(height))
                source: root.primaryAsset
                visible: root.diagramExpected && status === Image.Ready
                Accessible.name: root.hasProjection
                    ? (root.projectedKey + " " + root.projectionBadge)
                    : (root.primaryKey === "DH-01"
                        ? "Conceptual Hann-weighted diagnostic projection"
                        : "Conceptual arithmetic mean per channel")
            }
            Item {
                id: context
                objectName: "autoHealMathInsightContext"
                property real slot: root.contextRequested ? 0 : -1
                Behavior on slot {
                    enabled: root.initialized && root.contextRequested
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                x: slot*flick.width
                y: 0
                width: flick.width
                height: flick.height
                clip: true
                visible: root.contextRequested
                Image {
                    id: contextImage
                    objectName: "autoHealMathInsightContextDiagram"
                    anchors.fill: parent
                    clip: true
                    fillMode: Image.PreserveAspectFit
                    sourceSize.width: Math.max(1, Math.ceil(width))
                    sourceSize.height: Math.max(1, Math.ceil(height))
                    source: !root.contextRequested ? "" : Math.min(width/780,height/270)>=0.8
                        ? "../resources/autoheal/v1.5/DC-03.svg"
                        : "../resources/autoheal/v1.5/DC-03-compact.svg"
                    visible: status === Image.Ready
                    Accessible.name: "Conceptual causal ambiguity of measured DC mean"
                }
            }
            Label {
                id: unavailableLabel
                objectName: "autoHealMathInsightUnavailable"
                anchors.centerIn: parent
                width: Math.max(0, flick.width-8)
                visible: root.pageCount === 0 || (!primary.visible && !context.visible)
                text: root.unavailableText()
                color: root.hasProjection ? "#A3B4C4" : root.secondary
                font.pixelSize: 10
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                clip: true
                horizontalAlignment: Text.AlignHCenter
            }
        }
        RowLayout {
            id: navigation
            objectName: "autoHealMathInsightNavigation"
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            visible: root.pageCount > 1
            spacing: 6
            StudioButton {
                objectName: "autoHealInsightPrevious"
                text: "‹"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                enabled: root.currentPage > 0
                accentColor: root.accent
                onClicked: root.goToPage(root.currentPage-1,true)
                Accessible.name: "Newer conceptual diagram"
            }
            Item { Layout.fillWidth: true }
            Repeater {
                model: root.pageCount
                delegate: StudioButton {
                    required property int index
                    text: index === root.currentPage ? "●" : "○"
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 24
                    minimumControlWidth: 0
                    contentPadding: 2
                    selected: index === root.currentPage
                    selectedFamilyAccent: true
                    accentColor: root.accent
                    onClicked: root.goToPage(index,true)
                    Accessible.name: "Conceptual diagram " + (index+1)
                }
            }
            Label {
                text: root.currentKey + " · " + (root.currentPage+1) + "/" + root.pageCount
                color: root.secondary
                font.pixelSize: 9
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            StudioButton {
                objectName: "autoHealInsightNext"
                text: "›"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                enabled: root.currentPage+1 < root.pageCount
                accentColor: root.accent
                onClicked: root.goToPage(root.currentPage+1,true)
                Accessible.name: "Older conceptual diagram"
            }
        }
    }
    // Compact metadata strip only for native validated projections. It
    // reports explicit state/actual parameters; pending has no fabricated
    // value, and no repair is implied for observation-only evidence.
    Rectangle {
        id: insightMeta
        objectName: "autoHealMathInsightMeta"
        visible: root.hasProjection && root.pageCount > 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: navigation.visible ? navigation.height + tapeLayout.spacing : 0
        height: visible ? 16 : 0
        color: "#D90B1622"
        border.color: "#2A3947"
        border.width: 1
        radius: 2
        clip: true
        z: 4
        Label {
            id: stateBadge
            objectName: "autoHealMathInsightStateBadge"
            anchors.left: parent.left
            anchors.leftMargin: 3
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, parent.width * 0.42))
            height: 14
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            clip: true
            text: root.projectionBadge
            color: root.projectedState === "applied" ? "#66E5AD"
                : root.projectedState === "observation_pending" ? "#FFB54D"
                : root.projectedState === "unavailable" ? "#FF657C" : "#67CFFF"
            font.pixelSize: 9
            font.weight: Font.DemiBold
            Accessible.name: text
        }
        Label {
            id: parametersLabel
            objectName: "autoHealMathInsightParameters"
            anchors.left: stateBadge.right
            anchors.leftMargin: 4
            anchors.right: parent.right
            anchors.rightMargin: 3
            anchors.verticalCenter: parent.verticalCenter
            height: 14
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            clip: true
            text: root.projectionDetail
            color: "#E5EDF5"
            font.pixelSize: 9
            Accessible.name: text
        }
    }
}
