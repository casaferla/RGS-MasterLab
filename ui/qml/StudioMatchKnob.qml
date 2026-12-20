import QtQuick
import QtQuick.Controls

// One approved AutoMatch amount knob: vertical drag, precise numeric backup
// in the native Product dialog, 270-degree LED arc and proportional glow.
// Pure presentation/input. The existing AutoMatchViewModel remains the only
// authority to validate and start a search; no DSP mutation occurs here.
Item {
    id: root
    objectName: "studioMatchKnob"
    property real value: 100.0
    property color accentColor: "#4E86C6"
    property bool editable: true
    property bool prominent: false
    // Opt-in circular push control: selection and measured angle are
    // independent. No drag, wheel or target/shortfall ring in this mode.
    property bool selectionMode: false
    property bool directEndpoint: false
    // Noninteractive AutoHeal face: an activity arc, never a score.
    property bool indicatorMode: false
    property bool indicatorLit: false
    // Opt-in AH family review uses the same direct push mechanism as AM,
    // but remains an activity face, never a numerical endpoint or score.
    property bool indicatorReviewEnabled: false
    readonly property bool indicatorReviewAdmitted: indicatorMode && directEndpoint &&
        indicatorReviewEnabled && indicatorLit && !breathingEnabled
    // Explicit independent diagnostic action, never a score or review removal.
    property bool indicatorActionEnabled: false
    readonly property bool indicatorActionAdmitted: indicatorMode && directEndpoint &&
        indicatorActionEnabled && !indicatorReviewEnabled
    readonly property bool inputAdmitted: (editable && !indicatorMode) || indicatorReviewAdmitted || indicatorActionAdmitted
    readonly property bool indicatorReviewGlyphVisible: indicatorReviewAdmitted &&
        (directHovered || activeFocus || directDown)
    property string endpointGlyph: ""
    property real glyphAspect: 1
    readonly property bool endpointGlyphVisible: directEndpoint && !indicatorMode
        && !endpointMeasured && endpointGlyph.length > 0
    // Static identity is not a measured arc or processing state.
    readonly property bool identityGlowVisible: indicatorMode || endpointGlyphVisible
    // Fixed lower identity segment, never part of the measured 270° sweep.
    // The full-circle halo's inner edge (including its nested border)
    // is an explicit radial limit, not the measured arc radius.
    readonly property real identityDialSize: Math.min(width, height)
    readonly property real identityHaloDiameterRatio: 0.87
    readonly property real identityHaloBorderWidth: 3
    readonly property real identityHaloInnerRadius:
        identityDialSize * identityHaloDiameterRatio / 2 - identityHaloBorderWidth
    readonly property real identityGapStrokeWidth: Math.max(1.0, identityDialSize * 0.035)
    readonly property real identityGapRadius: Math.max(0, Math.min(identityDialSize * 0.34,
        identityHaloInnerRadius - identityGapStrokeWidth / 2 - 1.0))
    readonly property real identityGapClearance:
        identityHaloInnerRadius - identityGapRadius - identityGapStrokeWidth / 2
    readonly property real identityGapEndInset: 0.24
    // Tiny non-product fixtures must not paint over the central cap.
    readonly property bool identityGapVisible: directEndpoint && identityGapClearance >= 0.99
        && identityGapRadius - identityGapStrokeWidth / 2 >= identityDialSize * 0.305 + 0.5
    readonly property color identityGapColor: Qt.alpha(accentColor, 0.48)
    readonly property real identityGlowStrength: breathingEnabled
        ? 0.40 + 0.35 * breathingPhase : directHovered ? 0.85 : 0.24
    property string indicatorGlyph: ""
    property string indicatorText: ""
    readonly property bool pushControl: directEndpoint || selectionMode
    readonly property bool rotaryPointerVisible: !pushControl
    // Same state vocabulary and palette as TransportButton. The face is
    // dedicated to direct endpoints; legacy rotary/selection modes are intact.
    property int directKeyDown: 0
    readonly property bool directDown: directEndpoint && inputAdmitted
        && (directKeyDown !== 0 || (knobMouse.pressed && knobMouse.containsMouse))
    readonly property bool directHovered: directEndpoint && inputAdmitted && knobMouse.containsMouse
    readonly property string directVisualState: resolveDirectState(inputAdmitted, directDown, breathingEnabled, directHovered)
    function resolveDirectState(canPress, down, running, hovered) {
        if (down && canPress) return "pressed"
        if (running) return "active"
        if (!canPress) return "disabled"
        return hovered ? "hover" : "rest"
    }
    function isActivationKey(key) {
        return key === Qt.Key_Space || key === Qt.Key_Return || key === Qt.Key_Enter
    }
    onActiveFocusChanged: if (!activeFocus) directKeyDown = 0
    onDirectEndpointChanged: { directKeyDown = 0; dial.requestPaint(); breathingArc.requestPaint() }
    function formatEndpointDisplay(available, measured) {
        return available && Number.isFinite(measured) ? String(Math.round(measured)) + "%" : "—"
    }
    readonly property string endpointDisplayText: (endpointHistorical && endpointMeasured ? "H " : "")
        + formatEndpointDisplay(endpointAvailable, endpointValue)
    property bool selectionOn: false
    property bool selectionMixed: false
    property bool endpointAvailable: false
    property real endpointValue: 0
    property string endpointStage: ""
    // Historical percentages are readable but never draw a current-result arc.
    property bool endpointHistorical: false
    property bool previousScoreAvailable: false
    property real previousScore: 0
    readonly property bool previousTickVisible: directEndpoint && !indicatorMode && endpointMeasured &&
        !endpointHistorical && !breathingEnabled && previousScoreAvailable && Number.isFinite(previousScore)
    readonly property bool endpointMeasured: endpointAvailable && Number.isFinite(endpointValue)
    signal selectionToggled()
    signal directActivated()
    function activatePush() {
        if (!inputAdmitted) return
        if (directEndpoint) directActivated()
        else if (selectionMode) selectionToggled()
    }
    property string interactionHint: ""
    property real stepSize: 0.1
    property bool breathingEnabled: false
    property real breathingPhase: 0.72
    readonly property bool breathingArcActive: breathingEnabled && (indicatorMode ? indicatorLit : fraction > 0)
    readonly property real breathingArcOpacity: arcEnvelope.opacity * root.breathingPhase
    // Verified proximity and effective requested target share the
    // actual 0..100% reference-proximity scale. Stored Amount stays
    // separately editable in the existing numeric field.
    property bool achievedAvailable: false
    property string achievedScope: ""
    property real achievedValue: 0
    property real effectiveTargetValue: value
    readonly property bool showAchieved: achievedAvailable &&
        Number.isFinite(achievedValue) && Number.isFinite(effectiveTargetValue)
    readonly property real achievedFraction: Math.max(0, Math.min(1, achievedValue / 100.0))
    readonly property real targetFraction: Math.max(0, Math.min(1, effectiveTargetValue / 100.0))
    signal valueEdited(real nextValue)

    implicitWidth: prominent ? 38 : 30
    implicitHeight: implicitWidth
    activeFocusOnTab: inputAdmitted
    readonly property real fraction: Math.max(0, Math.min(1, (pushControl ? (endpointMeasured && !endpointHistorical ? endpointValue : 0) : value) / 100.0))

    function submit(raw) {
        if (!inputAdmitted || directEndpoint || selectionMode || !Number.isFinite(raw)) return
        const step = Math.max(0.01, stepSize)
        const clamped = Math.max(0, Math.min(100, raw))
        const next = Math.round(clamped / step) * step
        const rounded = Math.round(next * 100) / 100
        if (Math.abs(rounded - value) > 0.0001)
            valueEdited(rounded)
    }

    Keys.onPressed: function(event) {
        if (!root.inputAdmitted) return
        if (root.directEndpoint || root.selectionMode) {
            if (root.directEndpoint && root.isActivationKey(event.key)) {
                if (!event.isAutoRepeat && root.directKeyDown === 0)
                    root.directKeyDown = event.key
                event.accepted = true
                return
            }
            if (root.isActivationKey(event.key)) {
                if (!event.isAutoRepeat) root.selectionToggled()
                event.accepted = true
            }
            return
        }
        if (event.key === Qt.Key_Up || event.key === Qt.Key_Right) {
            root.submit(root.value + 1)
            event.accepted = true
        } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Left) {
            root.submit(root.value - 1)
            event.accepted = true
        } else if (event.key === Qt.Key_Home) {
            root.submit(0)
            event.accepted = true
        } else if (event.key === Qt.Key_End) {
            root.submit(100)
            event.accepted = true
        }
    }

    Keys.onReleased: function(event) {
        if (!root.inputAdmitted || !root.directEndpoint || !root.isActivationKey(event.key)) return
        event.accepted = true
        if (event.isAutoRepeat || root.directKeyDown !== event.key) return
        root.directKeyDown = 0
        if (root.activeFocus) root.activatePush()
    }

    Rectangle {
        objectName: "autoMatchDirectFocusHalo"
        visible: root.directEndpoint && root.inputAdmitted && root.activeFocus
        anchors.centerIn: parent
        width: parent.width + (root.prominent ? 10 : 6)
        height: width
        radius: width / 2
        color: "transparent"
        border.width: 2
        border.color: root.accentColor
        opacity: 0.85
    }
    // Fixed socket and lower sidewall: visibly separate from the
    // raised moving cap, even at zero or unavailable measurement.
    Rectangle {
        id: directSocket
        objectName: "autoMatchDirectSocket"
        visible: root.directEndpoint
        anchors.centerIn: parent
        width: parent.width
        height: width
        radius: width / 2
        color: "#05090D"
        border.width: 1
        border.color: "#26343E"
    }
    Rectangle {
        id: directSidewall
        objectName: "autoMatchDirectSidewall"
        visible: root.directEndpoint
        width: parent.width * 0.92
        height: width
        radius: width / 2
        anchors.horizontalCenter: parent.horizontalCenter
        y: (parent.height - height) / 2 + root.directTravel
        gradient: Gradient {
            GradientStop { position: 0; color: "#344754" }
            GradientStop { position: 0.60; color: "#101A22" }
            GradientStop { position: 1; color: "#04080C" }
        }
        border.width: 1
        border.color: "#0A1117"
    }
    readonly property real directTravel: Math.max(1, Math.min(2, height * 0.035))
    Item {
        id: movingFace
        objectName: "autoMatchDirectFace"
        width: root.width
        height: root.height
        y: root.directDown ? root.directTravel : 0
        Behavior on y { NumberAnimation { duration: 90; easing.type: Easing.OutQuad } }
        Rectangle {
            visible: root.directEndpoint
            anchors.centerIn: parent
            id: directBevel
            objectName: "autoMatchDirectBevel"
            width: parent.width * 0.92
            height: width
            radius: width / 2
            border.width: root.prominent ? 2 : 1
            border.color: root.directVisualState === "disabled" ? "#26343E"
                : root.directVisualState === "pressed" ? "#324A5B"
                : root.directVisualState === "active" ? "#425A69"
                : root.directHovered ? (root.prominent || root.indicatorMode ? Qt.lighter(root.accentColor,1.15) : "#527084")
                : "#324A5B"
            gradient: Gradient {
                GradientStop { position: 0; color: root.directVisualState === "pressed" ? "#07131B"
                    : root.directVisualState === "disabled" ? "#17232C"
                    : root.directHovered ? "#3A5362" : "#344958" }
                GradientStop { position: 0.48; color: root.directVisualState === "pressed" ? "#10202C"
                    : root.directHovered ? "#233B49" : "#1B2C38" }
                GradientStop { position: 1; color: root.directVisualState === "pressed" ? "#263B48"
                    : "#101B24" }
            }
        }
        // Independently lit central cap with an opposing bevel and
        // a real lower shadow. It is not a flat replacement of the dial.
        Rectangle {
            id: directCap
            objectName: "autoMatchDirectRaisedCap"
            visible: root.directEndpoint
            anchors.centerIn: parent
            width: parent.width * 0.61
            height: width
            radius: width / 2
            border.width: 1
            border.color: root.directDown ? "#101C25" : root.identityGlowVisible
                ? Qt.alpha(root.accentColor,0.64) : "#6A7E8C"
            gradient: Gradient {
                GradientStop { position: 0; color: root.directDown ? "#15232D" : "#536773" }
                GradientStop { position: 0.26; color: root.directDown ? "#233440" : "#3C505E" }
                GradientStop { position: 0.70; color: "#1C2D39" }
                GradientStop { position: 1; color: root.directDown ? "#344955" : "#0B141B" }
            }
        }
        // Full-circle identity glow, deliberately separate from the
        // measured 270-degree arc and the actual activity overlay.
        Rectangle {
            objectName: "matchIdentityGlow"
            visible: root.directEndpoint && root.identityGlowVisible
            anchors.centerIn: parent
            width: parent.width * root.identityHaloDiameterRatio
            height: width
            radius: width / 2
            color: "transparent"
            border.width: root.identityHaloBorderWidth
            border.color: root.accentColor
            opacity: root.identityGlowStrength
            Rectangle {
                anchors.centerIn: parent
                width: parent.width - 4
                height: width
                radius: width / 2
                color: "transparent"
                border.width: 1
                border.color: root.accentColor
                opacity: 0.78
            }
        }
        // Activity indicator is distinct from the numerical arc: even an
        // unavailable or zero score can be actively evaluated.
        Rectangle {
            objectName: "autoMatchDirectActivityHalo"
            visible: root.directEndpoint && root.breathingEnabled && !root.indicatorMode
            anchors.centerIn: parent
            width: parent.width * 0.96
            height: width
            radius: width / 2
            color: "transparent"
            border.width: root.prominent ? 3 : 2
            border.color: Qt.lighter(root.accentColor, 1.4)
            opacity: 0.12 + 0.88 * Math.max(0, Math.min(1, (root.breathingPhase - 0.42) / 0.58))
        }
    Canvas {
        id: dial
        anchors.fill: parent
        antialiasing: true
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)
            const size = Math.min(width, height)
            const cx = width / 2
            const cy = height / 2
            const r = size * 0.392
            const start = Math.PI * 0.75
            const sweep = Math.PI * 1.5
            const amount = root.indicatorMode ? (root.indicatorLit ? 1 : 0) : root.fraction
            ctx.lineCap = "round"

            // Continuous unlit base ring with lower 90-degree gap.
            ctx.beginPath()
            ctx.arc(cx, cy, r, start, start + sweep, false)
            ctx.lineWidth = Math.max(2.0, size * 0.085)
            ctx.strokeStyle = "#294153"
            ctx.stroke()

            // Static 90-degree identity gap: same tint for every direct
            // endpoint, including measured 0/100 and inactive AH. No glow.
            if (root.identityGapVisible) {
                ctx.beginPath()
                ctx.arc(cx, cy, root.identityGapRadius, start + sweep + root.identityGapEndInset,
                    start + 2*Math.PI - root.identityGapEndInset, false)
                ctx.lineWidth = root.identityGapStrokeWidth
                ctx.strokeStyle = root.identityGapColor
                ctx.stroke()
            }

            // Paint exact angular subintervals, with the same global
            // intensity law on both sides of the achieved boundary.
            // Red replaces only the shortfall, not the unrequested arc.
            function paintInterval(from, to, color) {
                if (to <= from) return
                ctx.save()
                ctx.lineCap = "butt"
                ctx.strokeStyle = color
                const segments = Math.max(1, Math.ceil(48 * (to - from)))
                const coreWidth = Math.max(2.0, size * 0.085)
                const widths = root.directEndpoint || root.editable || root.showAchieved
                    ? [Math.max(coreWidth, size * 0.18),
                       Math.max(coreWidth, size * 0.13), coreWidth]
                    : [coreWidth]
                const weights = root.directEndpoint || root.editable || root.showAchieved ? [0.13, 0.24, 1.0] : [0.23]
                for (let pass = 0; pass < widths.length; ++pass) {
                    ctx.lineWidth = widths[pass]
                    for (let i = 0; i < segments; ++i) {
                        const a = from + (to - from) * i / segments
                        const b = from + (to - from) * (i + 1) / segments
                        // Direct endpoints encode magnitude by angle alone; never dim a
                        // small verified result or a disabled Review/Apply control.
                        ctx.globalAlpha = weights[pass] * (root.directEndpoint ? 1.0 : (a + b) / 2)
                            * (root.indicatorMode && root.breathingEnabled ? 0.28 : 1.0)
                        ctx.beginPath()
                        ctx.arc(cx, cy, r, start + sweep * a, start + sweep * b, false)
                        ctx.stroke()
                    }
                }
                ctx.restore()
            }
            if (root.pushControl) {
                paintInterval(0, amount, root.accentColor)
            } else if (root.showAchieved) {
                paintInterval(0, root.achievedFraction, root.accentColor)
                paintInterval(root.achievedFraction, root.targetFraction, "#FF4C59")
            } else {
                paintInterval(0, amount, root.accentColor)
            }

            ctx.beginPath()
            ctx.arc(cx, cy, size * 0.285, 0, 2 * Math.PI)
            if (!root.directEndpoint) {
                ctx.fillStyle = root.selectionMode && !root.selectionOn ? "#101C26" : "#132638"
                ctx.fill()
            }
            ctx.strokeStyle = root.directEndpoint ? "#263844"
                : root.selectionMode && (root.selectionOn || root.selectionMixed) ? root.accentColor : "#355064"
            ctx.lineWidth = 1.0
            ctx.stroke()

            // Previous measured score: exact position on the displayed 0..100 scale.
            // Negative or >100 raw values use the same end-stop as the live arc;
            // the tooltip retains the signed, unclamped previous value.
            if (root.previousTickVisible) {
                const angle = start + sweep * Math.max(0, Math.min(1, root.previousScore / 100.0))
                const half = Math.max(2.0, size * 0.085) / 2 + 1
                ctx.save()
                ctx.beginPath()
                ctx.moveTo(cx + Math.cos(angle)*(r-half), cy + Math.sin(angle)*(r-half))
                ctx.lineTo(cx + Math.cos(angle)*(r+half), cy + Math.sin(angle)*(r+half))
                ctx.lineCap = "butt"
                ctx.strokeStyle = "#000000"
                ctx.lineWidth = 4
                ctx.stroke()
                ctx.strokeStyle = "#FFFFFF"
                ctx.lineWidth = 2
                ctx.stroke()
                ctx.restore()
            }
            // A circular push control has no rotary pointer.
            if (!root.rotaryPointerVisible) return
            // Pointer tracks the same 270-degree arc, never a static
            // decorative mark. Preserve precise values from TextField.
            const angle = start + sweep * amount
            const ux = Math.cos(angle)
            const uy = Math.sin(angle)
            ctx.save()
            ctx.beginPath()
            const pointerInner = root.showAchieved ? 0.205 : 0.115
            const pointerOuter = root.showAchieved ? 0.285 : 0.26
            ctx.moveTo(cx + ux * size * pointerInner, cy + uy * size * pointerInner)
            ctx.lineTo(cx + ux * size * pointerOuter, cy + uy * size * pointerOuter)
            ctx.strokeStyle = root.editable ? root.accentColor : "#647987"
            ctx.lineWidth = Math.max(1.6, size * 0.065)
            ctx.lineCap = "round"
            ctx.stroke()
            ctx.restore()
        }
    }

    // Cached optical overlay. Geometry is repainted only when the
    // amount, accent or size changes, never on a breathing frame.
    Item {
        id: arcEnvelope
        anchors.fill: parent
        opacity: root.breathingArcActive ? 1 : 0
        visible: opacity > 0 && (root.indicatorMode ? root.indicatorLit : root.fraction > 0)
        Behavior on opacity { NumberAnimation { duration: 360; easing.type: Easing.InOutSine } }
        Canvas {
            id: breathingArc
            objectName: "autoMatchBreathingArc"
            anchors.fill: parent
            antialiasing: true
            opacity: root.breathingPhase * (root.prominent ? 1.0 : 0.88)
            onVisibleChanged: if (visible) requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.clearRect(0, 0, width, height)
                const amount = root.indicatorMode ? (root.indicatorLit ? 1 : 0) : root.fraction
                if (amount <= 0) return
                const size = Math.min(width, height)
                const start = Math.PI * 0.75
                const end = start + Math.PI * 1.5 * amount
                const r = size * 0.414
                ctx.lineCap = "butt"
                ctx.strokeStyle = root.accentColor
                const widths = [size * 0.15, size * 0.09, size * 0.035]
                const alpha = [0.20, 0.42, 0.96]
                for (let i=0; i<widths.length; ++i) {
                    ctx.beginPath()
                    ctx.arc(width/2, height/2, r, start, end, false)
                    ctx.lineWidth = Math.max(1, widths[i])
                    ctx.globalAlpha = alpha[i]
                    if (i===2) ctx.strokeStyle = Qt.lighter(root.accentColor, 1.6)
                    ctx.stroke()
                }
                ctx.globalAlpha = 1
            }
        }
    }

    Text {
        anchors.centerIn: parent
        objectName: "autoMatchCenterReadout"
        width: parent.width * (root.directEndpoint ? 0.76 : 0.39)
        height: parent.height * (root.directEndpoint ? 0.44 : 0.36)
        visible: !root.indicatorMode && !root.endpointGlyphVisible && (root.pushControl || root.showAchieved)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.family: "Segoe UI"
        font.weight: Font.DemiBold
        font.pixelSize: root.directEndpoint ? (root.prominent ? 16 : 13) : (root.prominent ? 11 : 9)
        fontSizeMode: Text.Fit
        minimumPixelSize: 6
        // A measured endpoint retains its domain identity in every interaction state.
        color: root.directEndpoint && root.endpointHistorical ? "#A1B5C9"
            : root.directEndpoint && root.endpointMeasured ? root.accentColor
            : root.directEndpoint && root.directVisualState === "pressed" ? "#B8C7D9"
            : root.directEndpoint && root.directVisualState === "disabled" ? "#8295A1" : "#E6EEF0"
        text: root.directEndpoint ? root.endpointDisplayText : root.selectionMode
            ? (root.endpointMeasured ? Number(root.endpointValue).toFixed(0) : (root.endpointStage.length > 0 ? "—" : (root.selectionMixed ? "·" : root.selectionOn ? "ON" : "OFF")))
            : Number(root.achievedValue).toFixed(0)
    }
        StudioIcon {
            objectName: "matchCenterVectorGlyph"
            anchors.centerIn: parent
            // Same brain footprint in AH and AM; preserve the other
            // endpoint and family icon sizing (including review trash).
            width: parent.width * (kind === "adaptive-brain" ? 0.47
                : root.endpointGlyphVisible ? 0.53 : 0.47)
            height: width
            visible: root.indicatorReviewGlyphVisible || root.endpointGlyphVisible ||
                (root.indicatorMode && root.indicatorGlyph.length > 0)
            kind: root.indicatorReviewGlyphVisible ? "remove-dsp"
                : root.indicatorMode ? root.indicatorGlyph : root.endpointGlyph
            balanceAspect: root.glyphAspect
            strokeColor: root.indicatorReviewGlyphVisible ? "#F27683" : root.accentColor
            fillColor: strokeColor
            strokeWidth: 1.1
            glowEnabled: visible && !root.indicatorReviewGlyphVisible
            opacity: root.breathingEnabled ? 0.76 + 0.24*root.breathingPhase
                : root.inputAdmitted || root.indicatorLit ? 1.0 : 0.78
        }
        Text {
            anchors.centerIn: parent
            objectName: "matchIndicatorCenterText"
            visible: root.indicatorMode && !root.indicatorReviewGlyphVisible && root.indicatorText.length > 0
            text: root.indicatorText
            color: root.accentColor
            opacity: root.indicatorLit ? 1.0 : 0.78
            font.family: "Segoe UI"
            font.weight: Font.DemiBold
            font.pixelSize: Math.max(10, Math.round(root.width * 0.24))
        }
    } // movingFace
    function indicatorInputValid() {
        return indicatorMode && !rotaryPointerVisible && !endpointMeasured
            && inputAdmitted === (indicatorReviewAdmitted || indicatorActionAdmitted)
            && activeFocusOnTab === inputAdmitted
            && knobMouse.enabled === inputAdmitted
            && knobMouse.cursorShape === (inputAdmitted ? Qt.PointingHandCursor : Qt.ArrowCursor)
    }
    function directReliefValid() {
        return directEndpoint && !rotaryPointerVisible && directSocket.visible && directSidewall.visible
            && directBevel.visible && directCap.visible
            && directSocket.width === width && directSocket.height === height
            && directBevel.width < directSocket.width
            && directCap.width < directBevel.width
            && directCap.width > width * 0.55
            && directSidewall.y > directBevel.y
            && directTravel >= 1 && directTravel <= 2
    }
    onIndicatorModeChanged: { directKeyDown = 0; dial.requestPaint(); breathingArc.requestPaint() }
    onIndicatorLitChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onSelectionModeChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onBreathingEnabledChanged: dial.requestPaint()
    onSelectionOnChanged: dial.requestPaint()
    onSelectionMixedChanged: dial.requestPaint()
    onPreviousTickVisibleChanged: dial.requestPaint()
    onPreviousScoreChanged: dial.requestPaint()
    onEndpointAvailableChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onEndpointValueChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onAchievedAvailableChanged: dial.requestPaint()
    onAchievedValueChanged: dial.requestPaint()
    onEffectiveTargetValueChanged: dial.requestPaint()
    onValueChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onAccentColorChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onEditableChanged: { if (!editable) directKeyDown = 0; dial.requestPaint() }
    onInputAdmittedChanged: if (!inputAdmitted) directKeyDown = 0
    onWidthChanged: { dial.requestPaint(); breathingArc.requestPaint() }
    onHeightChanged: { dial.requestPaint(); breathingArc.requestPaint() }

    StudioTooltipDwell {
        id: knobDwell
        anchors.fill: parent
        canShow: root.interactionHint.length > 0 && (root.editable || root.showAchieved || root.pushControl)
        interacting: knobMouse.pressed || root.directKeyDown !== 0
    }
    ToolTip.text: root.pushControl ? root.interactionHint + (root.endpointStage.length > 0
        ? "\n" + root.endpointStage + ": " + (root.endpointMeasured ? root.endpointValue.toFixed(2) + "%" : "unavailable") : "")
        + (root.previousTickVisible ? "\nPrevious measured: " + root.previousScore.toFixed(2) + "%" : "")
        : root.interactionHint + (root.showAchieved
        ? "\nAchieved (independent numerical measurement): " + root.achievedValue.toFixed(2) + "%"
          + (root.achievedScope.length > 0 ? "\n" + root.achievedScope : "")
          + "\nEffective requested target: " + root.effectiveTargetValue.toFixed(2) + "%"
          + "\nStored Amount: " + root.value.toFixed(0) + "%"
          + "\nRed arc: shortfall on the reference-proximity scale."
        : "")
    ToolTip.visible: knobDwell.ready
    ToolTip.delay: 0

    // Noninteractive indicator faces must not advertise a click affordance.
    HoverHandler {
        enabled: root.indicatorMode && !root.inputAdmitted
        cursorShape: Qt.ArrowCursor
    }

    MouseArea {
        id: knobMouse
        anchors.fill: parent
        enabled: root.inputAdmitted
        cursorShape: !root.inputAdmitted ? Qt.ArrowCursor : root.pushControl ? Qt.PointingHandCursor : Qt.SizeVerCursor
        hoverEnabled: true
        property real pressY: 0
        property real pressValue: 0
        onPressed: function(mouse) {
            pressY = mouse.y
            pressValue = root.value
            root.forceActiveFocus()
        }
        onPositionChanged: function(mouse) {
            if (pressed && !root.directEndpoint && !root.selectionMode)
                root.submit(pressValue + (pressY - mouse.y) * 0.8)
        }
        onClicked: root.activatePush()
        onWheel: function(wheel) {
            if (root.directEndpoint || root.selectionMode) { wheel.accepted = false; return }
            root.submit(root.value + (wheel.angleDelta.y >= 0 ? 1 : -1))
            wheel.accepted = true
        }
    }
}
