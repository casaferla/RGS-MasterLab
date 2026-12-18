import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "transientShaperEditor"
    property var transientModule: null
    readonly property color copper: "#C4774A"
    // Read-only Product presentation of the accepted AutoMatch C00 values.
    readonly property bool editorEnabled: !!transientModule
        && transientModule.manualEditable === true

    property var activity: ({})
    implicitWidth: 760
    implicitHeight: 570
    // Preserve P2's top-left-anchored geometry and control interaction.
    // The activity plot below uses only remaining vertical space.
    readonly property real verticalSpaceFactor:
        Math.max(0, Math.min(1, (root.height - 480) / 220))
    readonly property double attackDb: transientModule ? transientModule.attackAmountDb : 0.0
    readonly property double sustainDb: transientModule ? transientModule.sustainAmountDb : 0.0
    // Numeric drafts never trigger DSP work on each keystroke. Same 120x32,
    // Consolas 16, GAIN-field visual grammar as InputGainEditor.
    // Both amount controls have a legal neutral zero; only an intentional dirty commit maps empty to zero.
    function parseNumeric(text, low, high) {
        const trimmed=String(text).length===0 ? "0" : String(text).trim()
        // Number() alone accepts hex, exponent and Infinity-like drafts.
        // Parameter wells use explicit ordinary decimal notation only.
        if(!/^[+-]?(?:[0-9]+(?:[.,][0-9]*)?|[.,][0-9]+)$/.test(trimmed))
            return NaN
        const parsed=Number(trimmed.replace(",","."))
        if(!Number.isFinite(parsed) || parsed<low || parsed>high) return NaN
        return Math.round(parsed*10)/10
    }
    function commitNumeric(control, low, high, current, setter) {
        if (!root.editorEnabled) return false
        if (!control.numericDirty) return true
        const field = control === attackEntry ? "Attack" : "Sustain"
        const canonical = root.parseNumeric(control.text, low, high)
        if (!Number.isFinite(canonical)) {
            if (root.transientModule.reportNumericValidation)
                root.transientModule.reportNumericValidation(field,
                    field + " must be a number between " + low + " and " + high + ".")
            return false
        }
        if (setter(canonical) === false) return false
        control.numericDirty = false
        if (root.transientModule.reportNumericValidation)
            root.transientModule.reportNumericValidation(field, "")
        control.text = canonical.toFixed(1)
        return true
    }
    function cancelNumeric(control, field, value) {
        control.numericDirty = false
        if (root.editorEnabled && root.transientModule.reportNumericValidation)
            root.transientModule.reportNumericValidation(field, "")
        control.text = value.toFixed(1)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 5
        // Reset belongs to the shared Product header, not a duplicate local action.
        Rectangle {
            objectName: "transientShaperMainPanel"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            radius: 8
            color: "#0B1824" // InputGainEditor mainPanel
            border.width: 1
            border.color: "#1E354A"

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 9
                spacing: 2 + 5 * root.verticalSpaceFactor

                // Input Gain's large centered numeric readout ABOVE its
                // full-width horizontal slider, repeated twice, not two
                // small knobs/side-by-side compact rows. Exact 36px Consolas
                // Bold, 640px maximum track, 8px track and 18px thumb.
                ColumnLayout {
                    objectName: "transientShaperAttackGroup"
                    Layout.fillWidth: true
                    Layout.maximumWidth: 640
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 1 + 5 * root.verticalSpaceFactor

                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 41 + 9 * root.verticalSpaceFactor
                        Text {
                            text: "ATTACK"
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                        Text {
                            objectName: "transientShaperAttackDisplay"
                            anchors.centerIn: parent
                            text: (root.attackDb > 0 ? "+" : "") + root.attackDb.toFixed(1) + " dB"
                            color: root.attackDb === 0.0 ? "#F5F8FC" : root.copper
                            font.family: "Consolas"
                            font.pixelSize: 36
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 13
                        Text { text: "−12.0 dB"; color: "#586773"; font.family: "Consolas"; font.pixelSize: 10 }
                        Item { Layout.fillWidth: true }
                        Text { text: "0.0 dB"; color: root.attackDb === 0.0 ? root.copper : "#A1B5C9"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold }
                        Item { Layout.fillWidth: true }
                        Text { text: "+12.0 dB"; color: "#586773"; font.family: "Consolas"; font.pixelSize: 10 }
                    }
                    StudioParameterSlider {
                        objectName: "transientShaperAttackSlider"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 24
                        Layout.minimumHeight: 24
                        compact: false // Input Gain 8px track / 18px thumb, even at 1184x688
                        from: -12; to: 12; stepSize: 0.1
                        wheelEnabled: true
                        enabled: root.editorEnabled
                        // Signed Attack fill starts at neutral 0 dB.
                        fillFromOrigin: true
                        positionFillOrigin: 0
                        showOriginTick: true
                        positionFillColor: Qt.alpha(root.copper, 0.38)
                        accentColor: root.copper
                        value: root.attackDb
                        accessibleName: "Transient Shaper Attack slider"
                        interactionHint: "Attack amount. Mouse wheel: 0.1 dB per detent; drag and release to apply."
                        onCommitRequested: function(v) {
                            if (root.transientModule) root.transientModule.setAttackAmountDb(v)
                        }
                    }
                    RowLayout {
                        objectName: "transientShaperAttackNumericRow"
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 12
                        Text {
                            text: "ATTACK"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                            font.bold: true
                        }
                        Rectangle {
                            objectName: "transientShaperAttackNumericWell"
                            width: 120; height: 32; radius: 4
                            color: "#0E1F2E"
                            border.width: attackEntry.activeFocus ? 2 : 1
                            border.color: root.transientModule && root.transientModule.attackValidationMessage
                                ? "#F27683" : attackEntry.activeFocus ? root.copper : "#2C5A78"
                            TextInput {
                                id: attackEntry
                                property bool numericDirty: false
                                onTextEdited: numericDirty = true
                                enabled: root.editorEnabled
                                objectName: "transientShaperAttackNumericInput"
                                ToolTip.text: "Set the attack amount in dB. Clear and commit for 0 dB; Enter or click away to apply; Esc to cancel."
                                ToolTip.visible: transientShaperAttackNumericInputDwell.ready
                                ToolTip.delay: 0
                                StudioTooltipDwell {
                                    id: transientShaperAttackNumericInputDwell
                                    anchors.fill: parent
                                    interacting: parent.activeFocus
                                }
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                verticalAlignment: TextInput.AlignVCenter
                                horizontalAlignment: TextInput.AlignRight
                                text: "0.0"
                                font.family: "Consolas"
                                font.pixelSize: 16
                                color: "#F5F8FC"
                                selectByMouse: true
                                selectionColor: "#40C4774A"
                                selectedTextColor: "#F5F8FC"
                                activeFocusOnTab: true
                                // Synchronize EXTERNAL slider/default edits
                                // without overwriting a live numeric draft
                                // during focus loss (commit runs on blur).
                                Connections {
                                    target: root
                                    function onAttackDbChanged() {
                                        if(!attackEntry.activeFocus && !attackEntry.numericDirty)
                                            attackEntry.text=root.attackDb.toFixed(1)
                                    }
                                    function onEditorEnabledChanged() {
                                        // A revoked edit gate invalidates an unfinished draft,
                                        // even if the text field still has keyboard focus.
                                        if(!root.editorEnabled) {
                                            attackEntry.numericDirty=false
                                            attackEntry.text=root.attackDb.toFixed(1)
                                        }
                                    }
                                }
                                Component.onCompleted: text=root.attackDb.toFixed(1)
                                Keys.onReturnPressed: function(event) {
                                    if (root.commitNumeric(attackEntry,-12,12,
                                        root.attackDb,function(v) {
                                            return root.transientModule.setAttackAmountDb(v)
                                        })) root.forceActiveFocus(Qt.OtherFocusReason)
                                    event.accepted=true
                                }
                                Keys.onEnterPressed: function(event) {
                                    if (root.commitNumeric(attackEntry,-12,12,
                                        root.attackDb,function(v) {
                                            return root.transientModule.setAttackAmountDb(v)
                                        })) root.forceActiveFocus(Qt.OtherFocusReason)
                                    event.accepted=true
                                }
                                Keys.onEscapePressed: function(event) {
                                    root.cancelNumeric(attackEntry, "Attack", root.attackDb)
                                    attackEntry.focus=false
                                    event.accepted=true
                                }
                                function selectAcquiredValue() {
                                    if (activeFocus && enabled && !readOnly) selectAll()
                                }
                                onActiveFocusChanged: {
                                    if (activeFocus) Qt.callLater(selectAcquiredValue)
                                    else root.commitNumeric(attackEntry,-12,12,
                                        root.attackDb,function(v) {
                                            return root.transientModule.setAttackAmountDb(v)
                                        })
                                }
                                Accessible.name: "Transient Shaper Attack numeric dB"
                            }
                        }
                        Text {
                            text: "dB"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                        }
                    }
                }

                ColumnLayout {
                    objectName: "transientShaperSustainGroup"
                    Layout.fillWidth: true
                    Layout.maximumWidth: 640
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 1 + 5 * root.verticalSpaceFactor

                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 41 + 9 * root.verticalSpaceFactor
                        Text {
                            text: "SUSTAIN"
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                        Text {
                            objectName: "transientShaperSustainDisplay"
                            anchors.centerIn: parent
                            text: (root.sustainDb > 0 ? "+" : "") + root.sustainDb.toFixed(1) + " dB"
                            color: root.sustainDb === 0.0 ? "#F5F8FC" : root.copper
                            font.family: "Consolas"
                            font.pixelSize: 36
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 13
                        Text { text: "−12.0 dB"; color: "#586773"; font.family: "Consolas"; font.pixelSize: 10 }
                        Item { Layout.fillWidth: true }
                        Text { text: "0.0 dB"; color: root.sustainDb === 0.0 ? root.copper : "#A1B5C9"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold }
                        Item { Layout.fillWidth: true }
                        Text { text: "+12.0 dB"; color: "#586773"; font.family: "Consolas"; font.pixelSize: 10 }
                    }
                    StudioParameterSlider {
                        objectName: "transientShaperSustainSlider"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 24
                        Layout.minimumHeight: 24
                        compact: false // Input Gain 8px track / 18px thumb
                        from: -12; to: 12; stepSize: 0.1
                        wheelEnabled: true
                        enabled: root.editorEnabled
                        fillFromOrigin: true
                        positionFillOrigin: 0
                        showOriginTick: true
                        accentColor: root.copper
                        value: root.sustainDb
                        accessibleName: "Transient Shaper Sustain slider"
                        interactionHint: "Sustain amount. Mouse wheel: 0.1 dB per detent."
                        onCommitRequested: function(v) {
                            if (root.transientModule) root.transientModule.setSustainAmountDb(v)
                        }
                    }
                    RowLayout {
                        objectName: "transientShaperSustainNumericRow"
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 12
                        Text {
                            text: "SUSTAIN"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                            font.bold: true
                        }
                        Rectangle {
                            objectName: "transientShaperSustainNumericWell"
                            width: 120; height: 32; radius: 4
                            color: "#0E1F2E"
                            border.width: sustainEntry.activeFocus ? 2 : 1
                            border.color: root.transientModule && root.transientModule.sustainValidationMessage
                                ? "#F27683" : sustainEntry.activeFocus ? root.copper : "#2C5A78"
                            TextInput {
                                id: sustainEntry
                                property bool numericDirty: false
                                onTextEdited: numericDirty = true
                                enabled: root.editorEnabled
                                objectName: "transientShaperSustainNumericInput"
                                ToolTip.text: "Set the sustain amount in dB. Clear and commit for 0 dB; Enter or click away to apply; Esc to cancel."
                                ToolTip.visible: transientShaperSustainNumericInputDwell.ready
                                ToolTip.delay: 0
                                StudioTooltipDwell {
                                    id: transientShaperSustainNumericInputDwell
                                    anchors.fill: parent
                                    interacting: parent.activeFocus
                                }
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                verticalAlignment: TextInput.AlignVCenter
                                horizontalAlignment: TextInput.AlignRight
                                text: "0.0"
                                font.family: "Consolas"
                                font.pixelSize: 16
                                color: "#F5F8FC"
                                selectByMouse: true
                                selectionColor: "#40C4774A"
                                selectedTextColor: "#F5F8FC"
                                activeFocusOnTab: true
                                // Synchronize EXTERNAL slider/default edits
                                // without overwriting a live numeric draft
                                // during focus loss (commit runs on blur).
                                Connections {
                                    target: root
                                    function onSustainDbChanged() {
                                        if(!sustainEntry.activeFocus && !sustainEntry.numericDirty)
                                            sustainEntry.text=root.sustainDb.toFixed(1)
                                    }
                                    function onEditorEnabledChanged() {
                                        if(!root.editorEnabled) {
                                            sustainEntry.numericDirty=false
                                            sustainEntry.text=root.sustainDb.toFixed(1)
                                        }
                                    }
                                }
                                Component.onCompleted: text=root.sustainDb.toFixed(1)
                                Keys.onReturnPressed: function(event) {
                                    if (root.commitNumeric(sustainEntry,-12,12,
                                        root.sustainDb,function(v) {
                                            return root.transientModule.setSustainAmountDb(v)
                                        })) root.forceActiveFocus(Qt.OtherFocusReason)
                                    event.accepted=true
                                }
                                Keys.onEnterPressed: function(event) {
                                    if (root.commitNumeric(sustainEntry,-12,12,
                                        root.sustainDb,function(v) {
                                            return root.transientModule.setSustainAmountDb(v)
                                        })) root.forceActiveFocus(Qt.OtherFocusReason)
                                    event.accepted=true
                                }
                                Keys.onEscapePressed: function(event) {
                                    root.cancelNumeric(sustainEntry, "Sustain", root.sustainDb)
                                    sustainEntry.focus=false
                                    event.accepted=true
                                }
                                function selectAcquiredValue() {
                                    if (activeFocus && enabled && !readOnly) selectAll()
                                }
                                onActiveFocusChanged: {
                                    if (activeFocus) Qt.callLater(selectAcquiredValue)
                                    else root.commitNumeric(sustainEntry,-12,12,
                                        root.sustainDb,function(v) {
                                            return root.transientModule.setSustainAmountDb(v)
                                        })
                                }
                                Accessible.name: "Transient Shaper Sustain numeric dB"
                            }
                        }
                        Text {
                            text: "dB"
                            color: "#A1B5C9"
                            font.family: "Segoe UI"
                            font.pixelSize: 12
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 90
                    Layout.preferredHeight: 180
                    radius: 6
                    color: "#081824"
                    border.width: 1
                    border.color: "#1A3E55"
                    TransientActivityScope {
                        anchors.fill: parent
                        anchors.margins: 5
                        history: root.activity.buckets || []
                        telemetryAvailable: root.activity.available === true
                        telemetryRealizationId: root.activity.realizationId || ""
                        audibleRealizationId: root.activity.realizationId || ""
                        audibleFrame: root.activity.audibleFrame === undefined ? -1 : root.activity.audibleFrame
                        sampleRateHz: root.activity.sampleRateHz || 0
                        auditioningProcessed: root.activity.available === true
                        bypassed: false
                        stateText: root.activity.stateText || "TELEMETRY UNAVAILABLE"
                    }
                }
            }
        }
    }
}
