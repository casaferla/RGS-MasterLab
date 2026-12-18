import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic as Basic
import QtQuick.Layouts

Rectangle {
    id: root
    property var viewModel: null
    property var spectrumViewModel: null
    property bool showLocalValidation: true

    implicitWidth: 992
    implicitHeight: 612

    color: "transparent"

    // One visual scale at every supported window size.
    // Responsive behavior may redistribute free space, but never miniaturizes controls.

    readonly property var bandColors: [
        "#2ED3FF", // 1 Cyan
        "#2FD98F", // 2 Emerald
        "#FFD84A", // 3 Warm Yellow
        "#FF6B6B", // 4 Coral Red
        "#4F7CFF", // 5 Cobalt Blue
        "#F5F8FC"  // 6 Neutral White
    ]
    readonly property bool multiBand: !!root.viewModel
        && typeof root.viewModel.maximumBandCount === "number" && root.viewModel.maximumBandCount > 6
    // MBEQ has no per-band hue; the shared accent follows the selection.
    readonly property color selectedBandHue: root.multiBand ? "#2ED3FF" : bandColors[
        root.viewModel ? Math.max(0, root.viewModel.selectedIndex) % bandColors.length : 0]
    readonly property bool whiteSelectedBand:
        !root.multiBand && !!root.viewModel && root.viewModel.selectedIndex % bandColors.length === 5

    function getFilterAbbrev(token) {
        if (token === "BELL") return "BELL"
        if (token === "NOTCH") return "NOTCH"
        if (token === "LOW_SHELF") return "LS"
        if (token === "HIGH_SHELF") return "HS"
        if (token === "HIGH_PASS") return "HP"
        if (token === "LOW_PASS") return "LP"
        return token
    }

    ColumnLayout {
        anchors.fill: parent
        // Never steal from the graph's 102px canonical minimum.
        // Validation errors transiently overlay its bottom 16px rather
        // than reserving a permanently empty footer.
        spacing: 2

        // Unified toolbar: fixed control scale at every supported width.
        RowLayout {
            objectName: "eqTopToolbarRegion"
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            spacing: 6

            StudioToggle {
                objectName: "bandEnabledToggle"
                ToolTip.text: "Enable or disable the selected EQ band without deleting its settings."
                ToolTip.visible: bandEnabledToggleDwell.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: bandEnabledToggleDwell
                    anchors.fill: parent
                }
                text: "Band " + (root.viewModel ? root.viewModel.selectedIndex + 1 : 1) + " Enabled"
                checked: root.viewModel ? root.viewModel.enabled : true
                onClicked: if (root.viewModel) root.viewModel.setEnabled(checked)
                Accessible.name: "Enable or disable band"
            }

            Item { Layout.fillWidth: true }

            StudioButton {
                objectName: "eqOverallToggleButton"
                text: "Overall"
                selected: root.viewModel ? root.viewModel.showCombinedResponse : false
                tone: root.viewModel && root.viewModel.showCombinedResponse ? "primary" : "secondary"
                accentColor: "#A989F2"
                minimumControlWidth: 72
                // FIX-UI-001: reserve identical geometry for OFF/ON text metrics.
                Layout.minimumWidth: 92
                Layout.preferredWidth: 92
                Layout.maximumWidth: 92
                enabled: root.viewModel !== null && root.viewModel !== undefined
                onClicked: {
                    if (root.viewModel) {
                        root.viewModel.showCombinedResponse = !root.viewModel.showCombinedResponse
                    }
                }
                Accessible.name: "Toggle Overall combined response curve"
                ToolTip.text: "Show or hide the combined total response curve of all active EQ bands"
                ToolTip.visible: (hovered) && stationaryTooltipDwell2.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: stationaryTooltipDwell2
                    anchors.fill: parent
                }
            }

            StudioButton {
                objectName: "eqSpectrumToggleButton"
                text: "Spectrum"
                selected: root.spectrumViewModel ? root.spectrumViewModel.spectrumEnabled : true
                tone: root.spectrumViewModel && root.spectrumViewModel.spectrumEnabled ? "primary" : "secondary"
                accentColor: "#3A7BD5"
                minimumControlWidth: 80
                // FIX-UI-001: reserve identical geometry for OFF/ON text metrics.
                Layout.minimumWidth: 100
                Layout.preferredWidth: 100
                Layout.maximumWidth: 100
                enabled: root.spectrumViewModel !== null && root.spectrumViewModel !== undefined
                onClicked: {
                    if (root.spectrumViewModel) {
                        root.spectrumViewModel.toggleSpectrum()
                    }
                }
                Accessible.name: "Toggle Live Spectrum display"
                ToolTip.text: "Show or hide the real-time Live Spectrum overlay"
                ToolTip.visible: (hovered) && stationaryTooltipDwell3.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: stationaryTooltipDwell3
                    anchors.fill: parent
                }
            }

            Rectangle {
                Layout.preferredWidth: 1; Layout.preferredHeight: 20; color: "#2C5A78"
            }

            StudioButton {
                objectName: "addBandButton"
                text: "+ Add Band"
                minimumControlWidth: 110
                contentPadding: 10
                enabled: root.viewModel !== null && root.viewModel !== undefined && root.viewModel.addAvailable
                onClicked: if (root.viewModel) root.viewModel.addBand()
                Accessible.name: "Add Band"
                ToolTip.text: root.viewModel && root.viewModel.fixedBandBank
                    ? "Native Multi-Band EQ has a fixed 32-band layout. Use Band Enabled to enable or disable individual bands."
                    : "Add a new EQ band"
                ToolTip.visible: (hovered) && stationaryTooltipDwell4.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: stationaryTooltipDwell4
                    anchors.fill: parent
                }
            }

            StudioButton {
                objectName: "removeBandButton"
                text: "- Remove Band"
                minimumControlWidth: 110
                contentPadding: 10
                enabled: root.viewModel !== null && root.viewModel !== undefined && root.viewModel.removeAvailable
                onClicked: if (root.viewModel) root.viewModel.removeSelectedBand()
                Accessible.name: "Remove Band"
                ToolTip.text: root.viewModel && root.viewModel.fixedBandBank
                    ? "Native Multi-Band EQ has a fixed 32-band layout. Use Band Enabled to enable or disable individual bands."
                    : "Remove the selected EQ band"
                ToolTip.visible: (hovered) && stationaryTooltipDwell5.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: stationaryTooltipDwell5
                    anchors.fill: parent
                }
            }
        }

        // Band Selector Strip (36 lp): buttons keep their original 32px
        // implicit height, with 2px vertical breathing room on each side.
        Rectangle {
            objectName: "eqBandStripRegion"
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: "#12243F"
            border.color: "#2C5A78"
            border.width: 1
            radius: 6

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 4

                // Keep the original PEQ six-button strip intact. MBEQ uses
                // one compact selector, with bounded navigation, not 32 buttons.
                StudioButton {
                    objectName: "mbEqPreviousBand"
                    visible: root.multiBand
                    text: "‹"
                    minimumControlWidth: 42
                    enabled: root.multiBand && root.viewModel.selectedIndex > 0
                    onClicked: root.viewModel.selectBand(root.viewModel.selectedIndex - 1)
                    Accessible.name: "Previous MBEQ band"
                    ToolTip.text: "Select the previous band"
                    ToolTip.visible: hovered && previousDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: previousDwell; anchors.fill: parent }
                }

                Basic.ComboBox {
                    id: mbEqBandSelector
                    objectName: "mbEqBandSelector"
                    visible: root.multiBand
                    Layout.preferredWidth: 250
                    Layout.preferredHeight: 32
                    model: root.multiBand ? root.viewModel.bandSummaries.map((band, index) =>
                        (index + 1) + "  " + root.getFilterAbbrev(band.filter) + "  " +
                        band.routing + (band.enabled ? "" : " (disabled)")) : []
                    currentIndex: root.multiBand ? root.viewModel.selectedIndex : -1
                    onActivated: function(index) { if (root.multiBand) root.viewModel.selectBand(index) }
                    Accessible.name: "Select MBEQ band"
                    font.family: "Segoe UI"
                    font.pixelSize: 12
                    leftPadding: 12
                    rightPadding: 34
                    contentItem: Text {
                        text: mbEqBandSelector.displayText
                        font: mbEqBandSelector.font
                        color: "#DDE6F3"
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    background: Rectangle {
                        radius: 6
                        color: mbEqBandSelector.down ? "#0B151E"
                            : mbEqBandSelector.hovered ? "#132433" : "#0E1A24"
                        border.width: 1
                        border.color: mbEqBandSelector.activeFocus || mbEqBandSelector.popup.visible
                            ? "#00C8FF" : "#2A3F4F"
                    }
                    indicator: Canvas {
                        x: mbEqBandSelector.width - width - 12
                        y: (mbEqBandSelector.height - height) / 2
                        width: 12
                        height: 8
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = "#DDE6F3"
                            ctx.lineWidth = 1.6
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            ctx.beginPath()
                            ctx.moveTo(1,1); ctx.lineTo(6,6); ctx.lineTo(11,1)
                            ctx.stroke()
                        }
                    }
                    delegate: Basic.ItemDelegate {
                        required property int index
                        required property string modelData
                        width: mbEqBandSelector.width - 2
                        height: 30
                        highlighted: mbEqBandSelector.highlightedIndex === index
                        contentItem: Text {
                            text: modelData
                            font: mbEqBandSelector.font
                            color: index === mbEqBandSelector.currentIndex ? "#2ED3FF" : "#DDE6F3"
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                        background: Rectangle {
                            color: parent.highlighted || parent.hovered ? "#173B50" : "#0E1A24"
                            radius: 3
                        }
                    }
                    popup: Basic.Popup {
                        y: mbEqBandSelector.height + 2
                        width: mbEqBandSelector.width
                        implicitHeight: Math.min(contentItem.implicitHeight + 4, 364)
                        padding: 2
                        onOpened: contentItem.positionViewAtIndex(mbEqBandSelector.currentIndex, ListView.Center)
                        contentItem: ListView {
                            clip: true
                            implicitHeight: contentHeight
                            model: mbEqBandSelector.popup.visible ? mbEqBandSelector.delegateModel : null
                            currentIndex: mbEqBandSelector.highlightedIndex
                            ScrollBar.vertical: ScrollBar { }
                        }
                        background: Rectangle {
                            color: "#0E1A24"
                            border.color: "#2C5A78"
                            radius: 6
                        }
                    }
                }

                StudioButton {
                    objectName: "mbEqNextBand"
                    visible: root.multiBand
                    text: "›"
                    minimumControlWidth: 42
                    enabled: root.multiBand && root.viewModel.selectedIndex + 1 < root.viewModel.bandCount
                    onClicked: root.viewModel.selectBand(root.viewModel.selectedIndex + 1)
                    Accessible.name: "Next MBEQ band"
                    ToolTip.text: "Select the next band"
                    ToolTip.visible: hovered && nextDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: nextDwell; anchors.fill: parent }
                }

                Text {
                    visible: root.multiBand
                    color: "#F5F8FC"
                    font.pixelSize: 13
                    text: root.multiBand ? (root.viewModel.selectedIndex + 1) + " / " + root.viewModel.bandCount : ""
                }

                Repeater {
                    model: root.viewModel && !root.multiBand ? root.viewModel.bandCount : 0
                    delegate: StudioButton {
                        required property int index

                        readonly property var bandSummary: (root.viewModel && root.viewModel.bandSummaries && index < root.viewModel.bandSummaries.length) ? root.viewModel.bandSummaries[index] : null
                        readonly property bool isSelectedBand: root.viewModel !== null && root.viewModel.selectedIndex === index
                        readonly property bool isEnabledBand: bandSummary ? bandSummary.enabled : true
                        readonly property string filterType: bandSummary ? bandSummary.filter : "BELL"
                        readonly property string routingType: bandSummary ? bandSummary.routing : "STEREO"
                        readonly property color bandHue: root.bandColors[index % root.bandColors.length]

                        objectName: "bandSelectorButton_" + index
                        text: (index + 1) + " " + root.getFilterAbbrev(filterType)
                        selected: isSelectedBand
                        tone: isSelectedBand ? "primary" : "secondary"
                        accentColor: bandHue
                        minimumControlWidth: 90
                        contentPadding: 8
                        activeFocusOnTab: true
                        opacity: isEnabledBand ? 1.0 : 0.5

                        onClicked: if (root.viewModel) root.viewModel.selectBand(index)

                        Accessible.name: "Band " + (index + 1) + " " + filterType.replace("_", " ") + (isEnabledBand ? "" : " (disabled)")
                        ToolTip.text: "Select Band " + (index + 1) + " (" + filterType.replace("_", " ") + ", " + routingType + ")"
                        ToolTip.visible: (hovered) && stationaryTooltipDwell6.ready
                        ToolTip.delay: 0
                        StudioTooltipDwell {
                            id: stationaryTooltipDwell6
                            anchors.fill: parent
                        }
                    }
                }

                Item { Layout.fillWidth: true }
            }
        }

        // Response Graph (Flexible min 200 lp)
        ParametricEqGraph {
            objectName: "parametricEqGraph"
            Layout.fillWidth: true
            Layout.fillHeight: true
            // The response graph is the vertically elastic surface. A constant low
            // minimum avoids a vertical breakpoint and lets the layout consume exactly
            // the height left after the fixed control tiers.
            Layout.minimumHeight: 102
            viewModel: root.viewModel
            spectrumViewModel: root.spectrumViewModel

            // A validation problem becomes a nonpersistent overlay at the
            // graph's lower edge; no extra height is consumed in the root.
            Rectangle {
                objectName: "eqStatusRegion"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 16
                z: 40
                visible: root.showLocalValidation && messageText.text.length > 0
                color: "#E012243F"
                radius: 3
    
                Text {
                    id: messageText
                    objectName: "validationMessageText"
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    text: {
                        if (!root.viewModel) return ""
                        if (root.viewModel.validationMessage.length > 0) return root.viewModel.validationMessage
                        if (root.viewModel.previewStatus === "ERROR") return root.viewModel.previewError
                        return ""
                    }
                    color: "#F27683"
                    font.family: "Segoe UI"
                    font.pixelSize: 12
                    visible: text.length > 0
                    elide: Text.ElideRight
    
                    ToolTip.text: text
                    ToolTip.visible: (messageMouseArea.containsMouse && text.length > 0) && stationaryTooltipDwell7.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell {
                        id: stationaryTooltipDwell7
                        anchors.fill: parent
                    }
    
                    Accessible.name: text
                    Accessible.description: text
    
                    MouseArea {
                        id: messageMouseArea
                        anchors.fill: parent
                        hoverEnabled: true
                    }
                }
            }
        }

        // Selected-Band Inspector: extended down for compact slider tier,
        // retaining the existing 164px numeric fields and graph elasticity.
        Rectangle {
            objectName: "eqInspectorRegion"
            Layout.fillWidth: true
            Layout.preferredHeight: 160
            color: "#12243F"
            border.color: "#2C5A78"
            border.width: 1
            radius: 6

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                anchors.topMargin: 4
                anchors.bottomMargin: 4
                spacing: 8

                // Right Column: Two Subrows + Numeric Tier
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 4

                    // Subrow 1: Filter Selection (581 lp group)
                    RowLayout {
                        objectName: "eqFilterGroup"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        spacing: 8

                        Text {
                            objectName: "eqFilterLabel"
                            text: "FILTER"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                            font.weight: Font.Bold
                            Layout.preferredWidth: 64
                        }

                        RowLayout {
                            spacing: 1
                            Repeater {
                                model: [
                                    { label: "Bell", token: "BELL" },
                                    { label: "Notch", token: "NOTCH" },
                                    { label: "Low Shelf", token: "LOW_SHELF" },
                                    { label: "High Shelf", token: "HIGH_SHELF" },
                                    { label: "High Pass", token: "HIGH_PASS" },
                                    { label: "Low Pass", token: "LOW_PASS" }
                                ]
                                delegate: StudioSegmentButton {
                                    required property var modelData
                                    objectName: "filterButton_" + modelData.token
                                    text: modelData.label
                                    minimumControlWidth: 88
                                    contentPadding: 4
                                    selected: root.viewModel && root.viewModel.filter === modelData.token
                                    tone: root.viewModel && root.viewModel.filter === modelData.token ? "primary" : "secondary"
                                    onClicked: if (root.viewModel) root.viewModel.setFilter(modelData.token)
                                    Accessible.name: "Filter type " + modelData.label
                                    ToolTip.text: "Set filter type to " + modelData.label
                                    ToolTip.visible: (hovered) && stationaryTooltipDwell8.ready
                                    ToolTip.delay: 0
                                    StudioTooltipDwell {
                                        id: stationaryTooltipDwell8
                                        anchors.fill: parent
                                    }
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    // Subrow 2: Routing Selection (404 lp group) + Mixed Badge (164 lp)
                    RowLayout {
                        objectName: "eqRoutingGroup"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        spacing: 8

                        Text {
                            objectName: "eqRoutingLabel"
                            text: "ROUTING"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                            font.weight: Font.Bold
                            Layout.preferredWidth: 64
                        }

                        RowLayout {
                            spacing: 1
                            Repeater {
                                model: [
                                    { label: "Stereo", token: "STEREO" },
                                    { label: "Mid", token: "MID" },
                                    { label: "Side", token: "SIDE" },
                                    { label: "Left", token: "LEFT" },
                                    { label: "Right", token: "RIGHT" }
                                ]
                                delegate: StudioSegmentButton {
                                    required property var modelData
                                    objectName: "routingButton_" + modelData.token
                                    text: modelData.label
                                    minimumControlWidth: 80
                                    contentPadding: 4
                                    enabled: modelData.token === "STEREO" || (root.viewModel && root.viewModel.routeAvailable)
                                    selected: root.viewModel && root.viewModel.routing === modelData.token
                                    tone: root.viewModel && root.viewModel.routing === modelData.token ? "primary" : "secondary"
                                    onClicked: if (root.viewModel) root.viewModel.setRouting(modelData.token)
                                    Accessible.name: "Routing " + modelData.label
                                    ToolTip.text: "Set channel routing to " + modelData.label
                                    ToolTip.visible: (hovered) && stationaryTooltipDwell9.ready
                                    ToolTip.delay: 0
                                    StudioTooltipDwell {
                                        id: stationaryTooltipDwell9
                                        anchors.fill: parent
                                    }
                                }
                            }
                        }

                        // Mixed Routing Badge (140 x 28 lp)
                        Rectangle {
                            objectName: "mixedRoutingBadge"
                            visible: root.viewModel !== null && root.viewModel !== undefined && root.viewModel.mixedRouting
                            Layout.preferredHeight: 28
                            Layout.preferredWidth: 140
                            radius: 8
                            color: "#336C4EA6"
                            border.color: "#B3A989F2"
                            border.width: 1

                            Text {
                                id: mixedText
                                objectName: "mixedText"
                                anchors.centerIn: parent
                                text: "MIXED ROUTING ACTIVE"
                                color: "#EEE9DCFF"
                                font.family: "Segoe UI"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: "#1C3A59" }

                    // Editable numeric boxes plus their third input mode:
                    // a common secondary track with a selected-band ring.
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 78
                        spacing: 12

                        StudioNumericSliderPair {
                            objectName: "eqFrequencyControl"
                            fieldObjectName: "frequencyField"
                            sliderObjectName: "eqFrequencySlider"
                            compact: false
                            sliderCompact: true
                            labelText: "FREQUENCY"
                            unitText: "Hz"
                            fieldName: "frequency"
                            rawText: root.viewModel ? root.viewModel.frequencyText : "1000"
                            value: root.viewModel ? root.viewModel.frequency : 1000.0
                            viewModel: root.viewModel
                            from: 20.0
                            to: root.viewModel ? root.viewModel.maximumFrequencyHz : 20000.0
                            stepSize: 1.0
                            logarithmic: true
                            positionFillColor: Qt.alpha("#C4774A", 0.38)
                            accentColor: root.selectedBandHue
                            semanticAccent: root.selectedBandHue
                            hasSemanticAccent: true
                            haloOnFocus: true
                            lightAccentSeparator: root.whiteSelectedBand
                            interactionHint: "Drag the EQ point left/right or use slider to adjust\nEnter to apply • Esc to cancel"
                            sliderAccessibleName: "FREQUENCY selected-band adjustment"
                        }

                        StudioNumericSliderPair {
                            objectName: "eqGainControl"
                            fieldObjectName: "gainField"
                            sliderObjectName: "eqGainSlider"
                            compact: false
                            sliderCompact: true
                            labelText: "GAIN"
                            unitText: "dB"
                            fieldName: "gain"
                            emptyCommitsZero: true
                            rawText: root.viewModel ? root.viewModel.gainText : "0.0"
                            value: root.viewModel ? root.viewModel.gain : 0.0
                            viewModel: root.viewModel
                            visible: root.viewModel ? root.viewModel.gainApplicable : true
                            from: -18.0
                            to: 18.0
                            stepSize: 0.1
                            logarithmic: false
                            fillFromOrigin: true
                            positionFillOrigin: 0.0
                            positionFillColor: Qt.alpha("#C4774A", 0.38)
                            accentColor: root.selectedBandHue
                            semanticAccent: root.selectedBandHue
                            hasSemanticAccent: true
                            haloOnFocus: true
                            lightAccentSeparator: root.whiteSelectedBand
                            interactionHint: "Drag the EQ point up/down or use slider to adjust\nEnter to apply • Esc to cancel"
                            sliderAccessibleName: "GAIN selected-band adjustment"
                        }

                        StudioNumericSliderPair {
                            objectName: "eqQControl"
                            fieldObjectName: "qField"
                            sliderObjectName: "eqQSlider"
                            compact: false
                            sliderCompact: true
                            labelText: "Q"
                            unitText: ""
                            fieldName: "q"
                            rawText: root.viewModel ? root.viewModel.qText : "0.707"
                            value: root.viewModel ? root.viewModel.q : 0.707
                            viewModel: root.viewModel
                            visible: root.viewModel ? root.viewModel.qApplicable : true
                            from: 0.10
                            to: 12.0
                            stepSize: 0.01
                            logarithmic: true
                            positionFillColor: Qt.alpha("#C4774A", 0.38)
                            accentColor: root.selectedBandHue
                            semanticAccent: root.selectedBandHue
                            hasSemanticAccent: true
                            haloOnFocus: true
                            lightAccentSeparator: root.whiteSelectedBand
                            interactionHint: "Mouse wheel over the EQ point or use slider to adjust\nShift + wheel for fine adjustment"
                            sliderAccessibleName: "Q selected-band adjustment"
                        }

                        StudioNumericSliderPair {
                            objectName: "eqShelfSlopeControl"
                            fieldObjectName: "shelfSlopeField"
                            sliderObjectName: "eqShelfSlopeSlider"
                            compact: false
                            sliderCompact: true
                            labelText: "SHELF SLOPE"
                            unitText: ""
                            fieldName: "shelfSlope"
                            rawText: root.viewModel ? root.viewModel.shelfSlopeText : "1"
                            value: root.viewModel ? root.viewModel.shelfSlope : 1.0
                            viewModel: root.viewModel
                            visible: root.viewModel ? root.viewModel.shelfSlopeApplicable : false
                            from: 0.10
                            to: 1.0
                            stepSize: 0.01
                            logarithmic: false
                            positionFillColor: Qt.alpha("#C4774A", 0.38)
                            accentColor: root.selectedBandHue
                            semanticAccent: root.selectedBandHue
                            hasSemanticAccent: true
                            haloOnFocus: true
                            lightAccentSeparator: root.whiteSelectedBand
                            interactionHint: "Mouse wheel over the EQ point or use slider to adjust\nShift + wheel for fine adjustment"
                            sliderAccessibleName: "SHELF SLOPE selected-band adjustment"
                        }

                        // HP/LP Slope DB/OCT: one fixed visual scale at every width.
                        // Two permanent rows avoid both clipping and responsive miniaturization.
                        RowLayout {
                            objectName: "slopeControls"
                            visible: root.viewModel ? root.viewModel.slopeApplicable : false
                            spacing: 8

                            Text {
                                objectName: "eqSlopeLabel"
                                text: "SLOPE"
                                color: "#A1B5C9"
                                font.family: "Segoe UI"
                                font.pixelSize: 12
                                font.weight: Font.Bold
                                Layout.preferredWidth: 44
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 6
                            }

                            ColumnLayout {
                                spacing: 1

                                RowLayout {
                                    spacing: 1
                                    Repeater {
                                        model: [6, 12, 18]
                                        delegate: StudioSegmentButton {
                                            required property int modelData
                                            objectName: "slopeButton_" + modelData
                                            text: modelData + " dB"
                                            minimumControlWidth: 80
                                            contentPadding: 4
                                            selected: root.viewModel && root.viewModel.slopeDbPerOct === modelData
                                            tone: root.viewModel && root.viewModel.slopeDbPerOct === modelData ? "primary" : "secondary"
                                            onClicked: {
                                                if (root.viewModel) {
                                                    root.viewModel.setDraftSlopeDbPerOct(modelData)
                                                    root.viewModel.commitDraft()
                                                }
                                            }
                                            Accessible.name: "Slope " + modelData + " dB per octave"
                                            ToolTip.text: "Set filter slope to " + modelData + " dB/octave"
                                            ToolTip.visible: (hovered) && stationaryTooltipDwell10.ready
                                            ToolTip.delay: 0
                                            StudioTooltipDwell {
                                                id: stationaryTooltipDwell10
                                                anchors.fill: parent
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    spacing: 1
                                    Repeater {
                                        model: [24, 36, 48]
                                        delegate: StudioSegmentButton {
                                            required property int modelData
                                            objectName: "slopeButton_" + modelData
                                            text: modelData + " dB"
                                            minimumControlWidth: 80
                                            contentPadding: 4
                                            selected: root.viewModel && root.viewModel.slopeDbPerOct === modelData
                                            tone: root.viewModel && root.viewModel.slopeDbPerOct === modelData ? "primary" : "secondary"
                                            onClicked: {
                                                if (root.viewModel) {
                                                    root.viewModel.setDraftSlopeDbPerOct(modelData)
                                                    root.viewModel.commitDraft()
                                                }
                                            }
                                            Accessible.name: "Slope " + modelData + " dB per octave"
                                            ToolTip.text: "Set filter slope to " + modelData + " dB/octave"
                                            ToolTip.visible: (hovered) && stationaryTooltipDwell11.ready
                                            ToolTip.delay: 0
                                            StudioTooltipDwell {
                                                id: stationaryTooltipDwell11
                                                anchors.fill: parent
                                            }
                                        }
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        Item { Layout.fillWidth: true }
                    }
                }
            }
        }


    }
}
