// AH-02 standalone native qualification for the 80-schema Math Insight
// inventory and presentation projection. No Qt, no DSP mutation, no PCM or
// productive admission. Run with C++20 warnings-as-errors.
#include "../../../app/src/internal/ah_math_insight_presentation.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <set>
#include <string>
#include <vector>

using namespace rgsml::app::ah_insight;

namespace {
int checks = 0;
bool failed = false;
void check(bool condition, const char* label) {
    ++checks;
    if (!condition) {
        failed = true;
        std::fprintf(stderr, "FAIL %s\n", label);
    }
}
template<class T>
void check_eq(const T& actual, const T& expected, const char* label) {
    ++checks;
    if (!(actual == expected)) {
        failed = true;
        std::fprintf(stderr, "FAIL %s\n", label);
    }
}
std::size_t count_class(SchemaClassification c) {
    std::size_t n = 0;
    for (const auto& entry : kSchemas) if (entry.classification == c) ++n;
    return n;
}
void inventory_and_classification() {
    check_eq(schema_count(), std::size_t{80}, "inventory 80");
    std::set<std::string> ids;
    for (const auto& entry : kSchemas) {
        check(entry.id && *entry.id, "schema id nonempty");
        ids.insert(entry.id);
        check(entry.family && *entry.family, "family present");
        check(entry.phase && *entry.phase, "phase present");
        check(entry.meaning && *entry.meaning, "meaning present");
        check(entry.limit && *entry.limit, "limit present");
        check(entry.detector && *entry.detector, "detector present");
        check(entry.native_operation && *entry.native_operation, "operation present");
        check(entry.observation_state && *entry.observation_state, "state present");
        check(entry.parameter_source && *entry.parameter_source, "parameter source present");
        check(entry.selection_condition && *entry.selection_condition, "selection condition present");
        check(entry.asset_compact && *entry.asset_compact, "compact asset present");
        check(entry.asset_extended && *entry.asset_extended, "extended asset present");
        check(entry.rationale && *entry.rationale, "rationale present");
        check(entry.schema_test && *entry.schema_test, "test present");
        check(find_schema(entry.id) == &entry, "find_schema exact");
    }
    check_eq(ids.size(), std::size_t{80}, "80 unique ids");
    check_eq(count_class(SchemaClassification::verified), std::size_t{3}, "verified count");
    check_eq(count_class(SchemaClassification::implementable), std::size_t{62}, "implementable count");
    check_eq(count_class(SchemaClassification::blocked), std::size_t{4}, "blocked count");
    check_eq(count_class(SchemaClassification::not_applicable), std::size_t{11}, "n/a count");
    check(find_schema("DC-01") && find_schema("DC-01")->classification == SchemaClassification::verified,
        "DC-01 verified");
    check(find_schema("DC-02") && find_schema("DC-02")->classification == SchemaClassification::verified,
        "DC-02 verified");
    check(find_schema("DH-01") && find_schema("DH-01")->classification == SchemaClassification::verified,
        "DH-01 verified");
    check(find_schema("DC-03") && find_schema("DC-03")->classification == SchemaClassification::not_applicable,
        "DC-03 contextual n/a");
    check(find_schema("CL-08") && find_schema("CL-08")->classification == SchemaClassification::blocked,
        "CL-08 blocked");
    check(find_schema("DOES-NOT-EXIST") == nullptr, "unknown schema refused");
    check(verified_binding("DC-01") && verified_binding("DC-02") && verified_binding("DH-01"),
        "only verified bindings");
    check(verified_binding("DC-03") == nullptr && verified_binding("CL-08") == nullptr,
        "non-verified binding absent");
}

void dc01_observation_association() {
    const RunKey owner{7, 11};
    DcObservationInput pending;
    pending.owner = owner; pending.instance = 4; pending.revision = 2; pending.pending = true;
    const auto p = make_dc_observation(pending);
    check(p.has_value(), "DC-01 pending valid");
    check(p && p->state == InsightState::observation_pending, "DC-01 pending state");
    check(p && p->parameters.empty() && !p->interval && !p->repair_applied,
        "DC-01 pending has no fake values/interval/repair");
    check(p && p->mapping == Mapping{"DC-01", ""}, "DC-01 observation mapping");
    check(p && validate_snapshot(*p).empty(), "DC-01 pending validates");

    DcObservationInput ready;
    ready.owner = owner; ready.instance = 4; ready.revision = 3;
    ready.channel_count = 2;
    ready.means_fs = {0.125, -0.5};
    ready.first = 100; ready.end = 200;
    const auto r = make_dc_observation(ready);
    check(r.has_value(), "DC-01 ready valid");
    check(r && r->state == InsightState::observation_ready, "DC-01 ready state");
    check(r && r->parameters.size() == 2, "DC-01 two channel parameters");
    check(r && r->parameters[0].name == "dc_mean" && r->parameters[0].channel == "L" &&
        r->parameters[0].value == 0.125 && r->parameters[0].unit == ParameterUnit::normalized_fs &&
        r->parameters[0].finite, "DC-01 actual L value/unit");
    check(r && r->parameters[1].channel == "R" && r->parameters[1].value == -0.5,
        "DC-01 actual R value/unit");
    check(r && !r->repair_applied && r->interval &&
        r->interval->first == 100 && r->interval->end == 200 && r->interval->channel_mask == 3,
        "DC-01 half-open interval/channel mask");
    check(r && validate_snapshot(*r).empty(), "DC-01 ready validates");

    auto bad = ready;
    bad.means_fs[1] = std::numeric_limits<double>::quiet_NaN();
    check(!make_dc_observation(bad).has_value(), "DC-01 NaN refused");
    bad = ready; bad.means_fs[0] = std::numeric_limits<double>::infinity();
    check(!make_dc_observation(bad).has_value(), "DC-01 infinity refused");
    bad = ready; bad.means_fs[1].reset();
    check(!make_dc_observation(bad).has_value(), "DC-01 missing channel refused");
    bad = ready; bad.end = bad.first;
    check(!make_dc_observation(bad).has_value(), "DC-01 empty interval refused");
    bad = ready; bad.channel_count = 0;
    check(!make_dc_observation(bad).has_value(), "DC-01 zero channels refused");
    bad = ready; bad.first = 0; bad.end = (std::numeric_limits<Id>::max)();
    check(make_dc_observation(bad).has_value(), "DC-01 long interval accepted");
    bad.first = 99; bad.end = 100;
    check(make_dc_observation(bad).has_value(), "DC-01 short one-frame interval accepted");

    // Observation builder cannot manufacture a repair or another schema.
    auto forged = *r;
    forged.repair_applied = true;
    check(validate_snapshot(forged) == "repair_state_mismatch", "DC-01 forged repair refused");
    forged = *r; forged.state = InsightState::applied; forged.repair_applied = true;
    check(validate_snapshot(forged) == "applied_requires_committed_receipt", "DC-01 cannot become applied");
    forged = *r; forged.mapping = {"DC-02", "stored-dc"};
    check(validate_snapshot(forged) == "mapping_mismatch", "DC-01 wrong mapping refused");
    forged = *r; forged.parameters.front().value = std::numeric_limits<double>::infinity();
    check(validate_snapshot(forged) == "invalid_parameter", "DC-01 nonfinite snapshot refused");
}

void dh01_observation_association() {
    const RunKey owner{9, 3};
    DehumH1ObservationInput pending;
    pending.owner = owner; pending.instance = 5; pending.revision = 1; pending.pending = true;
    const auto p = make_dehum_h1_observation(pending);
    check(p.has_value() && p->state == InsightState::observation_pending &&
        p->parameters.empty() && !p->interval, "DH-01 pending explicit without fake PSD");

    DehumH1ObservationInput ready;
    ready.owner = owner; ready.instance = 5; ready.revision = 2;
    ready.absolute_begin = 4096; ready.frame_count = 1024;
    ready.sample_rate_hz = 48000.0; ready.bin_spacing_hz = 48000.0 / 256.0;
    ready.channels = {
        DehumH1ChannelInput{{{50.0, 50.0, 0.25}, {60.0, 60.0, 1.5}}},
        DehumH1ChannelInput{{{50.0, 50.0, 0.125}, {60.0, 60.0, 0.75}}}
    };
    const auto r = make_dehum_h1_observation(ready);
    check(r.has_value(), "DH-01 ready valid");
    check(r && r->state == InsightState::observation_ready && !r->repair_applied,
        "DH-01 observation only");
    check(r && r->parameters.size() == 12, "DH-01 actual two bins x 3 x 2 channels");
    check(r && r->parameters[0].name == "requested_hz" &&
        r->parameters[0].unit == ParameterUnit::hertz && r->parameters[0].channel == "L" &&
        r->parameters[0].value == 50.0, "DH-01 requested Hz unit");
    check(r && r->parameters[2].name == "one_sided_psd" &&
        r->parameters[2].unit == ParameterUnit::fs2_per_hz && r->parameters[2].value == 0.25,
        "DH-01 PSD unit");
    check(r && r->interval && r->interval->first == 4096 &&
        r->interval->end == 5120 && r->interval->channel_mask == 3,
        "DH-01 source frame support/channel mask");
    check(r && validate_snapshot(*r).empty(), "DH-01 ready validates");

    auto bad = ready;
    bad.channels[0].bins[1].one_sided_psd = -1.0;
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 negative PSD refused");
    bad = ready; bad.channels[0].bins[0].requested_hz = std::numeric_limits<double>::quiet_NaN();
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 NaN frequency refused");
    bad = ready; bad.channels[0].bins[0].one_sided_psd = std::numeric_limits<double>::infinity();
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 infinite PSD refused");
    bad = ready; bad.bin_spacing_hz = 0.0;
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 zero spacing refused");
    bad = ready; bad.frame_count = 0;
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 zero frames refused");
    bad = ready; bad.absolute_begin = (std::numeric_limits<Id>::max)() - 1; bad.frame_count = 10;
    check(!make_dehum_h1_observation(bad).has_value(), "DH-01 frame overflow refused");
    bad = ready; bad.absolute_begin = 0; bad.frame_count = 1;
    check(make_dehum_h1_observation(bad).has_value(), "DH-01 short support accepted");
    bad.absolute_begin = 1; bad.frame_count = 1000000;
    check(make_dehum_h1_observation(bad).has_value(), "DH-01 long support accepted");
    bad = ready; bad.channels.pop_back();
    check(make_dehum_h1_observation(bad).has_value(), "DH-01 mono channel accepted");
}

void dc02_applied_association() {
    DcAppliedInput in;
    in.owner = {13, 2}; in.instance = 21; in.revision = 4;
    in.channel_count = 2;
    in.stored_offset_fs = {0.25, -0.125};
    in.changed_samples = {true, true};
    in.first = 5; in.end = 9;
    in.actual_committed_receipt = true;
    const auto valid = make_dc_applied(in);
    check(valid.has_value(), "DC-02 applied valid");
    check(valid && valid->state == InsightState::applied && valid->repair_applied,
        "DC-02 applied only state");
    check(valid && valid->mapping == Mapping{"DC-02", "stored-dc"},
        "DC-02 exact mapping preserved");
    check(valid && valid->parameters.size() == 2 &&
        valid->parameters[0].value == 0.25 && valid->parameters[0].unit == ParameterUnit::normalized_fs &&
        valid->interval && valid->interval->channel_mask == 3 &&
        valid->interval->first == 5 && valid->interval->end == 9,
        "DC-02 actual offset/channel/interval");
    check(valid && validate_snapshot(*valid).empty(), "DC-02 applied validates");

    DcAppliedInput noReceipt = in; noReceipt.actual_committed_receipt = false;
    check(!make_dc_applied(noReceipt).has_value(), "DC-02 no receipt cannot apply");
    DcAppliedInput zero = in; zero.stored_offset_fs = {0.0, 0.0}; zero.changed_samples = {false, false};
    check(!make_dc_applied(zero).has_value(), "DC-02 zero offset not an applied intervention");
    DcAppliedInput mismatch = in; mismatch.changed_samples = {true, false};
    check(!make_dc_applied(mismatch).has_value(), "DC-02 changed-sample mismatch refused");
    DcAppliedInput nonfinite = in; nonfinite.stored_offset_fs[0] = std::numeric_limits<double>::infinity();
    check(!make_dc_applied(nonfinite).has_value(), "DC-02 nonfinite offset refused");
    DcAppliedInput badInterval = in; badInterval.end = badInterval.first;
    check(!make_dc_applied(badInterval).has_value(), "DC-02 empty interval refused");
    DcAppliedInput stale = in; stale.stale = true;
    const auto staleSnapshot = make_dc_applied(stale);
    check(staleSnapshot.has_value() && !is_live(*staleSnapshot), "DC-02 stale not live");
    DcAppliedInput mono = in;
    mono.channel_count = 1; mono.stored_offset_fs = {0.5, 0.0}; mono.changed_samples = {true, false};
    const auto monoSnapshot = make_dc_applied(mono);
    check(monoSnapshot.has_value() && monoSnapshot->interval &&
        monoSnapshot->interval->channel_mask == 1, "DC-02 mono actual channel mask");

    auto forged = *valid;
    forged.repair_applied = false;
    check(validate_snapshot(forged) == "repair_state_mismatch", "DC-02 applied must claim repair");
    forged = *valid; forged.state = InsightState::review_only; forged.repair_applied = false;
    check(validate_snapshot(forged).empty(), "review_only distinct state allowed without repair");
    forged = *valid; forged.state = InsightState::bypassed; forged.repair_applied = false;
    check(validate_snapshot(forged).empty(), "bypass distinct state allowed without repair");
    forged = *valid; forged.state = InsightState::review_vetoed; forged.repair_applied = false;
    check(validate_snapshot(forged).empty(), "review veto distinct state allowed");
    forged = *valid; forged.state = InsightState::review_restored;
    check(validate_snapshot(forged) == "repair_state_mismatch",
        "review restore not a new execution");
    forged.repair_applied = false;
    check(validate_snapshot(forged).empty(), "review restored distinct historical state");
    forged = *valid; forged.state = InsightState::observation_ready; forged.repair_applied = false;
    check(validate_snapshot(forged) == "observation_mapping_only",
        "DC-02 receipt not observation");
}

void blocked_mappings_rejected() {
    for (const char* id : {"DC-10", "DC-11", "CL-08", "CL-16", "DC-03", "CA-01"}) {
        InsightSnapshot s;
        s.schema_id = id;
        s.owner = {1, 1}; s.instance = 1; s.revision = 1;
        s.mapping = {id, id};
        s.state = InsightState::observation_ready;
        s.interval = InsightInterval{0, 10, 1};
        s.parameters.push_back({"value", "C", 1.0, ParameterUnit::normalized_fs, true});
        check(validate_snapshot(s) == "unverified_schema", "unverified/blocked mapping refused");
    }
    InsightSnapshot unavailable;
    unavailable.schema_id = "CL-08";
    unavailable.owner = {1, 1};
    unavailable.state = InsightState::unavailable;
    check(validate_snapshot(unavailable).empty(), "explicit unavailable allowed");
    unavailable.parameters.push_back({"value", "C", 1.0, ParameterUnit::normalized_fs, true});
    check(validate_snapshot(unavailable) == "unavailable_parameters",
        "unavailable cannot carry fake parameters");
}

void stage_mapping_and_selection() {
    check(presentation_state(Stage::observation_started) == InsightState::observation_pending,
        "stage observation pending");
    check(presentation_state(Stage::observation_significant) == InsightState::observation_ready,
        "stage observation ready");
    check(presentation_state(Stage::candidate_started) == InsightState::proposed,
        "stage proposal");
    check(presentation_state(Stage::candidate_rejected) == InsightState::rejected,
        "stage rejected");
    check(presentation_state(Stage::intervention_applied) == InsightState::applied,
        "stage applied");
    const auto veto = presentation_state(Stage::review_veto_committed);
    const auto restore = presentation_state(Stage::review_restore_committed);
    check(veto == InsightState::review_vetoed && restore == InsightState::review_restored,
        "review states explicit");
    check(!is_repair_applied(*veto) && !is_repair_applied(*restore),
        "review states not new repairs");
    check(presentation_state(Stage::safety_suspended) == InsightState::abstained,
        "safety suspension distinct from rejection");
    check(presentation_state(Stage::verification_significant) == InsightState::verification,
        "verification distinct from applied");

    DcObservationInput dc;
    dc.owner = {21, 4}; dc.instance = 10; dc.revision = 2;
    dc.channel_count = 1; dc.means_fs = {0.5, std::nullopt};
    dc.first = 0; dc.end = 10;
    const auto dcSnapshot = make_dc_observation(dc);
    check(dcSnapshot.has_value(), "selection DC snapshot");
    DehumH1ObservationInput h1;
    h1.owner = {21, 4}; h1.instance = 11; h1.revision = 5;
    h1.absolute_begin = 0; h1.frame_count = 64;
    h1.sample_rate_hz = 48000.0; h1.bin_spacing_hz = 187.5;
    h1.channels = {DehumH1ChannelInput{{{60.0, 60.0, 0.1}}}};
    const auto h1Snapshot = make_dehum_h1_observation(h1);
    check(h1Snapshot.has_value(), "selection H1 snapshot");

    InsightSelection selection;
    check(selection.select(*dcSnapshot), "selection accepts valid DC");
    std::optional<InsightSnapshot> current;
    check(selection.current(current) && current && current->schema_id == "DC-01",
        "selection current DC");
    // Selection change to another verified observation is coherent and keeps
    // exact schema identity, no stale values from previous selection.
    check(selection.select(*h1Snapshot), "selection changes selection");
    check(selection.current(current) && current->schema_id == "DH-01" &&
        current->parameters.size() == 3, "selection current H1");
    // Older revision cannot overwrite newer one.
    auto newerH1 = *h1Snapshot; newerH1.revision = 8; newerH1.parameters[0].value = 70.0;
    check(selection.update(newerH1), "selection newer revision");
    auto olderH1 = *h1Snapshot;
    check(!selection.update(olderH1), "selection older revision refused");
    check(selection.current(current) && current->parameters[0].value == 70.0,
        "selection keeps newer value");
    // Stale update withdraws current; wrong owner cannot revoke it.
    InsightSelection second;
    check(second.select(*dcSnapshot), "second selection valid");
    second.revoke({99, 99});
    check(second.current(current), "foreign revoke ignored");
    auto stale = *dcSnapshot; stale.stale = true;
    check(!second.update(stale), "stale update refused");
    check(!second.current(current) && second.revoked(), "stale withdrawal");
    check(second.select(*dcSnapshot), "selection after stale revoke");
    second.revoke({21, 4});
    check(!second.current(current) && second.revoked(), "owner revoke exact");
    // Wrong mappings/nonfinite are never selectable.
    auto forged = *dcSnapshot; forged.mapping = {"DC-02", "stored-dc"};
    check(!selection.select(forged), "unverified mapping not selectable");
    forged = *dcSnapshot; forged.parameters[0].value = std::numeric_limits<double>::quiet_NaN();
    check(!selection.select(forged), "nonfinite not selectable");
}

void summary_has_no_fake_data() {
    DcObservationInput pending; pending.owner = {1, 1}; pending.instance = 1; pending.pending = true;
    const auto pendingSnapshot = make_dc_observation(pending);
    check(pendingSnapshot.has_value(), "summary pending snapshot");
    const auto pendingSummary = summarize_snapshot(*pendingSnapshot);
    check(pendingSummary.diagram_available && !pendingSummary.repair_claimed,
        "pending summary no repair");
    check(pendingSummary.parameters_text == "No measured value",
        "pending summary no fabricated zero");
    DcAppliedInput applied;
    applied.owner = {1, 1}; applied.instance = 2; applied.revision = 1;
    applied.channel_count = 1; applied.stored_offset_fs = {0.25, 0.0};
    applied.changed_samples = {true, false}; applied.first = 0; applied.end = 10;
    applied.actual_committed_receipt = true;
    const auto appliedSnapshot = make_dc_applied(applied);
    const auto appliedSummary = summarize_snapshot(*appliedSnapshot);
    check(appliedSummary.repair_claimed && appliedSummary.headline == "Applied intervention",
        "applied summary exact");
    applied.actual_committed_receipt = false;
    check(!make_dc_applied(applied).has_value(), "summary cannot fabricate applied");
}
void projection_review_distinction() {
    const RunKey run{17, 3};
    const Mapping dc02{"DC-02", "stored-dc"};
    const Region region{2, 6, 1};
    Projection projection;
    check(projection.begin(run, {dc02}), "projection begin");
    check(projection.ingest({run, 1, 1, dc02, Stage::candidate_started, region}),
        "projection candidate started");
    check(projection.ingest({run, 2, 1, dc02, Stage::intervention_applied, region}),
        "projection applied");
    const auto retained = projection.review_entry(run, 1);
    check(retained && retained->event.stage == Stage::intervention_applied,
        "projection applied receipt retained");
    const auto appliedState = presentation_state(retained->event.stage);
    check(appliedState == InsightState::applied && is_repair_applied(*appliedState),
        "applied stage is executed repair");
    check(projection.ingest({run, 3, 1, dc02, Stage::review_veto_committed, region}),
        "projection review veto");
    const auto vetoed = projection.review_entry(run, 1);
    const auto vetoState = vetoed ? presentation_state(vetoed->event.stage) : std::nullopt;
    check(vetoState == InsightState::review_vetoed && !is_repair_applied(*vetoState),
        "review veto not executed repair");
    check(projection.review_trash().size() == 1, "view veto enters trash projection");
    check(projection.ingest({run, 4, 1, dc02, Stage::review_restore_committed, region}),
        "projection review restore");
    const auto restored = projection.review_entry(run, 1);
    const auto restoreState = restored ? presentation_state(restored->event.stage) : std::nullopt;
    check(restoreState == InsightState::review_restored && !is_repair_applied(*restoreState),
        "review restore is historical, not new execution");
    check(projection.review_trash().empty(), "restored entry left trash projection");
}

} // namespace

int main() {
    inventory_and_classification();
    dc01_observation_association();
    dh01_observation_association();
    dc02_applied_association();
    blocked_mappings_rejected();
    stage_mapping_and_selection();
    projection_review_distinction();
    summary_has_no_fake_data();
    if (failed) {
        std::fprintf(stderr, "AH02_MATH_INSIGHT_TESTS=FAIL checks=%d\n", checks);
        return EXIT_FAILURE;
    }
    std::printf("AH02_MATH_INSIGHT_TESTS=PASS checks=%d schemas=80 verified=3 implementable=62 blocked=4 not_applicable=11\n",
        checks);
    return EXIT_SUCCESS;
}
