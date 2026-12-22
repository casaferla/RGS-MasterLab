import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "AutoHealV2SceneData.js" as SceneData

Item {
    id: root
    property real breath: 0.45
    // Real native activity flag (for example the diagnostic worker busy
    // state). Only an on-screen active entry may open selective Glow B.
    property bool dynamicActive: false
    property bool reducedMotion: false
    // Actual layout readout; projected alternative uses the same fixed
    // navigation allocation, not an invented observation or motor event.
    function viewportMetrics() {
        const navBudget = navigation.Layout.preferredHeight + tapeLayout.spacing
        const metaBudget = insightMeta.visible ? insightMeta.Layout.preferredHeight + tapeLayout.spacing : 0
        const without = flick.height + (navigation.visible ? navBudget : 0) + metaBudget
        return JSON.stringify({ width: flick.width, height: flick.height,
            navigation: navigation.visible, withoutNavigationHeight: without,
            withNavigationHeight: without-navBudget, navigationBudget: navBudget,
            metadataVisible: insightMeta.visible, metadataBudget: metaBudget })
    }
    readonly property var schemaRules: ({
        "DC-04": { state: "observation_ready", params: {"mean_fs": "FS", "sample_count": "count"} },
        "DC-05": { state: "observation_ready", params: {"bias_lower": "FS", "bias_upper": "FS"} },
        "DC-06": { state: "observation_ready", params: {"bias_lower": "FS", "bias_upper": "FS", "zero_compatible": "flag"} },
        "DC-07": { state: "diagnostic_hypothesis", params: {"grid_plans": "count", "scope_samples": "count"} },
        "DC-08": { state: "diagnostic_simulation", params: {"delta_lower": "2^-2148", "delta_upper": "2^-2148", "impact_pass": "flag"} },
        "DC-09": { state: "diagnostic_simulation", params: {"edit_peak": "FS", "edit_mean_square": "2^-2148"} },
        "DH-02": { state: "observation_ready", params: {"probe_frequency": "Hz", "probe_amplitude": "1"} },
        "DH-03": { state: "diagnostic_hypothesis", params: {"interval_low_hz": "Hz", "interval_high_hz": "Hz"} },
        "DH-04": { state: "diagnostic_simulation", params: {"center_hz": "Hz", "q_factor": "1", "depth_db": "dB"} },
        "DH-05": { state: "diagnostic_simulation", params: {"section_count": "count", "plan_count": "count"} },
        "DH-06": { state: "diagnostic_simulation", params: {"routing_code": "count", "channels": "count"} },
        "DH-07": { state: "diagnostic_simulation", params: {"region_begin": "frames", "region_end": "frames", "ramp_frames": "frames"} },
        "DH-08": { state: "diagnostic_hypothesis", params: {"epsilon_upper": "1", "score_lower": "1"} },
        "DH-09": { state: "diagnostic_hypothesis", params: {"series_profiles": "count", "alternative_sets": "count"} },
        "DH-10": { state: "observation_ready", params: {"transfer_energy": "2^-2148", "transfer_upper": "2^-2148"} },
        "DH-11": { state: "diagnostic_hypothesis", params: {"band_low_hz": "Hz", "band_high_hz": "Hz", "alternative_sets": "count"} },
        "DH-12": { state: "diagnostic_hypothesis", params: {"line_centre_hz": "Hz", "plan_count": "count"} },
        "DH-13": { state: "observation_ready", params: {"window_peak": "FS", "window_mean_square": "2^-2148"} },
        "DH-14": { state: "diagnostic_hypothesis", params: {"bank_count": "count", "ordinal_count": "count"} },
        "DH-15": { state: "diagnostic_hypothesis", params: {"winner_upper": "1", "pruned_count": "count"} },
        "DH-16": { state: "observation_ready", params: {"used_work_units": "count", "cap_work_units": "count"} },
        "DH-17": { state: "diagnostic_simulation", params: {"kernel_output_peak": "FS", "kernel_sections": "count"} },
        "DH-18": { state: "diagnostic_simulation", params: {"crop_frames": "frames", "full_origin_frames": "frames", "exact_match": "flag"} },
        "CL-02": { state: "observation_ready", params: {"region_begin": "frames", "region_end": "frames", "context_frames": "frames"} },
        "CL-03": { state: "diagnostic_hypothesis", params: {"coefficient_count": "count", "prediction_frames": "frames"} },
        "CL-04": { state: "diagnostic_simulation", params: {"fusion_samples": "frames", "fusion_peak": "FS"} },
        "CL-05": { state: "diagnostic_simulation", params: {"prediction_frames": "frames", "guard_peak_pass": "flag"} },
        "CL-06": { state: "diagnostic_simulation", params: {"amount_percent": "%", "blended_peak": "FS"} },
        "CL-07": { state: "observation_ready", params: {"envelope_low": "FS", "envelope_high": "FS"} },
        "CL-09": { state: "diagnostic_simulation", params: {"actual_peak": "FS", "global_peak": "FS", "impact_pass": "flag"} },
        "CL-10": { state: "diagnostic_hypothesis", params: {"centered_order": "count", "reflection_count": "count"} },
        "CL-11": { state: "observation_ready", params: {"prediction_peak": "FS", "peak_bound": "FS", "peak_pass": "flag"} },
        "CL-12": { state: "diagnostic_simulation", params: {"prediction_frames": "frames", "missing_endpoint": "flag"} },
        "CL-13": { state: "observation_ready", params: {"hermite_peak": "FS", "energy_pass": "flag"} },
        "CL-14": { state: "observation_ready", params: {"rail_lower": "FS", "rail_upper": "FS", "forced_samples": "count"} },
        "CL-15": { state: "observation_ready", params: {"global_edit_peak": "FS", "component_count": "count"} },
        "NO-01": { state: "observation_ready", params: {"window_frames": "frames", "hop_frames": "frames"} },
        "NO-02": { state: "diagnostic_hypothesis", params: {"planned_profiles": "count", "planned_bins": "count"} },
        "NO-03": { state: "observation_ready", params: {"profile_bins": "count", "profile_sum": "1"} },
        "NO-04": { state: "diagnostic_simulation", params: {"amplitude_gain": "1", "bin_energy": "1"} },
        "NO-05": { state: "diagnostic_simulation", params: {"cosine_weight": "1", "bin_hz": "Hz"} },
        "NO-06": { state: "diagnostic_simulation", params: {"crop_samples": "frames", "changed_samples": "count"} },
        "NO-07": { state: "observation_ready", params: {"energy_lower": "2^-2148", "energy_upper": "2^-2148"} },
        "NO-08": { state: "observation_ready", params: {"transfer_lower": "2^-2148", "transfer_upper": "2^-2148"} },
        "NO-09": { state: "diagnostic_hypothesis", params: {"candidate_count": "count", "alpha": "1"} },
        "NO-10": { state: "observation_ready", params: {"score_lower": "2^-2148", "score_upper": "2^-2148"} },
        "NO-11": { state: "diagnostic_hypothesis", params: {"selection_status": "count", "receipt_count": "count"} },
        "NO-12": { state: "observation_ready", params: {"global_peak": "FS", "window_count": "count"} },
        "NO-13": { state: "observation_ready", params: {"mid_energy": "2^-2148", "side_energy": "2^-2148"} },
        "NO-14": { state: "observation_ready", params: {"canonical_hop": "frames", "last_grid_index": "count"} },
        "NO-15": { state: "diagnostic_simulation", params: {"neutral_identity": "flag", "neutral_samples": "frames"} },
        "IM-02": { state: "diagnostic_hypothesis", params: {"hypotheses": "count", "alternative_plans": "count"} },
        "IM-03": { state: "observation_ready", params: {"protected_overlap": "count", "eligible_count": "count"} },
        "IM-04": { state: "diagnostic_hypothesis", params: {"coefficient_count": "count", "rcond": "1"} },
        "IM-05": { state: "observation_ready", params: {"component_count": "count", "component_span": "frames"} },
        "IM-06": { state: "diagnostic_simulation", params: {"singleton_components": "count", "changed_samples": "count"} },
        "IM-07": { state: "diagnostic_simulation", params: {"selected_samples": "count", "outside_preserved": "flag"} },
        "IM-08": { state: "diagnostic_hypothesis", params: {"hypothesis_sets": "count", "expanded_plans": "count"} },
        "IM-09": { state: "observation_ready", params: {"score_lower": "2^-2148", "score_upper": "2^-2148", "score_denominator": "count"} },
        "IM-10": { state: "observation_ready", params: {"augmented_rows": "count", "coefficient_count": "count"} },
        "DC-10": { state: "diagnostic_simulation", params: {"route_code": "count", "review_state_code": "count", "stage_predicate": "flag"} },
        "DC-11": { state: "diagnostic_simulation", params: {"crop_frames": "frames", "common_gain": "1", "pair_peak": "FS"} },
        "CL-08": { state: "diagnostic_simulation", params: {"context_status": "count", "blocked_stage": "count", "full_strict": "flag"} },
        "CL-16": { state: "observation_ready", params: {"effective_frames": "frames", "materialized": "flag", "rational_floor": "flag"} },
        "DC-03": { state: "contextual", params: {} },
        "CA-01": { state: "contextual", params: {} },
        "CA-02": { state: "contextual", params: {} },
        "CA-03": { state: "contextual", params: {} },
        "CA-04": { state: "contextual", params: {} },
        "CA-05": { state: "contextual", params: {} },
        "CA-06": { state: "contextual", params: {} },
        "CA-07": { state: "contextual", params: {} },
        "CA-08": { state: "contextual", params: {} },
        "CA-09": { state: "contextual", params: {} },
        "CA-10": { state: "contextual", params: {} }
    })

    property string primaryKey: ""
    property bool contextAvailable: false
    // Native-required mode never falls back to the legacy key-only diagrams.
    property bool nativeRequired: false
    // Optional strict expected identities supplied by a native owner/test.
    property string expectedOwnerKey: ""
    property string expectedInstanceKey: ""
    property string expectedRevisionKey: ""
    property color accent: "#F4A340"
    property color secondary: "#8A97A3"
    // Optional AH-02 native snapshot map. When absent, the legacy v1.5
    // fallback is used only until a projection has ever been supplied and
    // never when nativeRequired is true. Revoked/stale projections withhold.
    property var projection: null
    property bool projectionSeen: false
    onProjectionChanged: {
        if (projection !== null && projection !== undefined) projectionSeen = true
        resetTape()
    }
    readonly property bool hasProjection: projection !== null && typeof projection === "object"
    readonly property bool withheld: projectionProblem.length > 0
    readonly property bool legacyAllowed: !nativeRequired && !projectionSeen
        && !hasProjection && primaryKey.length > 0
    readonly property string projectedSchemaId: hasProjection
        && typeof projection.schemaId === "string" ? projection.schemaId : ""
    readonly property string projectedKey: hasProjection ? projectedSchemaId
        : legacyAllowed ? primaryKey : (withheld ? "UNAVAILABLE" : "")
    readonly property string projectedState: hasProjection
        && typeof projection.state === "string" ? projection.state : ""
    function isArrayLike(value) {
        return value !== null && value !== undefined
            && typeof value === "object"
            && typeof value.length === "number"
            && Number.isInteger(value.length) && value.length >= 0
    }
    function isPositiveDecimal(value) {
        if (typeof value !== "string" || value.length === 0) return false
        let nonzero = false
        for (let i = 0; i < value.length; ++i) {
            const c = value.charCodeAt(i)
            if (c < 48 || c > 57) return false
            if (c !== 48) nonzero = true
        }
        return nonzero
    }
    function validOwnerKey(value) {
        if (typeof value !== "string") return false
        const parts = value.split(":")
        return parts.length === 2 && isPositiveDecimal(parts[0]) && isPositiveDecimal(parts[1])
    }
    function knownState(state) {
        return ["unavailable", "observation_pending", "observation_ready",
            "detected", "proposed", "review_only", "applied", "verification",
            "bypassed", "historical", "review_vetoed", "review_restored",
            "rejected", "abstained", "diagnostic_hypothesis",
            "diagnostic_simulation", "contextual"].indexOf(state) >= 0
    }
    function stateAllowed(state, schema) {
        if (!knownState(state)) return false
        if (schemaRules[schema] !== undefined)
            return state === schemaRules[schema].state
        if (state === "applied") return schema === "DC-02"
        if (state === "observation_ready" || state === "detected" || state === "verification")
            return schema !== "DC-02"
        if (state === "observation_pending")
            return schema === "DC-01" || schema === "DH-01"
        return true
    }
    function schemaUnitAllowed(schema, row) {
        if (!row || typeof row.name !== "string" || typeof row.unit !== "string") return false
        const channelOk = row.channel === "C" || row.channel === "L" || row.channel === "R"
        if (!channelOk) return false
        if (schemaRules[schema] !== undefined) {
            const params = schemaRules[schema].params
            return Object.prototype.hasOwnProperty.call(params, row.name)
                && params[row.name] === row.unit
        }
        if (schema === "DC-01") return row.name === "dc_mean" && row.unit === "FS"
        if (schema === "DC-02") return row.name === "stored_offset" && row.unit === "FS"
        if (schema === "DH-01") {
            if (row.name === "requested_hz" || row.name === "measured_bin_hz")
                return row.unit === "Hz"
            return row.name === "one_sided_psd" && row.unit === "FS^2/Hz"
        }
        if (schema === "CL-01") {
            if (row.name === "plateau_value") return row.unit === "FS"
            return row.name === "plateau_frames" && row.unit === "frames"
        }
        if (schema === "IM-01") return row.name === "curvature_peak" && row.unit === "1"
        return false
    }
    function projectionParametersValid() {
        if (!hasProjection) return false
        const p = projection.parameters
        if (!isArrayLike(p)) return false
        if (projectedState === "observation_pending" || projectedState === "unavailable"
            || projectedState === "contextual")
            return p.length === 0
        if (p.length === 0) return false
        const names = []
        for (let i = 0; i < p.length; ++i) {
            const row = p[i]
            if (!row || typeof row.value !== "number" || !Number.isFinite(row.value)
                || row.finite === false || !schemaUnitAllowed(projectedSchemaId, row))
                return false
            names.push(row.name)
        }
        if (projectedSchemaId === "CL-01")
            return names.indexOf("plateau_value") >= 0 && names.indexOf("plateau_frames") >= 0
        if (projectedSchemaId === "DH-01")
            return names.indexOf("requested_hz") >= 0 && names.indexOf("measured_bin_hz") >= 0
                && names.indexOf("one_sided_psd") >= 0
        if (schemaRules[projectedSchemaId] !== undefined) {
            const params = schemaRules[projectedSchemaId].params
            for (const name in params)
                if (names.indexOf(name) < 0) return false
        }
        return true
    }
    function projectionIntervalValid() {
        if (!hasProjection) return false
        const active = projectedState !== "observation_pending"
            && projectedState !== "unavailable"
        if (!active) return projection.interval === undefined || projection.interval === null
        const i = projection.interval
        if (!i || typeof i !== "object") return false
        if (typeof i.first !== "number" || typeof i.end !== "number"
            || !Number.isFinite(i.first) || !Number.isFinite(i.end)
            || !Number.isInteger(i.first) || !Number.isInteger(i.end)
            || i.first < 0 || i.first >= i.end) return false
        if (typeof i.channelMask !== "number" || !Number.isInteger(i.channelMask)
            || i.channelMask <= 0 || i.channelMask > 3) return false
        if (projection.parameters.length === 0)
            return projectedState === "contextual"
                && i.channelMask >= 1 && i.channelMask <= 3
        let seen = 0
        for (let k = 0; k < projection.parameters.length; ++k) {
            const channel = projection.parameters[k].channel
            if (channel === "C" || channel === "L") seen |= 1
            else if (channel === "R") seen |= 2
            else return false
        }
        return seen !== 0 && seen === i.channelMask
    }
    readonly property string projectionProblem: {
        if (!hasProjection)
            return projectionSeen ? "revoked" : nativeRequired ? "missing" : ""
        if (projection.stale === true) return "stale"
        if (projection.revoked === true) return "revoked"
        if (primaryKey.length === 0 || projectedSchemaId !== primaryKey) return "schema"
        if (typeof projection.diagramId !== "string" || projection.diagramId !== projectedSchemaId)
            return "schema"
        if (!validOwnerKey(projection.ownerKey)) return "owner"
        if (!isPositiveDecimal(projection.instanceKey) || !isPositiveDecimal(projection.revisionKey))
            return "identity"
        if (expectedOwnerKey.length > 0 && projection.ownerKey !== expectedOwnerKey) return "owner"
        if (expectedInstanceKey.length > 0 && projection.instanceKey !== expectedInstanceKey)
            return "instance"
        if (expectedRevisionKey.length > 0 && projection.revisionKey !== expectedRevisionKey)
            return "revision"
        if (!stateAllowed(projectedState, projectedSchemaId)) return "state"
        if (projectedState === "applied") {
            if (projectedSchemaId !== "DC-02" || projection.repairApplied !== true
                || projection.interventionCode !== "stored-dc") return "applied"
        } else {
            if (projection.repairApplied === true) return "repair"
            if (projectedSchemaId === "DC-02") {
                if (projection.interventionCode !== undefined
                    && projection.interventionCode !== ""
                    && projection.interventionCode !== "stored-dc") return "repair"
            } else if (projection.interventionCode !== undefined
                && projection.interventionCode !== "") return "repair"
        }
        if (!projectionParametersValid()) return "parameters"
        if (!projectionIntervalValid()) return "interval"
        if (projection.diagramAsset !== undefined
            && projection.diagramAsset !== projectedSchemaId) return "asset"
        return ""
    }
    readonly property bool projectionValid: hasProjection && !withheld
    readonly property bool projectionReady: hasProjection && projectionValid
        && projectedState !== "unavailable"
    readonly property bool projectionPending: projectedState === "observation_pending"
    readonly property bool useExtendedAsset: width >= 500 && height >= 250
    // Legacy v1.5 plates remain unchanged for DC-01/DH-01 verified paths;
    // every other admitted schema uses the dynamic layered v2 renderer.
    readonly property string dynamicSchemaKey: hasProjection ? projectedSchemaId
        : legacyAllowed ? primaryKey : ""
    readonly property bool dynamicV2Schema: SceneData.has(dynamicSchemaKey)
        && dynamicSchemaKey !== "DC-01" && dynamicSchemaKey !== "DH-01"
    readonly property var dynamicSchemaRecord: SceneData.schema(dynamicSchemaKey)
    readonly property string dynamicTitle: dynamicSchemaRecord
        ? dynamicSchemaRecord.title : ""
    readonly property string dynamicCode: dynamicSchemaRecord
        ? dynamicSchemaRecord.code : ""
    readonly property bool primaryOnScreen: currentPage === (contextRequested ? 1 : 0)
    function assetFor(schema) {
        if (schema === "DH-01") return "../resources/autoheal/v1.5/DH-01.svg"
        if (schema === "DC-01") return "../resources/autoheal/v1.5/DC-01.svg"
        if (schemaRules[schema] !== undefined)
            return useExtendedAsset
                ? "qrc:/rgsml/autoheal/v2/" + schema + "_511x326.svg"
                : "qrc:/rgsml/autoheal/v2/" + schema + "_413x168.svg"
        if (schema === "CL-01") return useExtendedAsset
            ? "qrc:/rgsml/autoheal/v2/CL-01_511x326.svg"
            : "qrc:/rgsml/autoheal/v2/CL-01_413x168.svg"
        if (schema === "IM-01") return useExtendedAsset
            ? "qrc:/rgsml/autoheal/v2/IM-01_511x326.svg"
            : "qrc:/rgsml/autoheal/v2/IM-01_413x168.svg"
        if (schema === "DC-02") return useExtendedAsset
            ? "qrc:/rgsml/autoheal/v2/DC-02_511x326_body.svg"
            : "qrc:/rgsml/autoheal/v2/DC-02_413x168_body.svg"
        return ""
    }
    readonly property string primaryAsset: !hasProjection
        ? (legacyAllowed ? assetFor(primaryKey) : "")
        : !projectionValid ? ""
        : assetFor(projectedSchemaId)
    readonly property bool diagramExpected: hasProjection
        ? projectionReady && primaryAsset.length > 0
        : legacyAllowed && primaryAsset.length > 0
    readonly property bool contextRequested: contextAvailable
        && projectedKey === "DC-01" && (hasProjection ? !projectionPending && !withheld : true)
    readonly property int pageCount: (projectedKey.length === 0 && !withheld) ? 0
        : (contextRequested ? 2 : 1)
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
        case "diagnostic_hypothesis": return "DIAGNOSTIC HYPOTHESIS"
        case "diagnostic_simulation": return "DIAGNOSTIC SIMULATION"
        case "contextual": return "CONTEXT · NOT AN EVENT"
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
        if (withheld) {
            if (projectionProblem === "parameters" || projectionProblem === "interval")
                return "Invalid native parameter"
            if (projectionProblem === "stale" || projectionProblem === "revoked")
                return "No longer current"
            return "Withheld"
        }
        if (projectedState === "observation_pending") return "No measured value"
        if (projectedState === "contextual") return "Conceptual contract · not an executed event"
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
        if (withheld) {
            if (!hasProjection) return projectionProblem === "revoked"
                ? "Revoked · withheld" : "Unavailable · no current native projection"
            if (projectionProblem === "stale") return "Stale · withheld"
            if (projectionProblem === "revoked") return "Revoked · withheld"
            if (projectionProblem === "parameters" || projectionProblem === "interval")
                return "Unavailable · invalid native parameter"
            return "Unavailable · invalid native projection"
        }
        if (pageCount === 0) return "No current mathematical operation"
        if (hasProjection && projectedState === "unavailable") return "Unavailable"
        if (hasProjection && projectionReady && primaryAsset.length === 0)
            return "Unavailable · schema not admitted"
        return "Diagram unavailable"
    }
    readonly property string projectionBadge: {
        if (withheld) {
            if (!hasProjection) return projectionProblem === "revoked"
                ? "REVOKED · WITHHELD" : "UNAVAILABLE · NO CURRENT PROJECTION"
            if (projectionProblem === "stale") return "STALE · WITHHELD"
            if (projectionProblem === "revoked") return "REVOKED · WITHHELD"
            if (projectionProblem === "parameters" || projectionProblem === "interval")
                return "UNAVAILABLE · INVALID PARAMETER"
            return "UNAVAILABLE · INVALID PROJECTION"
        }
        return hasProjection ? stateLabel(projectedState) : ""
    }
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
        else currentPage = 0
    }
    onPrimaryKeyChanged: resetTape()
    onNativeRequiredChanged: resetTape()
    onExpectedOwnerKeyChanged: resetTape()
    onExpectedInstanceKeyChanged: resetTape()
    onExpectedRevisionKeyChanged: resetTape()
    onContextAvailableChanged: resetTape()
    onProjectionProblemChanged: resetTape()
    onPageCountChanged: if (currentPage >= Math.max(1, pageCount)) currentPage = 0
    Component.onCompleted: { initialized = true; resetTape() }
    function verifyLayout() {
        const metaVisible = insightMeta.visible
        const ok = flick.width > 0 && flick.height > 0
            && currentPage >= 0 && currentPage < Math.max(1,pageCount)
            && Math.abs(primary.width-flick.width)<0.5
            && Math.abs(context.width-flick.width)<0.5
            && navigation.visible === (pageCount > 1)
            && (!navigation.visible || navigation.y + navigation.height <= (metaVisible
                ? insightMeta.y - tapeLayout.spacing + 0.5 : height + 0.5))
            && (!metaVisible || (insightMeta.x >= -0.5
                && insightMeta.x + insightMeta.width <= width + 0.5
                && insightMeta.y >= flick.y + flick.height + tapeLayout.spacing - 0.5
                && insightMeta.y + insightMeta.height <= height + 0.5
                && insightMeta.width > 0 && insightMeta.height > 0
                && stateBadge.x >= -0.5 && stateBadge.width > 0
                && stateBadge.x + stateBadge.width <= insightMeta.width + 0.5
                && parametersLabel.x >= stateBadge.x + stateBadge.width - 0.5
                && parametersLabel.x + parametersLabel.width <= insightMeta.width + 0.5))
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
            // The legacy v1.5 Image remains only for preserved DC-01/DH-01
            // paths. All other admitted schemas render dynamically through the
            // shared AutoHealDiagram shell and layered vector scene.
            Item {
                id: primary
                objectName: "autoHealMathInsightDiagram"
                property url source: root.primaryAsset
                property real slot: root.contextRequested ? 1 : 0
                readonly property bool legacyReady: legacyImage.status === Image.Ready
                readonly property bool ready: root.dynamicV2Schema
                    ? root.diagramExpected && root.dynamicSchemaRecord !== null
                    : legacyReady
                Behavior on slot {
                    enabled: root.initialized && root.contextRequested
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                x: slot*flick.width
                y: 0
                width: flick.width
                height: flick.height
                clip: true
                visible: root.diagramExpected && ready
                Accessible.name: root.hasProjection
                    ? (root.projectedKey + " " + root.projectionBadge)
                    : (root.primaryKey === "DH-01"
                        ? "Conceptual Hann-weighted diagnostic projection"
                        : "Conceptual arithmetic mean per channel")
                Image {
                    id: legacyImage
                    objectName: "autoHealMathInsightLegacyImage"
                    anchors.fill: parent
                    visible: !root.dynamicV2Schema && status === Image.Ready
                    fillMode: Image.PreserveAspectFit
                    sourceSize.width: Math.max(1, Math.ceil(width))
                    sourceSize.height: Math.max(1, Math.ceil(height))
                    source: root.dynamicV2Schema ? "" : root.primaryAsset
                }
                AutoHealDiagram {
                    id: dynamicDiagram
                    objectName: "autoHealMathInsightDynamicDiagram"
                    anchors.fill: parent
                    visible: root.dynamicV2Schema && root.diagramExpected
                    diagramId: root.dynamicSchemaKey
                    titleText: root.dynamicTitle
                    codeText: root.dynamicCode
                    diagramState: root.projectedState
                    interventionCode: root.projectedState === "applied"
                        && typeof root.projection.interventionCode === "string"
                        ? root.projection.interventionCode : ""
                    breath: root.breath
                    dynamicActive: root.dynamicActive && root.visible
                        && root.primaryOnScreen
                    reducedMotion: root.reducedMotion
                    accent: root.accent
                    reviewEligible: false
                }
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
        // Fixed compact metadata strip as a real layout child: its height is
        // reserved and never overlaid on the diagram viewport. It reports
        // explicit state/actual parameters; pending has no fabricated value.
        Rectangle {
            id: insightMeta
            objectName: "autoHealMathInsightMeta"
            visible: root.pageCount > 0 && (root.hasProjection || root.withheld)
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 18 : 0
            Layout.minimumHeight: visible ? 18 : 0
            Layout.maximumHeight: visible ? 18 : 0
            color: "#D90B1622"
            border.color: "#2A3947"
            border.width: 1
            radius: 2
            clip: true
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
                color: root.withheld ? "#FF657C"
                    : root.projectedState === "applied" ? "#66E5AD"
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
}
