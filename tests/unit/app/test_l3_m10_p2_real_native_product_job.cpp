#include "internal/l3_canonical_host_final_assessment.hpp"
#include "internal/engine_v3/host_binding_receipt_projection.hpp"
#include "internal/engine_v3/native_coordinated_gain_round.hpp"
#include "internal/engine_v3/adaptive_native_gain_round.hpp"
#include "internal/engine_v3/iterative_native_gain_round.hpp"
#include "internal/engine_v3/fixed_tonal_bell_nomination.hpp"
#include "internal/engine_v3/fixed_tonal_cascade_nomination.hpp"
#include "internal/engine_v3/fixed_tonal_pair_escape.hpp"
#include "internal/engine_v3/fixed_tonal_shape_refit.hpp"
#include "internal/engine_v3/measured_tonal_feedback.hpp"
#include "internal/engine_v3/iterative_tonal_feedback.hpp"
#include "internal/engine_v3/terminal_tonal_receipt_projection.hpp"
#include "internal/engine_v3/joint_secant_nomination.hpp"
#include "internal/engine_v3/joint_secant_round.hpp"
#include "internal/engine_v3/multi_secant_round.hpp"
#include "internal/engine_v3/iso_iterative_round.hpp"
#include "internal/engine_v3/iso_terminal_gain.hpp"
#include "internal/l3_canonical_host_engine_result_shape.hpp"
#include "internal/l3_canonical_gain_hypotheses.hpp"
#include "internal/l3_canonical_headroom_gain.hpp"
#include "internal/l3_canonical_dynamics_augmentation.hpp"
#include "internal/l3_canonical_tonal_joint_refit.hpp"
#include "internal/l3_canonical_m20_tonal_prediction.hpp"
#include "internal/l3_canonical_mbeq_v2_d10.hpp"
#include "internal/l3_canonical_engine_v2_mbeq_seed.hpp"
#include "internal/l3_canonical_mbeq_repair.hpp"
#include "internal/l3_canonical_engine_v2_predictive_tonal.hpp"
#include "internal/l3_canonical_m19_predictive_gain.hpp"
#include "internal/l3_canonical_measured_tonal_gain.hpp"
#include "internal/l3_canonical_tonal_gain_round.hpp"
#include "internal/l3_canonical_seed_archive.hpp"
#include "internal/l3_canonical_peak_repair_round.hpp"
#include "internal/l3_canonical_gain_coupled_proposals.hpp"
#include "internal/l3_canonical_disjoint_seed_merge.hpp"
#include "internal/l3_canonical_complement_plan.hpp"
#include "internal/l3_canonical_complement_round.hpp"
#include "internal/offline_resource_ledger.hpp"
#include "internal/offline_batch_executor.hpp"
#include "internal/offline_lane_diagnostics.hpp"
#include "internal/offline_resource_decision.hpp"
#include "internal/offline_worker_priority.hpp"
#include "internal/offline_envelope_math.hpp"
#include "internal/offline_batch_admission.hpp"
#include "internal/offline_lane_governor.hpp"
#include "internal/offline_lane_policy.hpp"
#include "internal/offline_cpu_sampler.hpp"
#include "internal/offline_processing_profile.hpp"
#include "internal/offline_processing_profile_request.hpp"
#include "internal/l3_m10_p2_real_native_product_job.hpp"
#include "internal/l3_product_native_one_pass.hpp"
#include "internal/l3_m05m06_owned_full_source_native_facts.hpp"
#include "internal/l3_m05m06_original_prepared_reference_pair.hpp"
#include "internal/l3_m05m06_product_reference_full_native_worker.hpp"
#include "internal/l3_m05m06_product_qt_original_pair_worker.hpp"
#include "internal/l3_m10_p2_full_native_evidence.hpp"
#include "internal/l3_m10_p2_authoritative_native_score.hpp"
#include "internal/l3_native_automatch_worker.hpp"
#include "internal/l3_native_quality_names.hpp"
#include "internal/l3_native_residual_reconcile.hpp"
#include "internal/l3_native_residual_priority.hpp"
#include "internal/l3_canonical_trial_render.hpp"
#include "internal/l3_canonical_idir_proposals.hpp"
#include "internal/l3_canonical_idir_priority.hpp"
#include "internal/l3_canonical_native_qualification.hpp"
#include "internal/l3_canonical_idir_native_experiment.hpp"
#include "internal/l3_canonical_idir_native_comparison.hpp"
#include "internal/l3_canonical_apply_preview.hpp"
#include "internal/l3_legacy_correction_ordinary_bridge.hpp"
#include "internal/l3_canonical_typed_rollback.hpp"
#include "internal/l3_canonical_project_transition_carriers.hpp"
#include "internal/l3_canonical_clean_project_draft.hpp"
#include "internal/l3_canonical_clean_project_rollback.hpp"
#include "internal/l3_canonical_clean_project_redo.hpp"
#include "internal/l3_canonical_clean_apply_transaction.hpp"
#include "internal/l3_canonical_project_replay_pcm.hpp"
#include "internal/l3_canonical_clean_history_cursor.hpp"
#include "internal/l3_canonical_clean_session_checkpoint.hpp"
#include "internal/l3_canonical_live_registry_parity.hpp"
#include "l3_canonical_project_archive_fixture.hpp"
#ifdef _WIN32
#include <QTemporaryDir>
#include <rgsml/audio/wav_reader.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#endif
#include "internal/l3_canonical_typed_replay.hpp"
#include "internal/l3_canonical_diagnostic_total.hpp"
#include "internal/l3_canonical_native_search_experiment.hpp"
#include "internal/l3_canonical_seed_coordinate_requests.hpp"
#include "internal/l3_canonical_existing_instance_seeds.hpp"
#include "internal/l3_canonical_existing_instance_native_search.hpp"
#include "internal/l3_canonical_mixed_ordinary_native_search.hpp"
#include "internal/l3_canonical_engine_v2_activation_seeds.hpp"
#include "internal/l3_canonical_engine_v2_band_growth.hpp"
#include "internal/l3_canonical_joint_requests.hpp"
#include "internal/l3_canonical_native_scheduled_search.hpp"
#include "internal/l3_canonical_d12_risk.hpp"
#include "internal/l3_canonical_numeric_population_digest.hpp"
#include "l3_engine_fixture_trace.hpp"
#include "internal/l3_native_component_frequency.hpp"
#include "internal/l3_canonical_native_seed_screen.hpp"
#include "internal/l3_canonical_gain_fold.hpp"
#include "internal/l3_canonical_pcm_comparison.hpp"
#include "internal/l3_canonical_coordinate_decode.hpp"
#include "internal/l3_canonical_legacy_audit.hpp"
#include "internal/l3_native_common_analysis_spec.hpp"
#include "internal/l3_native_qt_search_worker.hpp"
#include "internal/l3_m12_preserved_native_winner.hpp"
#include "internal/l3_m09_native_selected_search.hpp"
#include "internal/l3_m09_native_role_graph.hpp"
#include "internal/l3_m09_native_loudness_seed.hpp"
#include "internal/l3_m09_native_micro_seed.hpp"
#include "internal/l3_m09_native_macro_seed.hpp"
#include "internal/l3_m09_native_stereo_seed.hpp"
#include "internal/l3_m09_native_eq_atom.hpp"
#include "internal/l3_m09_native_tonal_seed.hpp"
#include "internal/l3_m09_native_dynamic_seed.hpp"
#include "internal/l3_m09_native_family_seed_bank.hpp"
#include "internal/l3_m09_native_domain_stream.hpp"
#include "internal/l3_m09_native_fixed_seed_geometry.hpp"
#include "internal/l3_m10_p2_bound_native_worker_score.hpp"
#include "internal/l3_m10_p2_native_exact_cache_search.hpp"
#include "internal/l3_m10_p2_frozen_real_refinement_batch.hpp"
#include "internal/l3_m10_p2_actual_m16_guard.hpp"
#include "internal/l3_m10_p2_real_native_triple_binding.hpp"
#include "internal/l3_m10_p2_product_qt_owner_capture.hpp"
#include "internal/l3_m10_p2_verified_candidate_triple.hpp"
#include <rgsml/analysis/true_peak_measurement.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/render/render_request.hpp>
#include <rgsml/render/render_preview.hpp>
#include <QtTest/QTest>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <limits>
#include <numbers>
#include <optional>
#include <vector>
#include <type_traits>

namespace rgsml::tests {
namespace {
namespace a=rgsml::app::l3_automatch;
[[nodiscard]] core::Uuid uuid(const char* str) {
    const auto value=core::Uuid::parse(str);Q_ASSERT(value);
    return *value.value();
}
[[nodiscard]] dsp::ModuleInstanceId id(const char* str) {
    const auto value=dsp::ModuleInstanceId::from_uuid(uuid(str));
    Q_ASSERT(value);return *value.value();
}
// Compile the real Qt owner admission surface in the same Windows/Linux
// native product gate. This is NOT a Qt Product GUI integration test.
static_assert(std::is_pointer_v<
    decltype(&a::ProductQtP2NativeAdmission::capture_on_owner)>);
static_assert(std::is_pointer_v<
    decltype(&a::ProductQtP2NativeAdmission::still_current_on_owner)>);
static_assert(std::is_pointer_v<
    decltype(&a::measure_current_gold_full_native_worker)>);
static_assert(std::is_pointer_v<
    decltype(&a::measure_product_qt_original_pair_native_worker)>);
static_assert(std::is_same_v<
    decltype(std::declval<
        const a::ProductQtP2NativeAdmission::Accepted&>().
        native_worker_scope()),
    a::m10_frozen::P2NativeProductWorkerScope>);
namespace canonical=a::canonical;
[[nodiscard]] std::shared_ptr<const dsp::ModuleRegistry> canonical_fixture_registry(bool include_mbeq=false) {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    if(!base)return {};
    auto dynamic=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));
    if(!dynamic)return {};
    auto transient=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*dynamic.value()));
    if(!transient)return {};
    auto p2=dsp::ModuleRegistry::with_streaming_true_peak_preview(std::move(*transient.value()));
    if(!p2)return {};
    if(include_mbeq){
        auto mbeq=dsp::ModuleRegistry::with_multiband_eq(std::move(*p2.value()));
        if(!mbeq)return {};
        return std::make_shared<const dsp::ModuleRegistry>(std::move(*mbeq.value()));
    }
    return std::make_shared<const dsp::ModuleRegistry>(std::move(*p2.value()));
}
[[nodiscard]] std::optional<canonical::Baseline> canonical_fixture(bool include_p2=true,bool include_mbeq=false) {
    const auto registry=canonical_fixture_registry(include_mbeq);
    if(!registry)return {};
    const auto gain=dsp::GainParameters::create(0.0);
    const auto eq=dsp::ParametricEqParameters::create_legacy_default();
    const auto dynamic=dsp::DynamicEqParameters::create_default(uuid("be000000-0000-4000-8000-000000000101"));
    const auto transient=dsp::TransientShaperParameters::create_default();
    const auto compressor=dsp::CompressorParameters::create_default();
    const auto stereo=dsp::StereoMsParameters::create_default();
    const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,0.0,2);
    if(!gain||!eq||!dynamic||!transient||!compressor||!stereo||!p2)return {};
    const std::array<dsp::ModuleParameterPayload,7> params{
        *gain.value(),*eq.value(),*dynamic.value(),*transient.value(),*compressor.value(),*stereo.value(),*p2.value()};
    std::vector<dsp::ModuleInstance> nodes;
    std::vector<dsp::ModuleExecutionBinding> bindings;
    const auto count=canonical::slot_types.size()-(include_p2?0U:1U);
    for(std::size_t i=0;i<count;++i){
        core::Uuid::Bytes bytes{};bytes[0]=0xbc;bytes[15]=static_cast<std::uint8_t>(i+1U);
        const auto instance=dsp::ModuleInstanceId::from_uuid(core::Uuid{bytes});
        if(!instance)return {};
        auto node=dsp::ModuleInstance::create_manual(*instance.value(),std::string(canonical::slot_types[i]));
        if(!node)return {};
        node.value()->set_user_bypass(i!=0U);
        nodes.push_back(std::move(*node.value()));
        bindings.push_back({*instance.value(),params[i]});
    }
    const auto chain=dsp::ProcessingChain::restore(*registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL},7U,std::move(nodes));
    if(!chain)return {};
    return canonical::capture(registry,*chain.value(),bindings);
}
// Explicitly synthetic scheduling evidence. Real native qualification is
// separately exercised by canonicalNativeIdirRunsRealGainFixture.
[[nodiscard]] a::m10_frozen::TargetCost canonical_loudness_cost(double loss) {
    a::m10_frozen::TargetCost target;
    target.status=a::m10_frozen::TargetCostStatus::measured;
    target.j_target=loss;target.domain_loss[3]=loss;target.effective_coverage[3]=1.0;
    return target;
}
[[nodiscard]] canonical::NativeDraftQualification canonical_scheduler_fixture_evidence(
    const canonical::CandidateDraft& draft,double loss) {
    canonical::NativeDraftQualification result;
    result.candidate_identity=draft.candidate_identity;result.ticket="scheduler-fixture-only";
    result.target=canonical_loudness_cost(loss);result.proximity.canonical_population_current=true;
    result.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::within_exact_m11_ceiling;
    result.safety.protected_k.reason=a::m11_frozen::NoRegressionReason::pass;
    result.residuals[24].residual_mass=1.0;result.residuals[24].weighted_loss=loss;
    return result;
}
[[nodiscard]] std::optional<canonical::CandidateDraft> canonical_gain_fixture_draft(
    const canonical::Baseline& baseline,double gain_db) {
    const auto gain=dsp::GainParameters::create(gain_db);if(!gain)return {};
    const canonical::SlotEdit edit{canonical::Slot::input_gain,baseline.bindings[0].instance_id,*gain.value(),false};
    return canonical::draft(baseline,std::span<const canonical::SlotEdit>{&edit,1});
}
[[nodiscard]] std::optional<canonical::CoordinateInventory> canonical_gain_fixture_inventory(
    const canonical::Baseline& baseline,const canonical::CandidateDraft& candidate) {
    const canonical::CoordinateRequest request{canonical::Slot::input_gain,baseline.bindings[0].instance_id,
        a::m09_frozen::NativeField::gain_db,{},{},{}};
    return canonical::coordinate_inventory(baseline,candidate,std::span<const canonical::CoordinateRequest>{&request,1},48000);
}
// Build the actual typed ordinary state from the fixture, preserving
// every instance and revision instead of constructing a new default chain.
[[nodiscard]] std::optional<rgsml::app::MasteringChainState> canonical_fixture_typed_state(
    const canonical::Baseline& base,core::Uuid chain_id) {
    if(!base.inventory.usable()||base.bindings.size()<6U)return {};
    const auto& b=base.bindings;
    const bool p2=base.inventory.has_p2();
    auto state=rgsml::app::MasteringChainState::restore(base.registry,chain_id,base.chain,
        b[0].instance_id,std::get<dsp::GainParameters>(b[0].parameters),
        b[1].instance_id,std::get<dsp::ParametricEqParameters>(b[1].parameters),
        b[4].instance_id,std::get<dsp::CompressorParameters>(b[4].parameters),
        b[5].instance_id,std::get<dsp::StereoMsParameters>(b[5].parameters),
        p2?std::optional{b[6].instance_id}:std::nullopt,
        p2?std::optional{std::get<dsp::StreamingTruePeakLimiterParameters>(b[6].parameters)}:std::nullopt,
        b[2].instance_id,std::get<dsp::DynamicEqParameters>(b[2].parameters),
        b[3].instance_id,std::get<dsp::TransientShaperParameters>(b[3].parameters));
    if(!state||!base.matches(state.value()->chain(),state.value()->execution_bindings()))return {};
    return std::move(*state.value());
}
class P2RealNativeProductTest final:public QObject {
    Q_OBJECT
private slots:
    void canonicalPeqCoordinatePreservesUnrelatedUserBands() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto user=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000721"),
            true,dsp::EqFilterType::NOTCH,dsp::EqRouting::MID,dsp::NotchPayload{750.0,1.1});
        const auto automatic=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000722"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        QVERIFY(user&&automatic);
        const auto eq=dsp::ParametricEqParameters::create({*user.value(),*automatic.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(candidate);
        const canonical::CoordinateRequest coordinate{canonical::Slot::peq,base->bindings[1].instance_id,
            m09::NativeField::gain_db,automatic.value()->band_id(),{},{}};
        const auto inventory=canonical::coordinate_inventory(*base,*candidate,
            std::span<const canonical::CoordinateRequest>{&coordinate,1},48000);
        QVERIFY(inventory);
        const auto u=inventory->bindings.front().transform.to_normalized(2.0);QVERIFY(u);
        const std::array<double,1> target{*u};
        const auto changed=canonical::decode_coordinates(*base,*candidate,*inventory,target);
        QVERIFY(changed);
        const auto& bands=std::get<dsp::ParametricEqParameters>(changed->bindings[1].parameters).bands();
        QCOMPARE(bands.size(),std::size_t{2});
        QVERIFY(bands.front()==*user.value());
        QVERIFY(bands.back().band_id()==automatic.value()->band_id());
        QCOMPARE(std::get<dsp::BellPayload>(bands.back().payload()).gain_db,2.0);
    }
    void canonicalDynamicCoordinatePreservesUnrelatedUserBand() {
        namespace m09=a::m09_frozen;
        dsp::DynamicEqBandSpec user;user.band_id=uuid("be000000-0000-4000-8000-000000000723");
        user.control.base_gain_db=1.0;
        dsp::DynamicEqBandSpec automatic;automatic.band_id=uuid("be000000-0000-4000-8000-000000000724");
        automatic.control.range_db=-1.0;
        const auto aBand=dsp::DynamicEqBandParameters::create(automatic);
        const auto uBand=dsp::DynamicEqBandParameters::create(user);QVERIFY(aBand&&uBand);
        const auto seed=dsp::DynamicEqParameters::create({*uBand.value(),*aBand.value()});QVERIFY(seed);
        const std::array<m09::NativePhysicalField,1> fields{{{m09::NativeField::range_db,automatic.band_id,-1.5}}};
        const auto result=canonical::apply_canonical_physical_fields(dsp::ModuleParameterPayload{*seed.value()},fields);
        QVERIFY(result);
        const auto& bands=std::get<dsp::DynamicEqParameters>(*result).bands();
        QCOMPARE(bands.size(),std::size_t{2});
        QVERIFY(bands.front()==*uBand.value());
        QCOMPARE(bands.back().spec().control.range_db,-1.5);
        const std::array<m09::NativePhysicalField,1> illegal{{{m09::NativeField::range_db,user.band_id,-1.0}}};
        QVERIFY(!canonical::apply_canonical_physical_fields(dsp::ModuleParameterPayload{*seed.value()},illegal));
    }
    void canonicalSeedStrengthCoordinatesRespectExplicitPermissions() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto seed=canonical_gain_fixture_draft(*base,1.0);QVERIFY(seed);
        canonical::SeedPermissions allow;allow.allow_payload_change[0]=true;
        const auto plan=canonical::seed_strength_coordinates(*base,*seed,48000,allow);
        QVERIFY(plan&&plan->bindings.size()==1U);
        QVERIFY(plan->bindings.front().request.slot==canonical::Slot::input_gain);
        QVERIFY(!plan->bindings.front().request.band&&!plan->bindings.front().request.frequency_bounds);
        QVERIFY(!canonical::seed_strength_coordinates(*base,*seed,32000,allow));
        QVERIFY(!canonical::seed_strength_coordinates(*base,*seed,48000,canonical::SeedPermissions{}));
    }
    void canonicalActiveInputGainRefinementRequiresExplicitPermission() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(transient);
        const canonical::SlotEdit edit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const auto seed=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(seed);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto standard=canonical::seed_strength_coordinates(*base,*seed,48000,allow);
        const auto extended=canonical::seed_strength_coordinates(*base,*seed,48000,allow,{},true);
        QVERIFY(standard&&extended);
        QCOMPARE(extended->bindings.size(),standard->bindings.size()+1U);
        const auto& gain=extended->bindings.back();
        QVERIFY(gain.request.slot==canonical::Slot::input_gain);
        QCOMPARE(gain.initial_physical,0.0);
        auto denied=allow;denied.allow_payload_change[0]=false;
        const auto constrained=canonical::seed_strength_coordinates(*base,*seed,48000,denied,{},true);
        QVERIFY(constrained);QCOMPARE(constrained->bindings.size(),standard->bindings.size());
        std::vector<double> u;for(const auto& item:extended->bindings)u.push_back(item.initial_u);
        u.back()=0.625;
        const auto candidate=canonical::decode_coordinates(*base,*seed,*extended,u);
        QVERIFY(candidate&&canonical::delta_permitted(*base,*candidate,allow));
        QVERIFY(!canonical::delta_permitted(*base,*candidate,denied));
        QCOMPARE(std::get<dsp::GainParameters>(candidate->bindings[0].parameters).gain_db(),1.5);
        QVERIFY(candidate->bindings[3]==seed->bindings[3]);
    }
    void canonicalFinalDiagnosticChoiceRejectsTradeoffAgainstFullCost() {
        canonical::CanonicalDiagnosticTotal seed,refined;
        seed.balanced_target=2.0;seed.total=2.1;
        refined.balanced_target=1.5;refined.total=1.8;
        QVERIFY(canonical::choose_final_diagnostic(seed,refined)==canonical::SearchFinalChoice::refined);
        refined.total=2.2;
        QVERIFY(canonical::choose_final_diagnostic(seed,refined)==canonical::SearchFinalChoice::seed);
        refined.total=2.1;
        QVERIFY(canonical::choose_final_diagnostic(seed,refined)==canonical::SearchFinalChoice::seed);
        refined.total=1.8;refined.balanced_target=2.0;
        QVERIFY(canonical::choose_final_diagnostic(seed,refined)==canonical::SearchFinalChoice::seed);
        refined.total=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!canonical::choose_final_diagnostic(seed,refined));
    }
    void canonicalDomainScheduleRotatesAvailableDomains() {
        canonical::DomainSeedRequests requests;
        a::m09_frozen::AbstractFamilyChoice t1,t2,d,l;
        t1.tonal_eq_prefix=1U;t2.tonal_eq_prefix=2U;
        d.spectral_dynamic_eq_prefix=1U;l.loudness=a::m09_frozen::LoudnessMode::gain;
        requests[0]={{t1},{t2}};requests[1]={{d}};requests[3]={{l}};
        const auto order=canonical::schedule_domain_requests(requests,{1U,0U,3U,2U});
        QVERIFY(order&&order->size()==4U);
        QVERIFY((*order)[0].family.spectral_dynamic_eq_prefix==1U);
        QVERIFY((*order)[1].family.tonal_eq_prefix==1U);
        QVERIFY((*order)[2].family.loudness==a::m09_frozen::LoudnessMode::gain);
        QVERIFY((*order)[3].family.tonal_eq_prefix==2U);
        QVERIFY(!canonical::schedule_domain_requests(requests,{0U,0U,2U,3U}));
        QVERIFY(!canonical::schedule_domain_requests(requests,{0U,1U,2U,4U}));
        QVERIFY(!canonical::schedule_domain_requests(canonical::DomainSeedRequests{}));
    }
    void canonicalJointRequestsRetainOnlyAvailablePermittedDomains() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto eqBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000726"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        QVERIFY(eqBand);
        const auto eq=dsp::ParametricEqParameters::create({*eqBand.value()});
        const auto gain=dsp::GainParameters::create(1.0);
        const auto transient=dsp::TransientShaperParameters::create(-1.0,0.0);
        QVERIFY(eq&&gain&&transient);
        m09::NativeFamilySeedBank bank;
        bank.tonal.push_back({*eq.value(),{},{},{}});
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),1.0,-3.0,false,false};
        bank.micro[0]=*transient.value();
        const auto requests=canonical::domain_seed_requests(*base,bank,{true,true,true,true});
        QVERIFY(requests&&(*requests)[0].size()==1U&&(*requests)[1].size()==1U&&
            (*requests)[2].empty()&&(*requests)[3].size()==1U);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto schedule=canonical::joint_seed_schedule(*base,bank,*requests,allow);
        QVERIFY(schedule&&schedule->size()==4U);
        const auto& joint=schedule->back();
        QVERIFY(joint.family.tonal_eq_prefix==1U&&joint.family.micro==m09::MicroMode::attack&&
            joint.family.loudness==m09::LoudnessMode::gain);
        const auto stream=canonical::canonical_seed_stream(*base,bank,*schedule,allow,4U);
        QVERIFY(stream&&stream->back().candidate&&stream->back().candidate->chain.instances()[1].active()&&
            stream->back().candidate->chain.instances()[3].active());
        allow.allow_activation[3]=false;
        const auto reduced=canonical::first_joint_domain_request(*base,bank,*requests,allow);
        QVERIFY(reduced&&reduced->family.micro==m09::MicroMode::none);
        allow.allow_activation[1]=false;
        QVERIFY(!canonical::first_joint_domain_request(*base,bank,*requests,allow));
        const auto onlyLoudness=canonical::domain_seed_requests(*base,bank,{false,false,false,true});
        QVERIFY(onlyLoudness&&(*onlyLoudness)[0].empty()&&(*onlyLoudness)[1].empty()&&
            (*onlyLoudness)[2].empty()&&(*onlyLoudness)[3].size()==1U);
    }
    void canonicalD12RiskSeparatesMissingPopulationAndStrictVeto() {
        namespace m11=a::m11_frozen;
        m11::ProtectionLedgerRow row{17U,0U,"band-0",
            {true,true,true,0.0,0.0,0.0,0.115,0.05,0.01,0.02},
            0.9,0.04,0.25};
        const auto shadow=m11::evaluate_protection_shadow({row},true,true);
        QVERIFY(shadow);
        const auto risk=canonical::measured_d12_risk(*shadow);
        QVERIFY(risk&&risk->measured==1U&&risk->protected_count==1U&&risk->strict_vetoes==1U);
        QVERIFY(std::abs(risk->maximum_margin_ratio-2.75)<1e-12);
        QVERIFY(std::abs(risk->weighted_square-0.3025)<1e-12);
        QVERIFY(!risk->authorizes_product_publication());
        auto other=*shadow;other.rows.clear();
        QVERIFY(!canonical::measured_d12_risk(other));
        other=*shadow;other.strict_vetoes[17]=0;
        QVERIFY(!canonical::measured_d12_risk(other));
        row.guard.artistic_soft_margin=0.0;
        const auto zero=m11::evaluate_protection_shadow({row},true,true);
        QVERIFY(zero);
        const auto riskZero=canonical::measured_d12_risk(*zero);
        QVERIFY(riskZero&&riskZero->zero_margin_excess==1U&&riskZero->strict_vetoes==1U);
    }
    void canonicalM11ShadowRespectsStrictAndD12OnlySupport() {
        namespace m11=a::m11_frozen;
        m11::ProtectionLedgerRow d12{17U,0U,"band-0",
            {true,true,true,0.0,0.0,0.0,0.115,0.05,0.01,0.02},
            0.9,0.04,0.25};
        const auto result=m11::evaluate_protection_shadow({d12},true,true);
        QVERIFY(result&&!result->strict&&!result->moderate&&result->flexible&&result->d12_only_3x);
        QCOMPARE(result->strict_vetoes[17],std::size_t{1});
        QVERIFY(result->rows[0].v1_excess&&result->rows[0].delta_rho_gold);
        QVERIFY(std::abs(*result->rows[0].v1_excess-0.055)<1e-12);
        QVERIFY(std::abs(*result->rows[0].delta_rho_gold-std::tanh(0.115))<1e-12);
        QVERIFY(!result->authorizes_product_publication());
        d12.support=0.79;
        const auto low=m11::evaluate_protection_shadow({d12},true,true);
        QVERIFY(low&&low->flexible&&!low->d12_only_3x);
        d12.support=0.9;
        d12.guard.candidate_z=0.095;
        const auto moderate=m11::evaluate_protection_shadow({d12},true,true);
        QVERIFY(moderate&&!moderate->strict&&moderate->moderate&&moderate->flexible);
        d12.guard.candidate_z=0.07;
        const auto strict=m11::evaluate_protection_shadow({d12},true,true);
        QVERIFY(strict&&strict->strict&&strict->moderate&&strict->flexible&&strict->d12_only_3x);
        QVERIFY(!m11::evaluate_protection_shadow({d12},false,true));
        QVERIFY(!m11::evaluate_protection_shadow({d12},true,false));
    }
    void canonicalM11ShadowRejectsLateInvalidAndKeepsZeroMargin() {
        namespace m11=a::m11_frozen;
        m11::ProtectionLedgerRow tonal{0U,0U,"band-0",
            {true,true,true,0.0,1.0,1.0,0.86,0.05,0.01,0.04},1.0,0.1,1.0};
        const auto directional=m11::evaluate_protection_shadow({tonal},true,true);
        QVERIFY(directional&&!directional->strict&&directional->flexible&&!directional->d12_only_3x);
        m11::ProtectionLedgerRow zero{26U,0U,"scalar",
            {true,true,true,0.0,0.0,0.0,0.4,0.20,0.10,0.0},1.0,0.1,1.0};
        const auto noMargin=m11::evaluate_protection_shadow({tonal,zero},true,true);
        QVERIFY(noMargin&&!noMargin->strict&&!noMargin->moderate&&!noMargin->flexible&&!noMargin->d12_only_3x);
        zero.guard.candidate_z=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!m11::evaluate_protection_shadow({tonal,zero},true,true));
        zero.guard.candidate_z=0.0;zero.guard.exact_current=false;
        QVERIFY(!m11::evaluate_protection_shadow({tonal,zero},true,true));
        QVERIFY(!m11::evaluate_protection_shadow({tonal,tonal},true,true));
        QVERIFY(!m11::evaluate_protection_shadow({zero,tonal},true,true));
    }
    void canonicalProtectedSeedIdsIncludeOrdinaryBandsAndInstances() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto protectedId=uuid("be000000-0000-4000-8000-000000000727");
        const std::array<core::Uuid,1> projectIds{protectedId};
        const auto ids=canonical::seed_protected_ids(*base,projectIds);
        QVERIFY(ids&&std::find(ids->begin(),ids->end(),protectedId)!=ids->end());
        for(const auto& item:base->bindings) {
            QVERIFY(std::find(ids->begin(),ids->end(),item.instance_id.uuid())!=ids->end());
        }
        const auto& dynamic=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters);
        for(const auto& band:dynamic.bands())
            QVERIFY(std::find(ids->begin(),ids->end(),band.spec().band_id)!=ids->end());
        const std::array<core::Uuid,1> nilId{core::Uuid{}};
        QVERIFY(!canonical::seed_protected_ids(*base,nilId));
    }
    void canonicalNumericalDigestDistinguishesComponentEvidence() {
        a::m08_frozen::AuthenticatedPairSlot slot;
        slot.binding_id="binding";slot.source_feature_id="feature";slot.exact_feature_dependency="owner-a";
        slot.feature_authority_attested=true;
        a::m08_frozen::AuthenticatedPairComponent cell;
        cell.current_valid=true;cell.paired_native_support=0.5;
        cell.prepared.z=1.0;cell.reference.z=2.0;cell.current_candidate_z=1.5;
        cell.candidate_native.selector="selected";cell.candidate_native.value=1.5;
        slot.configured.push_back(cell);
        const std::vector<a::m08_frozen::AuthenticatedPairSlot> population{slot};
        const auto digest=canonical::numerical_population_digest(population);
        QCOMPARE(digest.size(),std::size_t{64});
        auto other=population;other[0].exact_feature_dependency="owner-b";
        QVERIFY(canonical::numerical_population_digest(other)==digest);
        other[0].configured[0].paired_native_support=0.6;
        QVERIFY(canonical::numerical_population_digest(other)!=digest);
        other=population;other[0].configured[0].candidate_native.selector="different";
        QVERIFY(canonical::numerical_population_digest(other)!=digest);
        other=population;other[0].configured[0].reference.endpoint=a::m08_frozen::Endpoint::mono_side_muted;
        QVERIFY(canonical::numerical_population_digest(other)!=digest);
        other=population;other[0].configured[0].current_candidate_z=1.6;
        QVERIFY(canonical::numerical_population_digest(other)!=digest);
    }
    void canonicalSeedObservationPreservesRejectedGate() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        const auto result=canonical::screen_canonical_seeds(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial)->std::optional<canonical::NativeDraftQualification> {
                if(trial.candidate_identity==second->candidate_identity)return {};
                auto e=canonical_scheduler_fixture_evidence(trial,1.0);
                e.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
                e.full_m16_peak=1.1;
                return e;
            });
        QVERIFY(result&&!result->winner&&result->trials.size()==2U);
        QVERIFY(result->trials[0].measured&&!result->trials[0].admissible&&result->trials[0].observation);
        QVERIFY(!result->trials[0].observation->peak_pass&&result->trials[0].observation->protected_pass);
        QVERIFY(result->trials[0].observation->full_m16_peak==std::optional<double>{1.1});
        QVERIFY(!result->trials[1].measured&&!result->trials[1].observation);
    }
    void canonicalIdirSkipsPreviouslyAttemptedSeedIdentity() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0),prior=canonical_gain_fixture_draft(*base,4.5);
        QVERIFY(center&&prior);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const std::vector<a::m10_frozen::ExactCacheBytes> seen{prior->candidate_identity};
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;policy.coordinate_pair_blocks=true;
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,1.0),canonical_loudness_cost(4.0),*inventory,policy,
            [&](const canonical::CandidateDraft& trial){
                return std::optional{canonical_scheduler_fixture_evidence(trial,2.0)};
            },nullptr,seen);
        QVERIFY(result&&result->ledger.reconciled());
        QCOMPARE(result->ledger.attempts.size(),std::size_t{1});
        QVERIFY(result->ledger.attempts.front().trial_identity!=prior->candidate_identity);
        QVERIFY(result->ledger.attempts.front().observation);
    }
    void canonicalSearchRetainsNegativeOutcomeEvidence() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto seed=canonical_gain_fixture_draft(*base,3.0);QVERIFY(seed);
        const std::vector<canonical::SeedStreamEntry> stream{{{},canonical::SeedDisposition::ready,*seed}};
        canonical::SearchBudget budget;budget.total_attempts=4U;budget.seed_attempts=1U;
        budget.refinement.max_attempts=2U;budget.refinement.max_passes=1U;
        canonical::SeedPermissions allow;allow.allow_payload_change[0]=true;
        const auto eval=[](const canonical::CandidateDraft& trial){
            return std::optional{canonical_scheduler_fixture_evidence(trial,5.0)};
        };
        const auto result=canonical::run_search_experiment(*base,stream,canonical_loudness_cost(4.0),budget,allow,eval,
            [&](const canonical::CandidateDraft& candidate){return canonical_gain_fixture_inventory(*base,candidate);});
        QVERIFY(result&&result->no_improvement&&result->refinement);
        QCOMPARE(result->qualification_attempts,result->screen.trials.size()+result->refinement->ledger.attempts.size());
        QVERIFY(canonical::valid_host_engine_result_shape(*result,stream,budget));
        auto malformed=*result;
        malformed.screen.winner=stream.size();
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
        malformed=*result;malformed.screen.evidence.reset();
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
        malformed=*result;malformed.qualification_attempts=budget.total_attempts;
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
        malformed=*result;malformed.original_anchor.reset();
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
        malformed=*result;malformed.refinement->evidence.candidate_identity={};
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
        const auto unavailable=canonical::run_search_experiment(*base,stream,canonical_loudness_cost(4.0),budget,allow,eval,
            [](const canonical::CandidateDraft&)->std::optional<canonical::CoordinateInventory>{return {};});
        QVERIFY(unavailable&&unavailable->refinement_unavailable&&!unavailable->refinement);
        QVERIFY(unavailable->screen.evidence&&unavailable->qualification_attempts==1U);
        QVERIFY(canonical::valid_host_engine_result_shape(*unavailable,stream,budget));
        malformed=*unavailable;
        malformed.screen.trials.front().stream_index=stream.size();
        QVERIFY(!canonical::valid_host_engine_result_shape(malformed,stream,budget));
    }
    void canonicalAdaptiveExpansionRetainsMeasuredClusterIdentity() {
        namespace m09=a::m09_frozen;
        dsp::DynamicEqBandSpec spec;
        spec.band_id=uuid("be000000-0000-4000-8000-000000000785");
        spec.filter_type=dsp::DynamicEqFilterType::LOW_SHELF;
        spec.shape=dsp::DynamicEqShelfShape{81.0,1.0};
        spec.control={0.0,2.0,-23.0,1.5,50.0,30.0,200.0};
        const auto band=dsp::DynamicEqBandParameters::create(spec);QVERIFY(band);
        const auto deq=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(deq);
        m09::NativeDynamicPrefix prefix{*deq.value(),{{}},
            {{*band.value(),5.0,0.7,-23.0,true}}};
        const auto expanded=canonical::adaptive_expansion_payload(prefix,44100U,2U);
        QVERIFY(expanded&&expanded->bands().size()==1U);
        const auto& next=expanded->bands().front().spec();
        QVERIFY(next.band_id==spec.band_id&&next.shape==spec.shape&&next.routing==spec.routing);
        QCOMPARE(next.control.range_db,15.0);
        QCOMPARE(next.control.base_gain_db,-4.0);
        QCOMPARE(next.control.threshold_dbfs,-23.0);
        QVERIFY(prefix.payload==*deq.value());
        prefix.seeds[0].raw_range_db=-5.0;
        QVERIFY(!canonical::adaptive_expansion_payload(prefix,44100U,2U));
        prefix.seeds[0].raw_range_db=5.0;
        QVERIFY(!canonical::adaptive_expansion_payload(prefix,100U,2U));
    }
    void canonicalAdaptiveDynamicsPairScheduleKeepsOrdinarySlotsAndConsent() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        dsp::DynamicEqBandSpec spec;
        spec.band_id=uuid("be000000-0000-4000-8000-000000000786");
        spec.shape=dsp::DynamicEqBellShape{95.0,0.7};
        spec.control={0.0,2.0,-23.0,1.5,50.0,30.0,200.0};
        const auto band=dsp::DynamicEqBandParameters::create(spec);QVERIFY(band);
        const auto deq=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(deq);
        const auto ts=dsp::TransientShaperParameters::create(-1.0,0.5);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(ts&&gain);
        m09::NativeFamilySeedBank bank;
        bank.spectral.push_back({*deq.value(),{{}},{{*band.value(),5.0,0.7,-23.0,true}}});
        auto& prefix=bank.spectral.front();
        prefix.canonical_expansion_payload=canonical::adaptive_expansion_payload(prefix,44100U,2U);
        QVERIFY(prefix.canonical_expansion_payload);
        bank.micro[2]=*ts.value();
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),3.0,2.0,false,true};
        canonical::SeedPermissions allow;allow.allow_activation.fill(true);allow.allow_payload_change.fill(true);
        const auto requests=canonical::domain_seed_requests(*base,bank,{false,true,false,true});
        QVERIFY(requests);
        auto order=canonical::diverse_joint_seed_schedule(*base,bank,*requests,allow);QVERIFY(order);
        const auto before=order->size();
        QVERIFY(canonical::insert_dynamics_pair_hypotheses(*base,bank,*requests,allow,0.99,0.0,*order));
        QCOMPARE(order->size(),before+3U);
        const auto& pair=(*order)[2];
        QVERIFY(pair.family.micro==m09::MicroMode::balanced&&pair.family.macro==m09::MacroMode::none);
        QVERIFY(pair.family.loudness==m09::LoudnessMode::none);
        QCOMPARE((*order)[3].gain_fraction,0.5);
        QCOMPARE((*order)[4].gain_fraction,0.25);
        const auto candidate=canonical::canonical_seed_family(*base,bank,(*order)[3].family,allow,
            (*order)[3].gain_destination,false,(*order)[3].gain_fraction);
        QVERIFY(candidate&&candidate->chain.instances()[2].active()&&candidate->chain.instances()[3].active());
        QVERIFY(!candidate->chain.instances()[4].active()&&!candidate->chain.instances()[5].active());
        QVERIFY(candidate->bindings[2].instance_id==base->bindings[2].instance_id);
        QVERIFY(std::get<dsp::DynamicEqParameters>(candidate->bindings[2].parameters)==*prefix.canonical_expansion_payload);
        allow.allow_activation[3]=false;
        auto denied=canonical::diverse_joint_seed_schedule(*base,bank,*requests,allow);QVERIFY(denied);
        const auto count=denied->size();
        QVERIFY(canonical::insert_dynamics_pair_hypotheses(*base,bank,*requests,allow,0.99,0.0,*denied));
        QCOMPARE(denied->size(),count);
    }
    void canonicalMixedDynamicsHypothesisPreservesOrdinarySlots() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(comp&&transient);
        m09::NativeFamilySeedBank bank;
        bank.macro[0]=m09::NativeCompressorSeed{*comp.value(),0.5,-20.0,false};
        bank.micro[2]=*transient.value();
        const auto requests=canonical::domain_seed_requests(*base,bank,{false,true,false,false});
        QVERIFY(requests);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto mixed=canonical::mixed_dynamics_request(*base,bank,*requests,allow);
        QVERIFY(mixed&&mixed->family.macro==m09::MacroMode::linked_max&&mixed->family.micro==m09::MicroMode::balanced);
        const auto candidate=canonical::canonical_seed_family(*base,bank,mixed->family,allow);
        QVERIFY(candidate&&candidate->chain.instances()[3].active()&&candidate->chain.instances()[4].active());
        QVERIFY(candidate->bindings[3].instance_id==base->bindings[3].instance_id);
        QVERIFY(candidate->bindings[4].instance_id==base->bindings[4].instance_id);
        allow.allow_activation[3]=false;
        QVERIFY(!canonical::mixed_dynamics_request(*base,bank,*requests,allow));
    }
    void canonicalDiverseJointScheduleAddsDomainPairs() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto eqBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000729"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        QVERIFY(eqBand);
        const auto eq=dsp::ParametricEqParameters::create({*eqBand.value()});
        const auto gain=dsp::GainParameters::create(1.0);
        const auto transient=dsp::TransientShaperParameters::create(-1.0,0.0);
        QVERIFY(eq&&gain&&transient);
        m09::NativeFamilySeedBank bank;
        bank.tonal.push_back({*eq.value(),{},{},{}});
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),1.0,-3.0,false,false};
        bank.micro[0]=*transient.value();
        const auto requests=canonical::domain_seed_requests(*base,bank,{true,true,false,true});
        QVERIFY(requests);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto diversified=canonical::diverse_joint_seed_schedule(*base,bank,*requests,allow);
        QVERIFY(diversified&&diversified->size()==7U);
        QVERIFY((*diversified)[3].family.tonal_eq_prefix==1U&&
            (*diversified)[3].family.micro==m09::MicroMode::attack&&
            (*diversified)[3].family.loudness==m09::LoudnessMode::gain);
        const auto stream=canonical::canonical_seed_stream(*base,bank,*diversified,allow,5U);
        QVERIFY(stream);
        QCOMPARE(std::count_if(stream->begin(),stream->end(),[](const auto& e){
            return e.disposition==canonical::SeedDisposition::ready;
        }),std::ptrdiff_t{5});
        QVERIFY(!canonical::diverse_joint_seed_schedule(*base,bank,*requests,allow,{0U,0U,2U,3U}));
    }
    void candidateActivityDistinguishesSideFromTonalIntent() {
        const auto eq=a::candidate_activity_bit("rgsml.dsp.parametric-eq");
        const auto tonal=a::candidate_domain_bit(0U),dynamics=a::candidate_domain_bit(1U),
            stereo=a::candidate_domain_bit(2U),loudness=a::candidate_domain_bit(3U);
        const auto t=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000761"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1000,1.0,0.707});
        const auto side=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000762"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000,1.0,0.707});
        QVERIFY(t&&side);
        const auto tOnly=dsp::ParametricEqParameters::create({*t.value()});
        const auto sOnly=dsp::ParametricEqParameters::create({*side.value()});
        const auto both=dsp::ParametricEqParameters::create({*t.value(),*side.value()});
        QVERIFY(tOnly&&sOnly&&both);
        QCOMPARE(a::candidate_activity_for_payload("rgsml.dsp.parametric-eq",*sOnly.value()),eq|stereo);
        QCOMPARE(a::candidate_activity_for_payload("rgsml.dsp.parametric-eq",*both.value()),eq|stereo|tonal);
        QCOMPARE(a::candidate_activity_for_edit("rgsml.dsp.parametric-eq",*tOnly.value(),true,*both.value(),true),eq|stereo);
        QCOMPARE(a::candidate_activity_for_edit("rgsml.dsp.parametric-eq",*tOnly.value(),false,*both.value(),true),eq|stereo|tonal);
        QCOMPARE(a::candidate_requested_domains({true,false,true,false}),tonal|stereo);
        QCOMPARE(a::candidate_domain_bit(4U),0U);
        auto state=std::make_shared<a::CandidateActivity>();
        {
            const a::CandidateActivity::Scope one{state,eq|stereo};
            {
                const a::CandidateActivity::Scope two{state,eq|tonal|dynamics|loudness};
                QCOMPARE(state->mask(),eq|tonal|dynamics|stereo|loudness);
            }
            QCOMPARE(state->mask(),eq|stereo);
        }
        QCOMPARE(state->mask(),0U);
    }
    void candidateActivityTracksOverlappingScopesAndClears() {
        auto state=std::make_shared<a::CandidateActivity>();
        const auto eq=a::candidate_activity_bit("rgsml.dsp.parametric-eq");
        const auto comp=a::candidate_activity_bit("rgsml.dsp.compressor");
        QVERIFY(eq&&comp&&eq!=comp);
        QCOMPARE(a::candidate_activity_bit("rgsml.dsp.master-monitor"),0U);
        QCOMPARE(state->mask(),0U);
        {
            const a::CandidateActivity::Scope one{state,eq};
            QCOMPARE(state->mask(),eq);
            {
                const a::CandidateActivity::Scope two{state,eq|comp};
                QCOMPARE(state->mask(),eq|comp);
            }
            QCOMPARE(state->mask(),eq);
        }
        QCOMPARE(state->mask(),0U);
        {
            const a::CandidateActivity::Scope fixed{state,0U};
            QCOMPARE(state->mask(),0U);
        }
        const auto next=std::make_shared<a::CandidateActivity>();
        const a::CandidateActivity::Scope stale{state,comp};
        QCOMPARE(next->mask(),0U);
    }
    void canonicalComplementPlanRequiresMeasuredDistinctImprovement() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto gain=canonical_gain_fixture_draft(*base,0.5);
        const auto alternate=canonical_gain_fixture_draft(*base,0.25);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(gain&&alternate&&transient);
        const canonical::SlotEdit edit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const auto dynamics=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(dynamics);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*gain},
            {{},canonical::SeedDisposition::ready,*dynamics},
            {{},canonical::SeedDisposition::ready,*alternate}};
        auto screen=canonical::screen_canonical_seeds(stream,canonical_loudness_cost(9.0),3U,
            [&](const canonical::CandidateDraft& trial) {
                return std::optional{canonical_scheduler_fixture_evidence(trial,
                    trial.candidate_identity==gain->candidate_identity?1.0:2.0)};
            });
        QVERIFY(screen&&screen->winner&&*screen->winner==0U);
        for(auto& row:screen->trials) {
            QVERIFY(row.observation&&row.admissible);
            row.observation->domain_proximity[1]=row.stream_index?0.4:0.1;
            row.observation->domain_proximity[3]=0.2;
        }
        const std::array<bool,4> requested{false,true,false,true};
        const auto plan=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,2U);
        QVERIFY(plan);QCOMPARE(plan->size(),std::size_t{1});
        const auto filtered=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,2U,
            [](const canonical::CandidateDraft&){return false;});
        QVERIFY(filtered&&filtered->empty());
        auto jointBudget=canonical::v2_joint_complement_budget(canonical::v2_seed_budget());
        QCOMPARE(jointBudget.total_attempts,32U);
        QCOMPARE(jointBudget.seed_attempts,16U);
        QCOMPARE(jointBudget.reserved_fresh_attempts,1U);
        QCOMPARE(jointBudget.complement_attempts,2U);
        const auto remaining=canonical::remaining_refinement_budget(jointBudget,16U,2U);
        QVERIFY(remaining&&remaining->max_attempts==12U);
        QCOMPARE(plan->front().complement_index,std::size_t{1});
        QVERIFY(!plan->front().draft.authorizes_apply());
        std::size_t calls=0;
        const auto round=canonical::evaluate_seed_complements(*base,stream,*screen,canonical_loudness_cost(9.0),allow,requested,2U,
            [&](const canonical::CandidateDraft& d){++calls;return std::optional{canonical_scheduler_fixture_evidence(d,0.5)};});
        QVERIFY(round&&round->winner&&round->evidence);
        QCOMPARE(calls,std::size_t{1});
        QCOMPARE(round->attempts.size(),std::size_t{1});
        QVERIFY(round->evidence->candidate_identity==plan->front().draft.candidate_identity);
        const auto equal=canonical::evaluate_seed_complements(*base,stream,*screen,canonical_loudness_cost(9.0),allow,requested,2U,
            [&](const canonical::CandidateDraft& d){return std::optional{canonical_scheduler_fixture_evidence(d,1.0)};});
        QVERIFY(equal&&!equal->winner&&!equal->evidence&&equal->attempts[0].trial.admissible);
        const auto rejected=canonical::evaluate_seed_complements(*base,stream,*screen,canonical_loudness_cost(9.0),allow,requested,2U,
            [&](const canonical::CandidateDraft& d){auto e=canonical_scheduler_fixture_evidence(d,0.0);e.safety.protected_k.reason=a::m11_frozen::NoRegressionReason::protected_component_regressed;return std::optional{e};});
        QVERIFY(rejected&&!rejected->winner&&!rejected->attempts[0].trial.admissible);
        std::atomic<bool> cancel{false};
        const auto cancelled=canonical::evaluate_seed_complements(*base,stream,*screen,canonical_loudness_cost(9.0),allow,requested,2U,
            [&](const canonical::CandidateDraft& d){cancel.store(true);return std::optional{canonical_scheduler_fixture_evidence(d,0.0)};},&cancel);
        QVERIFY(cancelled&&cancelled->cancelled&&!cancelled->winner&&!cancelled->evidence);
        QCOMPARE(cancelled->attempts.size(),std::size_t{1});
        screen->trials[1].admissible=false;
        const auto unsafe=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,2U);
        QVERIFY(unsafe&&unsafe->empty());
        screen->trials[1].admissible=true;
        screen->trials[1].observation->domain_proximity[1].reset();
        const auto missing=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,2U);
        QVERIFY(missing&&missing->empty());
        QVERIFY(!canonical::plan_seed_complements(*base,stream,*screen,allow,requested,3U));
        screen->cancelled=true;
        QVERIFY(!canonical::plan_seed_complements(*base,stream,*screen,allow,requested,2U));
    }
    void canonicalTwoCenterBudgetNeverAddsRenderAllowance() {
        canonical::IDIRPolicy policy;
        policy.coordinate_pair_blocks=true;
        policy.finer_second_pass=true;
        policy.gain_coupled_second_pass=true;
        policy.reserve_second_pass=true;
        for(std::uint32_t count=1U;count<=12U;++count){
            policy.max_attempts=count;
            const auto split=canonical::split_idir_for_alternate(policy);
            if(count<6U){QVERIFY(!split);continue;}
            QVERIFY(split);
            QCOMPARE(split->primary.max_attempts+split->alternate.max_attempts,count);
            QVERIFY(split->primary.max_attempts>=4U);
            QVERIFY(split->alternate.max_attempts>=2U);
            QCOMPARE(split->alternate.max_passes,1U);
            QVERIFY(!split->alternate.reserve_second_pass&&!split->alternate.gain_coupled_second_pass);
            QVERIFY(canonical::valid_idir_policy(split->primary)&&canonical::valid_idir_policy(split->alternate));
            for(std::uint32_t used=0;used<=split->primary.max_attempts;++used){
                const auto alternate=canonical::remaining_alternate_policy(*split,used);
                QVERIFY(alternate);
                QCOMPARE(alternate->max_attempts+used,count);
                QCOMPARE(alternate->max_passes,alternate->max_attempts>=4U?2U:1U);
                QVERIFY(canonical::valid_idir_policy(*alternate));
            }
            QVERIFY(!canonical::remaining_alternate_policy(*split,split->primary.max_attempts+1U));
        }
        policy.balanced_residual_priority=true;
        const auto split=canonical::split_idir_for_alternate(policy);QVERIFY(split);
        const auto alternate=canonical::remaining_alternate_policy(*split,5U);
        QVERIFY(alternate&&alternate->tonal_alternate_gain_first);
        QCOMPARE(alternate->max_attempts,7U);
        QVERIFY(alternate->gain_coupled_second_pass&&alternate->reserve_second_pass);
        QCOMPARE(canonical::idir_pass_attempt_limit(*alternate,0U),3U);
        const auto tight=canonical::remaining_alternate_policy(*split,split->primary.max_attempts);
        QVERIFY(tight&&!tight->gain_coupled_second_pass&&!tight->reserve_second_pass);
        const auto side=canonical::remaining_alternate_policy(*split,5U,2U);
        QVERIFY(side&&side->alternate_focus_domain==2U&&side->max_attempts==7U);
        QVERIFY(!canonical::remaining_alternate_policy(*split,5U,1U));
        QVERIFY(!canonical::remaining_alternate_policy(*split,5U,3U));
        policy.coordinate_pair_blocks=false;
        QVERIFY(!canonical::split_idir_for_alternate(policy));
    }
    void canonicalTonalAlternateRequiresAdmittedMeasuredImprovement() {
        canonical::SeedScreenEntry trial{};
        trial.measured=true;trial.admissible=true;trial.balanced_target=0.8;
        trial.observation.emplace();
        trial.observation->domain_proximity[0]=0.05;
        const auto eligible=[&]{return canonical::eligible_tonal_complement_alternate(trial,0.0,1.0);};
        QVERIFY(eligible());
        trial.admissible=false;QVERIFY(!eligible());
        trial.admissible=true;trial.measured=false;QVERIFY(!eligible());
        trial.measured=true;trial.balanced_target=1.0;QVERIFY(!eligible());
        trial.balanced_target=0.8;
        QVERIFY(!canonical::eligible_tonal_complement_alternate(trial,0.06,1.0));
        trial.observation->domain_proximity[0]=0.0;QVERIFY(!eligible());
        trial.observation->domain_proximity[0].reset();QVERIFY(!eligible());
        trial.observation->domain_proximity[0]=std::numeric_limits<double>::quiet_NaN();QVERIFY(!eligible());

        trial.observation->domain_proximity[2]=0.15;
        QVERIFY(canonical::eligible_spectral_complement_alternate(trial,2U,0.05,1.0));
        QVERIFY(!canonical::eligible_spectral_complement_alternate(trial,2U,0.20,1.0));
        QVERIFY(!canonical::eligible_spectral_complement_alternate(trial,1U,0.0,1.0));
        QVERIFY(!canonical::eligible_spectral_complement_alternate(trial,4U,0.0,1.0));
        trial.admissible=false;
        QVERIFY(!canonical::eligible_spectral_complement_alternate(trial,2U,0.05,1.0));
    }
    void canonicalCoexistencePrefersNearBestDynamicsPreservingTonalDonor() {
        // Synthetic ranking fixture. Neither the ranking nor admission
        // of a donor predicts the combined candidate's M11 outcome.
        QVERIFY(canonical::coexistence_tonal_precedes(0.0424,0.0528,-0.0007,-0.0040,0.0528));
        QVERIFY(!canonical::coexistence_tonal_precedes(0.0528,0.0424,-0.0040,-0.0007,0.0528));
        QVERIFY(canonical::coexistence_tonal_precedes(0.0528,0.025,-0.0040,0.1,0.0528));
        QVERIFY(!canonical::coexistence_tonal_precedes(0.025,0.0528,0.1,-0.0040,0.0528));
        QVERIFY(canonical::coexistence_tonal_precedes(0.0528,0.0424,-0.001,-0.001,0.0528));
        QVERIFY(!canonical::coexistence_tonal_precedes(0.0528,0.0528,-0.001,-0.001,0.0528));
    }
    void canonicalComplementPrioritizesWeakestRequestedDomain() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=canonical_gain_fixture_draft(*base,0.5);QVERIFY(gain);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(transient);
        const auto ms=dsp::StereoMsParameters::create(0.0,0.5);QVERIFY(ms);
        const canonical::SlotEdit trEdit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const canonical::SlotEdit msEdit{canonical::Slot::stereo,base->bindings[5].instance_id,*ms.value(),false};
        const auto dynamics=canonical::draft(*base,std::span<const canonical::SlotEdit>{&trEdit,1});
        const auto stereo=canonical::draft(*base,std::span<const canonical::SlotEdit>{&msEdit,1});
        QVERIFY(dynamics&&stereo);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*gain},
            {{},canonical::SeedDisposition::ready,*dynamics},
            {{},canonical::SeedDisposition::ready,*stereo}};
        auto screen=canonical::screen_canonical_seeds(stream,canonical_loudness_cost(9.0),3U,
            [&](const canonical::CandidateDraft& trial){
                return std::optional{canonical_scheduler_fixture_evidence(trial,
                    trial.candidate_identity==gain->candidate_identity?1.0:2.0)};
            });
        QVERIFY(screen&&screen->winner&&*screen->winner==0U);
        for(auto& row:screen->trials){
            QVERIFY(row.observation&&row.admissible);
            row.observation->domain_proximity[1]=row.stream_index==1U?0.3:0.1;
            row.observation->domain_proximity[2]=row.stream_index==2U?0.9:0.5;
        }
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const std::array<bool,4> requested{false,true,true,false};
        const auto ordinary=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,1U);
        const auto balanced=canonical::plan_seed_complements(*base,stream,*screen,allow,requested,1U,{},true);
        QVERIFY(ordinary&&ordinary->size()==1U&&ordinary->front().complement_index==2U);
        QVERIFY(balanced&&balanced->size()==1U&&balanced->front().complement_index==1U);
        QVERIFY(balanced->front().weakest_domain_advantage>0.0);
        const auto eval=[](const canonical::CandidateDraft& trial){
            return std::optional{canonical_scheduler_fixture_evidence(trial,0.5)};
        };
        const auto fixed=canonical_loudness_cost(9.0);
        const auto serial=canonical::evaluate_seed_complements(*base,stream,*screen,fixed,allow,requested,2U,eval,nullptr,{},true);
        QVERIFY(serial&&serial->attempts.size()==2U&&serial->winner&&serial->evidence);
        for(const bool memoryAllowed:{true,false}){
            canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
            canonical::SeedParallelContext ctx{runtime,{},[memoryAllowed]{
                const auto now=canonical::SeedBatchRuntime::Clock::now();
                const auto capacity=memoryAllowed?1024U:1U;
                return std::optional{canonical::SeedBatchRuntime::Sample{now,{capacity,capacity},{0U,0U},true}};
            }};
            std::atomic<unsigned> calls{0U};
            const canonical::IDIRBatchEvaluator batch=[&](std::span<const canonical::CandidateDraft> drafts){
                return canonical::evaluate_joined_idir_batch(drafts,[&](const canonical::CandidateDraft& trial){
                    calls.fetch_add(1U,std::memory_order_relaxed);return eval(trial);
                },ctx);
            };
            const auto joined=canonical::evaluate_seed_complements(*base,stream,*screen,fixed,allow,requested,2U,eval,nullptr,{},true,batch);
            QVERIFY(joined&&joined->winner&&joined->evidence&&runtime.clean());
            QCOMPARE(calls.load(),2U);
            QCOMPARE(joined->joined_attempts,std::size_t{2});
            QCOMPARE(joined->companion_completed,memoryAllowed?std::size_t{1}:std::size_t{0});
            QCOMPARE(*joined->winner,*serial->winner);
            QVERIFY(joined->evidence->candidate_identity==serial->evidence->candidate_identity);
            for(std::size_t i=0;i<2U;++i){
                QVERIFY(joined->attempts[i].proposal.draft.candidate_identity==serial->attempts[i].proposal.draft.candidate_identity);
                QCOMPARE(joined->attempts[i].trial.admissible,serial->attempts[i].trial.admissible);
            }
        }
    }
    void canonicalDisjointSeedMergePreservesOrdinaryGraphAndConsent() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto gain=canonical_gain_fixture_draft(*base,0.5);
        const auto alternate=canonical_gain_fixture_draft(*base,0.25);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(gain&&alternate&&transient);
        const canonical::SlotEdit edit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const auto dynamics=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(dynamics);
        const auto joint=canonical::merge_disjoint_seed_drafts(*base,*gain,*dynamics,allow);
        const auto reversed=canonical::merge_disjoint_seed_drafts(*base,*dynamics,*gain,allow);
        QVERIFY(joint&&reversed);
        QVERIFY(joint->candidate_identity==reversed->candidate_identity);
        const auto delta=canonical::draft_delta(*base,*joint);QVERIFY(delta);
        QCOMPARE(delta->size(),std::size_t{2});
        QVERIFY(joint->bindings[0]==gain->bindings[0]);
        QVERIFY(joint->bindings[3]==dynamics->bindings[3]);
        QVERIFY(joint->bindings[1]==base->bindings[1]);
        QCOMPARE(joint->chain.instances().size(),base->chain.instances().size());
        QVERIFY(!joint->authorizes_apply());
        QVERIFY(!canonical::merge_disjoint_seed_drafts(*base,*gain,*alternate,allow));
        QVERIFY(!canonical::merge_disjoint_seed_drafts(*base,*gain,*gain,allow));
        auto denied=allow;denied.allow_activation[3]=false;
        QVERIFY(!canonical::merge_disjoint_seed_drafts(*base,*gain,*dynamics,denied));
        auto tampered=*dynamics;tampered.candidate_identity.clear();
        QVERIFY(!canonical::merge_disjoint_seed_drafts(*base,*gain,tampered,allow));
    }
    void canonicalSeedArchiveNominatesDistinctSafeCenters() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=canonical_gain_fixture_draft(*base,0.5);QVERIFY(gain);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(transient);
        const canonical::SlotEdit edit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const auto dynamics=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(dynamics);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto joint=canonical::merge_disjoint_seed_drafts(*base,*gain,*dynamics,allow);QVERIFY(joint);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*gain},
            {{},canonical::SeedDisposition::ready,*dynamics},
            {{},canonical::SeedDisposition::ready,*joint}};
        canonical::SeedScreenResult screen;
        for(std::size_t i=0;i<stream.size();++i) {
            canonical::AttemptObservation obs;obs.peak_pass=true;obs.protected_pass=true;
            obs.domain_target={1.0,1.0,1.0,1.0};obs.domain_proximity={0.1,0.1,0.1,0.1};
            obs.domain_proximity[0]=i==0U?0.4:0.1;
            obs.domain_proximity[1]=i==1U?0.5:0.1;
            // The fixture starts with Gain active even in the TS-only edit.
            // Make the combined candidate strictly better than that second center.
            screen.trials.push_back({i,true,true,i==0U?1.0:(i==1U?3.0:2.0),obs,0});
        }
        const std::array<bool,4> requested{true,true,true,true};
        auto archive=canonical::nominate_seed_centers(stream,screen,requested);
        QVERIFY(archive.overall==std::optional<std::size_t>{0U});
        QVERIFY(archive.tonal==std::optional<std::size_t>{0U});
        QVERIFY(archive.dynamics==std::optional<std::size_t>{1U});
        QVERIFY(archive.active_gain_joint==std::optional<std::size_t>{2U});
        QCOMPARE(archive.distinct().size(),std::size_t{3});
        screen.trials[2].observation->peak_pass=false;
        QVERIFY(canonical::nominate_seed_centers(stream,screen,requested).active_gain_joint==std::optional<std::size_t>{1U});
        screen.trials[1].observation->domain_proximity[1].reset();
        QVERIFY(canonical::nominate_seed_centers(stream,screen,requested).dynamics==std::optional<std::size_t>{0U});
        screen.cancelled=true;
        QVERIFY(canonical::nominate_seed_centers(stream,screen,requested).distinct().empty());
    }
    void canonicalMeasuredTonalGainRoundRequiresNewAdmission() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto band=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000784"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,-2.0,0.707});
        QVERIFY(band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto parent=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(parent);
        canonical::SeedRequest request;request.family.tonal_eq_prefix=1U;
        const std::vector<canonical::SeedStreamEntry> stream{{request,canonical::SeedDisposition::ready,*parent}};
        canonical::SeedScreenResult screen;
        screen.winner=0U;screen.evidence=canonical_scheduler_fixture_evidence(*parent,2.0);
        canonical::AttemptObservation obs;obs.peak_pass=true;obs.protected_pass=true;obs.stereo_pass=true;
        obs.independent_ceiling=0.0;obs.full_m16_peak=0.8;obs.measured_l01_db=-15.0;
        obs.domain_proximity[0]=0.2;
        screen.trials.push_back({0U,true,true,0.5,obs,0});
        canonical::SearchBudget budget;budget.total_attempts=16U;budget.seed_attempts=8U;
        budget.refinement.max_attempts=7U;budget.tonal_gain_attempts=2U;
        QVERIFY(canonical::valid_search_budget(budget));
        const auto remaining=canonical::remaining_refinement_budget(budget,8U,0U,0U,2U);
        QVERIFY(remaining&&remaining->max_attempts==5U);
        QVERIFY(!canonical::remaining_refinement_budget(budget,8U,0U,0U,3U));
        budget.peak_repair_attempts=1U;
        QVERIFY(!canonical::valid_search_budget(budget));
        const auto fixed=canonical_loudness_cost(4.0);
        const auto plans=canonical::plan_tonal_gain_probes(*base,stream,screen,allow,0.0,-12.0,2U);
        QVERIFY(plans&&plans->size()==1U);
        QCOMPARE(plans->front().parent_l01_db,-15.0);
        QCOMPARE(plans->front().target_l01_db,-12.0);
        std::size_t invocations=0U;
        const auto rejected=canonical::evaluate_tonal_gain_probes(*base,stream,screen,fixed,allow,0.0,-12.0,2U,
            [&](const auto& candidate)->std::optional<canonical::NativeDraftQualification>{
                ++invocations;
                return canonical_scheduler_fixture_evidence(candidate,3.0);
            });
        QVERIFY(rejected&&rejected->attempts.size()==1U&&!rejected->winner);
        const auto accepted=canonical::evaluate_tonal_gain_probes(*base,stream,screen,fixed,allow,0.0,-12.0,2U,
            [&](const auto& candidate)->std::optional<canonical::NativeDraftQualification>{
                ++invocations;
                return canonical_scheduler_fixture_evidence(candidate,1.0);
            });
        QVERIFY(accepted&&accepted->winner&&accepted->evidence);
        QCOMPARE(invocations,std::size_t{2});
        QVERIFY(accepted->evidence->candidate_identity==accepted->attempts[0].proposal.draft.candidate_identity);
        screen.trials[0].observation->measured_l01_db.reset();
        const auto missing=canonical::plan_tonal_gain_probes(*base,stream,screen,allow,0.0,-12.0,2U);
        QVERIFY(missing&&missing->empty());
        screen.trials[0].observation->measured_l01_db=-15.0;
        screen.trials[0].observation->domain_proximity[0]=-0.1;
        const auto regressed=canonical::plan_tonal_gain_probes(*base,stream,screen,allow,0.0,-12.0,2U);
        QVERIFY(regressed&&regressed->empty());
        screen.trials[0].observation->domain_proximity[0]=0.2;
        screen.trials[0].admissible=false;
        const auto unsafe=canonical::plan_tonal_gain_probes(*base,stream,screen,allow,0.0,-12.0,2U);
        QVERIFY(unsafe&&unsafe->empty());
    }
    void canonicalMeasuredTonalGainUsesParentPeakAndPreservesPeq() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto band=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000783"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,-2.0,0.707});
        QVERIFY(band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto parent=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(parent);
        auto evidence=canonical_scheduler_fixture_evidence(*parent,1.0);
        evidence.full_m16_peak=0.8;evidence.independent_ceiling=0.0;
        const auto next=canonical::propose_measured_tonal_gain(*base,*parent,evidence,allow,0.0,4.0);
        QVERIFY(next);
        const double expected=-20.0*std::log10(0.8)-0.1;
        QVERIFY(std::abs(std::get<dsp::GainParameters>(next->bindings[0].parameters).gain_db()-expected)<1e-10);
        for(std::size_t i=1;i<parent->bindings.size();++i)
            QVERIFY(next->bindings[i]==parent->bindings[i]);
        QVERIFY(!next->authorizes_apply());
        auto denied=allow;denied.allow_payload_change[0]=false;
        QVERIFY(!canonical::propose_measured_tonal_gain(*base,*parent,evidence,denied,0.0,4.0));
        QVERIFY(!canonical::propose_measured_tonal_gain(*base,*parent,evidence,allow,0.0,-4.0));
        evidence.full_m16_peak=1.0;
        QVERIFY(!canonical::propose_measured_tonal_gain(*base,*parent,evidence,allow,0.0,4.0));
        evidence.full_m16_peak=0.8;evidence.candidate_identity.clear();
        QVERIFY(!canonical::propose_measured_tonal_gain(*base,*parent,evidence,allow,0.0,4.0));
    }
    void canonicalTonalGeometryRefitNeverWorsensGainOnlyProxy() {
        const auto fs=core::SampleRate::create(48000);QVERIFY(fs);
        const auto id=uuid("be000000-0000-4000-8000-000000000787");
        const auto initial=dsp::EqBandParameters::create(id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,2.0,0.707});
        const auto desired=dsp::EqBandParameters::create(id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1300.0,2.0,1.0});
        QVERIFY(initial&&desired);
        const auto eq=dsp::ParametricEqParameters::create({*initial.value()});QVERIFY(eq);
        const std::vector<double> frequencies{250,500,700,1000,1200,1400,1700,2200,4000};
        const auto curve=dsp::evaluate_band_response(*desired.value(),frequencies,*fs.value());QVERIFY(curve);
        std::vector<a::m09_frozen::NativeEqFitCell> cells;
        for(std::size_t i=0;i<frequencies.size();++i)
            cells.push_back({frequencies[i],(*curve.value())[i].magnitude_db,1.0,false});
        const auto gain=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value());
        const auto geometry=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value(),true);
        QVERIFY(gain&&geometry&&geometry->geometry_moves>0U);
        QVERIFY(geometry->final_proxy_cost<gain->final_proxy_cost);
        QCOMPARE(geometry->accepted_moves,gain->accepted_moves);
        const auto& band=geometry->payload.bands().front();
        QVERIFY(band.band_id()==id&&band.routing()==dsp::EqRouting::STEREO);
        const auto& shape=std::get<dsp::BellPayload>(band.payload());
        QVERIFY(shape.frequency_hz>=1000.0/std::sqrt(2.0)&&shape.frequency_hz<=1000.0*std::sqrt(2.0));
        QVERIFY(shape.q>=0.707/2.0&&shape.q<=0.707*2.0);
        const auto again=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value(),true);
        QVERIFY(again&&again->payload==geometry->payload);
    }
    void canonicalTonalJointRefitPreservesNativeShape() {
        const auto fs=core::SampleRate::create(48000);QVERIFY(fs);
        const auto one=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000781"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{500.0,0.0,0.707});
        const auto two=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000782"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{2500.0,0.0,0.707});
        QVERIFY(one&&two);
        const auto eq=dsp::ParametricEqParameters::create({*one.value(),*two.value()});QVERIFY(eq);
        std::vector<a::m09_frozen::NativeEqFitCell> cells{
            {100.0,0.0,0.1,true},{250.0,0.5,0.1,false},{500.0,2.0,0.2,false},
            {1000.0,0.5,0.2,false},{2500.0,-2.0,0.2,false},{5000.0,-0.5,0.1,false},
            {10000.0,0.0,0.1,true}};
        const auto result=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value());
        QVERIFY(result&&result->accepted_moves>0U);
        QVERIFY(result->final_proxy_cost<result->initial_proxy_cost);
        QCOMPARE(result->payload.bands().size(),std::size_t{2});
        for(std::size_t i=0;i<2U;++i) {
            const auto& original=eq.value()->bands()[i];const auto& fitted=result->payload.bands()[i];
            QVERIFY(original.band_id()==fitted.band_id());
            QVERIFY(original.routing()==fitted.routing());
            const auto& before=std::get<dsp::BellPayload>(original.payload());
            const auto& after=std::get<dsp::BellPayload>(fitted.payload());
            QCOMPARE(before.frequency_hz,after.frequency_hz);
            QCOMPARE(before.q,after.q);
            QVERIFY(std::abs(after.gain_db)<=3.0);
        }
        const auto again=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value());
        QVERIFY(again&&again->payload==result->payload);
        // Measured fractions are a different physical quantity from
        // paired support. Refit must work with a nonuniform distribution
        // and reject incomplete or physically impossible energy mass.
        for(std::size_t i=0;i<cells.size();++i)
            cells[i].fixed_power_fraction_db=10.0*std::log10(i==2U?0.45:0.05);
        const auto energy=canonical::refit_tonal_seed(*eq.value(),cells,*fs.value());
        QVERIFY(energy&&energy->accepted_moves>0U&&energy->final_proxy_cost<energy->initial_proxy_cost);
        cells[0].fixed_power_fraction_db.reset();
        QVERIFY(!canonical::refit_tonal_seed(*eq.value(),cells,*fs.value()));
        cells[0].fixed_power_fraction_db=0.0;
        QVERIFY(!canonical::refit_tonal_seed(*eq.value(),cells,*fs.value()));
        for(auto& c:cells)c.fixed_power_fraction_db.reset();
        cells[0].residual_db=1.0;
        QVERIFY(!canonical::refit_tonal_seed(*eq.value(),cells,*fs.value()));
    }
    void canonicalDynamicsAugmentationPreservesExactMultidomainParent() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto parent=canonical_gain_fixture_draft(*base,0.5);QVERIFY(parent);
        const auto otherGain=dsp::GainParameters::create(0.25);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        QVERIFY(otherGain&&transient&&comp);
        const std::array<canonical::SlotEdit,3> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*otherGain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false},
            {canonical::Slot::compressor,base->bindings[4].instance_id,*comp.value(),false}}};
        const auto donor=canonical::draft(*base,edits);QVERIFY(donor);
        const auto augmented=canonical::augment_missing_dynamics_role(*base,*parent,*donor,canonical::Slot::compressor,allow);
        QVERIFY(augmented);
        QVERIFY(augmented->bindings[0]==parent->bindings[0]);
        QVERIFY(augmented->bindings[3]==parent->bindings[3]);
        QVERIFY(augmented->bindings[4]==donor->bindings[4]);
        QVERIFY(augmented->chain.instances()[4].active());
        QVERIFY(!augmented->chain.instances()[3].active());
        QVERIFY(!augmented->authorizes_apply());
        QVERIFY(!canonical::augment_missing_dynamics_role(*base,*augmented,*donor,canonical::Slot::compressor,allow));
        QVERIFY(!canonical::augment_missing_dynamics_role(*base,*parent,*donor,canonical::Slot::input_gain,allow));
        auto denied=allow;denied.allow_activation[4]=false;
        QVERIFY(!canonical::augment_missing_dynamics_role(*base,*parent,*donor,canonical::Slot::compressor,denied));
        auto stale=*donor;stale.candidate_identity.clear();
        QVERIFY(!canonical::augment_missing_dynamics_role(*base,*parent,stale,canonical::Slot::compressor,allow));
    }
    void canonicalStandaloneCoverageReservesDistinctLegalRoles() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        const auto gain=dsp::GainParameters::create(1.0);
        QVERIFY(comp&&transient&&gain);
        m09::NativeFamilySeedBank bank;
        bank.macro[0]=m09::NativeCompressorSeed{*comp.value(),0.5,-20.0,false};
        bank.micro[2]=*transient.value();
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),1.0,-3.0,false,false};
        m09::AbstractFamilyChoice joint; joint.macro=m09::MacroMode::linked_max;
        joint.micro=m09::MicroMode::balanced;
        m09::AbstractFamilyChoice c;c.macro=joint.macro;
        m09::AbstractFamilyChoice t;t.micro=joint.micro;
        m09::AbstractFamilyChoice g;g.loudness=m09::LoudnessMode::gain;
        const std::vector<canonical::SeedRequest> original{{joint},{c},{c},{t},{g},
            {g,canonical::GainDestination::p2_drive}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        auto order=original;
        QVERIFY(canonical::prioritize_standalone_roles(*base,bank,allow,order));
        QCOMPARE(order.size(),original.size());
        QVERIFY(order[0].family.macro==c.macro&&order[0].family.micro==m09::MicroMode::none);
        QVERIFY(order[1].family.micro==t.micro&&order[1].family.macro==m09::MacroMode::none);
        QVERIFY(order[2].family.loudness==g.loudness);
        QVERIFY(order[3].family.macro==joint.macro&&order[3].family.micro==joint.micro);
        const auto stream=canonical::canonical_seed_stream(*base,bank,order,allow,3U);
        QVERIFY(stream);
        for(std::size_t i=0;i<3U;++i)QVERIFY((*stream)[i].candidate);
        QVERIFY((*stream)[3].disposition==canonical::SeedDisposition::budget_excluded);
        allow.allow_activation[4]=false;
        order=original;
        QVERIFY(canonical::prioritize_standalone_roles(*base,bank,allow,order));
        QVERIFY(order[0].family.micro==t.micro);
        QVERIFY(order[1].family.loudness==g.loudness);
        QVERIFY(order[2].family.macro==joint.macro&&order[2].family.micro==joint.micro);
    }
    void canonicalUnifiedSearchBudgetReservesFreshReplay() {
        canonical::SearchBudget budget;
        QVERIFY(canonical::valid_search_budget(budget));
        budget.total_attempts=5U;budget.seed_attempts=2U;
        budget.refinement.max_attempts=12U;
        const auto allSeeds=canonical::remaining_refinement_budget(budget,2U);
        QVERIFY(allSeeds&&allSeeds->max_attempts==2U);
        const auto oneSeed=canonical::remaining_refinement_budget(budget,1U);
        QVERIFY(oneSeed&&oneSeed->max_attempts==3U);
        QVERIFY(!canonical::remaining_refinement_budget(budget,3U));
        QVERIFY(!canonical::remaining_refinement_budget(budget,2U,1U));
        budget.complement_attempts=1U;
        QVERIFY(canonical::valid_search_budget(budget));
        const auto afterComplement=canonical::remaining_refinement_budget(budget,2U,1U);
        QVERIFY(afterComplement&&afterComplement->max_attempts==1U);
        QVERIFY(!canonical::remaining_refinement_budget(budget,2U,2U));
        budget.complement_attempts=2U;QVERIFY(!canonical::valid_search_budget(budget));
        budget.complement_attempts=0U;
        budget.peak_repair_attempts=1U;
        QVERIFY(canonical::valid_search_budget(budget));
        const auto afterRepair=canonical::remaining_refinement_budget(budget,2U,0U,1U);
        QVERIFY(afterRepair&&afterRepair->max_attempts==1U);
        QVERIFY(!canonical::remaining_refinement_budget(budget,2U,0U,2U));
        budget.complement_attempts=1U;QVERIFY(!canonical::valid_search_budget(budget));
        budget.complement_attempts=0U;budget.peak_repair_attempts=2U;
        QVERIFY(!canonical::valid_search_budget(budget));
        budget.peak_repair_attempts=0U;
        budget.reserved_fresh_attempts=0U;QVERIFY(!canonical::valid_search_budget(budget));
        budget.reserved_fresh_attempts=1U;budget.total_attempts=3U;
        QVERIFY(!canonical::valid_search_budget(budget));
        budget.total_attempts=801U;QVERIFY(!canonical::valid_search_budget(budget));
    }
    void canonicalBalancedResidualAttributionReconciles() {
        a::BindingResiduals residuals{};
        auto fixed=canonical_loudness_cost(20.0),current=canonical_loudness_cost(5.0);
        fixed.domain_loss[0]=4.0;fixed.j_target=12.0;fixed.effective_coverage[0]=1.0;
        current.domain_loss[0]=2.0;current.j_target=3.5;current.effective_coverage[0]=1.0;
        residuals[0].residual_mass=0.8;residuals[0].weighted_loss=1.5;
        residuals[5].residual_mass=0.2;residuals[5].weighted_loss=0.5;
        residuals[24].residual_mass=1.0;residuals[24].weighted_loss=5.0;
        const auto result=a::balanced_residual_attribution(residuals,fixed,current);QVERIFY(result);
        QCOMPARE(result->balanced_target,4.5);
        QCOMPARE(result->contributions[0],2.25);
        QCOMPARE(result->contributions[5],0.75);
        QCOMPARE(result->contributions[24],1.5);
        residuals[0].weighted_loss=0.0;
        QVERIFY(!a::balanced_residual_attribution(residuals,fixed,current));
    }
    void canonicalResidualRoutesMatchM07BindingIds() {
        using S=canonical::Slot;
        const auto mapped=[](std::size_t binding,S slot){
            return canonical::residual_routes(a::m07_frozen::kBindings[binding].binding_id)[*canonical::slot_index(slot)];
        };
        QVERIFY(mapped(0U,S::peq)&&mapped(5U,S::peq));
        QVERIFY(mapped(15U,S::dynamic_eq)&&mapped(16U,S::dynamic_eq)&&mapped(17U,S::dynamic_eq));
        QVERIFY(!mapped(15U,S::compressor)&&!mapped(16U,S::transient));
        QVERIFY(mapped(20U,S::peq)&&mapped(20U,S::stereo));
        QVERIFY(!mapped(22U,S::peq)&&mapped(22U,S::stereo));
        QVERIFY(mapped(24U,S::input_gain)&&mapped(24U,S::p2));
    }
    void canonicalBalancedPrioritiesAvoidDoubleCounting() {
        a::BindingResiduals residuals{};
        a::m10_frozen::TargetCost fixed,current;
        fixed.status=current.status=a::m10_frozen::TargetCostStatus::measured;
        fixed.domain_loss[2]=8.0;fixed.j_target=8.0;
        current.domain_loss[2]=4.0;current.j_target=4.0;
        residuals[20].residual_mass=1.0;residuals[20].weighted_loss=4.0;
        canonical::InteractionMask eligible{true,true,true,true,true,true,true};
        auto priority=canonical::balanced_idir_priorities(residuals,fixed,current,eligible);
        QVERIFY(priority&&priority->size()==2U);
        QVERIFY(priority->front().slot==canonical::Slot::peq);
        QCOMPARE((*priority)[0].evidence_weight,2.0);QCOMPARE((*priority)[1].evidence_weight,2.0);
        eligible[1]=false;
        priority=canonical::balanced_idir_priorities(residuals,fixed,current,eligible);
        QVERIFY(priority&&priority->size()==1U&&priority->front().slot==canonical::Slot::stereo);
        QCOMPARE(priority->front().evidence_weight,4.0);
    }
    void canonicalWeakestDomainPriorityUsesOnlyMeasuredCorrectiveResiduals() {
        a::BindingResiduals residuals{};
        auto fixed=canonical_loudness_cost(20.0),current=canonical_loudness_cost(5.0);
        fixed.domain_loss[0]=4.0;fixed.j_target=12.0;fixed.effective_coverage[0]=1.0;
        current.domain_loss[0]=2.0;current.j_target=3.5;current.effective_coverage[0]=1.0;
        residuals[0].residual_mass=0.8;residuals[0].weighted_loss=1.5;
        residuals[5].residual_mass=0.2;residuals[5].weighted_loss=0.5;
        residuals[24].residual_mass=1.0;residuals[24].weighted_loss=5.0;
        canonical::InteractionMask eligible{true,true,true,true,true,true,true};
        std::array<std::optional<double>,4> proximity{0.01,std::nullopt,std::nullopt,0.5};
        using S=canonical::Slot;
        const auto choose=[&]{return canonical::weakest_domain_idir_slot(residuals,fixed,current,eligible,proximity);};
        const auto reachable=[&]{return canonical::weakest_reachable_idir_domain(residuals,fixed,current,eligible,proximity);};
        QVERIFY(choose()==S::peq);
        auto route=reachable();QVERIFY(route&&route->domain==0U&&route->slot==S::peq);
        eligible[1]=false;
        QVERIFY(!choose()); // strict historical helper remains unchanged
        route=reachable();QVERIFY(route&&route->domain==3U&&route->slot==S::input_gain);
        eligible.fill(false);
        QVERIFY(!reachable());
        eligible.fill(true);
        proximity[0]=0.7;
        QVERIFY(choose()==S::input_gain);
        route=reachable();QVERIFY(route&&route->domain==3U&&route->slot==S::input_gain);
        proximity[0]=std::nullopt;
        QVERIFY(!choose()); // missing corrective measurement is not zero
        QVERIFY(!reachable());
        proximity[0]=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!choose());
        QVERIFY(!reachable());
    }
    void canonicalPairProposalsRespectBoundsAndCenter() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,6.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto pair=canonical::canonical_coordinate_pair(*inventory,0U,0.125);
        QVERIFY(pair&&pair->directions.size()==1U);
        QCOMPARE(pair->directions.front().normalized[0],0.875);
        QVERIFY(pair->directions.front().center_identity==center->candidate_identity);
        QVERIFY(!canonical::canonical_coordinate_pair(*inventory,1U,0.125));
        QVERIFY(!canonical::canonical_coordinate_pair(*inventory,0U,0.3));
    }
    void canonicalPairDecodeRequiresAuthenticCenter() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto pair=canonical::decode_coordinate_pair(*base,*center,*inventory,0U,0.125,{});
        QVERIFY(pair&&pair->size()==2U);
        const std::vector<a::m10_frozen::ExactCacheBytes> seen{pair->front().candidate_identity};
        const auto remaining=canonical::decode_coordinate_pair(*base,*center,*inventory,0U,0.125,seen);
        QVERIFY(remaining&&remaining->size()==1U);
        QVERIFY(remaining->front().candidate_identity==pair->back().candidate_identity);
        auto invalid=*inventory;invalid.bindings[0].weight+=1.0;
        QVERIFY(!canonical::decode_coordinate_pair(*base,*center,invalid,0U,0.125,{}));
    }
    void canonicalComponentResidualPriorityReconciles() {
        a::BindingResiduals residuals{};
        auto fixed=canonical_loudness_cost(8.0),current=canonical_loudness_cost(4.0);
        residuals[24].residual_mass=1.0;residuals[24].weighted_loss=4.0;
        std::vector<a::NativeComponentResidual> components{
            {24U,0U,"a",1.0,0.25,1.0},{24U,1U,"b",-2.0,0.75,3.0}};
        auto ranked=a::rank_native_component_residuals(components,residuals,fixed,current);
        QVERIFY(ranked&&ranked->size()==2U);
        QCOMPARE(ranked->front().component_index,std::size_t{1});
        QCOMPARE(ranked->front().contribution,3.0);
        QCOMPARE(ranked->front().target_minus_current,-2.0);
        components[1].component_index=0U;
        QVERIFY(!a::rank_native_component_residuals(components,residuals,fixed,current));
        components[1].component_index=1U;components[1].mass=0.5;
        QVERIFY(!a::rank_native_component_residuals(components,residuals,fixed,current));
    }
    void canonicalM19PredictiveGainTrimUsesEnergyAndHeadroom() {
        const auto attenuation=canonical::bounded_predictive_gain_trim(0.0,2.0,0.9,0.0);
        QVERIFY(attenuation);QCOMPARE(*attenuation,-2.0);
        const auto bounded=canonical::bounded_predictive_gain_trim(6.0,1.0,0.99,0.0);
        QVERIFY(bounded);QCOMPARE(*bounded,0.0);
        const auto correction=canonical::bounded_predictive_gain_trim(1.0,-0.5,0.5,0.0);
        QVERIFY(correction);QCOMPARE(*correction,1.5);
        const auto lower=canonical::bounded_predictive_gain_trim(-9.0,1.0,0.9,0.0);
        QVERIFY(lower);QCOMPARE(*lower,-3.0);
        QVERIFY(!canonical::bounded_predictive_gain_trim(1.0,1.0,0.0,0.0));
    }
    void multibandV2TypedStrengthAndEvidenceGuards() {
        namespace mb=canonical::mbeq_v2;
        std::vector<core::Uuid> ids;
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<32U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xfa;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            ids.emplace_back(bytes);
            const auto band=mb::payload({ids.back(),300.0+100.0*static_cast<double>(i),
                i%2U?1.0:-2.0,1.4});
            QVERIFY(band);bands.push_back(*band.value());
        }
        const auto typed=dsp::MultiBandEqParameters::create(bands);QVERIFY(typed);
        const auto scaled=mb::scaled_payload(*typed.value(),0.5);QVERIFY(scaled);
        QCOMPARE(scaled->bands().size(),std::size_t{32});
        for(std::size_t i=0;i<bands.size();++i){
            const auto& original=bands[i];const auto& next=scaled->bands()[i];
            QVERIFY(original.band_id()==next.band_id());
            QVERIFY(original.routing()==next.routing()&&original.enabled()==next.enabled());
            const auto old=std::get<dsp::BellPayload>(original.payload());
            const auto now=std::get<dsp::BellPayload>(next.payload());
            QCOMPARE(now.frequency_hz,old.frequency_hz);
            QCOMPARE(now.q,old.q);
            QCOMPARE(now.gain_db,old.gain_db*0.5);
        }
        QVERIFY(!mb::scaled_payload(*typed.value(),0.0));
        QVERIFY(!mb::scaled_payload(*typed.value(),1.1));
        QVERIFY(!mb::scaled_payload(*typed.value(),std::numeric_limits<double>::quiet_NaN()));
        const auto rate=core::SampleRate::create(48000);QVERIFY(rate);
        const std::vector<double> hz{20.0,100.0,1000.0,4000.0,16000.0};
        const auto direct=dsp::evaluate_multiband_eq_response(*scaled,hz,*rate.value());QVERIFY(direct);
        std::vector<double> cascade(hz.size(),0.0);
        for(std::size_t first=0;first<scaled->bands().size();first+=6U){
            const auto last=(std::min)(first+6U,scaled->bands().size());
            const auto block=dsp::ParametricEqParameters::create(
                {scaled->bands().begin()+static_cast<std::ptrdiff_t>(first),
                 scaled->bands().begin()+static_cast<std::ptrdiff_t>(last)});
            QVERIFY(block);
            const auto response=dsp::evaluate_parametric_eq_response(*block.value(),hz,*rate.value());QVERIFY(response);
            for(std::size_t i=0;i<hz.size();++i)cascade[i]+=(*response.value())[i].magnitude_db;
        }
        for(std::size_t i=0;i<hz.size();++i)
            QVERIFY(std::abs(cascade[i]-(*direct.value())[i].magnitude_db)<1e-8);
        const a::m11_frozen::NativeFixedPopulation absent;
        const a::m08_frozen::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
        QVERIFY(!mb::fit(absent,amount,ids));
        auto duplicate=ids;duplicate.back()=duplicate.front();
        QVERIFY(!mb::fit(absent,amount,duplicate));
        const std::atomic<bool> cancelled{true};
        QVERIFY(!mb::fit(absent,amount,ids,&cancelled));
        mb::Fit proposal;proposal.cap=32U;proposal.payload=*typed.value();
        QVERIFY(!proposal.authorizes_apply());
        QVERIFY(!mb::project_d10(absent,amount,proposal,0.5));
        QVERIFY(!mb::select_d10(absent,amount,proposal,&cancelled));
    }
    void multibandV2FullOrdinarySeedAnchor() {
        namespace mb=canonical::mbeq_v2;
        using F=a::m09_frozen::NativeField;
        const auto base=canonical_fixture(true,true);QVERIFY(base);
        const auto instance=id("be000000-0000-4000-8000-000000000799");
        std::vector<dsp::EqBandParameters> bands;
        for(std::size_t i=0;i<32U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xfa;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            const auto band=mb::payload({core::Uuid{bytes},300.0+100.0*static_cast<double>(i),
                i%2U?1.0:-2.0,1.4});
            QVERIFY(band);bands.push_back(*band.value());
        }
        const auto eq=dsp::MultiBandEqParameters::create(bands);QVERIFY(eq);
        canonical::SearchBudget budget;budget.total_attempts=7U;budget.seed_attempts=4U;
        budget.refinement.max_attempts=2U;
        canonical::SeedPermissions allow;allow.allow_ordinary_additions=true;
        allow.allow_payload_change[1]=allow.allow_activation[1]=true;
        const std::array<bool,4> tonal{true,false,false,false};
        const canonical::EngineSeedRequest request{*base,48000,tonal,0.0,budget,allow,{},{}};
        const auto seed=canonical::stage_v2_mbeq_seed(request,*eq.value(),instance);
        QVERIFY(seed&&seed->entry.candidate);
        const auto& draft=*seed->entry.candidate;
        QCOMPARE(seed->anchor.bindings.size(),std::size_t{32});
        QCOMPARE(draft.chain.instances().size(),base->chain.instances().size()+1U);
        QVERIFY(draft.chain.instances().back()==base->chain.instances().back());
        const auto count=canonical::delta_complexity(*base,draft);
        QVERIFY(count&&count->mbeq);
        QCOMPARE(count->bands,32U);QCOMPARE(count->modules,1U);
        const auto cost=canonical::canonical_delta_complexity_cost(*count);
        QVERIFY(cost&&*cost>1.0);
        QVERIFY(!a::m10_frozen::complexity_cost(1U,32U));
        std::vector<double> center;
        for(const auto& coord:seed->anchor.bindings){
            QVERIFY(coord.request.instance==instance&&coord.request.field==F::gain_db);
            center.push_back(coord.initial_u);
        }
        center[0]=0.5;
        const auto changed=canonical::decode_coordinates(*base,draft,seed->anchor,center);
        QVERIFY(changed&&changed->candidate_identity!=draft.candidate_identity);
        const auto additions=canonical::reconstruct_ordinary_additions(base->registry,base->chain,base->bindings,
            changed->chain,changed->bindings);
        QVERIFY(additions&&additions->size()==1U);
        const auto* decoded=std::get_if<dsp::MultiBandEqParameters>(&additions->front().parameters);
        QVERIFY(decoded&&decoded->bands().size()==32U);
        QCOMPARE(std::get<dsp::BellPayload>(decoded->bands().front().payload()).gain_db,0.0);
        for(std::size_t i=1;i<bands.size();++i)QVERIFY(decoded->bands()[i]==bands[i]);
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*changed,allow,tonal));
        const std::array<bool,4> stereo{false,false,true,false};
        const canonical::EngineSeedRequest wrongDomain{*base,48000,stereo,0.0,budget,allow,{},{}};
        QVERIFY(!canonical::stage_v2_mbeq_seed(wrongDomain,*eq.value(),instance));
        auto denied=allow;denied.allow_payload_change[1]=false;
        const canonical::EngineSeedRequest deniedRequest{*base,48000,tonal,0.0,budget,denied,{},{}};
        QVERIFY(!canonical::stage_v2_mbeq_seed(deniedRequest,*eq.value(),instance));
        const std::array<core::Uuid,1> protectedIds{instance.uuid()};
        const canonical::EngineSeedRequest collision{*base,48000,tonal,0.0,budget,allow,protectedIds,{}};
        QVERIFY(!canonical::stage_v2_mbeq_seed(collision,*eq.value(),instance));
        auto forged=seed->anchor;forged.bindings[0].reference_u=0.1;
        QVERIFY(!canonical::decode_coordinates(*base,draft,forged,center));
        // A full mixed budget must retain the only Loudness seed and
        // the primary PEQ witness; MBEQ may replace redundant Tonal.
        auto mixedAllow=allow;mixedAllow.allow_payload_change[0]=true;
        mixedAllow.allow_activation[0]=true;mixedAllow.allow_existing_activation=true;
        const std::array<bool,4> joint{true,false,false,true};
        const canonical::EngineSeedRequest jointRequest{*base,48000,joint,0.0,budget,mixedAllow,{},{}};
        canonical::MixedOrdinarySeedStream pool;
        for(double gain:{-1.0,-2.0,-3.0}){
            const auto one=dsp::EqBandParameters::create(bands.front().band_id(),true,
                dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,gain,1.4});
            QVERIFY(one);
            const auto typed=dsp::ParametricEqParameters::create({*one.value()});QVERIFY(typed);
            const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*typed.value(),false};
            const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
            QVERIFY(candidate);
            const canonical::CoordinateRequest coordinate{canonical::Slot::peq,base->bindings[1].instance_id,
                F::gain_db,bands.front().band_id(),{},{}};
            const auto anchor=canonical::search_coordinates(*base,*candidate,
                std::span<const canonical::CoordinateRequest>{&coordinate,1},48000,mixedAllow);
            QVERIFY(anchor);
            pool.entries.push_back({{},canonical::SeedDisposition::ready,*candidate});
            pool.anchors.push_back(*anchor);++pool.existing;
        }
        const auto gainCandidate=canonical_gain_fixture_draft(*base,1.0);QVERIFY(gainCandidate);
        const auto gainAnchor=canonical_gain_fixture_inventory(*base,*gainCandidate);QVERIFY(gainAnchor);
        pool.entries.push_back({{},canonical::SeedDisposition::ready,*gainCandidate});
        pool.anchors.push_back(*gainAnchor);++pool.existing;
        pool.predictive_tonal=canonical::PredictiveTonalWitness{2U,2.0,1.0,0.0};
        QVERIFY(canonical::valid_host_seed_output(jointRequest,pool));
        QCOMPARE(canonical::v2_mbeq_budget_slot(jointRequest,pool),std::optional<std::size_t>{1U});
        pool.predictive_tonal->backoff_stream_index=1U;
        QVERIFY(!canonical::v2_mbeq_budget_slot(jointRequest,pool));
    }
    void multibandV2MeasuredVetoRepairPlan() {
        namespace mb=canonical::mbeq_v2;
        const auto base=canonical_fixture(true,true);QVERIFY(base);
        const auto instance=id("be000000-0000-4000-8000-000000000793");
        const auto band=mb::payload({uuid("be000000-0000-4000-8000-000000000792"),3000.0,-2.0,1.4});
        QVERIFY(band);
        const auto eq=dsp::MultiBandEqParameters::create({*band.value()});QVERIFY(eq);
        canonical::SearchBudget budget;budget.total_attempts=7U;budget.seed_attempts=4U;
        budget.refinement.max_attempts=2U;
        canonical::SeedPermissions allow;allow.allow_ordinary_additions=true;
        allow.allow_payload_change[1]=allow.allow_activation[1]=true;
        const std::array<bool,4> tonal{true,false,false,false};
        const canonical::EngineSeedRequest request{*base,48000,tonal,0.0,budget,allow,{},{}};
        const auto parent=canonical::stage_v2_mbeq_seed(request,*eq.value(),instance);
        QVERIFY(parent&&parent->entry.candidate);
        // Controlled synthetic observation of a rejected strict gate.
        // This verifies the planner, NOT an actual measured musical veto.
        canonical::SeedScreenEntry trial{0U,true,false,{}};
        canonical::AttemptObservation obs;
        obs.native_population_current=true;obs.raw_target=0.1;
        obs.peak_pass=true;obs.protected_pass=false;obs.stereo_pass=true;
        trial.observation=obs;
        const std::vector<canonical::SeedStreamEntry> stream{parent->entry};
        canonical::SeedScreenResult screen;screen.trials.push_back(trial);
        const auto plans=canonical::plan_mbeq_repairs(*base,stream,screen,48000,allow,tonal,2U);
        QVERIFY(plans&&plans->size()==2U);
        for(std::size_t i=0;i<plans->size();++i){
            const auto& p=(*plans)[i];
            QCOMPARE(p.parent_index,0U);
            QCOMPARE(p.strength,i==0U?0.5:0.25);
            QVERIFY(p.draft.candidate_identity!=parent->entry.candidate->candidate_identity);
            QVERIFY(p.anchor.center_identity==p.draft.candidate_identity);
            const auto adds=canonical::reconstruct_ordinary_additions(base->registry,base->chain,base->bindings,
                p.draft.chain,p.draft.bindings);
            QVERIFY(adds&&adds->size()==1U&&adds->front().instance==instance);
            const auto& payload=std::get<dsp::MultiBandEqParameters>(adds->front().parameters);
            QVERIFY(payload.bands().size()==1U&&payload.bands().front().band_id()==band.value()->band_id());
            const auto& bell=std::get<dsp::BellPayload>(payload.bands().front().payload());
            QCOMPARE(bell.gain_db,-2.0*p.strength);
            QCOMPARE(bell.frequency_hz,3000.0);
            QCOMPARE(bell.q,1.4);
            QVERIFY(p.draft.chain.instances().back()==base->chain.instances().back());
            QVERIFY(!p.draft.authorizes_apply());
        }
        QVERIFY((*plans)[0].draft.candidate_identity!=(*plans)[1].draft.candidate_identity);
        const std::array<bool,4> stereo{false,false,true,false};
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,trial,48000,allow,stereo,0.5));
        auto revoked=allow;revoked.allow_payload_change[1]=false;
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,trial,48000,revoked,tonal,0.5));
        auto noMeasurement=trial;noMeasurement.measured=false;
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,noMeasurement,48000,allow,tonal,0.5));
        auto successful=trial;successful.admissible=true;
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,successful,48000,allow,tonal,0.5));
        auto noVeto=trial;noVeto.observation->protected_pass=true;
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,noVeto,48000,allow,tonal,0.5));
        auto missingPopulation=trial;missingPopulation.observation->native_population_current=false;
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,missingPopulation,48000,allow,tonal,0.5));
        QVERIFY(!canonical::propose_mbeq_repair(*base,*parent->entry.candidate,trial,48000,allow,tonal,1.0));
        auto duplicate=screen;duplicate.trials.push_back(trial);
        QVERIFY(!canonical::plan_mbeq_repairs(*base,stream,duplicate,48000,allow,tonal,2U));
    }
    void multibandV2RetainedAppendOnlyReuse() {
        namespace mb=canonical::mbeq_v2;
        using F=a::m09_frozen::NativeField;
        const auto base=canonical_fixture(true,true);QVERIFY(base);
        const auto instance=id("be000000-0000-4000-8000-000000000798");
        const auto user=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000797"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{1000.0,1.0,1.0});
        QVERIFY(user);
        const auto userEq=dsp::MultiBandEqParameters::create({*user.value()});QVERIFY(userEq);
        const canonical::OrdinaryAddition add{base->chain.instances().size()-1U,instance,
            std::string(canonical::multiband_eq_type),*userEq.value()};
        const auto installed=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
            std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(installed);
        std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
        for(std::size_t k=0;k<primary.size();++k)if(base->inventory.positions[k])
            primary[k]=base->bindings[*base->inventory.positions[k]].instance_id;
        const auto retained=canonical::capture_additive_baseline(base->registry,installed->chain,installed->bindings,primary);
        QVERIFY(retained);
        const auto fresh=mb::payload({uuid("be000000-0000-4000-8000-000000000796"),3000.0,-2.0,1.4});
        QVERIFY(fresh);
        const auto residual=dsp::MultiBandEqParameters::create({*fresh.value()});QVERIFY(residual);
        canonical::SearchBudget budget;budget.total_attempts=7U;budget.seed_attempts=4U;
        budget.refinement.max_attempts=2U;
        canonical::SeedPermissions allow;allow.allow_ordinary_additions=true;
        allow.allow_payload_change[1]=allow.allow_activation[1]=true;
        allow.allow_existing_band_addition=true;
        const std::array<bool,4> tonal{true,false,false,false};
        const canonical::EngineSeedRequest request{*retained,48000,tonal,0.0,budget,allow,{},{}};
        auto activationPermissions=allow;
        activationPermissions.allow_existing_activation=true;
        const canonical::EngineSeedRequest activationRequest{*retained,48000,tonal,0.0,budget,activationPermissions,{},{}};
        const auto activation=canonical::build_v2_activation_seeds(activationRequest);
        QVERIFY(activation);
        QVERIFY(canonical::valid_host_seed_output(activationRequest,*activation));
        for(const auto& entry:activation->entries){
            const auto& graph=*entry.candidate;
            const auto prior=std::find_if(retained->bindings.begin(),retained->bindings.end(),
                [&](const auto& binding){return binding.instance_id==instance;});
            const auto next=std::find_if(graph.bindings.begin(),graph.bindings.end(),
                [&](const auto& binding){return binding.instance_id==instance;});
            QVERIFY(prior!=retained->bindings.end()&&next!=graph.bindings.end()&&*prior==*next);
        }
        QCOMPARE(canonical::v2_mbeq_reuse_capacity(request),std::size_t{31});
        const auto reuse=canonical::stage_v2_mbeq_reuse(request,*residual.value());
        QVERIFY(reuse&&reuse->entry.candidate);
        const auto& candidate=*reuse->entry.candidate;
        QCOMPARE(candidate.chain.instances().size(),retained->chain.instances().size());
        QVERIFY(std::equal(candidate.chain.instances().begin(),candidate.chain.instances().end(),retained->chain.instances().begin()));
        QCOMPARE(reuse->anchor.bindings.size(),std::size_t{1});
        QVERIFY(reuse->anchor.bindings.front().request.instance==instance);
        QVERIFY(reuse->anchor.bindings.front().request.band==fresh.value()->band_id());
        const auto delta=canonical::draft_delta(*retained,candidate);
        QVERIFY(delta&&delta->size()==1U&&delta->front().instance==instance);
        const auto& payload=std::get<dsp::MultiBandEqParameters>(delta->front().after);
        QVERIFY(payload.bands().size()==2U&&payload.bands().front()==*user.value());
        const auto mbeqBit=a::candidate_activity_bit(canonical::multiband_eq_type);
        const auto tonalBit=a::candidate_domain_bit(0U),stereoBit=a::candidate_domain_bit(2U);
        QVERIFY(mbeqBit!=0U&&mbeqBit!=a::candidate_activity_bit("rgsml.dsp.parametric-eq"));
        QVERIFY((mbeqBit&a::candidate_domain_mask)==0U);
        QCOMPARE(a::candidate_activity_for_payload(canonical::multiband_eq_type,payload),mbeqBit|tonalBit|stereoBit);
        QCOMPARE(a::candidate_activity_for_edit(canonical::multiband_eq_type,*userEq.value(),true,payload,true),mbeqBit|tonalBit);
        const auto activity=std::make_shared<a::CandidateActivity>();
        {
            a::CandidateActivity::Scope scope{activity,mbeqBit|tonalBit};
            QCOMPARE(activity->mask(),mbeqBit|tonalBit);
            {
                a::CandidateActivity::Scope companion{activity,stereoBit|mbeqBit};
                QCOMPARE(activity->mask(),mbeqBit|tonalBit|stereoBit);
            }
            QCOMPARE(activity->mask(),mbeqBit|tonalBit);
        }
        QCOMPARE(activity->mask(),0U);
        const auto count=canonical::delta_complexity(*retained,candidate);
        QVERIFY(count&&count->mbeq&&count->bands==1U);
        const auto rebuilt=canonical::reconstruct_delta(*retained,*delta);
        QVERIFY(rebuilt&&rebuilt->candidate_identity==candidate.candidate_identity);
        // The real owner stores the changed extra binding, not primary PEQ.
        const auto primaryState=canonical_fixture_typed_state(*base,
            uuid("be000000-0000-4000-8000-000000000794"));
        QVERIFY(primaryState);
        const auto live=primaryState->prepare_ordinary_additions_state(installed->chain,installed->bindings);
        QVERIFY(live&&retained->matches(live.value()->chain(),live.value()->execution_bindings()));
        const auto staged=live.value()->prepare_explicit_manual_preset_state(candidate.chain,candidate.bindings);
        QVERIFY(staged&&staged.value()->execution_bindings()==candidate.bindings);
        QVERIFY(live.value()->execution_bindings()==retained->bindings);
        QVERIFY(staged.value()->execution_binding(instance)&&
            staged.value()->execution_binding(instance)->parameters==delta->front().after);
        QVERIFY(staged.value()->execution_binding(base->bindings[1].instance_id)==
            live.value()->execution_binding(base->bindings[1].instance_id));
        // Rebase a subsequent Dynamics endpoint on the accepted Tonal MBEQ.
        // Its ordinary addition must not rewrite either retained band or identity.
        const auto secondBaseline=canonical::capture_additive_baseline(
            candidate.registry,candidate.chain,candidate.bindings,primary);
        QVERIFY(secondBaseline);
        const auto secondTransient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(secondTransient);
        const auto secondId=id("be000000-0000-4000-8000-000000000793");
        const canonical::OrdinaryAddition secondAdd{candidate.chain.instances().size()-1U,
            secondId,"rgsml.dsp.transient-shaper",*secondTransient.value()};
        const auto secondGraph=canonical::stage_ordinary_additions(secondBaseline->registry,
            secondBaseline->chain,secondBaseline->bindings,
            std::span<const canonical::OrdinaryAddition>{&secondAdd,1});
        QVERIFY(secondGraph);
        const canonical::CandidateDraft secondCandidate{secondGraph->registry,secondGraph->chain,
            secondGraph->bindings,secondGraph->before_identity,secondGraph->after_identity};
        canonical::SeedPermissions secondAllow;
        secondAllow.allow_payload_change.fill(true);secondAllow.allow_activation.fill(true);
        secondAllow.allow_ordinary_additions=true;
        const std::array<bool,4> dynamicsOnly{false,true,false,false};
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*secondBaseline,secondCandidate,
            secondAllow,dynamicsOnly));
        const auto secondOwner=staged.value()->prepare_ordinary_additions_state(
            secondGraph->chain,secondGraph->bindings);
        QVERIFY(secondOwner);
        const auto secondMbeq=secondOwner.value()->execution_binding(instance);
        const auto firstMbeq=staged.value()->execution_binding(instance);
        QVERIFY(secondMbeq&&firstMbeq);
        QVERIFY(*secondMbeq==*firstMbeq);
        QVERIFY(secondOwner.value()->execution_binding(secondId));
        QVERIFY(!staged.value()->execution_binding(secondId));

        const std::array<double,1> neutral{0.5};
        const auto changed=canonical::decode_coordinates(*retained,candidate,reuse->anchor,neutral);
        QVERIFY(changed&&changed->candidate_identity!=candidate.candidate_identity);
        const auto changedDelta=canonical::draft_delta(*retained,*changed);
        QVERIFY(changedDelta&&changedDelta->size()==1U);
        const auto& next=std::get<dsp::MultiBandEqParameters>(changedDelta->front().after);
        QVERIFY(next.bands().front()==*user.value());
        QCOMPARE(std::get<dsp::BellPayload>(next.bands().back().payload()).gain_db,0.0);
        const canonical::CoordinateRequest forbidden{canonical::Slot::peq,instance,F::gain_db,user.value()->band_id(),{},{}};
        QVERIFY(!canonical::search_coordinates(*retained,candidate,
            std::span<const canonical::CoordinateRequest>{&forbidden,1},48000,allow));
        auto revoked=allow;revoked.allow_existing_band_addition=false;
        QVERIFY(!canonical::product_delta_permitted(*retained,candidate,revoked));
        const canonical::EngineSeedRequest denied{*retained,48000,tonal,0.0,budget,revoked,{},{}};
        QVERIFY(!canonical::stage_v2_mbeq_reuse(denied,*residual.value()));
        const std::array<bool,4> stereo{false,false,true,false};
        QVERIFY(!canonical::direct_endpoint_candidate_permitted(*retained,candidate,allow,stereo));
        QVERIFY(!canonical::stage_v2_mbeq_reuse(request,*userEq.value()));
        // Preserve the full module unchanged; new residual does not fit.
        std::vector<dsp::EqBandParameters> full;
        for(std::size_t i=0;i<32U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xfc;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            const auto band=mb::payload({core::Uuid{bytes},300.0+100.0*static_cast<double>(i),1.0,1.0});
            QVERIFY(band);full.push_back(*band.value());
        }
        const auto fullEq=dsp::MultiBandEqParameters::create(full);QVERIFY(fullEq);
        auto fullAdd=add;fullAdd.parameters=*fullEq.value();
        const auto fullGraph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
            std::span<const canonical::OrdinaryAddition>{&fullAdd,1});QVERIFY(fullGraph);
        const auto fullBase=canonical::capture_additive_baseline(base->registry,fullGraph->chain,fullGraph->bindings,primary);
        QVERIFY(fullBase);
        const canonical::EngineSeedRequest fullRequest{*fullBase,48000,tonal,0.0,budget,allow,{},{}};
        QCOMPARE(canonical::v2_mbeq_reuse_capacity(fullRequest),std::size_t{0});
        auto almost=full;almost.pop_back();
        const auto almostEq=dsp::MultiBandEqParameters::create(almost);QVERIFY(almostEq);
        auto almostAdd=add;almostAdd.parameters=*almostEq.value();
        const auto almostGraph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
            std::span<const canonical::OrdinaryAddition>{&almostAdd,1});QVERIFY(almostGraph);
        const auto almostBase=canonical::capture_additive_baseline(base->registry,almostGraph->chain,almostGraph->bindings,primary);
        QVERIFY(almostBase);
        const canonical::EngineSeedRequest almostRequest{*almostBase,48000,tonal,0.0,budget,allow,{},{}};
        QCOMPARE(canonical::v2_mbeq_reuse_capacity(almostRequest),std::size_t{1});
        const auto lastBand=canonical::stage_v2_mbeq_reuse(almostRequest,*residual.value());
        QVERIFY(lastBand&&lastBand->entry.candidate);
        const auto lastDelta=canonical::draft_delta(*almostBase,*lastBand->entry.candidate);
        QVERIFY(lastDelta&&lastDelta->size()==1U);
        const auto& lastPayload=std::get<dsp::MultiBandEqParameters>(lastDelta->front().after);
        QVERIFY(lastPayload.bands().size()==32U&&std::equal(almost.begin(),almost.end(),lastPayload.bands().begin()));
        QVERIFY(!canonical::stage_v2_mbeq_reuse(fullRequest,*residual.value()));
        const auto fallback=canonical::stage_v2_mbeq_seed(fullRequest,*residual.value(),
            id("be000000-0000-4000-8000-000000000795"));
        QVERIFY(fallback&&fallback->entry.candidate&&fallback->entry.candidate->chain.instances().size()==
            fullBase->chain.instances().size()+1U);
    }
    void v3NativeJointKnownGainCompressor_data() {
        QTest::addColumn<bool>("transientRich");
        QTest::addColumn<bool>("retainedPeq");
        QTest::addColumn<bool>("retainedMbeq");
        QTest::addColumn<int>("nonlinear");
        QTest::newRow("coverage-boundary")<<false<<false<<false<<0;
        QTest::newRow("transient-rich")<<true<<false<<false<<0;
        QTest::newRow("retained-peq")<<true<<true<<false<<0;
        QTest::newRow("retained-mbeq")<<true<<false<<true<<0;
        QTest::newRow("retained-ts")<<true<<false<<false<<1;
        QTest::newRow("retained-deq")<<true<<false<<false<<2;
        QTest::newRow("retained-peq-deq-ts")<<true<<true<<false<<3;
        QTest::newRow("stereo-retained-ts")<<true<<false<<false<<5;
        QTest::newRow("stereo-retained-deq")<<true<<false<<false<<6;
        QTest::newRow("stereo-retained-peq-deq-ts")<<true<<true<<false<<7;
        QTest::newRow("stereo-actuator-peq-deq-ts")<<true<<true<<false<<15;
        QTest::newRow("stereo-contraction-peq-deq-ts")<<true<<true<<false<<31;
        QTest::newRow("stereo-bandlimited-widening-peq-deq-ts")<<true<<true<<false<<47;
        QTest::newRow("stereo-bandlimited-anchor-recovery")<<true<<true<<false<<111;
        QTest::newRow("stereo-bandlimited-reflected-probe")<<true<<true<<false<<239;
        QTest::newRow("stereo-bandlimited-reduced-model")<<true<<true<<false<<495;
        QTest::newRow("stereo-bandlimited-measured-control")<<true<<true<<false<<1007;
        QTest::newRow("stereo-holdout-reduced-model")<<true<<true<<false<<1519;
        QTest::newRow("stereo-holdout-measured-control")<<true<<true<<false<<2031;
        QTest::newRow("all-domain-peq-predictive")<<true<<true<<false<<4511;
        QTest::newRow("all-domain-peq-measured-control")<<true<<true<<false<<5023;
        QTest::newRow("all-domain-seven-axis-predictive")<<true<<true<<false<<12703;
        QTest::newRow("all-domain-seven-axis-control")<<true<<true<<false<<13215;
        QTest::newRow("all-domain-seven-axis-all-improving-control")<<true<<true<<false<<29599;
        QTest::newRow("all-domain-seven-axis-holdout-predictive")<<true<<true<<false<<13727;
        QTest::newRow("all-domain-seven-axis-holdout-all-improving-control")<<true<<true<<false<<30623;
        QTest::newRow("all-domain-seven-axis-third-predictive")<<true<<true<<false<<46495;
        QTest::newRow("all-domain-seven-axis-third-all-improving-control")<<true<<true<<false<<63391;
        QTest::newRow("all-domain-seven-axis-third-pair-diagnostic")<<true<<true<<false<<112031;
        QTest::newRow("all-domain-seven-axis-third-mixed-diagnostic")<<true<<true<<false<<243103;
        QTest::newRow("all-domain-seven-axis-first-recalibrated")<<true<<true<<false<<274847;
        QTest::newRow("all-domain-seven-axis-holdout-recalibrated")<<true<<true<<false<<275871;
        QTest::newRow("all-domain-seven-axis-third-recalibrated")<<true<<true<<false<<308639;
        QTest::newRow("all-domain-eight-axis-predictive")<<true<<true<<false<<536991;
        QTest::newRow("all-domain-eight-axis-all-improving-control")<<true<<true<<false<<553887;
        QTest::newRow("all-domain-eight-axis-holdout-predictive")<<true<<true<<false<<538015;
        QTest::newRow("all-domain-eight-axis-holdout-all-improving-control")<<true<<true<<false<<554911;
        QTest::newRow("all-domain-eight-axis-retained-bypassed-p2")<<true<<true<<false<<1585567;
        QTest::newRow("all-domain-eight-axis-retained-active-p2")<<true<<true<<false<<3682719;
        QTest::newRow("all-domain-eight-axis-retained-active-p2-control")<<true<<true<<false<<3699615;
        QTest::newRow("all-domain-eight-axis-p2-drive-predictive")<<true<<true<<false<<7352735;
        QTest::newRow("all-domain-eight-axis-p2-drive-control")<<true<<true<<false<<7369631;
        QTest::newRow("all-domain-eight-axis-matched-v2")<<true<<true<<false<<8925471;
        QTest::newRow("all-domain-eight-axis-holdout-matched-v2")<<true<<true<<false<<8926495;
        QTest::newRow("all-domain-eight-axis-expanded-matched-v2")<<true<<true<<false<<42479903;
        QTest::newRow("all-domain-eight-axis-holdout-expanded-matched-v2")<<true<<true<<false<<42480927;
        QTest::newRow("all-domain-six-probe-expanded-matched-v2")<<true<<true<<false<<109588767;
        QTest::newRow("all-domain-six-probe-holdout-expanded-matched-v2")<<true<<true<<false<<109589791;
        // New isolated qualification control; all historical synthetic
        // arms retain their exact prior initial conditions and case IDs.
        QTest::newRow("all-domain-eight-axis-near-neutral-matched-v2")<<true<<true<<false<<176697631;
        QTest::newRow("all-domain-eight-axis-signed-near-neutral-matched-v2")<<true<<true<<false<<445133087;
        QTest::newRow("all-domain-six-probe-signed-near-neutral-matched-v2")<<true<<true<<false<<512241951;
        QTest::newRow("all-domain-eight-axis-iso-level-research")<<true<<true<<false<<982003999;
        QTest::newRow("all-domain-six-probe-iso-level-research")<<true<<true<<false<<1049112863;
        // Predeclared distinct synthetic programme/target families; both
        // profiles use the same programme, not independent samples.
        QTest::newRow("all-domain-eight-axis-iso-level-cohort-b")<<true<<true<<false<<982005023;
        QTest::newRow("all-domain-six-probe-iso-level-cohort-b")<<true<<true<<false<<1049113887;
        QTest::newRow("all-domain-eight-axis-iso-level-cohort-c")<<true<<true<<false<<982036767;
        QTest::newRow("all-domain-six-probe-iso-level-cohort-c")<<true<<true<<false<<1049145631;
#ifdef _WIN32
        if(qEnvironmentVariableIsSet("RGS_V3_MUSIC_PREPARED")||qEnvironmentVariableIsSet("RGS_V3_MUSIC_REFERENCE")){
            QTest::newRow("all-domain-eight-axis-private-music-v2")<<true<<true<<false<<25702687;
            QTest::newRow("all-domain-eight-axis-private-music-wide-v2")<<true<<true<<false<<59257119;
            QTest::newRow("all-domain-six-probe-private-music-wide-v2")<<true<<true<<false<<126365983;
        }
#endif
    }
    void v3NativeJointKnownGainCompressor() {
        namespace m10=a::m10_frozen;
        QFETCH(bool,transientRich);
        QFETCH(bool,retainedPeq);
        QFETCH(bool,retainedMbeq);
        QFETCH(int,nonlinear);
        const bool stereoFixture=(nonlinear&4)!=0;
        const bool stereoActuator=(nonlinear&8)!=0;
        const bool stereoContraction=(nonlinear&16)!=0;
        const bool stereoBandLimited=(nonlinear&32)!=0;
        const bool anchorRecovery=(nonlinear&64)!=0;
        const bool reflectProbe=(nonlinear&128)!=0;
        const bool reduceModel=(nonlinear&256)!=0;
        const bool measuredControl=(nonlinear&512)!=0;
        const bool holdout=(nonlinear&1024)!=0;
        const bool allDomains=(nonlinear&4096)!=0;
        const bool sevenAxes=(nonlinear&8192)!=0;
        const bool allImproving=(nonlinear&16384)!=0;
        const bool thirdBank=(nonlinear&32768)!=0;
        const bool pairDiagnostic=(nonlinear&65536)!=0;
        const bool mixedDiagnostic=(nonlinear&131072)!=0;
        const bool recalibrate=(nonlinear&262144)!=0;
        const bool eightAxes=(nonlinear&524288)!=0;
        const bool retainedP2=(nonlinear&1048576)!=0;
        const bool activeP2=(nonlinear&2097152)!=0;
        const bool driveAxis=(nonlinear&4194304)!=0;
        const bool compareV2=(nonlinear&8388608)!=0;
        const bool privateMusic=(nonlinear&16777216)!=0;
        const bool expandedRadius=(nonlinear&33554432)!=0;
        const bool selectiveProbes=(nonlinear&67108864)!=0;
        const bool nearNeutralWitness=(nonlinear&134217728)!=0;
        const bool nearNeutral=privateMusic||nearNeutralWitness;
        const bool signedSchedule=privateMusic||(nonlinear&268435456)!=0;
        // The signed synthetic witnesses always exercise the new research
        // replay. Music is explicitly opt-in: it re-renders admitted drafts.
        const bool privateIso=privateMusic&&qEnvironmentVariable("RGS_V3_ISO_ONLINE")=="1";
        const bool privateTerminal=privateMusic&&qEnvironmentVariable("RGS_V3_TERMINAL_ONLINE")=="1";
        QVERIFY2(!privateTerminal||(privateIso&&selectiveProbes&&qEnvironmentVariable("RGS_V3_CONTROLLED_LEVEL")!="1"),
            "Terminal gain pilot requires online iso, Selective and no retrospective replay");
        if(privateTerminal)
            qInfo("V3_PRIVATE_TERMINAL_MODE case=%d policy=neutral_terminal_v1 development_only=1",nonlinear);
        const bool isoLevel=(nonlinear&536870912)!=0||privateIso;
        if(privateIso)
            qInfo("V3_PRIVATE_ISO_MODE case=%d policy=anchor_tds_headroom_v2 development_only=1",nonlinear);
        const bool controlledReplay=signedSchedule&&!isoLevel&&
            (!privateMusic||qEnvironmentVariable("RGS_V3_CONTROLLED_LEVEL")=="1");
        // Conservative first feasibility experiment, not a learned seed.
        // The native DEQ coordinate requires a nonzero signed range.
        // Keep a very small negative range without inventing a new policy
        // or crossing zero during the local positive probe.
        const double initialGain=nearNeutral?0.0:1.0;
        const double initialRatio=nearNeutral?1.0:1.5;
        const double initialSide=nearNeutral?0.0:(stereoContraction?-0.5:0.25);
        const double initialPeq=nearNeutral?0.0:-2.0;
        const double initialDeq=nearNeutral?-0.01:-2.0;
        const double initialAttack=nearNeutral?0.0:2.0;
        const double initialSustain=nearNeutral?0.0:-1.0;
        std::optional<audio::AudioBuffer> musicPrepared,musicReference,musicExternal;
#ifdef _WIN32
        if(privateMusic){
            const auto load=[](const QString& path)->std::optional<audio::AudioBuffer>{
                if(path.isEmpty())return {};
                const auto utf8=path.toUtf8();
                const auto ref=platform::windows::WindowsResourceReader::make_read_reference(
                    std::string_view(utf8.constData(),static_cast<std::size_t>(utf8.size())),"private-music");
                if(!ref)return {};
                auto resource=platform::windows::WindowsResourceReader::open_read_only(*ref.value());
                if(!resource)return {};
                auto reader=audio::WavReader::open(std::move(*resource.value()));
                if(!reader)return {};
                const auto info=(*reader.value())->info();
                if(info.audio_format().sample_rate().value()!=48000||
                   info.audio_format().channel_layout()!=audio::ChannelLayout::STEREO_LR||
                   info.frame_count().value()<48000*3||info.frame_count().value()>48000*600)return {};
                auto decoded=audio::AudioBuffer::create(info.audio_format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                    core::FrameIndex{0},info.frame_count());
                if(!decoded)return {};
                std::int64_t completed=0;
                while(completed<info.frame_count().value()){
                    const auto n=(std::min)(std::int64_t{4096},info.frame_count().value()-completed);
                    const auto count=core::FrameCount::create(n);
                    if(!count)return {};
                    auto dest=decoded.value()->mutable_view().subview(core::FrameIndex{completed},*count.value());
                    if(!dest)return {};
                    const auto read=(*reader.value())->read_frames(core::FrameIndex{completed},*dest.value());
                    if(!read||read.value()->value()!=n)return {};
                    completed+=n;
                }
                if(!(*reader.value())->close())return {};
                return std::move(*decoded.value());
            };
            musicPrepared=load(qEnvironmentVariable("RGS_V3_MUSIC_PREPARED"));
            musicReference=load(qEnvironmentVariable("RGS_V3_MUSIC_REFERENCE"));
            const auto externalPath=qEnvironmentVariable("RGS_V3_MUSIC_EXTERNAL");
            if(!externalPath.isEmpty()){
                musicExternal=load(externalPath);
                QVERIFY2(musicExternal,"External diagnostic WAV must be readable full 48 kHz stereo (3-600 seconds)");
            }
            QVERIFY2(musicPrepared&&musicReference,"Private WAV pair must be readable full 48 kHz stereo (3-600 seconds each)");
            qInfo("V3_PRIVATE_MUSIC_INPUT case=%d prepared_frames=%lld reference_frames=%lld",nonlinear,
                static_cast<long long>(musicPrepared->view().frame_count().value()),
                static_cast<long long>(musicReference->view().frame_count().value()));
        }
#endif
        auto base=canonical_fixture(retainedP2,retainedMbeq||(transientRich&&!retainedPeq));QVERIFY(base);
        if(activeP2){
            const auto limiter=dsp::StreamingTruePeakLimiterParameters::create(-1.0,driveAxis?12.0:1.0,2);QVERIFY(limiter);
            const canonical::SlotEdit edit{canonical::Slot::p2,base->bindings[6].instance_id,*limiter.value(),false};
            const auto graph=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(graph);
            const auto registry=base->registry;
            base=canonical::capture(registry,graph->chain,graph->bindings);QVERIFY(base);
        }
        if(retainedPeq){
            const auto band=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000794"),
                true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,initialPeq,1.4});
            QVERIFY(band);
            const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
            const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
            const auto graph=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(graph);
            const auto registry=base->registry;
            base=canonical::capture(registry,graph->chain,graph->bindings);QVERIFY(base);
        }
        if(retainedMbeq){
            const auto band=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000795"),
                true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,-2.0,1.4});
            QVERIFY(band);
            const auto eq=dsp::MultiBandEqParameters::create({*band.value()});QVERIFY(eq);
            const canonical::OrdinaryAddition add{base->chain.instances().size(),
                id("be000000-0000-4000-8000-000000000796"),std::string(canonical::multiband_eq_type),*eq.value()};
            const auto graph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
                std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(graph);
            std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
            for(std::size_t k=0;k<primary.size();++k)if(base->inventory.positions[k])
                primary[k]=base->bindings[*base->inventory.positions[k]].instance_id;
            const auto registry=base->registry;
            base=canonical::capture_additive_baseline(registry,graph->chain,graph->bindings,primary);QVERIFY(base);
        }
        if(nonlinear){
            std::vector<canonical::SlotEdit> retainedEdits;
            if(nonlinear&1){
                const auto ts=dsp::TransientShaperParameters::create(initialAttack,initialSustain);QVERIFY(ts);
                retainedEdits.push_back({canonical::Slot::transient,base->bindings[3].instance_id,*ts.value(),false});
            }
            if(nonlinear&2){
                auto bandSpec=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front().spec();
                bandSpec.shape=dsp::DynamicEqBellShape{1700.0,1.1};
                bandSpec.control.range_db=initialDeq;bandSpec.control.threshold_dbfs=-35.0;
                const auto band=dsp::DynamicEqBandParameters::create(bandSpec);QVERIFY(band);
                const auto eq=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(eq);
                retainedEdits.push_back({canonical::Slot::dynamic_eq,base->bindings[2].instance_id,*eq.value(),false});
            }
            const auto graph=canonical::draft(*base,retainedEdits);QVERIFY(graph);
            const auto registry=base->registry;
            base=canonical::capture(registry,graph->chain,graph->bindings);QVERIFY(base);
        }
        const auto fs=core::SampleRate::create(48000);
        const auto frames=core::FrameCount::create(48000*(transientRich?18:12));
        const auto block=core::FrameCount::create(4096);
        QVERIFY(fs&&frames&&block);
        const auto format=audio::AudioFormat::create(*fs.value(),stereoFixture?audio::ChannelLayout::STEREO_LR:audio::ChannelLayout::MONO_C);
        QVERIFY(format);
        auto source=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());
        QVERIFY(source);
        const auto samples=source.value()->mutable_view().channel(0);
        QVERIFY(samples);
        // Broadband deterministic signal and varying envelope. Oracle is
        // actual Gain -> RMS Compressor rendering, not the V3 model.
        std::uint32_t rng=thirdBank?0x2f3c9b17U:holdout?(sevenAxes?0x4ab79d13U:0xc471a3d5U):0x5d0c29a1U;
        for(std::size_t i=0;i<samples.value()->size();++i){
            rng=1664525U*rng+1013904223U;
            const double noise=2.0*static_cast<double>(rng)/4294967295.0-1.0;
            const double t=static_cast<double>(i)/48000.0;
            const double env=0.55+0.44*std::sin(2.0*std::numbers::pi*(thirdBank?0.47:holdout?1.13:0.8)*t);
            (*samples.value())[i]=env*(0.17*noise+
                0.07*std::sin(2.0*std::numbers::pi*(thirdBank?110.0:holdout?83.0:55.0)*t)+
                0.04*std::sin(2.0*std::numbers::pi*(thirdBank?329.63:holdout?523.25:440.0)*t));
            if(transientRich){
                // Independent deterministic transient-rich programme.
                // Alternating broadband attacks, 4--12 ms rise and
                // 45 ms decay, separated by 500 ms. No event injection.
                const auto beat=i/(thirdBank?28800U:holdout?19200U:24000U);
                const auto phase=i%(thirdBank?28800U:holdout?19200U:24000U);
                const auto rise=192U+96U*(beat%5U);
                const double hit=phase<rise?static_cast<double>(phase)/static_cast<double>(rise):
                    std::exp(-static_cast<double>(phase-rise)/2160.0);
                const double section=beat/6U%2U?0.65:1.0;
                const double tone=std::sin(2.0*std::numbers::pi*(1700.0+350.0*static_cast<double>(beat%3U))*t);
                (*samples.value())[i]=section*(0.35*(*samples.value())[i]+
                    (0.18+0.025*static_cast<double>(beat%4U))*hit*(0.65*noise+0.35*tone));
            }
        }
        if(stereoFixture){
            // Non-identical channels: retain a correlated component and add
            // independent broadband/tonal content with a separate envelope.
            const auto right=source.value()->mutable_view().channel(1);QVERIFY(right);
            std::uint32_t rightRng=thirdBank?0x6da84f25U:holdout?(sevenAxes?0x89ec3f21U:0x71bc324dU):0x9e3779b9U;
            for(std::size_t i=0;i<right.value()->size();++i){
                rightRng=1664525U*rightRng+1013904223U;
                const double n=2.0*static_cast<double>(rightRng)/4294967295.0-1.0;
                const double t=static_cast<double>(i)/48000.0;
                const double env=0.55+0.35*std::sin(2.0*std::numbers::pi*(thirdBank?0.37:holdout?0.91:0.63)*t);
                (*right.value())[i]=(thirdBank?0.78:holdout?0.68:0.58)*(*samples.value())[i]+env*(0.065*n+
                    0.045*std::sin(2.0*std::numbers::pi*(thirdBank?659.25:holdout?997.0:730.0)*t));
            }
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});
        QVERIFY(empty);
        const auto input=musicPrepared?musicPrepared->view():source.value()->view();
        const auto clean=render::RenderRequest::create(input,input.absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(clean);
        auto pcm=render::render_preview(*clean.value(),*base->registry);QVERIFY(pcm);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*pcm.value()));
        const auto oracleGain=dsp::GainParameters::create(thirdBank?2.75:holdout?3.5:4.0);
        const auto oracleComp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,thirdBank?-23.0:holdout?-24.0:-25.0,thirdBank?2.2:holdout?2.0:1.8,6.0,eightAxes?(holdout?15.0:5.0):10.0,100.0,10.0,0.0,100.0,0.0);
        QVERIFY(oracleGain&&oracleComp);
        std::vector<canonical::SlotEdit> oracleEdits{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*oracleGain.value(),false},
            {canonical::Slot::compressor,base->bindings[4].instance_id,*oracleComp.value(),false}};
        if(stereoActuator){
            const auto ms=stereoBandLimited?dsp::StereoMsParameters::create(0.0,holdout?0.8:1.0,false,dsp::MonoBassMode::LR24,250.0,holdout?35.0:30.0):
                dsp::StereoMsParameters::create(0.0,stereoContraction?(thirdBank?-0.65:holdout&&sevenAxes?-0.85:-1.0):1.5);QVERIFY(ms);
            oracleEdits.push_back({canonical::Slot::stereo,base->bindings[5].instance_id,*ms.value(),false});
        }
        if(allDomains){
            // Oracle changes the same physical BELL band, within native
            // automatic gain bounds; anchor is independent of the oracle.
            const auto& original=std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters).bands().front();
            const auto band=dsp::EqBandParameters::create(original.band_id(),true,dsp::EqFilterType::BELL,
                dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,thirdBank?1.0:holdout&&sevenAxes?1.75:2.5,1.4});
            QVERIFY(band);
            const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
            oracleEdits.push_back({canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false});
        }
        if(sevenAxes){
            auto bs=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front().spec();
            bs.control.range_db=thirdBank?-1.25:holdout?-1.0:-0.5;
            const auto band=dsp::DynamicEqBandParameters::create(bs);QVERIFY(band);
            const auto eq=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(eq);
            const auto ts=dsp::TransientShaperParameters::create(thirdBank?1.5:holdout?1.0:0.5,-1.0);QVERIFY(ts);
            oracleEdits.push_back({canonical::Slot::dynamic_eq,base->bindings[2].instance_id,*eq.value(),false});
            oracleEdits.push_back({canonical::Slot::transient,base->bindings[3].instance_id,*ts.value(),false});
        }
        if(driveAxis){
            const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,16.0,2);QVERIFY(p2);
            oracleEdits.push_back({canonical::Slot::p2,base->bindings[6].instance_id,*p2.value(),false});
        }
        const auto oracle=retainedMbeq?canonical::draft_by_instance(*base,oracleEdits):canonical::draft(*base,oracleEdits);QVERIFY(oracle);
        const auto goldInput=musicReference?musicReference->view():source.value()->view();
        const auto goldRequest=musicReference?
            render::RenderRequest::create(goldInput,goldInput.absolute_range(),*empty.value(),{},*block.value()):
            render::RenderRequest::create(goldInput,goldInput.absolute_range(),oracle->chain,oracle->bindings,*block.value());
        QVERIFY(goldRequest);
        const auto gold=render::render_preview(*goldRequest.value(),*base->registry);QVERIFY(gold);
        if(driveAxis){
            // Independent native stress witness: same oracle upstream graph,
            // bypass P2 solely in a diagnostic render, never a search offer.
            auto bypassEdits=oracleEdits;bypassEdits.back().bypass=true;
            const auto bypass=canonical::draft(*base,bypassEdits);QVERIFY(bypass);
            const auto req=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
                bypass->chain,bypass->bindings,*block.value());QVERIFY(req);
            const auto pre=render::render_preview(*req.value(),*base->registry);QVERIFY(pre);
            double prePeak=0.0,postPeak=0.0;
            for(std::size_t channel=0;channel<2U;++channel){
                const auto before=pre.value()->view().channel(channel);
                const auto after=gold.value()->view().channel(channel);
                QVERIFY(before&&after&&before.value()->size()==after.value()->size());
                for(const auto x:*before.value())prePeak=(std::max)(prePeak,std::abs(static_cast<double>(x)));
                for(const auto x:*after.value())postPeak=(std::max)(postPeak,std::abs(static_cast<double>(x)));
            }
            const double driven=prePeak*std::pow(10.0,16.0/20.0);
            qInfo("V3_P2_DRIVE_STRESS case=%d pre=%.12g driven=%.12g post=%.12g",nonlinear,prePeak,driven,postPeak);
            QVERIFY(driven>std::pow(10.0,-1.0/20.0));
            QVERIFY(postPeak<driven);
        }
        const std::string fixtureBase=sevenAxes?(holdout?(measuredControl?"v3-seven-axis-holdout-all-control":"v3-seven-axis-holdout-predictive"):allImproving?"v3-seven-axis-all-control":measuredControl?"v3-seven-axis-control":"v3-seven-axis-predictive"):allDomains?(measuredControl?"v3-all-domain-control":"v3-all-domain-predictive"):holdout?(measuredControl?"v3-stereo-holdout-control":"v3-stereo-holdout-predictive"):measuredControl?"v3-joint-stereo-measured-control":reduceModel?"v3-joint-stereo-reduced":reflectProbe?"v3-joint-stereo-reflected":anchorRecovery?"v3-joint-stereo-anchor-recovery":stereoBandLimited?"v3-joint-stereo-bandlimited":stereoContraction?"v3-joint-stereo-contraction":stereoActuator?"v3-joint-stereo-actuator":nonlinear==5?"v3-joint-stereo-ts":nonlinear==6?"v3-joint-stereo-deq":nonlinear==7?"v3-joint-stereo-peq-deq-ts":nonlinear==1?"v3-joint-retained-ts":nonlinear==2?"v3-joint-retained-deq":nonlinear==3?"v3-joint-retained-peq-deq-ts":retainedMbeq?"v3-joint-retained-mbeq":retainedPeq?"v3-joint-retained-peq":transientRich?"v3-joint-transient-rich":"v3-joint-gain-compressor";
        const std::string fixture=fixtureBase+(thirdBank?"-third":"")+(pairDiagnostic?"-pair-diagnostic":"")+(mixedDiagnostic?"-mixed":"")+(recalibrate?"-recalibrated":"")+(eightAxes?"-attack-axis":"")+(retainedP2?(activeP2?"-active-p2":"-bypassed-p2"):"")+(driveAxis?"-drive-axis":"")+(compareV2?"-matched-v2":"")+(privateMusic?"-private-music":"")+(expandedRadius?"-expanded-radius":"")+(selectiveProbes?"-six-probe":"")+(nearNeutral?"-near-neutral-v1":"");
        const a::OfflineProductOwnerStamp stamp{81U,82U,83U,fixture,"source",fixture,"reference"};
        const auto common=a::build_current_native_common_analysis_spec(48000,48000,true);
        QVERIFY(common);
        const auto pair=a::measure_original_prepared_reference_native_once(prepared->buffer(),
            a::native_product_original_identity(stamp,a::OriginalProductRole::prepared),common->prepared,
            gold.value()->buffer(),a::native_product_original_identity(stamp,a::OriginalProductRole::reference),
            common->reference,common->common,1e-12,true,true,true);
        QVERIFY(pair);
        auto spec=common->prepared;
        QVERIFY(a::bind_product_native_fft_metadata(spec,48000U));
        QVERIFY(a::bind_original_pair_profile_common(spec,*pair.value()));
        m10::NativeDefinitionPolicy definitions;
        definitions.exact_density_floor=1e-12;
        definitions.exact_current_registry_and_phase6_policy_attested=true;
        for(std::size_t i=0;i<definitions.records.size();++i){
            const auto& binding=a::m07_frozen::kBindings[i];
            definitions.records[i]={std::string(binding.binding_id),std::string(binding.source_feature_id),
                fixture+"-"+std::to_string(i)};
        }
        definitions.records[9].exact_dependency=definitions.records[8].exact_dependency;
        const m10::P2NativeProductWorkerScope owners{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const std::string generation=fixture+"-generation",fixedTicket=fixture+"-fixed";
        const auto fixed=m10::measure_current_product_fixed(owners,*pair.value(),spec,generation,
            fixedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,fixedTicket,spec);
            });
        QVERIFY(fixed);
        const a::m08_frozen::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
        namespace v3=a::engine_v3;
        const std::array<bool,4> requested{allDomains,true,stereoActuator,true};
        const auto assessment=a::m11_frozen::assess_native_fixed_targets(*fixed,amount,requested);
        QVERIFY(assessment.valid_current);
        qInfo("V3_JOINT_FIXED dynamics=%d loudness=%d all_met=%d",assessment.corrective[1]?1:0,
            assessment.corrective[3]?1:0,assessment.all_requested_targets_met?1:0);
        // Initial anchor is fixed independently of the oracle parameters.
        const auto gain=dsp::GainParameters::create(initialGain);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,initialRatio,6.0,10.0,100.0,10.0,0.0,100.0,0.0);
        if(nearNeutral){
            QVERIFY(retainedPeq&&sevenAxes&&eightAxes&&allDomains&&compareV2&&!stereoBandLimited&&!activeP2);
            const auto& eq=std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters);
            const auto& deq=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters);
            const auto& ts=std::get<dsp::TransientShaperParameters>(base->bindings[3].parameters);
            QCOMPARE(std::get<dsp::BellPayload>(eq.bands().front().payload()).gain_db,0.0);
            QCOMPARE(deq.bands().front().spec().control.range_db,-0.01);
            QCOMPARE(deq.bands().front().spec().control.base_gain_db,0.0);
            QCOMPARE(ts.attack_amount_db(),0.0);QCOMPARE(ts.sustain_amount_db(),0.0);
            qInfo("V3_NEAR_NEUTRAL_INIT case=%d policy=near_neutral_v1 gain_db=%.17g ratio=%.17g side_db=%.17g peq_db=%.17g deq_range_db=%.17g ts_attack_db=%.17g ts_sustain_db=%.17g",
                nonlinear,initialGain,initialRatio,initialSide,initialPeq,initialDeq,initialAttack,initialSustain);
        }
        QVERIFY(gain&&comp);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::compressor,base->bindings[4].instance_id,*comp.value(),false}}};
        const auto center=retainedMbeq?canonical::draft_by_instance(*base,edits):canonical::draft(*base,edits);QVERIFY(center);
        canonical::SeedPermissions allow;
        allow.allow_payload_change[0]=true;allow.allow_payload_change[4]=true;
        allow.allow_activation[4]=true;allow.allow_existing_activation=true;
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::compressor,edits[1].instance,F::threshold_dbfs,{},{},{}}}};
        if(retainedMbeq){
            // Expanded baseline needs the existing ordinary-instance
            // authority even for a SAME-size delta. Preserve the refusal
            // without it; no EQ edits or activation authority is added.
            QVERIFY(!canonical::search_coordinates(*base,*center,reqs,48000,allow));
            QVERIFY(!canonical::delta_permitted(*base,*center,allow));
            QVERIFY(canonical::exact_coordinate_draft_current(*base,*center));
            allow.allow_ordinary_additions=true;
            QVERIFY(!allow.allow_payload_change[1]&&!allow.allow_activation[1]);
            QVERIFY(canonical::instance_delta_permitted(*base,*center,allow));
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*center,allow,assessment.corrective));
            QCOMPARE(center->chain.instances().size(),base->chain.instances().size());
            qInfo("V3_RETAINED_MBEQ_AUTHORITY expanded=1 missing_refused=1 same_size=1 eq_edit=0");
        }
        if(stereoActuator){
            // New oracle has a real Stereo target; the existing 2D and 3D
            // controls above remain unchanged on their original fixtures.
            const auto cost=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,amount,assessment.corrective);
            qInfo("V3_STEREO_ACTUATOR_GATE case=%d dynamics=%d stereo=%d loudness=%d cost_status=%u cost_valid=%d",
                nonlinear,assessment.corrective[1]?1:0,assessment.corrective[2]?1:0,assessment.corrective[3]?1:0,
                static_cast<unsigned>(cost.status),cost.valid_measured()?1:0);
            if(allDomains)qInfo("V3_ALL_DOMAIN_GATE case=%d tonal=%d",nonlinear,assessment.corrective[0]?1:0);
            if(!cost.valid_measured()||(allDomains&&!assessment.corrective[0])||!assessment.corrective[1]||!assessment.corrective[2]||!assessment.corrective[3]){
                qInfo("V3_STEREO_ACTUATOR case=%d unavailable=fixed",nonlinear);
                if(isoLevel&&(holdout||thirdBank||privateIso))
                    qInfo("V3_ISO_COHORT_REFUSAL case=%d reason=fixed",nonlinear);
                return;
            }
            if(nearNeutral){
                for(const auto& v:cost.domain_loss)QVERIFY(v&&std::isfinite(*v));
                const auto b=m10::balanced_native_target_loss(cost,cost);QVERIFY(b);
                qInfo("V3_NEAR_NEUTRAL_FIXED case=%d Jbalanced=%.17g T=%.17g D=%.17g S=%.17g L=%.17g",
                    nonlinear,*b,*cost.domain_loss[0],*cost.domain_loss[1],*cost.domain_loss[2],*cost.domain_loss[3]);
            }
            // Test-only observational diagnostics. No host receipt or Apply
            // authority; all measurements share the actual Fixed/P/G.
            const auto reportDiagnostic=[&](const audio::AudioBuffer& pcm,const char* engine,
                bool compensated,double gainDb,std::optional<double> controlledTarget={},std::size_t replayIndex=0U,const char* stagingArm=nullptr,std::optional<double>* eligibleCost=nullptr){
                const auto refuse=[&](const char* reason){
                    if(stagingArm)qInfo("V3_STAGE_RESULT case=%d arm=%s unavailable=%s",nonlinear,stagingArm,reason);
                    else if(controlledTarget)qInfo("V3_CONTROLLED_TRIAL case=%d engine=%s index=%zu unavailable=%s",
                        nonlinear,engine,replayIndex,reason);
                    else if(compensated)qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=%s",nonlinear,engine,reason);
                    else qInfo("V3_EXTERNAL_MASTER case=%d unavailable=%s",nonlinear,reason);
                };
                auto extSpec=spec;
                extSpec.retain_native_spectral_energy=false;
                auto observation=a::measure_real_full_owned_pcm_native_once(pcm,std::move(extSpec));
                if(!observation){refuse("analysis");return;}
                double actualLufs=0.0,referenceLufs=0.0;
                if(compensated){
                    const auto& level=observation.value()->levels.integrated_lufs;
                    const auto& ref=pair.value()->reference.full_native.levels.integrated_lufs;
                    if(!level.db||!ref.db||!std::isfinite(*level.db)||!std::isfinite(*ref.db)||
                       (!stagingArm&&std::abs(*level.db-controlledTarget.value_or(*ref.db))>0.05)){refuse("level_mismatch");return;}
                    actualLufs=*level.db;referenceLufs=*ref.db;
                }
                const auto ticket=fixture+"-diagnostic-"+engine+(stagingArm?std::string("-stage-")+stagingArm:controlledTarget?
                    "-controlled-"+std::to_string(replayIndex):compensated?"-level-matched":"-raw");
                auto definition=m10::resolve_original_definitions_from_fixed(*fixed,*pair.value(),stamp,generation,ticket);
                if(!definition){refuse("definitions");return;}
                const auto owner=a::native_product_candidate_identity(stamp,ticket);
                if(!m10::rebind_independent_original_native_pair(*definition,*pair.value(),owner)){refuse("definitions");return;}
                const auto actual=a::m05m06_real::import_actual_full_source(
                    observation.value()->levels,observation.value()->tonal,owner,
                    observation.value()->selected_original_m20_ordinals);
                if(!actual.source){refuse("source");return;}
                const auto bound=m10::bind_original_native_triple_from_measured_source(
                    std::move(*definition),*actual.source,observation.value()->tonal,pcm.view(),
                    observation.value()->d07_d09,observation.value()->d10_d12,observation.value()->s03_s06,
                    owner,static_cast<std::int64_t>(observation.value()->exact_observed_active_frames),true);
                if(!bound.fragments){refuse("bindings");return;}
                a::m07_frozen::ExactTwentySevenFeatureAssembler assembler{generation,true};
                const auto admission=a::m07_frozen::collect_existing_m05m06_native_fragments(assembler,*bound.fragments);
                if(admission.status!=a::m07_frozen::NativeFragmentAdmission::accepted_complete){refuse("features");return;}
                const auto population=assembler.complete_canonical_population();
                if(!population){refuse("population");return;}
                const auto target=m10::diagnostic_native_target_loss(*fixed,*population,amount,assessment.corrective);
                const auto balanced=m10::balanced_native_target_loss(cost,target);
                if(!balanced||target.effective_coverage!=cost.effective_coverage||
                   !std::all_of(target.domain_loss.begin(),target.domain_loss.end(),[](const auto& v){return v&&std::isfinite(*v);})||
                   !observation.value()->exact_full_resource_m16){refuse("cost");return;}
                const auto peak=observation.value()->exact_full_resource_m16->global_linear_peak();
                if(controlledTarget){
                    const auto safety=a::audit_native_observed_safety(*fixed,*pair.value(),pcm.view(),
                        observation.value()->levels,observation.value()->tonal,observation.value()->s03_s06,
                        observation.value()->selected_original_m20_ordinals,*observation.value()->exact_full_resource_m16,
                        owner,*population,amount,0.0);
                    double tds=0.0,scaleSum=0.0;
                    for(std::size_t k=0;k<4U;++k){
                        const auto scale=(std::max)(1.0,*cost.domain_loss[k]);
                        scaleSum+=scale;
                        if(k<3U)tds+=*target.domain_loss[k]/scale;
                    }
                    tds*=scaleSum/16.0;
                    const bool stereoPass=!safety.stereo_required||(safety.stereo&&safety.stereo->passes_hard_gate());
                    if(eligibleCost&&safety.passes()&&v3::iso_level_within(actualLufs,*controlledTarget))
                        *eligibleCost=tds;
                    if(stagingArm)qInfo("V3_STAGE_RESULT case=%d arm=%s status=measured gain_db=%.17g target_lufs=%.17g actual_lufs=%.17g Jtds=%.17g T=%.17g D=%.17g S=%.17g L=%.17g linear_peak=%.17g peak=%d protected=%d stereo=%d eligible=%d",
                        nonlinear,stagingArm,gainDb,*controlledTarget,actualLufs,tds,
                        *target.domain_loss[0],*target.domain_loss[1],*target.domain_loss[2],*target.domain_loss[3],
                        peak,safety.peak.passes()?1:0,safety.protected_k.is_admissible()?1:0,stereoPass?1:0,
                        safety.passes()&&v3::iso_level_within(actualLufs,*controlledTarget)?1:0);
                    else qInfo("V3_CONTROLLED_TRIAL case=%d engine=%s index=%zu status=measured gain_db=%.17g target_lufs=%.17g actual_lufs=%.17g Jtds=%.17g Jbalanced=%.17g T=%.17g D=%.17g S=%.17g L=%.17g linear_peak=%.17g peak=%d protected=%d stereo=%d eligible=%d",
                        nonlinear,engine,replayIndex,gainDb,*controlledTarget,actualLufs,tds,*balanced,
                        *target.domain_loss[0],*target.domain_loss[1],*target.domain_loss[2],*target.domain_loss[3],
                        peak,safety.peak.passes()?1:0,safety.protected_k.is_admissible()?1:0,stereoPass?1:0,
                        safety.passes()?1:0);
                }else if(compensated){
                    qInfo("V3_LEVEL_MATCHED case=%d engine=%s status=measured frames=%lld gain_db=%.17g reference_lufs=%.17g actual_lufs=%.17g Jbalanced=%.17g T=%.17g D=%.17g S=%.17g L=%.17g linear_peak=%.17g",
                        nonlinear,engine,static_cast<long long>(pcm.view().frame_count().value()),
                        gainDb,referenceLufs,actualLufs,*balanced,*target.domain_loss[0],
                        *target.domain_loss[1],*target.domain_loss[2],*target.domain_loss[3],peak);
                }else{
                    qInfo("V3_EXTERNAL_MASTER case=%d status=measured frames=%lld Jbalanced=%.17g T=%.17g D=%.17g S=%.17g L=%.17g linear_peak=%.17g",
                        nonlinear,static_cast<long long>(pcm.view().frame_count().value()),*balanced,
                        *target.domain_loss[0],*target.domain_loss[1],*target.domain_loss[2],*target.domain_loss[3],peak);
                }
            };
            // Uniform double-precision gain only, no limiter, clipping or
            // change to the original resources. Re-measure native M19 after
            // scaling; gating may move and a mismatch is explicitly refused.
            const auto scaledCopy=[](const audio::AudioBuffer& pcm,double gainDb)->std::optional<audio::AudioBuffer>{
                const auto input=pcm.view();
                const auto frames=core::FrameCount::create(input.frame_count().value());
                if(!frames||!std::isfinite(gainDb)||std::abs(gainDb)>24.0)return {};
                auto scaled=audio::AudioBuffer::create(input.format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                    core::FrameIndex{0},*frames.value());
                if(!scaled)return {};
                const auto factor=std::pow(10.0,gainDb/20.0);
                for(std::size_t channel=0;channel<input.format().channel_count();++channel){
                    const auto from=input.channel(channel);
                    const auto to=scaled.value()->mutable_view().channel(channel);
                    if(!from||!to||from.value()->size()!=to.value()->size())return {};
                    for(std::size_t i=0;i<from.value()->size();++i){
                        const auto x=(*from.value())[i]*factor;
                        if(!std::isfinite(x))return {};
                        (*to.value())[i]=x;
                    }
                }
                return std::move(*scaled.value());
            };
            const auto reportLevelMatched=[&](const audio::AudioBuffer& pcm,const char* engine){
                const auto level=analysis::measure_basic_level_scope(pcm.view(),core::FrameIndex{0},
                    pcm.view().frame_count(),audio::FrameDomainId::SOURCE_PROCESSING_RATE);
                const auto& ref=pair.value()->reference.full_native.levels.integrated_lufs;
                if(!level||!level.value()->integrated_lufs.db||!ref.db){
                    qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=loudness",nonlinear,engine);return;
                }
                const auto gainDb=*ref.db-*level.value()->integrated_lufs.db;
                const auto scaled=scaledCopy(pcm,gainDb);
                if(!scaled){qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=gain",nonlinear,engine);return;}
                reportDiagnostic(*scaled,engine,true,gainDb);
            };
            // Exact oracle as positive raw control, plus a deliberately
            // attenuated copy to exercise nonzero compensation in CI.
            const bool diagnosticControl=!privateMusic&&nonlinear==42479903;
            if(musicExternal||diagnosticControl){
                const auto& external=musicExternal?*musicExternal:gold.value()->buffer();
                reportDiagnostic(external,"external",false,0.0);
                if(diagnosticControl){
                    const auto attenuated=scaledCopy(external,-6.0);QVERIFY(attenuated);
                    reportLevelMatched(*attenuated,"external");
                }else reportLevelMatched(external,"external");
            }
            const auto ms=stereoBandLimited?dsp::StereoMsParameters::create(0.0,0.25,false,dsp::MonoBassMode::LR24,250.0,45.0):
                dsp::StereoMsParameters::create(0.0,initialSide);QVERIFY(ms);
            const std::array<canonical::SlotEdit,3> stereoEdits{{edits[0],edits[1],
                {canonical::Slot::stereo,base->bindings[5].instance_id,*ms.value(),false}}};
            const auto stereoCenter=canonical::draft(*base,stereoEdits);QVERIFY(stereoCenter);
            std::vector<canonical::CoordinateRequest> stereoReqs{
                reqs[0],reqs[1],{canonical::Slot::compressor,edits[1].instance,F::ratio,{},{},{}},
                {canonical::Slot::stereo,stereoEdits[2].instance,F::side_gain_db,{},{},{}}};
            if(stereoBandLimited)stereoReqs.push_back({canonical::Slot::stereo,stereoEdits[2].instance,F::low_width_percent,{},{},{}});
            // No Stereo activation or payload permission in original allow.
            QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow));
            allow.allow_payload_change[5]=true;allow.allow_activation[5]=true;
            if(allDomains){
                const auto& eq=std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters);
                stereoReqs.push_back({canonical::Slot::peq,base->bindings[1].instance_id,F::gain_db,eq.bands().front().band_id(),{},{}});
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow));
                allow.allow_payload_change[1]=true;
            }
            if(sevenAxes){
                const auto& eq=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters);
                stereoReqs.push_back({canonical::Slot::dynamic_eq,base->bindings[2].instance_id,F::range_db,eq.bands().front().spec().band_id,{},{}});
                stereoReqs.push_back({canonical::Slot::transient,base->bindings[3].instance_id,F::attack_amount_db,{},{},{}});
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow));
                allow.allow_payload_change[2]=true;
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow));
                allow.allow_payload_change[3]=true;
            }
            if(eightAxes)stereoReqs.push_back({canonical::Slot::compressor,edits[1].instance,F::attack_ms,{},{},{}});
            if(driveAxis){
                using T=a::m10_frozen::Transform;
                // Explicit research policy for this stress fixture only.
                // Native typed limits and fixed Ceiling/Margin stay authoritative.
                const a::m09_frozen::NativeP2CoordinatePolicy policy{
                    {T::additive_or_linear,-12.0,0.0,-1.0,1.0},
                    {T::additive_or_linear,0.0,16.0,0.0,1.0}};
                QVERIFY(a::m09_frozen::valid_native_p2_coordinate_policy(policy));
                stereoReqs.push_back({canonical::Slot::p2,base->bindings[6].instance_id,F::p2_drive_db,{},{},policy});
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow));
                allow.allow_payload_change[6]=true;allow.allow_ordinary_additions=true;
                auto missingPolicy=stereoReqs;missingPolicy.back().p2_policy.reset();
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,missingPolicy,48000,allow));
                auto invalidPolicy=stereoReqs;invalidPolicy.back().p2_policy->drive.upper=25.0;
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,invalidPolicy,48000,allow));
                auto ceilingRequest=stereoReqs;ceilingRequest.back().field=F::p2_ceiling_db_tp;
                QVERIFY(!canonical::search_coordinates(*base,*stereoCenter,ceilingRequest,48000,allow));
            }
            const auto stereoInv=canonical::search_coordinates(*base,*stereoCenter,stereoReqs,48000,allow);
            QVERIFY(stereoInv);
            if(driveAxis){
                const auto& binding=stereoInv->bindings.back();
                QCOMPARE(binding.initial_physical,12.0);
                QCOMPARE(binding.transform.lower(),0.0);
                QCOMPARE(binding.transform.upper(),16.0);
                QCOMPARE(binding.reference_u,0.0);
                QCOMPARE(binding.weight,1.0);
            }
            std::vector<double> radii{0.75,0.75,signedSchedule?0.025:0.20,stereoContraction?0.25:0.50};
            if(stereoBandLimited)radii.push_back(5.0);
            if(allDomains)radii.push_back(0.75);
            if(sevenAxes){radii.push_back(nearNeutral?0.0025:0.5);radii.push_back(0.5);}
            if(eightAxes||driveAxis)radii.push_back(2.0);
            if(expandedRadius){
                const auto original=radii;
                QVERIFY(!v3::expanded_multi_secant_radii(*stereoInv,original,2.01));
                QVERIFY(!v3::expanded_multi_secant_radii(*stereoInv,original,0.99));
                const auto unchanged=v3::expanded_multi_secant_radii(*stereoInv,original,1.0);
                QVERIFY(unchanged&&*unchanged==original);
                const auto expanded=v3::expanded_multi_secant_radii(*stereoInv,original,2.0);
                QVERIFY(expanded&&expanded->size()==original.size());
                for(std::size_t j=0;j<original.size();++j){
                    QVERIFY((*expanded)[j]>=original[j]&&(*expanded)[j]<=2.0*original[j]);
                    QVERIFY(stereoInv->bindings[j].initial_physical+(*expanded)[j]<=stereoInv->bindings[j].transform.upper()+1e-12);
                }
                radii=*expanded;
                qInfo("V3_RADIUS_EXPANSION case=%d radii=%.12g/%.12g/%.12g/%.12g/%.12g/%.12g/%.12g/%.12g",
                    nonlinear,radii[0],radii[1],radii[2],radii[3],radii[4],radii[5],radii[6],radii[7]);
            }
            const auto axes=radii.size();
            // CI088 development arm: negative Side and DEQ, small
            // positive ratio. All old synthetic policies remain unchanged.
            const std::vector<int> initialSigns=signedSchedule?
                std::vector<int>{1,1,1,-1,1,-1,1,1}:std::vector<int>{};
            if(signedSchedule)QVERIFY(nearNeutral&&eightAxes&&compareV2&&axes==8U);
            const auto probes=v3::multi_secant_probes(*base,*stereoCenter,*stereoInv,radii,initialSigns);
            QVERIFY(probes&&probes->size()==axes+1U);
            // Independently inspect typed payloads: each axis must move
            // only its own field, with the expected physical sign.
            for(std::size_t k=0;k<probes->size();++k){
                const auto& d=(*probes)[k];
                const auto& g=std::get<dsp::GainParameters>(d.bindings[0].parameters);
                const auto& c=std::get<dsp::CompressorParameters>(d.bindings[4].parameters);
                const auto& m=std::get<dsp::StereoMsParameters>(d.bindings[5].parameters);
                QVERIFY(std::abs(g.gain_db()-(initialGain+(k==1U?radii[0]:0.0)))<1e-8);
                QVERIFY(std::abs(c.threshold_dbfs()-(-20.0+(k==2U?radii[1]:0.0)))<1e-8);
                QVERIFY(std::abs(c.ratio()-(initialRatio+(k==3U?radii[2]:0.0)))<1e-8);
                QVERIFY(std::abs(m.side_gain_db()-(initialSide+(k==4U?radii[3]*(signedSchedule?-1.0:1.0):0.0)))<1e-8);
                if(allDomains){
                    const auto& eq=std::get<dsp::ParametricEqParameters>(d.bindings[1].parameters);
                    const auto& bell=std::get<dsp::BellPayload>(eq.bands().front().payload());
                    QVERIFY(std::abs(bell.gain_db-(initialPeq+(k==((eightAxes||driveAxis)?5U:sevenAxes?axes-2U:axes)?radii[(eightAxes||driveAxis)?4U:sevenAxes?axes-3U:axes-1U]:0.0)))<1e-8);
                    QCOMPARE(bell.frequency_hz,3000.0);
                    QCOMPARE(bell.q,1.4);
                }
                if(sevenAxes){
                    const auto& eq=std::get<dsp::DynamicEqParameters>(d.bindings[2].parameters);
                    const auto& ts=std::get<dsp::TransientShaperParameters>(d.bindings[3].parameters);
                    QVERIFY(std::abs(eq.bands().front().spec().control.range_db-(initialDeq+(k==6U?radii[5]*(signedSchedule?-1.0:1.0):0.0)))<1e-8);
                    QCOMPARE(eq.bands().front().spec().control.threshold_dbfs,-35.0);
                    QVERIFY(std::abs(ts.attack_amount_db()-(initialAttack+(k==7U?radii[6]:0.0)))<1e-8);
                    QCOMPARE(ts.sustain_amount_db(),initialSustain);
                }
                if(driveAxis){
                    const auto& p2=std::get<dsp::StreamingTruePeakLimiterParameters>(d.bindings[6].parameters);
                    QCOMPARE(p2.drive_db(),12.0+(k==8U?2.0:0.0));
                    QCOMPARE(p2.ceiling_db_tp(),-1.0);QCOMPARE(p2.margin_percent(),2);
                    QVERIFY(d.chain.instances()[6]==base->chain.instances()[6]);
                }
                if(eightAxes){
                    QVERIFY(std::abs(c.attack_ms()-(10.0+(k==8U?radii[7]:0.0)))<1e-8);
                    QCOMPARE(c.release_ms(),100.0);
                }
                if(stereoBandLimited){
                    QVERIFY(m.mono_bass_mode()==dsp::MonoBassMode::LR24);
                    QCOMPARE(m.mono_bass_cutoff_hz(),250.0);
                    QVERIFY(std::abs(m.low_band_width_percent()-(45.0+(k==5U?5.0:0.0)))<1e-8);
                }
            }
            // Dedicated opt-in arm: two predeclared local alternatives.
            // Retain original case 47 with the default single anchor.
            const std::vector<std::vector<double>> alternatives=anchorRecovery?
                std::vector<std::vector<double>>{{0.0,0.0,0.0,0.5,-0.5},{-0.5,0.0,0.0,-0.5,0.5}}:
                std::vector<std::vector<double>>{};
            if(reflectProbe){
                std::vector<int> signs(axes,1);signs[3]=-1;
                const auto reflected=v3::multi_secant_probes(*base,*stereoCenter,*stereoInv,radii,signs);
                QVERIFY(reflected&&reflected->size()==axes+1U);
                const auto& m=std::get<dsp::StereoMsParameters>((*reflected)[4].bindings[5].parameters);
                QVERIFY(std::abs(m.side_gain_db()-((stereoContraction?-0.5:0.25)-radii[3]))<1e-8);
                if(stereoBandLimited)QCOMPARE(m.low_band_width_percent(),45.0);
                signs[3]=0;QVERIFY(!v3::multi_secant_probes(*base,*stereoCenter,*stereoInv,radii,signs));
            }
            const std::vector<std::pair<std::size_t,std::size_t>> diagnosticPairs=mixedDiagnostic?
                std::vector<std::pair<std::size_t,std::size_t>>{{0U,1U},{1U,2U},{1U,5U},{1U,6U}}:pairDiagnostic?
                std::vector<std::pair<std::size_t,std::size_t>>{{0U,1U},{0U,2U},{0U,5U},{0U,6U},{1U,2U},{5U,6U}}:
                std::vector<std::pair<std::size_t,std::size_t>>{};
            if(pairDiagnostic){
                // Keep the exact original third-bank options. Recovery is
                // enabled but must not be used by a full positive pair arm.
                QVERIFY(reflectProbe&&reduceModel&&!measuredControl&&alternatives.empty());
            }
            const std::optional<std::size_t> negativeAxis=mixedDiagnostic?std::optional<std::size_t>{1U}:std::nullopt;
            if(negativeAxis){
                std::vector<double> fractions(axes,0.0);fractions[*negativeAxis]=-1.0;
                const auto negative=v3::multi_secant_draft(*base,*stereoCenter,*stereoInv,radii,fractions);
                QVERIFY(negative);
                const auto& c=std::get<dsp::CompressorParameters>(negative->bindings[4].parameters);
                QVERIFY(std::abs(c.threshold_dbfs()-(-20.0-radii[1]))<1e-8);
                QCOMPARE(c.ratio(),1.5);
            }
            const auto pairReserve=(std::max)(diagnosticPairs.size()+(negativeAxis?1U:0U),(reflectProbe||recalibrate)?std::size_t{1}:std::size_t{0});
            if(retainedP2&&!driveAxis){
                QVERIFY(base->inventory.has_p2());
                QCOMPARE(base->chain.instances()[6].active(),activeP2);
                QVERIFY(v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,allow,true));
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,allow,false));
                auto overbroad=allow;overbroad.allow_payload_change[6]=true;
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,overbroad,true));
                overbroad=allow;overbroad.allow_activation[6]=true;
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,overbroad,true));
                for(const auto& probe:*probes)
                    QVERIFY(canonical::protected_product_p2_unchanged(*base,probe));
            }
            if(driveAxis){
                QVERIFY(v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,allow,true,true));
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,allow,true,false));
                auto denied=allow;denied.allow_payload_change[6]=false;
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,*stereoInv,denied,true,true));
                auto bad=*stereoInv;bad.bindings.back().request.field=F::p2_ceiling_db_tp;
                QVERIFY(!v3::multi_secant_retained_p2_allowed(*base,*stereoCenter,bad,allow,true,true));
            }
            // Predeclared reduced probe arm: retain all eight coordinates
            // in the host diagnostic; freeze TS attack and compressor attack.
            const std::vector<std::size_t> probeAxes=selectiveProbes?
                (signedSchedule?std::vector<std::size_t>{0U,2U,3U,4U,5U,6U}:
                 std::vector<std::size_t>{0U,1U,2U,3U,4U,5U}):std::vector<std::size_t>{};
            if(signedSchedule){
                QCOMPARE(radii[2],0.05);
                qInfo("V3_SIGNED_PROBE_POLICY case=%d policy=signed_neutral_v1 ratio_radius=%.17g side_sign=-1 deq_sign=-1 selective=%d",
                    nonlinear,radii[2],selectiveProbes?1:0);
                auto invalidSigns=initialSigns;invalidSigns[3]=0;
                QVERIFY(!v3::run_multi_secant_round(*base,*stereoCenter,*stereoInv,radii,allow,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0,nullptr,{},false,true,false,false,{}, {},false,false,false,probeAxes,invalidSigns));
            }
            const auto probeCount=probeAxes.empty()?axes:probeAxes.size();
            if(selectiveProbes){
                QVERIFY(expandedRadius&&compareV2&&eightAxes&&axes==8U);
                QVERIFY(!v3::run_multi_secant_round(*base,*stereoCenter,*stereoInv,radii,allow,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0,nullptr,{},false,false,false,false,{}, {},false,false,false,{0U,0U}));
            }
            std::optional<double> controlledLevel;
            std::vector<canonical::CandidateDraft> controlledV2,controlledV3;
            if(controlledReplay){
                const auto& prep=pair.value()->prepared.full_native.levels.integrated_lufs;
                const auto& ref=pair.value()->reference.full_native.levels.integrated_lufs;
                if(prep.db&&ref.db&&std::isfinite(*prep.db)&&std::isfinite(*ref.db)){
                    controlledLevel=(std::min)(*prep.db,*ref.db);
                    qInfo("V3_CONTROLLED_POLICY case=%d policy=source_reference_min_v1 target_lufs=%.17g prepared_lufs=%.17g reference_lufs=%.17g ceiling_db_tp=0",
                        nonlinear,*controlledLevel,*prep.db,*ref.db);
                }else qInfo("V3_CONTROLLED_POLICY case=%d unavailable=loudness",nonlinear);
            }
            const auto v3Started=std::chrono::steady_clock::now();
            const auto result=v3::run_multi_secant_round(*base,*stereoCenter,*stereoInv,radii,allow,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,activeP2?-1.0:0.0,nullptr,alternatives,reflectProbe,reduceModel,measuredControl,allImproving,diagnosticPairs,negativeAxis,recalibrate,retainedP2,driveAxis,probeAxes,initialSigns,
                controlledLevel?&controlledV3:nullptr,isoLevel,false,isoLevel);
            QVERIFY(result&&!result->authorizes_apply()&&result->active_retained==((sevenAxes?0U:allDomains?2U:3U)+(activeP2&&!driveAxis?1U:0U)));
            const auto v3Elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now()-v3Started).count();
            const auto& rr=result->result;
            if(isoLevel){
                // An unavailable common anchor on a new programme is a
                // measured feasibility result, never a successful pair.
                if((holdout||thirdBank||privateIso)&&!result->anchor_index){
                    const auto control=v3::run_multi_secant_round(*base,*stereoCenter,*stereoInv,radii,allow,owners,*pair.value(),
                        *fixed,spec,generation,amount,requested,0.0,nullptr,{},false,true,false,false,{}, {},false,false,false,probeAxes,initialSigns,
                        nullptr,true,true,true);
                    QVERIFY(control&&!control->authorizes_apply()&&!control->anchor_index);
                    const auto& cr=control->result;
                    QVERIFY(rr.claims==1U&&cr.claims==1U&&rr.trials.size()==1U&&cr.trials.size()==1U&&
                        result->trial_safety.size()==1U&&control->trial_safety.size()==1U&&
                        rr.receipts==0U&&cr.receipts==0U&&!rr.selected&&!cr.selected&&!rr.fresh&&!cr.fresh&&
                        rr.fresh_attempts==0U&&cr.fresh_attempts==0U&&!rr.cancelled&&!cr.cancelled);
                    QVERIFY(!rr.trials[0].admitted&&!cr.trials[0].admitted);
                    QCOMPARE(rr.trials[0].measured,cr.trials[0].measured);
                    QVERIFY(rr.trials[0].balanced_target==cr.trials[0].balanced_target);
                    const auto& p=result->trial_safety[0];
                    const auto& q=control->trial_safety[0];
                    QVERIFY(p.available==q.available&&p.peak_pass==q.peak_pass&&p.protected_pass==q.protected_pass&&
                        p.stereo_pass==q.stereo_pass&&p.domain_loss==q.domain_loss&&p.integrated_lufs==q.integrated_lufs);
                    qInfo("V3_ISO_COHORT_REFUSAL case=%d reason=anchor claims=1 measured=%d peak=%d protected=%d stereo=%d",
                        nonlinear,rr.trials[0].measured?1:0,p.peak_pass?1:0,p.protected_pass?1:0,p.stereo_pass?1:0);
                    if(!privateIso)return;
                    // Continue the historical unconstrained V2 baseline
                    // and ordinary trace on private anchor refusal.
                }else{
                QVERIFY(signedSchedule&&result->iso_anchor_lufs&&result->iso_anchor_tds);
                const auto smallRadius=v3::iso_headroom_gain_radius(1.5,0.89,0.0);
                QVERIFY(smallRadius&&*smallRadius>0.5&&*smallRadius<0.51);
                QCOMPARE(v3::iso_headroom_gain_radius(1.5,0.6,0.0).value_or(-1),1.5);
                QCOMPARE(v3::iso_headroom_gain_radius(1.5,1.0,0.0).value_or(-1),0.05);
                QVERIFY(!v3::iso_headroom_gain_radius(1.5,std::nullopt,0.0));
                QVERIFY(!v3::iso_headroom_gain_radius(1.5,0.0,0.0));
                // Isolated causal feasibility witness on one profile per
                // synthetic programme. No new search offers or free renders.
                // All arms use the same fixed compressor perturbation and
                // the original native anchor's output LUFS.
                if(!privateMusic&&!selectiveProbes){
                    QVERIFY(!v3::iso_staging_plan(1.0,false));
                    QVERIFY(!v3::iso_staging_plan(-7.0,true));
                    QVERIFY(!v3::iso_staging_plan(std::numeric_limits<double>::quiet_NaN(),true));
                    QCOMPARE(v3::iso_staging_restore(-20.0,-17.0).value_or(-1),3.0);
                    QVERIFY(!v3::iso_staging_restore(-40.0,-17.0));
                    for(const auto* arm:{"unattenuated","attenuated","translated"}){
                        const std::string label=arm;
                        const auto plan=v3::iso_staging_plan(label=="unattenuated"?0.0:-3.0,label=="translated");
                        QVERIFY(plan);
                        const auto preGain=dsp::GainParameters::create(plan->input_db);
                        const auto compressor=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
                            dsp::CompressorChannelLink::LINKED_MAX,-20.0+plan->threshold_delta_db,
                            1.05,6.0,10.0,100.0,10.0,0.0,100.0,0.0);
                        auto bandSpec=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front().spec();
                        bandSpec.control.threshold_dbfs+=plan->threshold_delta_db;
                        const auto band=dsp::DynamicEqBandParameters::create(bandSpec);QVERIFY(band);
                        const auto deq=dsp::DynamicEqParameters::create({*band.value()});
                        QVERIFY(preGain&&compressor&&deq);
                        const std::vector<canonical::SlotEdit> stageEdits{
                            {canonical::Slot::input_gain,base->bindings[0].instance_id,*preGain.value(),false},
                            {canonical::Slot::compressor,base->bindings[4].instance_id,*compressor.value(),false},
                            stereoEdits[2],
                            {canonical::Slot::dynamic_eq,base->bindings[2].instance_id,*deq.value(),false}};
                        const auto staged=canonical::draft(*base,stageEdits);QVERIFY(staged);
                        const auto sourceView=prepared->buffer().view();
                        const auto preRequest=render::RenderRequest::create(sourceView,sourceView.absolute_range(),
                            staged->chain,staged->bindings,*block.value());QVERIFY(preRequest);
                        const auto intermediate=render::render_preview(*preRequest.value(),*base->registry);QVERIFY(intermediate);
                        auto intermediateSpec=spec;
                        intermediateSpec.retain_native_spectral_energy=false;
                        const auto measured=a::measure_real_full_owned_pcm_native_once(intermediate.value()->buffer(),std::move(intermediateSpec));
                        QVERIFY(measured&&measured.value()->levels.integrated_lufs.db&&measured.value()->exact_full_resource_m16);
                        const auto preLufs=*measured.value()->levels.integrated_lufs.db;
                        const auto prePeak=measured.value()->exact_full_resource_m16->global_linear_peak();
                        const auto restore=v3::iso_staging_restore(preLufs,*result->iso_anchor_lufs);QVERIFY(restore);
                        const auto postGain=dsp::GainParameters::create(*restore);QVERIFY(postGain);
                        const canonical::OrdinaryAddition add{staged->chain.instances().size(),
                            id("be000000-0000-4000-8000-00000000079f"),"rgsml.dsp.gain",*postGain.value()};
                        const auto restored=canonical::stage_ordinary_additions(base->registry,staged->chain,staged->bindings,
                            std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(restored);
                        const auto finalRequest=render::RenderRequest::create(sourceView,sourceView.absolute_range(),
                            restored->chain,restored->bindings,*block.value());QVERIFY(finalRequest);
                        const auto final=render::render_preview(*finalRequest.value(),*restored->registry);QVERIFY(final);
                        qInfo("V3_STAGE_PLAN case=%d arm=%s input_db=%.17g threshold_delta_db=%.17g intermediate_lufs=%.17g intermediate_peak=%.17g restore_db=%.17g renders=2",
                            nonlinear,arm,plan->input_db,plan->threshold_delta_db,preLufs,prePeak,*restore);
                        reportDiagnostic(final.value()->buffer(),"staging",true,*restore,*result->iso_anchor_lufs,0U,arm);
                    }
                }
                // Selective-profile causal search witness. Shared anchor
                // already charged in the original round; six additional
                // full renders per arm, at most one independent replay.
                // No host receipt or production Apply authority.
                if(!privateMusic&&selectiveProbes){
                    QVERIFY(!v3::iso_staging_improves({},1.0));
                    QVERIFY(!v3::iso_staging_improves(1.0,1.0));
                    QVERIFY(v3::iso_staging_improves(0.9,1.0));
                    const auto sourceView=prepared->buffer().view();
                    for(const auto* placement:{"upstream","postgain","translated"}){
                        const std::string mode=placement;
                        const auto plan=v3::iso_staging_plan(mode=="translated"?-3.0:0.0,mode=="translated");
                        QVERIFY(plan);
                        auto best=*result->iso_anchor_tds;
                        std::optional<canonical::CandidateDraft> winner;
                        std::optional<std::size_t> chosen;
                        double bestRestore=0.0;
                        std::size_t renders=0;
                        for(std::size_t j=0;j<v3::iso_staging_probes.size();++j){
                            const auto probe=v3::iso_staging_probes[j];
                            const auto label=mode+"_"+std::to_string(j);
                            const auto preGain=dsp::GainParameters::create(plan->input_db);
                            const auto compressor=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
                                dsp::CompressorChannelLink::LINKED_MAX,-20.0+plan->threshold_delta_db,
                                probe.ratio,6.0,10.0,100.0,10.0,0.0,100.0,0.0);
                            auto bandSpec=std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front().spec();
                            bandSpec.control.threshold_dbfs+=plan->threshold_delta_db;
                            const auto band=dsp::DynamicEqBandParameters::create(bandSpec);QVERIFY(band);
                            const auto deq=dsp::DynamicEqParameters::create({*band.value()});
                            const auto& original=std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters).bands().front();
                            const auto eqBand=dsp::EqBandParameters::create(original.band_id(),true,
                                dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,probe.peq_db,1.4});
                            QVERIFY(eqBand);
                            const auto eq=dsp::ParametricEqParameters::create({*eqBand.value()});
                            QVERIFY(preGain&&compressor&&deq&&eq);
                            std::vector<canonical::SlotEdit> stageEdits{
                                {canonical::Slot::input_gain,base->bindings[0].instance_id,*preGain.value(),false},
                                {canonical::Slot::compressor,base->bindings[4].instance_id,*compressor.value(),false},
                                stereoEdits[2],
                                {canonical::Slot::dynamic_eq,base->bindings[2].instance_id,*deq.value(),false},
                                {canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false}};
                            const auto staged=canonical::draft(*base,stageEdits);QVERIFY(staged);
                            const auto preRequest=render::RenderRequest::create(sourceView,sourceView.absolute_range(),
                                staged->chain,staged->bindings,*block.value());QVERIFY(preRequest);
                            ++renders;
                            const auto intermediate=render::render_preview(*preRequest.value(),*base->registry);QVERIFY(intermediate);
                            auto intermediateSpec=spec;
                            intermediateSpec.retain_native_spectral_energy=false;
                            const auto measured=a::measure_real_full_owned_pcm_native_once(intermediate.value()->buffer(),std::move(intermediateSpec));
                            QVERIFY(measured&&measured.value()->levels.integrated_lufs.db&&measured.value()->exact_full_resource_m16);
                            const auto preLufs=*measured.value()->levels.integrated_lufs.db;
                            const auto prePeak=measured.value()->exact_full_resource_m16->global_linear_peak();
                            const auto restore=v3::iso_staging_restore(preLufs,*result->iso_anchor_lufs);QVERIFY(restore);
                            const auto correction=dsp::GainParameters::create(*restore);QVERIFY(correction);
                            std::optional<canonical::CandidateDraft> finalDraft;
                            if(mode=="upstream"){
                                stageEdits[0].payload=*correction.value();
                                finalDraft=canonical::draft(*base,stageEdits);
                            }else{
                                const canonical::OrdinaryAddition add{staged->chain.instances().size(),
                                    id("be000000-0000-4000-8000-00000000079e"),"rgsml.dsp.gain",*correction.value()};
                                const auto restored=canonical::stage_ordinary_additions(base->registry,staged->chain,staged->bindings,
                                    std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(restored);
                                finalDraft=canonical::CandidateDraft{restored->registry,restored->chain,restored->bindings,
                                    restored->before_identity,restored->after_identity};
                            }
                            QVERIFY(finalDraft);
                            const auto finalRequest=render::RenderRequest::create(sourceView,sourceView.absolute_range(),
                                finalDraft->chain,finalDraft->bindings,*block.value());QVERIFY(finalRequest);
                            ++renders;
                            const auto final=render::render_preview(*finalRequest.value(),*finalDraft->registry);QVERIFY(final);
                            qInfo("V3_STAGE_SEARCH_PLAN case=%d arm=%s probe=%zu ratio=%.17g peq_db=%.17g input_db=%.17g threshold_delta_db=%.17g intermediate_lufs=%.17g intermediate_peak=%.17g restore_db=%.17g renders=2",
                                nonlinear,label.c_str(),j,probe.ratio,probe.peq_db,plan->input_db,plan->threshold_delta_db,preLufs,prePeak,*restore);
                            std::optional<double> eligible;
                            reportDiagnostic(final.value()->buffer(),"staging-search",true,*restore,*result->iso_anchor_lufs,0U,label.c_str(),&eligible);
                            if(v3::iso_staging_improves(eligible,best)){
                                best=*eligible;winner=std::move(finalDraft);chosen=j;bestRestore=*restore;
                            }
                        }
                        QCOMPARE(renders,std::size_t{6});
                        std::size_t fresh=0;bool verified=false;
                        if(winner){
                            const auto replay=render::RenderRequest::create(sourceView,sourceView.absolute_range(),
                                winner->chain,winner->bindings,*block.value());QVERIFY(replay);
                            ++fresh;
                            const auto rendered=render::render_preview(*replay.value(),*winner->registry);QVERIFY(rendered);
                            const auto label=mode+"_fresh";
                            std::optional<double> eligible;
                            reportDiagnostic(rendered.value()->buffer(),"staging-search",true,bestRestore,*result->iso_anchor_lufs,0U,label.c_str(),&eligible);
                            verified=eligible&&std::abs(*eligible-best)<=1e-10*(std::max)(1.0,best);
                            QVERIFY(verified);
                        }
                        qInfo("V3_STAGE_SEARCH_END case=%d placement=%s renders=%zu fresh=%zu selected=%d verified=%d anchor_tds=%.17g best_tds=%.17g",
                            nonlinear,placement,renders,fresh,chosen?static_cast<int>(*chosen):-1,verified?1:0,*result->iso_anchor_tds,best);
                    }
                }
                // Native host integration of the independent gain actuator.
                // Both placement arms use the same neutral expanded graph,
                // freshly bound Fixed and same original target. No P2 or Apply.
                if(selectiveProbes&&(!privateMusic||privateTerminal)){
                    const auto terminal=id("be000000-0000-4000-8000-00000000079d");
                    const auto expanded=v3::iso_terminal_gain_baseline(*base,terminal);QVERIFY(expanded);
                    QVERIFY(!v3::iso_terminal_gain_baseline(*expanded,terminal));
                    QVERIFY(expanded->graph_identity!=base->graph_identity);
                    const auto expandedCenter=canonical::draft_by_instance(*expanded,stereoEdits);QVERIFY(expandedCenter);
                    auto expandedAllow=allow;expandedAllow.allow_ordinary_additions=true;
                    const m10::P2NativeProductWorkerScope expandedOwners{stamp,prepared,expanded->registry,
                        expanded->chain,expanded->bindings,*block.value(),true};
                    const auto expandedGeneration=generation+"-terminal";
                    const auto expandedTicket=fixedTicket+"-terminal";
                    const auto expandedFixed=m10::measure_current_product_fixed(expandedOwners,*pair.value(),spec,expandedGeneration,
                        expandedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                            return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,expandedTicket,spec);
                        });
                    QVERIFY(expandedFixed);
                    const auto expandedAssessment=a::m11_frozen::assess_native_fixed_targets(*expandedFixed,amount,requested);
                    QVERIFY(expandedAssessment.valid_current&&expandedAssessment.corrective==assessment.corrective);
                    const auto expandedCost=m10::diagnostic_native_target_loss(*expandedFixed,expandedFixed->measured_fixed,amount,expandedAssessment.corrective);
                    QVERIFY(expandedCost.valid_measured()&&expandedCost.effective_coverage==cost.effective_coverage);
                    for(std::size_t k=0;k<4U;++k){
                        QVERIFY(expandedCost.domain_loss[k]&&cost.domain_loss[k]);
                        QVERIFY(std::abs(*expandedCost.domain_loss[k]-*cost.domain_loss[k])<=1e-10*(std::max)(1.0,*cost.domain_loss[k]));
                    }
                    qInfo("V3_TERMINAL_HOST_FIXED case=%d equivalent=1 T=%.17g D=%.17g S=%.17g L=%.17g",
                        nonlinear,*expandedCost.domain_loss[0],*expandedCost.domain_loss[1],*expandedCost.domain_loss[2],*expandedCost.domain_loss[3]);
                    for(const bool useTerminal:{false,true}){
                        const auto placement=useTerminal?"terminal":"upstream";
                        const auto requests=v3::iso_terminal_gain_requests(*expanded,stereoReqs,terminal,useTerminal);
                        QVERIFY(requests&&requests->size()==stereoReqs.size());
                        QVERIFY((*requests)[0].instance==(useTerminal?terminal:base->bindings[0].instance_id));
                        QVERIFY(!canonical::search_coordinates(*expanded,*expandedCenter,*requests,48000,allow));
                        const auto expandedInv=canonical::search_coordinates(*expanded,*expandedCenter,*requests,48000,expandedAllow);
                        QVERIFY(expandedInv);
                        const auto expandedStarted=std::chrono::steady_clock::now();
                        const auto expandedRun=v3::run_multi_secant_round(*expanded,*expandedCenter,*expandedInv,radii,expandedAllow,
                            expandedOwners,*pair.value(),*expandedFixed,spec,expandedGeneration,amount,requested,0.0,
                            nullptr,{},false,true,false,false,{}, {},false,false,false,probeAxes,initialSigns,
                            nullptr,true,false,true);
                        const auto expandedElapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-expandedStarted).count();
                        QVERIFY(expandedRun&&!expandedRun->authorizes_apply()&&expandedRun->anchor_index&&expandedRun->iso_anchor_lufs&&expandedRun->iso_anchor_tds);
                        QVERIFY(std::abs(*expandedRun->iso_anchor_lufs-*result->iso_anchor_lufs)<=1e-10);
                        QVERIFY(std::abs(*expandedRun->iso_anchor_tds-*result->iso_anchor_tds)<=1e-10);
                        const auto& er=expandedRun->result;
                        QVERIFY(er.claims<=8U&&er.claims==er.trials.size()&&er.receipts<=er.claims&&er.fresh_attempts<=1U&&!er.cancelled);
                        if(er.verified()){
                            QVERIFY(expandedRun->iso_fresh_lufs&&expandedRun->iso_fresh_tds&&
                                v3::iso_level_within(expandedRun->iso_fresh_lufs,*result->iso_anchor_lufs)&&
                                *expandedRun->iso_fresh_tds+1e-12<*result->iso_anchor_tds);
                        }
                        qInfo("V3_TERMINAL_HOST_END case=%d placement=%s engine=predictive cap=8 claims=%zu receipts=%zu fresh=%zu verified=%d anchor_tds=%.17g target_lufs=%.17g final_tds=%.17g final_lufs=%.17g elapsed_us=%lld",
                            nonlinear,placement,er.claims,er.receipts,er.fresh_attempts,er.verified()?1:0,
                            *expandedRun->iso_anchor_tds,*expandedRun->iso_anchor_lufs,
                            er.verified()?expandedRun->iso_fresh_tds.value_or(-1.0):-1.0,er.verified()?expandedRun->iso_fresh_lufs.value_or(0.0):0.0,static_cast<long long>(expandedElapsed));
                        const auto iterativeStarted=std::chrono::steady_clock::now();
                        const auto iterative=v3::run_iso_iterative_round(*expanded,*expandedCenter,*expandedInv,radii,
                            probeAxes,initialSigns,expandedAllow,expandedOwners,*pair.value(),*expandedFixed,spec,expandedGeneration,
                            amount,requested,0.0,8U,nullptr,false,true);
                        const auto iterativeElapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-iterativeStarted).count();
                        QVERIFY(iterative&&!iterative->authorizes_apply()&&iterative->anchor_tds&&iterative->target_lufs);
                        QVERIFY(std::abs(*iterative->anchor_tds-*result->iso_anchor_tds)<=1e-10&&
                            std::abs(*iterative->target_lufs-*result->iso_anchor_lufs)<=1e-10);
                        QVERIFY(iterative->claims<=8U&&iterative->claims==iterative->trials.size()&&
                            iterative->receipts<=iterative->claims&&iterative->fresh_attempts<=1U&&!iterative->cancelled);
                        if(iterative->verified()){
                            QVERIFY(iterative->fresh_tds&&iterative->fresh_lufs&&
                                v3::iso_level_within(iterative->fresh_lufs,*result->iso_anchor_lufs)&&
                                *iterative->fresh_tds+1e-12<*result->iso_anchor_tds);
                        }
                        qInfo("V3_TERMINAL_HOST_END case=%d placement=%s engine=iterative cap=8 claims=%zu receipts=%zu fresh=%zu verified=%d anchor_tds=%.17g target_lufs=%.17g final_tds=%.17g final_lufs=%.17g elapsed_us=%lld",
                            nonlinear,placement,iterative->claims,iterative->receipts,iterative->fresh_attempts,iterative->verified()?1:0,
                            *iterative->anchor_tds,*iterative->target_lufs,
                            iterative->fresh_tds.value_or(-1.0),iterative->fresh_lufs.value_or(0.0),static_cast<long long>(iterativeElapsed));
                    }
                }
                QVERIFY(result->iso_gain_radius&&result->trial_safety[0].full_peak);
                QCOMPARE(*result->iso_gain_radius,v3::iso_headroom_gain_radius(
                    radii[0],result->trial_safety[0].full_peak,0.0).value_or(-1));
                const auto p=v3::iso_project_gain({0.0,0.5},{1.5,-0.6},{1,1},0U,-20.0,-20.0);
                QVERIFY(p&&std::abs((*p)[0]-0.2)<1e-12);
                QVERIFY(!v3::iso_project_gain({0.0,1.0},{0.1,2.0},{1,1},0U,-20.0,-20.0));
                QVERIFY(!v3::iso_project_gain({0.0,0.5},{0.0,-0.6},{1,1},0U,-20.0,-20.0));
                QVERIFY(!v3::iso_project_gain({0.0,0.5},{1.5,-0.6},{1,-1},0U,-20.0,-20.0));
                QVERIFY(!v3::iso_level_within(-19.94,-20.0));
                QVERIFY(v3::iso_level_within(-19.96,-20.0));
                const auto measured=v3::iso_measured_prefix(3.0,-20.0,{3.0,2.0,2.5},{-18.5,-20.6,-20.3},{1,1,-1},0U);
                QVERIFY(measured&&std::abs((*measured)[0]-0.6)<1e-12&&(*measured)[1]==1.0&&(*measured)[2]==-1.0);
                const auto reduced=v3::iso_measured_prefix(3.0,-20.0,{3.0,2.0,2.5},{-19.0,-20.6,-20.6},{1,1,-1},0U);
                QVERIFY(reduced&&std::abs((*reduced)[0]-0.6)<1e-12&&(*reduced)[1]==1.0&&(*reduced)[2]==0.0);
                QVERIFY(!v3::iso_measured_prefix(3.0,-20.0,{3.0,3.0},{-18.5,-20.6},{1,1},0U));
                const std::array<std::optional<double>,4> scales{1.,2.,3.,4.},loss{1.,2.,3.,100.};
                const auto tds=v3::iso_tds_cost(scales,loss);
                QVERIFY(tds&&std::abs(*tds-1.875)<1e-12);
                const auto absent=std::numeric_limits<double>::quiet_NaN();
                qInfo("V3_ISO_POLICY case=%d target_lufs=%.17g anchor_tds=%.17g tolerance_lu=%.17g",
                    nonlinear,*result->iso_anchor_lufs,*result->iso_anchor_tds,v3::iso_loudness_tolerance_lu);
                for(std::size_t k=0;k<rr.trials.size();++k){
                    const auto& t=result->trial_safety[k];
                    const auto costTds=v3::iso_tds_cost(cost.domain_loss,t.domain_loss);
                    if(rr.trials[k].admitted)QVERIFY(rr.trials[k].measured&&t.peak_pass&&t.protected_pass&&t.stereo_pass);
                    qInfo("V3_ISO_TRIAL case=%d trial=%zu native_admitted=%d actual_lufs=%.17g tds=%.17g in_level=%d peak=%d protected=%d stereo=%d T=%.17g D=%.17g S=%.17g L=%.17g",
                        nonlinear,k,rr.trials[k].admitted?1:0,t.integrated_lufs.value_or(absent),costTds.value_or(absent),
                        v3::iso_level_within(t.integrated_lufs,*result->iso_anchor_lufs)?1:0,
                        t.peak_pass?1:0,t.protected_pass?1:0,t.stereo_pass?1:0,
                        t.domain_loss[0].value_or(absent),t.domain_loss[1].value_or(absent),
                        t.domain_loss[2].value_or(absent),t.domain_loss[3].value_or(absent));
                }
                if(result->nomination){
                    const auto& m=*result->nomination;
                    QVERIFY(m.iso_target_lufs&&m.iso_predicted_lufs&&m.iso_best_tds&&m.iso_predicted_tds);
                    QCOMPARE(*m.iso_target_lufs,*result->iso_anchor_lufs);
                    QVERIFY(v3::iso_level_within(m.iso_predicted_lufs,*m.iso_target_lufs));
                    QVERIFY(*m.iso_predicted_tds<*m.iso_best_tds);
                    qInfo("V3_ISO_NOMINATION case=%d predicted_lufs=%.17g predicted_tds=%.17g best_tds=%.17g",
                        nonlinear,*m.iso_predicted_lufs,*m.iso_predicted_tds,*m.iso_best_tds);
                }
                if(rr.selected){
                    QVERIFY(result->iso_selected_tds&&*result->iso_selected_tds<*result->iso_anchor_tds);
                    QVERIFY(v3::iso_level_within(result->trial_safety[*rr.selected].integrated_lufs,*result->iso_anchor_lufs));
                }
                if(rr.verified()){
                    QVERIFY(result->iso_fresh_tds&&*result->iso_fresh_tds<*result->iso_anchor_tds);
                    QVERIFY(v3::iso_level_within(result->iso_fresh_lufs,*result->iso_anchor_lufs));
                }
                qInfo("V3_ISO_END case=%d selected=%d verified=%d selected_tds=%.17g fresh_lufs=%.17g fresh_tds=%.17g",
                    nonlinear,rr.selected?static_cast<int>(*rr.selected):-1,rr.verified()?1:0,
                    result->iso_selected_tds.value_or(absent),result->iso_fresh_lufs.value_or(absent),
                    result->iso_fresh_tds.value_or(absent));
                const auto controlStart=std::chrono::steady_clock::now();
                const auto control=v3::run_multi_secant_round(*base,*stereoCenter,*stereoInv,radii,allow,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0,nullptr,{},false,true,false,false,{}, {},false,false,false,probeAxes,initialSigns,
                    nullptr,true,true,true);
                QVERIFY(control&&!control->authorizes_apply()&&!control->nomination&&control->iso_anchor_lufs&&control->iso_anchor_tds);
                const auto controlElapsed=std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now()-controlStart).count();
                const auto& cr=control->result;
                QCOMPARE(*control->iso_anchor_lufs,*result->iso_anchor_lufs);
                QCOMPARE(*control->iso_anchor_tds,*result->iso_anchor_tds);
                QVERIFY(control->iso_gain_radius==result->iso_gain_radius);
                QVERIFY(control->modeled_axes==result->modeled_axes);
                const auto prefix=probeCount+1U;
                QVERIFY(rr.claims>=prefix&&cr.claims>=prefix&&cr.claims<=prefix+1U&&cr.fresh_attempts<=1U&&!cr.cancelled);
                QCOMPARE(cr.claims,prefix+(control->iso_control_attempted?1U:0U));
                for(std::size_t k=0;k<prefix;++k){
                    QCOMPARE(cr.trials[k].measured,rr.trials[k].measured);
                    QCOMPARE(cr.trials[k].admitted,rr.trials[k].admitted);
                    QVERIFY(cr.trials[k].balanced_target==rr.trials[k].balanced_target);
                    QVERIFY(control->trial_safety[k].domain_loss==result->trial_safety[k].domain_loss);
                    QVERIFY(control->trial_safety[k].integrated_lufs==result->trial_safety[k].integrated_lufs);
                }
                std::optional<double> minTds=control->iso_anchor_tds;
                for(std::size_t k=0;k<cr.trials.size();++k){
                    const auto& t=control->trial_safety[k];
                    const auto costTds=v3::iso_tds_cost(cost.domain_loss,t.domain_loss);
                    const bool eligible=cr.trials[k].admitted&&v3::iso_level_within(t.integrated_lufs,*control->iso_anchor_lufs);
                    if(eligible){
                        QVERIFY(costTds);
                        minTds=(std::min)(*minTds,*costTds);
                    }
                    if(cr.trials[k].admitted)QVERIFY(cr.trials[k].measured&&t.peak_pass&&t.protected_pass&&t.stereo_pass);
                    qInfo("V3_ISO_CONTROL_TRIAL case=%d trial=%zu native_admitted=%d actual_lufs=%.17g tds=%.17g eligible=%d peak=%d protected=%d stereo=%d T=%.17g D=%.17g S=%.17g L=%.17g",
                        nonlinear,k,cr.trials[k].admitted?1:0,t.integrated_lufs.value_or(absent),costTds.value_or(absent),eligible?1:0,
                        t.peak_pass?1:0,t.protected_pass?1:0,t.stereo_pass?1:0,
                        t.domain_loss[0].value_or(absent),t.domain_loss[1].value_or(absent),
                        t.domain_loss[2].value_or(absent),t.domain_loss[3].value_or(absent));
                }
                if(cr.selected){
                    QVERIFY(control->iso_selected_tds&&std::abs(*control->iso_selected_tds-*minTds)<=1e-12);
                    QVERIFY(*control->iso_selected_tds<*control->iso_anchor_tds);
                    QVERIFY(cr.trials[*cr.selected].admitted&&v3::iso_level_within(control->trial_safety[*cr.selected].integrated_lufs,*control->iso_anchor_lufs));
                }else QVERIFY(!(*minTds+1e-12<*control->iso_anchor_tds));
                if(cr.verified()){
                    QVERIFY(control->iso_fresh_tds&&*control->iso_fresh_tds<*control->iso_anchor_tds);
                    QVERIFY(v3::iso_level_within(control->iso_fresh_lufs,*control->iso_anchor_lufs));
                }
                qInfo("V3_ISO_CONTROL_END case=%d prefix=%zu claims=%zu attempted=%d selected=%d verified=%d selected_tds=%.17g fresh_lufs=%.17g fresh_tds=%.17g v3_elapsed_us=%lld control_elapsed_us=%lld",
                    nonlinear,prefix,cr.claims,control->iso_control_attempted?1:0,cr.selected?static_cast<int>(*cr.selected):-1,cr.verified()?1:0,
                    control->iso_selected_tds.value_or(absent),control->iso_fresh_lufs.value_or(absent),control->iso_fresh_tds.value_or(absent),
                    static_cast<long long>(v3Elapsed),static_cast<long long>(controlElapsed));
                const auto reportIsoFresh=[&](const char* arm,const v3::MultiSecantRound& run){
                    if(!run.result.verified())return;
                    const auto& d=run.result.fresh->evidence().target.domain_loss;
                    for(const auto& item:d)QVERIFY(item&&std::isfinite(*item));
                    qInfo("V3_ISO_FRESH_DOMAINS case=%d arm=%s T=%.17g D=%.17g S=%.17g L=%.17g",
                        nonlinear,arm,*d[0],*d[1],*d[2],*d[3]);
                };
                qInfo("V3_ISO_GAIN_RADIUS case=%d arm=predictive original_db=%.17g anchor_peak=%.17g ceiling_db=0 radius_db=%.17g",
                    nonlinear,radii[0],*result->trial_safety[0].full_peak,*result->iso_gain_radius);
                qInfo("V3_ISO_GAIN_RADIUS case=%d arm=control original_db=%.17g anchor_peak=%.17g ceiling_db=0 radius_db=%.17g",
                    nonlinear,radii[0],*control->trial_safety[0].full_peak,*control->iso_gain_radius);
                reportIsoFresh("predictive",*result);
                reportIsoFresh("control",*control);
                const auto corrected=v3::iso_iterative_gain_fraction(0.0,-20.4,-20.0,2.0);
                QVERIFY(corrected&&std::abs(*corrected-0.2)<1e-12);
                QVERIFY(!v3::iso_iterative_gain_fraction(0.9,-20.4,-20.0,2.0));
                QVERIFY(!v3::iso_iterative_gain_fraction(0.0,-20.4,-20.0,0.0));
                QVERIFY(!v3::iso_iterative_gain_fraction(0.0,absent,-20.0,2.0));
                auto iterativeAxes=probeAxes;
                if(iterativeAxes.empty())for(std::size_t j=0;j<axes;++j)iterativeAxes.push_back(j);
                for(const bool residualPriority:{false,true}){
                const auto iterativeStart=std::chrono::steady_clock::now();
                const auto iterative=v3::run_iso_iterative_round(*base,*stereoCenter,*stereoInv,radii,
                    iterativeAxes,initialSigns,allow,owners,*pair.value(),*fixed,spec,generation,amount,
                    requested,0.0,probeCount+2U,nullptr,residualPriority,true);
                QVERIFY(iterative&&!iterative->authorizes_apply()&&!iterative->cancelled);
                const auto iterativeElapsed=std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now()-iterativeStart).count();
                QVERIFY(iterative->target_lufs&&iterative->anchor_tds&&iterative->best_tds);
                QCOMPARE(*iterative->target_lufs,*result->iso_anchor_lufs);
                QCOMPARE(*iterative->anchor_tds,*result->iso_anchor_tds);
                QVERIFY(iterative->iso_gain_radius==result->iso_gain_radius);
                qInfo("V3_ISO_GAIN_RADIUS case=%d arm=%s original_db=%.17g anchor_peak=%.17g ceiling_db=0 radius_db=%.17g",
                    nonlinear,residualPriority?"guided":"iterative",radii[0],*result->trial_safety[0].full_peak,*iterative->iso_gain_radius);
                QVERIFY(iterative->claims>=1U&&iterative->claims<=probeCount+2U&&
                    iterative->claims==iterative->trials.size()&&iterative->fresh_attempts<=1U);
                std::size_t admitted=0U;double bestTds=*iterative->anchor_tds;std::size_t bestIndex=0U;
                for(std::size_t k=0;k<iterative->trials.size();++k){
                    const auto& t=iterative->trials[k];
                    if(t.admitted){++admitted;QVERIFY(t.measured&&t.peak_pass&&t.protected_pass&&t.stereo_pass);}
                    const bool eligible=t.admitted&&t.tds&&v3::iso_level_within(t.lufs,*iterative->target_lufs);
                    QCOMPARE(t.eligible,eligible);
                    const bool accepted=k>0&&eligible&&*t.tds+1e-12<bestTds;
                    QCOMPARE(t.accepted,accepted);
                    if(accepted){bestTds=*t.tds;bestIndex=k;}
                    if(t.correction){
                        QVERIFY(k>1U&&!iterative->trials[k-1U].correction&&iterative->trials[k-1U].admitted);
                        QCOMPARE(t.axis,iterative->trials[k-1U].axis);
                        QVERIFY(!v3::iso_level_within(iterative->trials[k-1U].lufs,*iterative->target_lufs));
                    }
                    qInfo("%s case=%d trial=%zu axis=%zu correction=%d measured=%d admitted=%d eligible=%d accepted=%d peak=%d protected=%d stereo=%d actual_lufs=%.17g tds=%.17g T=%.17g D=%.17g S=%.17g L=%.17g",
                        residualPriority?"V3_ISO_ITER_PRIORITY_TRIAL":"V3_ISO_ITER_TRIAL",nonlinear,k,t.axis,t.correction?1:0,t.measured?1:0,t.admitted?1:0,t.eligible?1:0,t.accepted?1:0,
                        t.peak_pass?1:0,t.protected_pass?1:0,t.stereo_pass?1:0,t.lufs.value_or(absent),t.tds.value_or(absent),
                        t.domains[0].value_or(absent),t.domains[1].value_or(absent),t.domains[2].value_or(absent),t.domains[3].value_or(absent));
                }
                QCOMPARE(admitted,iterative->receipts);
                QCOMPARE(bestTds,*iterative->best_tds);
                QCOMPARE(iterative->selected.has_value(),bestIndex!=0U);
                if(iterative->selected){QCOMPARE(*iterative->selected,bestIndex);QCOMPARE(iterative->fresh_attempts,std::size_t{1});}
                else QCOMPARE(iterative->fresh_attempts,std::size_t{0});
                if(iterative->verified()){
                    QVERIFY(iterative->fresh_tds&&*iterative->fresh_tds<*iterative->anchor_tds);
                    QVERIFY(v3::iso_level_within(iterative->fresh_lufs,*iterative->target_lufs));
                    for(const auto& d:iterative->fresh_domains)QVERIFY(d&&std::isfinite(*d));
                }
                qInfo("%s case=%d cap=%zu claims=%zu receipts=%zu selected=%d fresh=%zu verified=%d selected_tds=%.17g fresh_lufs=%.17g fresh_tds=%.17g elapsed_us=%lld T=%.17g D=%.17g S=%.17g L=%.17g",
                    residualPriority?"V3_ISO_ITER_PRIORITY_END":"V3_ISO_ITER_END",nonlinear,probeCount+2U,iterative->claims,iterative->receipts,iterative->selected?static_cast<int>(*iterative->selected):-1,
                    iterative->fresh_attempts,iterative->verified()?1:0,*iterative->best_tds,
                    iterative->fresh_lufs.value_or(absent),iterative->fresh_tds.value_or(absent),static_cast<long long>(iterativeElapsed),
                    iterative->fresh_domains[0].value_or(absent),iterative->fresh_domains[1].value_or(absent),
                    iterative->fresh_domains[2].value_or(absent),iterative->fresh_domains[3].value_or(absent));
                }
                }
            }
            QVERIFY(rr.claims>=1U&&rr.claims<=probeCount+2U+alternatives.size()+pairReserve&&rr.trials.size()==rr.claims);
            if(compareV2){
                QVERIFY(!reflectProbe&&!recalibrate&&alternatives.empty()&&diagnosticPairs.empty()&&axes==8U);
                const auto endpointPermissions=canonical::direct_endpoint_permissions(allow,assessment.corrective);
                const std::vector<canonical::SeedStreamEntry> stream{{{},canonical::SeedDisposition::ready,*stereoCenter}};
                const auto matchedCap=static_cast<std::uint32_t>(probeCount+2U);
                canonical::SearchBudget budget;budget.total_attempts=matchedCap+1U;budget.seed_attempts=1U;
                budget.refinement.max_attempts=matchedCap-1U;budget.refinement.balanced_residual_priority=true;
                budget.refinement.coordinate_pair_blocks=true;budget.refinement.finer_second_pass=true;
                QVERIFY(canonical::valid_search_budget(budget));
                const auto coordinates=[&](const canonical::CandidateDraft& d){
                    return canonical::search_coordinates(*base,d,stereoReqs,48000,endpointPermissions);
                };
                std::string v2Failure;
                const auto start=std::chrono::steady_clock::now();
                const auto v2=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0,true,budget,endpointPermissions,coordinates,
                    nullptr,nullptr,nullptr,canonical::engine_v2.selection,&v2Failure,controlledLevel?&controlledV2:nullptr);
                const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now()-start).count();
                QVERIFY2(v2,v2Failure.c_str());
                QVERIFY(v2->engine.id==canonical::EngineId::v2&&!v2->authorizes_apply()&&!v2->search.cancelled);
                QVERIFY(v2->host_trial_calls<=matchedCap&&v2->fresh_attempts<=1U&&rr.claims<=matchedCap&&rr.fresh_attempts<=1U);
                QCOMPARE(v2->host_trial_calls,v2->search.qualification_attempts);
                QVERIFY(!v2->search.parallel_seeds_requested&&v2->search.screen.trials.size()==1U);
                const auto& anchor=v2->search.screen.trials.front();
                QVERIFY(!rr.trials.empty());
                QCOMPARE(anchor.measured,rr.trials[0].measured);QCOMPARE(anchor.admissible,rr.trials[0].admitted);
                // V2 seed selection exposes balanced_target only for an
                // admitted seed. V3 retains the diagnostic cost even for
                // a measured veto. Compare like semantics, not presence
                // of a selection-only field against a diagnostic field.
                QCOMPARE(anchor.balanced_target.has_value(),anchor.admissible);
                if(anchor.admissible){
                    QVERIFY(rr.trials[0].balanced_target);
                    QVERIFY(std::abs(*anchor.balanced_target-*rr.trials[0].balanced_target)<1e-8*(1.0+std::abs(*anchor.balanced_target)));
                }else{
                    QCOMPARE(v2->host_trial_calls,std::size_t{1});
                    QCOMPARE(rr.claims,std::size_t{1});
                    QVERIFY(v2->host_receipts_retained==0U&&rr.receipts==0U&&
                        v2->fresh_attempts==0U&&rr.fresh_attempts==0U&&
                        !v2->host_verified_proposal_ready()&&!rr.verified()&&!rr.selected);
                }
                QVERIFY(!result->trial_safety.empty());
                const auto& anchorSafety=result->trial_safety.front();
                QCOMPARE(anchor.observation.has_value(),anchorSafety.available);
                if(anchor.observation){
                    QCOMPARE(anchor.observation->peak_pass,anchorSafety.peak_pass);
                    QCOMPARE(anchor.observation->protected_pass,anchorSafety.protected_pass);
                    QCOMPARE(anchor.observation->stereo_pass,anchorSafety.stereo_pass);
                }
                const double nan=std::numeric_limits<double>::quiet_NaN();
                // Report existing serial seed/IDIR observations, never render
                // again or alter host selection. Balanced diagnostic is derived
                // from the native Fixed scale and measured ledger losses,
                // including a refused observation; it is not a rank key.
                QVERIFY(!v2->search.discarded_refinement&&!v2->search.complements&&
                    !v2->search.peak_repairs&&!v2->search.tonal_gain&&!v2->search.mbeq_repairs);
                const auto reportV2Trial=[&](std::size_t trial,int phase,int slot,int pass,
                    bool measured,bool admitted,bool accepted,std::int64_t us,
                    const std::optional<canonical::AttemptObservation>& observation){
                    double balanced=nan;
                    if(measured&&observation){
                        auto target=cost;
                        target.j_target=observation->raw_target;
                        target.domain_loss=observation->domain_target;
                        balanced=m10::balanced_native_target_loss(cost,target).value_or(nan);
                    }
                    const auto domain=[&](std::size_t k){return observation?observation->domain_target[k].value_or(nan):nan;};
                    qInfo("V3_V2_NATIVE_TRIAL case=%d trial=%zu phase=%d slot=%d pass=%d measured=%d admitted=%d accepted=%d elapsed_us=%lld observed=%d peak=%d protected=%d stereo=%d Jbalanced=%.17g raw=%.17g T=%.17g D=%.17g S=%.17g L=%.17g",
                        nonlinear,trial,phase,slot,pass,measured?1:0,admitted?1:0,accepted?1:0,
                        static_cast<long long>(us),observation?1:0,
                        observation&&observation->peak_pass?1:0,observation&&observation->protected_pass?1:0,
                        observation&&observation->stereo_pass?1:0,balanced,
                        observation?observation->raw_target.value_or(nan):nan,domain(0),domain(1),domain(2),domain(3));
                    return balanced;
                };
                std::size_t traceIndex=0;
                const auto seedBalanced=reportV2Trial(traceIndex++,0,-1,-1,anchor.measured,anchor.admissible,
                    v2->search.screen.winner.has_value(),anchor.elapsed_us,anchor.observation);
                if(anchor.balanced_target)QVERIFY(std::isfinite(seedBalanced)&&
                    std::abs(seedBalanced-*anchor.balanced_target)<=1e-10*(1.0+std::abs(seedBalanced)));
                QCOMPARE(std::isfinite(seedBalanced),rr.trials[0].balanced_target.has_value());
                if(rr.trials[0].balanced_target)
                    QVERIFY(std::abs(seedBalanced-*rr.trials[0].balanced_target)<=1e-8*(1.0+std::abs(seedBalanced)));
                qInfo("V3_MATCHED_COMMON_ANCHOR case=%d measured=%d admitted=%d observed=%d peak=%d protected=%d stereo=%d peak_reason=%d protected_reason=%d stereo_reason=%d Jbalanced=%.17g",
                    nonlinear,anchor.measured?1:0,anchor.admissible?1:0,anchorSafety.available?1:0,
                    anchorSafety.peak_pass?1:0,anchorSafety.protected_pass?1:0,anchorSafety.stereo_pass?1:0,
                    anchorSafety.peak_reason,anchorSafety.protected_reason,anchorSafety.stereo_reason,seedBalanced);
                if(v2->search.refinement){
                    QVERIFY(v2->search.refinement->ledger.reconciled());
                    for(const auto& item:v2->search.refinement->ledger.attempts){
                        const auto score=reportV2Trial(traceIndex++,1,static_cast<int>(item.block),
                            static_cast<int>(item.pass_index),item.measured,item.admissible,item.accepted,
                            item.elapsed_us,item.observation);
                        if(item.admissible)QVERIFY(std::isfinite(score));
                    }
                }
                QCOMPARE(traceIndex,v2->host_trial_calls);
                qInfo("V3_V2_NATIVE_TRACE_END case=%d claims=%zu choice=%d fresh=%zu verified=%d",
                    nonlinear,traceIndex,v2->choice?(*v2->choice==canonical::SearchFinalChoice::refined?1:0):-1,
                    v2->fresh_attempts,v2->host_verified_proposal_ready()?1:0);
                qInfo("V3_V2_MATCHED_REFINEMENT case=%d engine=V2 cap=%u claims=%zu receipts=%zu fresh=%zu verified=%d Jbalanced=%.12g Jdiagnostic=%.12g elapsed_us=%lld",
                    nonlinear,matchedCap,v2->host_trial_calls,v2->host_receipts_retained,v2->fresh_attempts,
                    v2->host_verified_proposal_ready()?1:0,v2->total?v2->total->balanced_target:nan,v2->total?v2->total->total:nan,
                    static_cast<long long>(elapsed));
                qInfo("V3_V2_MATCHED_REFINEMENT case=%d engine=V3 cap=%u claims=%zu receipts=%zu fresh=%zu verified=%d Jbalanced=%.12g Jdiagnostic=%.12g elapsed_us=%lld",
                    nonlinear,matchedCap,rr.claims,rr.receipts,rr.fresh_attempts,rr.verified()?1:0,
                    rr.selected?rr.trials[*rr.selected].balanced_target.value_or(nan):nan,
                    rr.selected?rr.trials[*rr.selected].diagnostic_total.value_or(nan):nan,static_cast<long long>(v3Elapsed));
                const auto reportDomains=[&](const char* engine,const std::array<std::optional<double>,4>& d){
                    qInfo("V3_V2_MATCHED_DOMAINS case=%d engine=%s T=%.12g D=%.12g S=%.12g L=%.12g",
                        nonlinear,engine,d[0].value_or(nan),d[1].value_or(nan),d[2].value_or(nan),d[3].value_or(nan));
                };
                if(v2->host_verified_proposal_ready()){
                    QVERIFY(v2->selected_evidence);
                    for(const auto& d:v2->selected_evidence->target.domain_loss)QVERIFY(d&&std::isfinite(*d));
                    reportDomains("V2",v2->selected_evidence->target.domain_loss);
                }
                if(rr.verified()){
                    for(const auto& d:result->measured_domain_loss)QVERIFY(d&&std::isfinite(*d));
                    reportDomains("V3",result->measured_domain_loss);
                }
                // Controlled-level replay is a separate observational arm:
                // every admitted raw draft, including repeated identities,
                // same pre-search target, no feedback into either search.
                if(controlledLevel){
                    QCOMPARE(controlledV2.size(),v2->host_receipts_retained);
                    QCOMPARE(controlledV3.size(),rr.receipts);
                    const auto replayBank=[&](const std::vector<canonical::CandidateDraft>& bank,const char* engine){
                        qInfo("V3_CONTROLLED_BANK case=%d engine=%s count=%zu",nonlinear,engine,bank.size());
                        for(std::size_t i=0;i<bank.size();++i){
                            const auto refuse=[&](const char* reason){
                                qInfo("V3_CONTROLLED_TRIAL case=%d engine=%s index=%zu unavailable=%s",nonlinear,engine,i,reason);
                            };
                            const auto job=canonical::NativeDraftJob::recreate(*base,bank[i],owners);
                            if(!job){refuse("identity");continue;}
                            const auto rendered=job->execute();
                            if(!rendered||!job->result_has_expected_scope(*rendered.value())){refuse("render");continue;}
                            const auto& pcm=rendered.value()->buffer();
                            const auto level=analysis::measure_basic_level_scope(pcm.view(),core::FrameIndex{0},
                                pcm.view().frame_count(),audio::FrameDomainId::SOURCE_PROCESSING_RATE);
                            if(!level||!level.value()->integrated_lufs.db){refuse("loudness");continue;}
                            const auto gainDb=*controlledLevel-*level.value()->integrated_lufs.db;
                            const auto scaled=scaledCopy(pcm,gainDb);
                            if(!scaled){refuse("gain");continue;}
                            reportDiagnostic(*scaled,engine,true,gainDb,controlledLevel,i);
                        }
                    };
                    const auto replayStart=std::chrono::steady_clock::now();
                    replayBank(controlledV2,"V2");replayBank(controlledV3,"V3");
                    qInfo("V3_CONTROLLED_END case=%d elapsed_us=%lld",nonlinear,
                        static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(
                            std::chrono::steady_clock::now()-replayStart).count()));
                }
                // Outside both timed searches and their evaluation budgets:
                // rebuild only the final verified draft, check its PCM
                // digest against the independent fresh replay, then apply
                // a diagnostic scalar gain to a separate buffer.
                if(privateMusic||diagnosticControl){
                    const auto reportVerified=[&](const char* engine,
                        const canonical::CandidateDraft* draft,const canonical::FreshNativeReplay* fresh){
                        if(!draft||!fresh||!fresh->conformance().native_numerical_evidence_passed()){
                            qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=not_verified",nonlinear,engine);return;
                        }
                        const auto job=canonical::NativeDraftJob::recreate(*base,*draft,owners);
                        if(!job||draft->candidate_identity!=fresh->evidence().candidate_identity){
                            qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=identity",nonlinear,engine);return;
                        }
                        const auto rendered=job->execute();
                        if(!rendered||!job->result_has_expected_scope(*rendered.value())||
                           rgsml::app::internal::native_pcm_sha256(rendered.value()->view()).toStdString()!=fresh->evidence().fresh_pcm_sha256){
                            qInfo("V3_LEVEL_MATCHED case=%d engine=%s unavailable=pcm_digest",nonlinear,engine);return;
                        }
                        reportLevelMatched(rendered.value()->buffer(),engine);
                    };
                    reportVerified("V2",v2->host_verified_proposal_ready()?&*v2->selected_candidate:nullptr,
                        v2->fresh?&*v2->fresh:nullptr);
                    // Matched arm has no fallback, reflection, recalibration,
                    // or diagnostic probes. Resolve by fresh identity, never
                    // assume the nomination was selected.
                    const auto witnessGraphs=v3::multi_secant_probes(*base,*stereoCenter,*stereoInv,radii,initialSigns);
                    const canonical::CandidateDraft* selected=nullptr;
                    if(rr.verified()&&rr.fresh&&witnessGraphs){
                        const auto& identity=rr.fresh->evidence().candidate_identity;
                        for(const auto& graph:*witnessGraphs)
                            if(graph.candidate_identity==identity)selected=&graph;
                        if(result->nomination&&result->nomination->draft.candidate_identity==identity)
                            selected=&result->nomination->draft;
                    }
                    reportVerified("V3",selected,rr.fresh?&*rr.fresh:nullptr);
                }
            }
            QVERIFY(rr.receipts<=rr.claims&&rr.fresh_attempts<=1U&&!rr.cancelled);
            QCOMPARE(result->trial_safety.size(),rr.trials.size());
            if(!measuredControl&&rr.receipts>=probeCount+1U)QVERIFY(result->swapped_ticket_refused);
            if(selectiveProbes){
                for(const auto axis:result->modeled_axes)
                    QVERIFY(std::binary_search(probeAxes.begin(),probeAxes.end(),axis));
                qInfo("V3_SELECTIVE_PROBES case=%d planned=%zu modeled=%zu claims=%zu",nonlinear,probeCount,result->modeled_axes.size(),rr.claims);
            }
            if(measuredControl){
                QVERIFY(!result->nomination&&!result->swapped_ticket_refused);
                QVERIFY(result->control_axes.empty()||(result->control_axes.size()>=2U&&result->control_axes.size()<=(allImproving?axes:2U)));
                if(allImproving){
                    for(const auto axis:result->control_axes)QVERIFY(std::find(result->modeled_axes.begin(),result->modeled_axes.end(),axis)!=result->modeled_axes.end());
                    qInfo("V3_ALL_IMPROVING_CONTROL case=%d chosen=%zu attempted=%d",nonlinear,result->control_axes.size(),result->measured_control_attempted?1:0);
                }
                if(result->measured_control_attempted)QCOMPARE(rr.claims,result->anchor_attempts+axes+1U+result->reflection_attempts);
            }else QVERIFY(!result->measured_control_attempted&&result->control_axes.empty());
            qInfo("V3_STEREO_MATCHED_CONTROL case=%d enabled=%d attempted=%d axes=%zu first=%d second=%d",
                nonlinear,measuredControl?1:0,result->measured_control_attempted?1:0,result->control_axes.size(),
                result->control_axes.empty()?-1:static_cast<int>(result->control_axes[0]),
                result->control_axes.size()<2U?-1:static_cast<int>(result->control_axes[1]));
            QVERIFY(result->modeled_axes.size()<=axes);
            for(std::size_t j=0;j<result->modeled_axes.size();++j){
                QVERIFY(result->modeled_axes[j]<axes);
                if(j)QVERIFY(result->modeled_axes[j]>result->modeled_axes[j-1U]);
            }
            const bool sideModeled=std::find(result->modeled_axes.begin(),result->modeled_axes.end(),3U)!=result->modeled_axes.end();
            qInfo("V3_STEREO_REDUCTION case=%d enabled=%d axes=%zu modeled=%zu side_modeled=%d",
                nonlinear,reduceModel?1:0,axes,result->modeled_axes.size(),sideModeled?1:0);
            QVERIFY(result->anchor_attempts>=1U&&result->anchor_attempts<=1U+alternatives.size());
            if(result->anchor_index){
                QVERIFY(*result->anchor_index<rr.trials.size()&&rr.trials[*result->anchor_index].admitted);
                QCOMPARE(*result->anchor_index+1U,result->anchor_attempts);
                for(std::size_t k=0;k<*result->anchor_index;++k)QVERIFY(!rr.trials[k].admitted);
            }else{
                QVERIFY(!result->nomination&&!rr.selected&&rr.receipts==0U);
            }
            qInfo("V3_STEREO_ANCHOR case=%d attempts=%zu index=%d cap=%zu",
                nonlinear,result->anchor_attempts,result->anchor_index?static_cast<int>(*result->anchor_index):-1,
                probeCount+2U+alternatives.size()+pairReserve);
            QVERIFY(result->reflection_attempts<=(reflectProbe?1U:0U));
            std::size_t reflectedAxes=0U;
            for(std::size_t j=0;j<result->probe_signs.size();++j){
                const int sign=result->probe_signs[j];QVERIFY(sign==1||sign==-1);
                const int planned=initialSigns.empty()?1:initialSigns[j];
                if(sign!=planned)++reflectedAxes;
            }
            QVERIFY(reflectedAxes<=result->reflection_attempts);
            qInfo("V3_STEREO_REFLECTION case=%d attempts=%zu admitted_axes=%zu side_sign=%d",
                nonlinear,result->reflection_attempts,reflectedAxes,result->probe_signs.size()>3U?result->probe_signs[3]:0);
            for(std::size_t k=0;k<result->trial_safety.size();++k){
                const auto& d=result->trial_safety[k];
                qInfo("V3_STEREO_ACTUATOR_SAFETY case=%d trial=%zu available=%d peak=%d protected=%d stereo=%d peak_reason=%d protected_reason=%d stereo_reason=%d low_end=%d linear_peak=%.12g",
                    nonlinear,k,d.available?1:0,d.peak_pass?1:0,d.protected_pass?1:0,d.stereo_pass?1:0,
                    d.peak_reason,d.protected_reason,d.stereo_reason,d.low_end_ordinal,
                    d.full_peak.value_or(std::numeric_limits<double>::quiet_NaN()));
                if(allDomains)qInfo("V3_ALL_DOMAIN_TONAL case=%d trial=%zu T=%.12g",nonlinear,k,d.domain_loss[0].value_or(std::numeric_limits<double>::quiet_NaN()));
                qInfo("V3_STEREO_DOMAIN_LOSS case=%d trial=%zu D=%.12g S=%.12g L=%.12g",
                    nonlinear,k,d.domain_loss[1].value_or(std::numeric_limits<double>::quiet_NaN()),
                    d.domain_loss[2].value_or(std::numeric_limits<double>::quiet_NaN()),
                    d.domain_loss[3].value_or(std::numeric_limits<double>::quiet_NaN()));
                for(std::size_t j=0;j<d.protected_vetoes.size();++j)if(d.protected_vetoes[j])
                    qInfo("V3_STEREO_ACTUATOR_PROTECTED case=%d trial=%zu binding=%zu id=%s vetoes=%zu",
                        nonlinear,k,j,std::string(a::m07_frozen::kBindings[j].binding_id).c_str(),d.protected_vetoes[j]);
            }
            QVERIFY(!result->negative_diagnostic_admitted||result->negative_diagnostic_attempted);
            if(!mixedDiagnostic)QVERIFY(!result->negative_diagnostic_attempted&&!result->negative_diagnostic_admitted);
            const std::size_t negativeAttempts=result->negative_diagnostic_attempted?1U:0U;
            if(mixedDiagnostic)qInfo("V3_NEGATIVE_DIAGNOSTIC case=%d axis=1 attempted=%d admitted=%d",nonlinear,
                result->negative_diagnostic_attempted?1:0,result->negative_diagnostic_admitted?1:0);
            if(!mixedDiagnostic)QVERIFY(!result->signed_diagnostic);
            if(mixedDiagnostic&&result->negative_diagnostic_admitted&&result->nomination&&
               result->nomination->fractions[1]<0.0&&rr.selected&&*rr.selected==8U){
                QVERIFY(result->signed_diagnostic);
                const auto& d=*result->signed_diagnostic;
                QVERIFY(rr.trials[8].balanced_target);
                QVERIFY(std::abs(d.measured_total-*rr.trials[8].balanced_target)<=1e-8*(1.0+d.measured_total));
                qInfo("V3_SIGNED_SECANT_TOTAL case=%d linear=%.17g signed=%.17g measured=%.17g",
                    nonlinear,d.linear_total,d.signed_total,d.measured_total);
                for(std::size_t z=0;z<4U;++z){
                    QVERIFY(d.negative_linear[z]&&d.negative_measured[z]&&d.curvature_rms[z]&&
                        d.nomination_linear[z]&&d.nomination_signed[z]&&d.nomination_measured[z]);
                    qInfo("V3_SIGNED_SECANT_DOMAIN case=%d domain=%zu negative_linear=%.17g negative_measured=%.17g curvature_rms=%.17g linear=%.17g signed=%.17g measured=%.17g",
                        nonlinear,z,*d.negative_linear[z],*d.negative_measured[z],*d.curvature_rms[z],
                        *d.nomination_linear[z],*d.nomination_signed[z],*d.nomination_measured[z]);
                }
            }
            if(mixedDiagnostic)qInfo("V3_SIGNED_SECANT_STATUS case=%d available=%d",nonlinear,result->signed_diagnostic?1:0);
            std::size_t pairAttempts=0U;
            if(pairDiagnostic&&result->anchor_index)QCOMPARE(result->pair_diagnostics.size(),diagnosticPairs.size());
            if(!pairDiagnostic)QVERIFY(result->pair_diagnostics.empty());
            for(std::size_t k=0;k<result->pair_diagnostics.size();++k){
                const auto& d=result->pair_diagnostics[k];
                QCOMPARE(d.first,diagnosticPairs[k].first);QCOMPARE(d.second,diagnosticPairs[k].second);
                if(d.attempted){
                    ++pairAttempts;
                    if(mixedDiagnostic)QVERIFY(result->negative_diagnostic_admitted);
                    QCOMPARE(result->reflection_attempts,std::size_t{0});
                    QCOMPARE(result->modeled_axes.size(),axes);
                    QVERIFY(std::all_of(result->probe_signs.begin(),result->probe_signs.end(),[](int sign){return sign==1;}));
                }
                QVERIFY(!d.admitted||d.attempted);QCOMPARE(d.reconciled,d.admitted);
                if(d.reconciled)for(std::size_t z=0;z<4U;++z){
                    QVERIFY(d.rms_standardized_interaction[z]&&d.cells[z]>0U);
                    QVERIFY(std::isfinite(*d.rms_standardized_interaction[z])&&*d.rms_standardized_interaction[z]>=0.0);
                }
                qInfo("V3_PAIR_INTERACTION case=%d i=%zu j=%zu attempted=%d admitted=%d reconciled=%d T=%.12g D=%.12g S=%.12g L=%.12g",
                    nonlinear,d.first,d.second,d.attempted?1:0,d.admitted?1:0,d.reconciled?1:0,
                    d.rms_standardized_interaction[0].value_or(-1.0),d.rms_standardized_interaction[1].value_or(-1.0),
                    d.rms_standardized_interaction[2].value_or(-1.0),d.rms_standardized_interaction[3].value_or(-1.0));
            }
            if(pairDiagnostic)qInfo("V3_PAIR_DIAGNOSTIC_SUMMARY case=%d pairs=%zu attempts=%zu",nonlinear,result->pair_diagnostics.size(),pairAttempts);
            if(!recalibrate)QVERIFY(!result->recalibrated_nomination&&!result->recalibration_attempted&&!result->recalibration_admitted);
            QVERIFY(!result->recalibration_admitted||result->recalibration_attempted);
            if(result->recalibration_attempted){
                QVERIFY(result->recalibrated_nomination&&result->nomination);
                QCOMPARE(result->reflection_attempts,std::size_t{0});
                QVERIFY(result->recalibrated_nomination->projections<=16U*axes);
                QVERIFY(result->recalibrated_nomination->predicted<result->recalibrated_nomination->best_observed);
            }
            if(recalibrate)qInfo("V3_RECALIBRATION case=%d nominated=%d attempted=%d admitted=%d predicted=%.17g best=%.17g",
                nonlinear,result->recalibrated_nomination?1:0,result->recalibration_attempted?1:0,result->recalibration_admitted?1:0,
                result->recalibrated_nomination?result->recalibrated_nomination->predicted:-1.0,
                result->recalibrated_nomination?result->recalibrated_nomination->best_observed:-1.0);
            if(rr.selected)QVERIFY(*rr.selected<rr.trials.size()-pairAttempts-negativeAttempts);
            if(result->nomination){
                QCOMPARE(rr.claims,result->anchor_attempts+probeCount+1U+result->reflection_attempts+pairAttempts+negativeAttempts+(result->recalibration_attempted?1U:0U));
                for(std::size_t j=0;j<result->probe_signs.size();++j)if(result->probe_signs[j]<0)
                    QVERIFY(result->nomination->fractions[j]<=0.0);
                QVERIFY(result->nomination->fractions.size()==axes&&result->nomination->projections<=16U*result->modeled_axes.size());
                QVERIFY(result->swapped_ticket_refused);
                for(std::size_t j=0;j<axes;++j)if(std::find(result->modeled_axes.begin(),result->modeled_axes.end(),j)==result->modeled_axes.end())
                    QCOMPARE(result->nomination->fractions[j],0.0);
                if(!sideModeled&&stereoBandLimited&&!holdout&&!allDomains){
                    const auto& m=std::get<dsp::StereoMsParameters>(result->nomination->draft.bindings[5].parameters);
                    QCOMPARE(m.side_gain_db(),0.5);
                }
                if(stereoBandLimited)qInfo("V3_STEREO_BANDLIMITED_LOW_WIDTH fraction=%.12g",result->nomination->fractions[4]);
                QVERIFY(result->nomination->cells[2]>0U);
                if(allDomains){
                    const auto& eq=std::get<dsp::ParametricEqParameters>(result->nomination->draft.bindings[1].parameters);
                    const auto& bell=std::get<dsp::BellPayload>(eq.bands().front().payload());
                    qInfo("V3_ALL_DOMAIN_MODEL case=%d tonal_cells=%zu peq_fraction=%.12g peq_gain=%.12g",nonlinear,result->nomination->cells[0],result->nomination->fractions[sevenAxes?4U:axes-1U],bell.gain_db);
                }
                if(sevenAxes){
                    const auto& predicted=result->nomination->projected_domain_loss;
                    const auto& fixedLoss=result->nomination->fixed_domain_loss;
                    double normalizedSum=0.0,scaleSum=0.0;
                    for(std::size_t d=0;d<4U;++d){
                        QVERIFY(predicted[d]&&fixedLoss[d]);
                        QVERIFY(std::isfinite(*predicted[d])&&std::isfinite(*fixedLoss[d]));
                        const double scale=(std::max)(1.0,*fixedLoss[d]);
                        normalizedSum+=*predicted[d]/scale;scaleSum+=scale;
                    }
                    QVERIFY(std::abs(normalizedSum*scaleSum/16.0-result->nomination->predicted)
                        <=1e-8*(1.0+std::abs(result->nomination->predicted)));
                    qInfo("V3_PROJECTED_DOMAINS case=%d T=%.17g D=%.17g S=%.17g L=%.17g fixedT=%.17g fixedD=%.17g fixedS=%.17g fixedL=%.17g",
                        nonlinear,*predicted[0],*predicted[1],*predicted[2],*predicted[3],
                        *fixedLoss[0],*fixedLoss[1],*fixedLoss[2],*fixedLoss[3]);
                    const auto& eq=std::get<dsp::DynamicEqParameters>(result->nomination->draft.bindings[2].parameters);
                    const auto& ts=std::get<dsp::TransientShaperParameters>(result->nomination->draft.bindings[3].parameters);
                    qInfo("V3_SEVEN_AXIS_MODEL case=%d deq_fraction=%.12g ts_fraction=%.12g deq_range=%.12g ts_attack=%.12g",nonlinear,
                        result->nomination->fractions[5],result->nomination->fractions[6],
                        eq.bands().front().spec().control.range_db,ts.attack_amount_db());
                }
                for(std::size_t k=sevenAxes?4U:allDomains?2U:1U;k<=3U;++k){
                    QVERIFY(result->nomination->draft.bindings[k]==base->bindings[k]);
                    QVERIFY(result->nomination->draft.chain.instances()[k]==base->chain.instances()[k]);
                }
                if(retainedP2&&!driveAxis)QVERIFY(canonical::protected_product_p2_unchanged(*base,result->nomination->draft));
                if(driveAxis){
                    const auto& p2=std::get<dsp::StreamingTruePeakLimiterParameters>(result->nomination->draft.bindings[6].parameters);
                    QVERIFY(std::abs(p2.drive_db()-(12.0+2.0*result->nomination->fractions[7]))<1e-8);
                    QCOMPARE(p2.ceiling_db_tp(),-1.0);QCOMPARE(p2.margin_percent(),2);
                    QVERIFY(result->nomination->draft.chain.instances()[6]==base->chain.instances()[6]);
                    qInfo("V3_P2_DRIVE_MODEL case=%d fraction=%.12g drive=%.12g",nonlinear,result->nomination->fractions[7],p2.drive_db());
                }
                if(eightAxes){
                    const auto& c=std::get<dsp::CompressorParameters>(result->nomination->draft.bindings[4].parameters);
                    QVERIFY(std::abs(c.attack_ms()-(10.0+radii[7]*result->nomination->fractions[7]))<1e-8);
                    qInfo("V3_EIGHT_AXIS_MODEL case=%d attack_fraction=%.12g attack_ms=%.12g",nonlinear,result->nomination->fractions[7],c.attack_ms());
                }
                qInfo("V3_STEREO_ACTUATOR_MODEL case=%d projections=%zu refused=%zu stereo_cells=%zu fractions=%.12g/%.12g/%.12g/%.12g best=%.12g predicted=%.12g",
                    nonlinear,result->nomination->projections,result->nomination->guard_refused,result->nomination->cells[2],
                    result->nomination->fractions[0],result->nomination->fractions[1],result->nomination->fractions[2],
                    result->nomination->fractions[3],result->nomination->best_observed,result->nomination->predicted);
            }
            for(std::size_t k=0;k<rr.trials.size();++k){
                const auto& row=rr.trials[k];
                qInfo("V3_STEREO_ACTUATOR_TRIAL case=%d trial=%zu measured=%d admitted=%d Jbalanced=%.12g",
                    nonlinear,k,row.measured?1:0,row.admitted?1:0,
                    row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            }
            if(rr.selected){
                QVERIFY(*rr.selected<rr.trials.size()&&rr.trials[*rr.selected].admitted);
                QCOMPARE(rr.fresh_attempts,std::size_t{1});
            }else QCOMPARE(rr.fresh_attempts,std::size_t{0});
            if(retainedP2){
                for(std::size_t k=0;k<rr.trials.size();++k)if(rr.trials[k].admitted){
                    const auto& d=result->trial_safety[k];
                    QVERIFY(d.peak_pass&&d.protected_pass&&d.stereo_pass&&d.full_peak);
                }
                qInfo("V3_RETAINED_P2 case=%d active=%d retained=%zu claims=%zu receipts=%zu fresh=%zu verified=%d",
                    nonlinear,activeP2?1:0,result->active_retained,rr.claims,rr.receipts,rr.fresh_attempts,rr.verified()?1:0);
            }
            qInfo("V3_STEREO_ACTUATOR case=%d claims=%zu receipts=%zu nominated=%d selected=%d fresh=%zu verified=%d stereo_loss=%.12g Jbalanced=%.12g",
                nonlinear,rr.claims,rr.receipts,result->nomination?1:0,rr.selected?static_cast<int>(*rr.selected):-1,
                rr.fresh_attempts,rr.verified()?1:0,
                result->measured_domain_loss[2].value_or(std::numeric_limits<double>::quiet_NaN()),
                rr.selected?rr.trials[*rr.selected].balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
            return;
        }
        const auto inv=canonical::search_coordinates(*base,*center,reqs,48000,allow);QVERIFY(inv);
        const std::array<double,2> displacements{-1.0,1.0};
        canonical::SearchBudget budget;budget.total_attempts=6U;budget.seed_attempts=4U;
        QVERIFY(canonical::valid_search_budget(budget));
        std::string fixedFailure;
        const auto cost=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,amount,assessment.corrective,&fixedFailure);
        qInfo("V3_JOINT_FIXED_COST status=%u dynamics_coverage=%.17g loudness_coverage=%.17g actual_dynamics_coverage=%.17g detail=%s",
            static_cast<unsigned>(cost.status),assessment.coverage[1].value_or(-1.0),
            assessment.coverage[3].value_or(-1.0),cost.effective_coverage[1].value_or(-1.0),fixedFailure.c_str());
        for(std::size_t k=0;k<fixed->measured_fixed.size();++k){
            const auto& binding=a::m07_frozen::kBindings[k];
            if(static_cast<std::size_t>(binding.domain)!=1U)continue;
            const auto& components=fixed->measured_fixed[k].configured;
            double supported=0.0;
            for(const auto& component:components)
                if(component.current_valid)supported+=component.paired_native_support;
            qInfo("V3_JOINT_SUPPORT binding=%s components=%zu support_sum=%.17g",
                std::string(binding.binding_id).c_str(),components.size(),supported);
        }
        if(nonlinear){
            // Preserve original placement: Gain -> PEQ -> DEQ -> TS ->
            // Compressor. Retained modules remain unchanged in every
            // candidate. No commutation assumption for the nonlinear DSP.
            const auto count=static_cast<std::size_t>((nonlinear&1?1:0)+(nonlinear&2?1:0)+(retainedPeq?1:0));
            if(!cost.valid_measured()||!assessment.corrective[1]||!assessment.corrective[3]){
                qInfo("V3_SECANT_RETAINED case=%d retained=%zu unavailable=fixed status=%u",
                    nonlinear,count,static_cast<unsigned>(cost.status));return;
            }
            const std::atomic<bool> cancelledSecant{true};
            QVERIFY(!v3::run_joint_secant_round(*base,*center,*inv,0U,1U,0.75,allow,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0,&cancelledSecant));
            QVERIFY(!v3::run_joint_secant_round(*base,*center,*inv,1U,0U,0.75,allow,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0));
            const auto tested=v3::run_joint_secant_round(*base,*center,*inv,0U,1U,0.75,allow,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0);
            QVERIFY(tested&&!tested->authorizes_apply()&&tested->active_retained==count);
            const auto& rr=tested->result;
            QVERIFY(rr.claims>=1U&&rr.claims<=4U&&rr.trials.size()==rr.claims);
            QVERIFY(rr.receipts<=rr.claims&&rr.fresh_attempts<=1U&&!rr.cancelled);
            if(tested->nomination){
                QCOMPARE(rr.claims,std::size_t{4});
                if(stereoFixture)qInfo("V3_SECANT_STEREO_SUPPORT case=%d cells=%zu",nonlinear,tested->nomination->cells[2]);
                QVERIFY(tested->nomination->predicted<tested->nomination->best_observed);
                for(std::size_t k=0;k<base->bindings.size();++k)if(k!=0U&&k!=4U){
                    QVERIFY(tested->nomination->draft.bindings[k]==base->bindings[k]);
                    QVERIFY(tested->nomination->draft.chain.instances()[k]==base->chain.instances()[k]);
                }
            }
            for(std::size_t k=0;k<rr.trials.size();++k){
                const auto& row=rr.trials[k];
                qInfo("V3_SECANT_RETAINED_TRIAL case=%d trial=%zu measured=%d admitted=%d Jbalanced=%.12g",
                    nonlinear,k,row.measured?1:0,row.admitted?1:0,
                    row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            }
            if(rr.selected){
                QVERIFY(*rr.selected<rr.trials.size()&&rr.trials[*rr.selected].admitted);
                QCOMPARE(rr.fresh_attempts,std::size_t{1});
            }else QCOMPARE(rr.fresh_attempts,std::size_t{0});
            qInfo("V3_SECANT_RETAINED case=%d retained=%zu claims=%zu receipts=%zu nominated=%d fresh=%zu verified=%d selected=%d predicted=%.12g Jbalanced=%.12g",
                nonlinear,count,rr.claims,rr.receipts,tested->nomination?1:0,rr.fresh_attempts,rr.verified()?1:0,
                rr.selected?static_cast<int>(*rr.selected):-1,
                tested->nomination?tested->nomination->predicted:std::numeric_limits<double>::quiet_NaN(),
                rr.selected?rr.trials[*rr.selected].balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
            if(stereoFixture){
                const std::array<canonical::CoordinateRequest,3> multiReqs{{
                    reqs[0],reqs[1],
                    {canonical::Slot::compressor,edits[1].instance,F::ratio,{},{},{}}}};
                const auto multiInv=canonical::search_coordinates(*base,*center,multiReqs,48000,allow);
                QVERIFY(multiInv);
                const std::vector<double> radii{0.75,0.75,0.20};
                const auto probes=v3::multi_secant_probes(*base,*center,*multiInv,radii);
                QVERIFY(probes&&probes->size()==4U);
                QVERIFY(!v3::multi_secant_probes(*base,*center,*multiInv,{0.75,0.0,0.20}));
                QVERIFY(!v3::run_multi_secant_round(*base,*center,*multiInv,radii,allow,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0,&cancelledSecant));
                const auto multi=v3::run_multi_secant_round(*base,*center,*multiInv,radii,allow,owners,*pair.value(),
                    *fixed,spec,generation,amount,requested,0.0);
                QVERIFY(multi&&!multi->authorizes_apply()&&multi->active_retained==count);
                const auto& mr=multi->result;
                QVERIFY(mr.claims>=1U&&mr.claims<=5U&&mr.trials.size()==mr.claims);
                QVERIFY(mr.receipts<=mr.claims&&mr.fresh_attempts<=1U&&!mr.cancelled);
                if(multi->nomination){
                    QCOMPARE(mr.claims,std::size_t{5});
                    QVERIFY(multi->nomination->fractions.size()==3U);
                    QVERIFY(multi->nomination->projections<=48U);
                    QVERIFY(multi->nomination->predicted<multi->nomination->best_observed);
                    for(std::size_t k=0;k<base->bindings.size();++k)if(k!=0U&&k!=4U){
                        QVERIFY(multi->nomination->draft.bindings[k]==base->bindings[k]);
                        QVERIFY(multi->nomination->draft.chain.instances()[k]==base->chain.instances()[k]);
                    }
                    qInfo("V3_MULTI_SECANT_MODEL case=%d projections=%zu refused=%zu fractions=%.12g/%.12g/%.12g best=%.12g predicted=%.12g",
                        nonlinear,multi->nomination->projections,multi->nomination->guard_refused,
                        multi->nomination->fractions[0],multi->nomination->fractions[1],multi->nomination->fractions[2],
                        multi->nomination->best_observed,multi->nomination->predicted);
                }
                for(std::size_t k=0;k<mr.trials.size();++k){
                    const auto& row=mr.trials[k];
                    qInfo("V3_MULTI_SECANT_TRIAL case=%d trial=%zu measured=%d admitted=%d Jbalanced=%.12g",
                        nonlinear,k,row.measured?1:0,row.admitted?1:0,
                        row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
                }
                if(mr.selected){
                    QVERIFY(*mr.selected<mr.trials.size()&&mr.trials[*mr.selected].admitted);
                    QCOMPARE(mr.fresh_attempts,std::size_t{1});
                }else QCOMPARE(mr.fresh_attempts,std::size_t{0});
                qInfo("V3_MULTI_SECANT case=%d claims=%zu receipts=%zu nominated=%d selected=%d fresh=%zu verified=%d Jbalanced=%.12g",
                    nonlinear,mr.claims,mr.receipts,multi->nomination?1:0,
                    mr.selected?static_cast<int>(*mr.selected):-1,mr.fresh_attempts,mr.verified()?1:0,
                    mr.selected?mr.trials[*mr.selected].balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
            }
            return;
        }
        if(retainedPeq||retainedMbeq){
            // Independent native render of both translated graphs, not
            // model-produced PCM. The retained non-neutral PEQ is immutable.
            const auto translated=v3::matched_gain_threshold_drafts(*base,*center,*inv,0U,1U,0.75,allow);
            QVERIFY(translated);
            const auto retainedIndex=retainedMbeq?base->bindings.size()-1U:1U;
            QVERIFY(translated->translated.bindings[retainedIndex]==base->bindings[retainedIndex]);
            QVERIFY(translated->gain_only.bindings[retainedIndex]==base->bindings[retainedIndex]);
            QCOMPARE(translated->gain_only.chain.instances().size(),base->chain.instances().size());
            QCOMPARE(translated->translated.chain.instances().size(),base->chain.instances().size());
            QVERIFY(translated->gain_only.chain.instances()[retainedIndex]==base->chain.instances()[retainedIndex]);
            QVERIFY(translated->translated.chain.instances()[retainedIndex]==base->chain.instances()[retainedIndex]);
            const auto renderDraft=[&](const canonical::CandidateDraft& d){
                const auto rq=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
                    d.chain,d.bindings,*block.value());
                return rq?std::optional{render::render_preview(*rq.value(),*base->registry)}:std::nullopt;
            };
            const auto initial=renderDraft(*center),shifted=renderDraft(translated->translated);
            QVERIFY(initial&&shifted&&*initial&&*shifted);
            const auto x=initial->value()->view().channel(0),y=shifted->value()->view().channel(0);
            QVERIFY(x&&y);QCOMPARE(x.value()->size(),y.value()->size());
            double energy=0.0,error=0.0;
            const double scale=std::pow(10.0,0.75/20.0);
            for(std::size_t k=0;k<x.value()->size();++k){
                const double predicted=scale*(*x.value())[k];
                const double e=(*y.value())[k]-predicted;
                energy+=predicted*predicted;error+=e*e;
            }
            QVERIFY(energy>0.0&&std::isfinite(error));
            const double relative=std::sqrt(error/energy);
            qInfo("V3_RETAINED_%s_PCM relative_rms=%.17g",retainedMbeq?"MBEQ":"PEQ",relative);
            QVERIFY(relative<1e-3);
            // Do not change any native guard to manufacture admission.
            if(!cost.valid_measured()||!assessment.corrective[1]||!assessment.corrective[3]){
                qInfo("V3_RETAINED_%s_HOST unavailable=fixed status=%u",retainedMbeq?"MBEQ":"PEQ",static_cast<unsigned>(cost.status));
                return;
            }
            const auto strict=v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
                owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,3U);
            QVERIFY(strict&&strict->result.claims==1U&&!strict->result.selected&&!strict->result.fresh);
            const auto expanded=v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
                owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,3U,nullptr,
                retainedMbeq?v3::GainNominationScope::retained_terminal_mbeq:v3::GainNominationScope::retained_intervening_peq);
            QVERIFY(expanded&&!expanded->authorizes_apply());
            const auto& rr=expanded->result;
            QVERIFY(rr.claims<=3U&&rr.fresh_attempts<=1U&&!rr.cancelled);
            QCOMPARE(rr.claims,rr.trials.size());
            if(!rr.step)QVERIFY(rr.claims==1U&&!rr.selected&&!rr.fresh);
            else QCOMPARE(rr.claims,std::size_t{3});
            qInfo("V3_RETAINED_%s_HOST claims=%zu receipts=%zu nominated=%d fresh=%zu verified=%d strict_refused=1",
                retainedMbeq?"MBEQ":"PEQ",rr.claims,rr.receipts,rr.step?1:0,rr.fresh_attempts,rr.verified()?1:0);
            return;
        }
        std::string jointFailure;
        // No oracle graph, payload, score or receipt reaches this call.
        const auto result=v3::run_native_coordinated_gain_round(*base,*center,*inv,0U,1U,
            displacements,{},owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,budget,allow,nullptr,&jointFailure);
        if(!transientRich){
            // Preserve CI022/023's observed insufficient-coverage case
            // as a negative regression; never classify it as a solve.
            QCOMPARE(cost.status,m10::TargetCostStatus::insufficient_effective_coverage);
            QVERIFY(!result);
            QVERIFY(jointFailure.find("fixed_target:")==0U);
            qInfo("V3_JOINT_COVERAGE_REFUSAL preserved=1");
            return;
        }
        QVERIFY(assessment.corrective[1]&&assessment.corrective[3]);
        QVERIFY2(cost.valid_measured(),fixedFailure.c_str());
        QVERIFY2(result,jointFailure.c_str());
        QVERIFY(!result->authorizes_apply());
        if(!assessment.corrective[1]||!assessment.corrective[3]){
            QVERIFY(!result->measured&&result->plan.pairs.empty());
            qInfo("V3_JOINT_NATIVE unavailable=1 reason=corrective_mask");
        }else{
            QVERIFY(result->plan.pairs.size()==2U&&result->measured);
            const auto& measured=*result->measured;
            QCOMPARE(measured.host_trial_calls,std::size_t{4});
            QVERIFY(measured.fresh_attempts<=1U&&measured.total_attempts()<=budget.total_attempts);
            QCOMPARE(measured.search.screen.trials.size(),std::size_t{4});
            for(const auto& trial:measured.search.screen.trials){
                qInfo("V3_JOINT_NATIVE index=%zu measured=%d admitted=%d Jbalanced=%.12g",
                    trial.stream_index,trial.measured?1:0,trial.admissible?1:0,
                    trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            }
            qInfo("V3_JOINT_NATIVE_SUMMARY claims=%zu receipts=%zu fresh=%zu verified=%d",
                measured.host_trial_calls,measured.host_receipts_retained,measured.fresh_attempts,
                measured.host_verified_proposal_ready()?1:0);
        }
        // Explicit research-only receipt retention on the true measured
        // Gain -> Compressor output. The ordinary candidate policy stays
        // unchanged. Local suffix witness is not a Product proposal.
        const auto stageContext=canonical::qualification_context(owners,*fixed,generation,amount,requested,0.0);
        QVERIFY(stageContext);
        const auto stageEvidence=canonical::evaluate_host_native_trial(*base,*center,owners,*pair.value(),*fixed,
            spec,generation,amount,requested,0.0,true,*stageContext,nullptr,canonical::NativeTonalRetention::mean_psd);
        QVERIFY(stageEvidence&&stageEvidence->admissible_diagnostic()&&stageEvidence->measured_tonal_spectrum);
        const auto plainEvidence=canonical::evaluate_host_native_trial(*base,*center,owners,*pair.value(),*fixed,
            spec,generation,amount,requested,0.0,true,*stageContext);
        QVERIFY(plainEvidence&&!plainEvidence->measured_tonal_spectrum);
        QVERIFY(plainEvidence->ticket==stageEvidence->ticket&&plainEvidence->target.j_target==stageEvidence->target.j_target);
        QVERIFY(stageEvidence->measured_tonal_spectrum->correlation_grid100.empty()&&
                stageEvidence->measured_tonal_spectrum->width_selected_union.empty());
        const auto stageBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-0000000007c1"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,-2.0,1.4});
        QVERIFY(stageBand);
        const auto stageEq=dsp::MultiBandEqParameters::create({*stageBand.value()});QVERIFY(stageEq);
        canonical::HostReceiptStore<canonical::NativeDraftQualification> stageReceipts(2U),plainReceipts(1U);
        QVERIFY(stageReceipts.retain(*stageEvidence)&&plainReceipts.retain(*plainEvidence));
        QVERIFY(!v3::predict_terminal_mbeq_from_receipt(*base,*center,owners,*fixed,*stageContext,
            plainReceipts,plainEvidence->ticket,*stageEq.value()));
        QVERIFY(!v3::predict_terminal_mbeq_from_receipt(*base,*center,owners,*fixed,*stageContext,
            stageReceipts,"wrong-ticket",*stageEq.value()));
        const auto stageProjection=v3::predict_terminal_mbeq_from_receipt(*base,*center,owners,*fixed,*stageContext,
            stageReceipts,stageEvidence->ticket,*stageEq.value());
        QVERIFY(stageProjection&&!stageProjection->authorizes_apply());
        const canonical::OrdinaryAddition stageAdd{center->chain.instances().size(),
            id("be000000-0000-4000-8000-0000000007c2"),std::string(canonical::multiband_eq_type),*stageEq.value()};
        // Independent local renderer witness. This graph is NOT offered to
        // the search host: mixed edit+addition permission is not inferred.
        const auto stageGraph=canonical::stage_ordinary_additions(base->registry,center->chain,center->bindings,
            std::span<const canonical::OrdinaryAddition>{&stageAdd,1});
        QVERIFY(stageGraph);
        const auto stageRequest=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            stageGraph->chain,stageGraph->bindings,*block.value());
        QVERIFY(stageRequest);
        const auto stagePcm=render::render_preview(*stageRequest.value(),*base->registry);QVERIFY(stagePcm);
        const auto stageObserved=a::measure_real_full_owned_pcm_native_once(stagePcm.value()->buffer(),spec);
        QVERIFY(stageObserved);
        const auto& stageDefs=*fixed->original_definition_authority;
        const auto& stageGrid=stageDefs.t01.authoritative_primary_grid;
        const auto stageCommon=stageDefs.t02_t06.exact_common;
        const auto stageFloor=stageDefs.t02_t06.exact_accepted_density_floor;
        const auto stageActual=canonical::predict_m20_tonal(stageObserved.value()->tonal,stageCommon,stageFloor,stageGrid);
        QVERIFY(fixed->measured_fixed_tonal_spectrum);
        const auto stageWrong=v3::predict_fixed_mbeq_tonal(*fixed->measured_fixed_tonal_spectrum,
            stageCommon,stageFloor,stageGrid,*stageEq.value());
        QVERIFY(stageActual&&stageWrong);
        std::size_t stageCells=0U;double stageError=0.0,wrongError=0.0,stageMax=0.0;
        for(std::size_t k=0;k<stageGrid.size();++k){
            const auto x=stageProjection->projected.t01_db[k],y=stageActual->t01_db[k],z=stageWrong->t01_db[k];
            if(!x||!y||!z)continue;
            ++stageCells;
            stageError+=std::abs(*x-*y);wrongError+=std::abs(*z-*y);
            stageMax=(std::max)(stageMax,std::abs(*x-*y));
        }
        QVERIFY(stageCells>0U&&std::isfinite(stageError)&&std::isfinite(wrongError));
        qInfo("V3_STAGE_LOCAL_TONAL cells=%zu actual_anchor_mae_db=%.12g fixed_anchor_mae_db=%.12g max_db=%.12g",
            stageCells,stageError/static_cast<double>(stageCells),wrongError/static_cast<double>(stageCells),stageMax);
        // Same immutable native anchor, translated Gain/Threshold arm:
        // compare true observed transformed coordinates in each domain,
        // never infer that gate membership remains equal under scaling.
        const auto stageTranslated=v3::matched_gain_threshold_drafts(*base,*center,*inv,0U,1U,0.75,allow);
        QVERIFY(stageTranslated);
        const auto shiftedEvidence=canonical::evaluate_host_native_trial(*base,stageTranslated->translated,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,*stageContext);
        QVERIFY(shiftedEvidence&&shiftedEvidence->admissible_diagnostic());
        const auto stageLedger=v3::build_native_binding_ledger(*fixed,stageEvidence->native_population,amount,requested,assessment.corrective);
        const auto shiftedLedger=v3::build_native_binding_ledger(*fixed,shiftedEvidence->native_population,amount,requested,assessment.corrective);
        QVERIFY(stageLedger&&shiftedLedger&&stageLedger->rows.size()==shiftedLedger->rows.size());
        std::array<double,4> domainMax{};std::array<std::size_t,4> domainCells{};
        for(std::size_t k=0;k<stageLedger->rows.size();++k){
            const auto& x=stageLedger->rows[k];const auto& y=shiftedLedger->rows[k];
            QVERIFY(x.binding_id==y.binding_id&&x.component==y.component);
            if(!x.candidate_z||!y.candidate_z)continue;
            // Deliberately narrow hypotheses. Invariance of normalized
            // tonal descriptors and global crest; additive integrated
            // loudness and scoped TP. Gate changes can violate hypotheses.
            const bool tonalCell=x.domain==a::m07_frozen::Domain::tonal;
            const bool crest=x.binding_id=="rgsml.reference-match.binding.dynamics.d06";
            const bool level=x.binding_id=="rgsml.reference-match.binding.loudness.l01"||
                             x.binding_id=="rgsml.reference-match.binding.loudness.l03";
            if(!tonalCell&&!crest&&!level)continue;
            const auto d=static_cast<std::size_t>(x.domain);
            const double error=std::abs(*y.candidate_z-*x.candidate_z-(level?0.75:0.0));
            QVERIFY(std::isfinite(error));
            domainMax[d]=(std::max)(domainMax[d],error);++domainCells[d];
        }
        for(const auto d:{0U,1U,3U}){
            QVERIFY(domainCells[d]>0U);
            qInfo("V3_STAGE_TRANSLATED_DOMAIN domain=%u cells=%zu max_coordinate_error=%.12g",d,domainCells[d],domainMax[d]);
        }
        // Three independent native observations, same original inventory
        // and objective. At most one extra measured secant proposal.
        const auto gainOnlyEvidence=canonical::evaluate_host_native_trial(*base,stageTranslated->gain_only,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,*stageContext);
        QVERIFY(gainOnlyEvidence&&gainOnlyEvidence->admissible_diagnostic());
        canonical::HostReceiptStore<canonical::NativeDraftQualification> secantReceipts(4U);
        QVERIFY(secantReceipts.retain(*stageEvidence)&&secantReceipts.retain(*gainOnlyEvidence)&&
            secantReceipts.retain(*shiftedEvidence));
        const std::array<std::string,3> secantTickets{stageEvidence->ticket,gainOnlyEvidence->ticket,shiftedEvidence->ticket};
        auto swappedTickets=secantTickets;std::swap(swappedTickets[1],swappedTickets[2]);
        QVERIFY(!v3::nominate_joint_secant(*base,*center,*inv,0U,1U,0.75,allow,owners,*fixed,
            *stageContext,secantReceipts,swappedTickets));
        const std::atomic<bool> stopSecant{true};
        QVERIFY(!v3::nominate_joint_secant(*base,*center,*inv,0U,1U,0.75,allow,owners,*fixed,
            *stageContext,secantReceipts,secantTickets,&stopSecant));
        const auto secant=v3::nominate_joint_secant(*base,*center,*inv,0U,1U,0.75,allow,owners,*fixed,
            *stageContext,secantReceipts,secantTickets);
        if(secant){
            QVERIFY(!secant->authorizes_apply()&&secant->projections<=78U&&secant->predicted<secant->best_observed);
            QVERIFY(std::abs(secant->gain_delta)<=0.75&&std::abs(secant->threshold_delta)<=0.75);
            QVERIFY(secant->cells[0]>0U&&secant->cells[1]>0U&&secant->cells[3]>0U);
            qInfo("V3_JOINT_SECANT projections=%zu refused=%zu gain=%.12g threshold=%.12g best_observed=%.12g predicted=%.12g cells=%zu/%zu/%zu/%zu",
                secant->projections,secant->guard_refused,secant->gain_delta,secant->threshold_delta,
                secant->best_observed,secant->predicted,secant->cells[0],secant->cells[1],secant->cells[2],secant->cells[3]);
            const auto measuredSecant=canonical::evaluate_host_native_trial(*base,secant->draft,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0,true,*stageContext);
            const auto secantJ=measuredSecant?m10::balanced_native_target_loss(cost,measuredSecant->target):std::nullopt;
            bool promoted=false,verifiedSecant=false;
            if(measuredSecant&&measuredSecant->admissible_diagnostic()&&secantJ){
                QVERIFY(secantReceipts.retain(*measuredSecant));
                const auto permitted=canonical::direct_endpoint_permissions(allow,assessment.corrective);
                const canonical::EngineFinalProposal candidateOffer{{*center,stageEvidence->ticket},
                    {secant->draft,measuredSecant->ticket},*inv};
                const auto assessedSecant=canonical::assess_host_final_proposal(candidateOffer,*base,owners,*fixed,
                    *stageContext,permitted,secantReceipts);
                QVERIFY(assessedSecant);
                promoted=*secantJ<secant->best_observed;
                for(const auto* control:{&stageTranslated->gain_only,&stageTranslated->translated}){
                    const auto& ticket=control==&stageTranslated->gain_only?gainOnlyEvidence->ticket:shiftedEvidence->ticket;
                    const canonical::EngineFinalProposal controlOffer{{*center,stageEvidence->ticket},{*control,ticket},*inv};
                    const auto assessedControl=canonical::assess_host_final_proposal(controlOffer,*base,owners,*fixed,
                        *stageContext,permitted,secantReceipts);
                    QVERIFY(assessedControl);
                    const auto choice=canonical::choose_final_diagnostic(assessedControl->candidate_total,assessedSecant->candidate_total);
                    promoted=promoted&&choice&&*choice==canonical::SearchFinalChoice::refined;
                }
                const auto anchorChoice=canonical::choose_final_diagnostic(assessedSecant->anchor_total,assessedSecant->candidate_total);
                promoted=promoted&&anchorChoice&&*anchorChoice==canonical::SearchFinalChoice::refined;
                if(promoted){
                    const auto replay=canonical::FreshNativeReplay::execute(*base,secant->draft,*measuredSecant,owners,
                        *pair.value(),*fixed,spec,generation,amount,requested,0.0,true,nullptr);
                    verifiedSecant=replay&&replay->conformance().native_numerical_evidence_passed();
                }
            }
            qInfo("V3_JOINT_SECANT_NATIVE claims=4 measured=%d admitted=%d promoted=%d fresh=%d verified=%d Jbalanced=%.12g",
                secantJ?1:0,measuredSecant&&measuredSecant->admissible_diagnostic()?1:0,promoted?1:0,
                promoted?1:0,verifiedSecant?1:0,secantJ.value_or(std::numeric_limits<double>::quiet_NaN()));
        }else qInfo("V3_JOINT_SECANT unavailable=1");
        QVERIFY(stageReceipts.retain(*stageEvidence));
        QVERIFY(!v3::predict_terminal_mbeq_from_receipt(*base,*center,owners,*fixed,*stageContext,
            stageReceipts,stageEvidence->ticket,*stageEq.value()));
        // Separate adaptive qualification arm: same Fixed and initial
        // anchor, no oracle supplied, three exploratory claims plus one
        // reserved fresh. This is not a full equal-budget V2 comparison.
        const auto adaptive=v3::run_adaptive_native_gain_round(*base,*center,*inv,0U,1U,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,3U);
        QVERIFY(adaptive);
        QVERIFY(!adaptive->authorizes_apply());
        QVERIFY(!adaptive->cancelled&&adaptive->claims<=3U&&adaptive->fresh_attempts<=1U);
        QCOMPARE(adaptive->claims,adaptive->trials.size());
        QVERIFY(adaptive->step);
        QCOMPARE(adaptive->claims,std::size_t{3});
        qInfo("V3_ADAPTIVE_STEP residual=%.17g headroom=%.17g delta=%.17g",
            adaptive->step->signed_residual_db,adaptive->step->peak_headroom_db,adaptive->step->delta_db);
        for(std::size_t k=0;k<adaptive->trials.size();++k){
            const auto& trial=adaptive->trials[k];
            qInfo("V3_ADAPTIVE_NATIVE index=%zu measured=%d admitted=%d Jbalanced=%.12g Jdiagnostic=%.12g",
                k,trial.measured?1:0,trial.admitted?1:0,
                trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                trial.diagnostic_total.value_or(std::numeric_limits<double>::quiet_NaN()));
        }
        qInfo("V3_ADAPTIVE_SUMMARY claims=%zu receipts=%zu fresh=%zu verified=%d selected=%d",
            adaptive->claims,adaptive->receipts,adaptive->fresh_attempts,adaptive->verified()?1:0,
            adaptive->selected?static_cast<int>(*adaptive->selected):-1);
        // Iterative arm: preserve original scoring anchor while re-nominating
        // from the latest accepted native receipt. No oracle input.
        const auto v3Started=std::chrono::steady_clock::now();
        const auto iterative=v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,5U);
        const auto v3Elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-v3Started).count();
        QVERIFY(iterative&&!iterative->authorizes_apply());
        const auto& it=iterative->result;
        QVERIFY(!it.cancelled&&it.claims<=5U&&it.fresh_attempts<=1U);
        QCOMPARE(it.claims,it.trials.size());
        QCOMPARE(iterative->steps.size(),iterative->round_centers.size());
        QCOMPARE(iterative->steps.size(),std::size_t{2});
        QCOMPARE(it.claims,std::size_t{5});
        QCOMPARE(iterative->round_centers[0],std::size_t{0});
        QVERIFY(iterative->round_centers[1]>0U&&iterative->round_centers[1]<3U);
        QVERIFY(it.selected&&it.verified());
        for(std::size_t k=0;k<iterative->steps.size();++k){
            const auto& step=iterative->steps[k];
            qInfo("V3_ITERATIVE_STEP round=%zu center=%zu residual=%.17g headroom=%.17g delta=%.17g",
                k,iterative->round_centers[k],step.signed_residual_db,step.peak_headroom_db,step.delta_db);
        }
        for(std::size_t k=0;k<it.trials.size();++k){
            const auto& trial=it.trials[k];
            qInfo("V3_ITERATIVE_NATIVE index=%zu measured=%d admitted=%d Jbalanced=%.12g Jdiagnostic=%.12g",
                k,trial.measured?1:0,trial.admitted?1:0,
                trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                trial.diagnostic_total.value_or(std::numeric_limits<double>::quiet_NaN()));
        }
        qInfo("V3_ITERATIVE_SUMMARY claims=%zu receipts=%zu fresh=%zu verified=%d selected=%zu stop=%u",
            it.claims,it.receipts,it.fresh_attempts,it.verified()?1:0,*it.selected,
            static_cast<unsigned>(iterative->stop));
        const std::atomic<bool> v3Cancelled{true};
        QVERIFY(!v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,5U,&v3Cancelled));
        QVERIFY(!v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,4U));
        // Admitted measured anchor, but invalid nomination roles. No
        // new claim or final replay may be manufactured from this case.
        const auto unavailable=v3::run_iterative_native_gain_round(*base,*center,*inv,1U,0U,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,5U);
        QVERIFY(unavailable&&!unavailable->authorizes_apply());
        QVERIFY(unavailable->stop==v3::IterativeGainStop::unavailable);
        const auto& unavailableResult=unavailable->result;
        QCOMPARE(unavailableResult.claims,std::size_t{1});
        QCOMPARE(unavailableResult.receipts,std::size_t{1});
        QCOMPARE(unavailableResult.trials.size(),std::size_t{1});
        QVERIFY(unavailable->steps.empty()&&unavailable->round_centers.empty());
        QVERIFY(!unavailableResult.selected&&!unavailableResult.fresh&&!unavailableResult.verified());
        QCOMPARE(unavailableResult.fresh_attempts,std::size_t{0});
        qInfo("V3_ITERATIVE_UNAVAILABLE claims=1 fresh=0 preserved=1");
        // Same immutable input and objective, independently invoked cap sweep.
        // Do not require the larger allowance to be spent or to improve.
        for(std::size_t cap=0U;cap<=11U;++cap)
            QCOMPARE(v3::valid_iterative_gain_cap(cap),cap>=3U&&cap<=9U&&cap%2U==1U);
        for(const std::size_t cap:{3U,7U,9U}){
            const auto sweep=v3::run_iterative_native_gain_round(*base,*center,*inv,0U,1U,
                owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,allow,0.75,cap);
            QVERIFY(sweep&&!sweep->authorizes_apply());
            const auto& sr=sweep->result;
            QVERIFY(!sr.cancelled&&sr.claims<=cap&&sr.fresh_attempts<=1U);
            QCOMPARE(sr.claims,sr.trials.size());
            QCOMPARE(sr.claims,1U+2U*sweep->steps.size());
            QCOMPARE(sweep->steps.size(),sweep->round_centers.size());
            QVERIFY(sr.verified()&&sr.selected&&*sr.selected<sr.trials.size());
            const auto shared=(std::min)(sr.trials.size(),it.trials.size());
            for(std::size_t k=0;k<shared;++k){
                QCOMPARE(sr.trials[k].admitted,it.trials[k].admitted);
                QCOMPARE(sr.trials[k].balanced_target.has_value(),it.trials[k].balanced_target.has_value());
                if(sr.trials[k].balanced_target)
                    QVERIFY(std::abs(*sr.trials[k].balanced_target-*it.trials[k].balanced_target)<1e-9);
            }
            const auto& winner=sr.trials[*sr.selected];
            QVERIFY(winner.balanced_target&&winner.diagnostic_total);
            const auto& comparator=cap==3U?it.trials[1]:it.trials[*it.selected];
            QVERIFY(comparator.balanced_target&&comparator.diagnostic_total);
            QVERIFY(*winner.balanced_target<=*comparator.balanced_target+1e-9);
            QVERIFY(*winner.diagnostic_total<=*comparator.diagnostic_total+1e-9);
            qInfo("V3_BUDGET_SWEEP cap=%zu claims=%zu receipts=%zu rounds=%zu fresh=%zu verified=%d Jbalanced=%.12g Jdiagnostic=%.12g stop=%u",
                cap,sr.claims,sr.receipts,sweep->steps.size(),sr.fresh_attempts,sr.verified()?1:0,
                *winner.balanced_target,*winner.diagnostic_total,static_cast<unsigned>(sweep->stop));
        }
        // Matched refinement pilot: actual registered V2 dispatch, same
        // initial measured candidate, same two coordinates, serial workers,
        // cap five exploratory claims plus one fresh. Not full seed generation.
        const auto endpointPermissions=canonical::direct_endpoint_permissions(allow,assessment.corrective);
        const std::vector<canonical::SeedStreamEntry> matchedStream{
            {{},canonical::SeedDisposition::ready,*center}};
        canonical::SearchBudget matchedBudget;
        matchedBudget.total_attempts=6U;matchedBudget.seed_attempts=1U;
        matchedBudget.refinement.max_attempts=4U;
        matchedBudget.refinement.balanced_residual_priority=true;
        matchedBudget.refinement.coordinate_pair_blocks=true;
        matchedBudget.refinement.finer_second_pass=true;
        QVERIFY(canonical::valid_search_budget(matchedBudget));
        const auto coordinates=[&](const canonical::CandidateDraft& d){
            return canonical::search_coordinates(*base,d,reqs,48000,endpointPermissions);
        };
        std::string v2Failure;
        const auto v2Started=std::chrono::steady_clock::now();
        const auto matchedV2=canonical::run_native_search_experiment(*base,matchedStream,
            owners,*pair.value(),*fixed,spec,generation,amount,requested,0.0,true,
            matchedBudget,endpointPermissions,coordinates,nullptr,nullptr,nullptr,
            canonical::engine_v2.selection,&v2Failure);
        const auto v2Elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-v2Started).count();
        QVERIFY2(matchedV2,v2Failure.c_str());
        QVERIFY(!matchedV2->authorizes_apply()&&!matchedV2->search.cancelled);
        QVERIFY(matchedV2->engine.id==canonical::EngineId::v2);
        QVERIFY(matchedV2->host_trial_calls<=5U&&matchedV2->fresh_attempts<=1U);
        QCOMPARE(matchedV2->host_trial_calls,matchedV2->search.qualification_attempts);
        QVERIFY(!matchedV2->search.parallel_seeds_requested);
        QVERIFY(matchedV2->search.screen.trials.size()==1U);
        const auto& matchedAnchor=matchedV2->search.screen.trials.front();
        QVERIFY(matchedAnchor.measured&&matchedAnchor.admissible&&matchedAnchor.balanced_target);
        QVERIFY(it.trials[0].balanced_target);
        QVERIFY(std::abs(*matchedAnchor.balanced_target-*it.trials[0].balanced_target)<1e-9);
        const auto nan=std::numeric_limits<double>::quiet_NaN();
        const auto& v3Winner=it.trials[*it.selected];
        qInfo("V3_MATCHED_REFINEMENT engine=V2 cap=5 claims=%zu receipts=%zu fresh=%zu verified=%d Jbalanced=%.12g Jdiagnostic=%.12g elapsed_us=%lld",
            matchedV2->host_trial_calls,matchedV2->host_receipts_retained,matchedV2->fresh_attempts,
            matchedV2->host_verified_proposal_ready()?1:0,
            matchedV2->total?matchedV2->total->balanced_target:nan,
            matchedV2->total?matchedV2->total->total:nan,static_cast<long long>(v2Elapsed));
        qInfo("V3_MATCHED_REFINEMENT engine=V3 cap=5 claims=%zu receipts=%zu fresh=%zu verified=%d Jbalanced=%.12g Jdiagnostic=%.12g elapsed_us=%lld",
            it.claims,it.receipts,it.fresh_attempts,it.verified()?1:0,
            v3Winner.balanced_target.value_or(nan),v3Winner.diagnostic_total.value_or(nan),
            static_cast<long long>(v3Elapsed));
        // No assertion of superiority: either engine may win, tie or refuse.
        // Separate oracle control after the blind scheduling arm. One
        // independent exploratory claim, never fed back into scheduling.
        const auto context=canonical::qualification_context(owners,*fixed,generation,amount,requested,0.0);
        QVERIFY(context);
        const auto control=canonical::evaluate_host_native_trial(*base,*oracle,owners,*pair.value(),*fixed,spec,
            generation,amount,requested,0.0,true,*context);
        QVERIFY(control&&control->target.valid_measured());
        qInfo("V3_JOINT_ORACLE measured=1 admitted=%d Jtarget=%.12g",control->admissible_diagnostic()?1:0,
            control->target.j_target.value_or(std::numeric_limits<double>::quiet_NaN()));
    }
    void v3TonalFullCapacityBenchmark_data(){
        QTest::addColumn<bool>("multi");
        QTest::newRow("single-bell")<<false;
        QTest::newRow("three-bell")<<true;
    }
    void v3TonalFullCapacityBenchmark(){
        QFETCH(bool,multi);
        namespace v3=a::engine_v3;
        namespace m10=a::m10_frozen;
        namespace mb=canonical::mbeq_v2;
        const auto base=canonical_fixture(false,true);QVERIFY(base);
        const auto fs=core::SampleRate::create(48000);
        const auto frames=core::FrameCount::create(48000*12);
        const auto block=core::FrameCount::create(4096);
        QVERIFY(fs&&frames&&block);
        const auto format=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::MONO_C);
        QVERIFY(format);
        auto source=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());
        QVERIFY(source);
        const auto samples=source.value()->mutable_view().channel(0);
        QVERIFY(samples);
        // Broadband deterministic signal and varying envelope. Oracle is
        // the actual PEQ renderer, not the MBEQ predictor or its target grid.
        std::uint32_t rng=0x5d0c29a1U;
        for(std::size_t i=0;i<samples.value()->size();++i){
            rng=1664525U*rng+1013904223U;
            const double noise=2.0*static_cast<double>(rng)/4294967295.0-1.0;
            const double t=static_cast<double>(i)/48000.0;
            const double env=0.72+0.25*std::sin(2.0*std::numbers::pi*0.8*t);
            (*samples.value())[i]=env*(0.17*noise+
                0.07*std::sin(2.0*std::numbers::pi*55.0*t)+
                0.04*std::sin(2.0*std::numbers::pi*440.0*t));
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});
        QVERIFY(empty);
        const auto clean=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(clean);
        auto pcm=render::render_preview(*clean.value(),*base->registry);QVERIFY(pcm);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*pcm.value()));
        const auto oracleBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000790"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,-3.0,1.4});
        QVERIFY(oracleBand);
        std::vector<dsp::EqBandParameters> oracleBands{*oracleBand.value()};
        if(multi){
            const auto low=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000792"),
                true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{710.0,2.25,0.9});
            const auto high=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000793"),
                true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{8100.0,1.75,2.1});
            QVERIFY(low&&high);oracleBands.push_back(*low.value());oracleBands.push_back(*high.value());
        }
        const auto oracleEq=dsp::ParametricEqParameters::create(oracleBands);QVERIFY(oracleEq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*oracleEq.value(),false};
        const auto oracle=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(oracle);
        const auto goldRequest=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            oracle->chain,oracle->bindings,*block.value());QVERIFY(goldRequest);
        const auto gold=render::render_preview(*goldRequest.value(),*base->registry);QVERIFY(gold);
        const a::OfflineProductOwnerStamp stamp{81U,82U,83U,"v3-tonal-full-cap","source","v3-tonal-full-cap","reference"};
        const auto common=a::build_current_native_common_analysis_spec(48000,48000,true);
        QVERIFY(common);
        const auto pair=a::measure_original_prepared_reference_native_once(prepared->buffer(),
            a::native_product_original_identity(stamp,a::OriginalProductRole::prepared),common->prepared,
            gold.value()->buffer(),a::native_product_original_identity(stamp,a::OriginalProductRole::reference),
            common->reference,common->common,1e-12,true,true,true);
        QVERIFY(pair);
        auto spec=common->prepared;
        QVERIFY(a::bind_product_native_fft_metadata(spec,48000U));
        QVERIFY(a::bind_original_pair_profile_common(spec,*pair.value()));
        m10::NativeDefinitionPolicy definitions;
        definitions.exact_density_floor=1e-12;
        definitions.exact_current_registry_and_phase6_policy_attested=true;
        for(std::size_t i=0;i<definitions.records.size();++i){
            const auto& binding=a::m07_frozen::kBindings[i];
            definitions.records[i]={std::string(binding.binding_id),std::string(binding.source_feature_id),
                "v3-tonal-full-cap-"+std::to_string(i)};
        }
        definitions.records[9].exact_dependency=definitions.records[8].exact_dependency;
        const m10::P2NativeProductWorkerScope owners{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const std::string generation="v3-tonal-full-cap-generation",fixedTicket="v3-tonal-full-cap-fixed";
        const auto fixed=m10::measure_current_product_fixed(owners,*pair.value(),spec,generation,
            fixedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,fixedTicket,spec);
            });
        QVERIFY(fixed);
        QVERIFY(fixed->measured_fixed_tonal_spectrum&&fixed->measured_fixed_spectral_energy);
        const a::m08_frozen::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
        std::vector<core::Uuid> ids;
        for(std::size_t i=0;i<32U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xfa;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);ids.emplace_back(bytes);
        }
        const std::array<bool,4> requested{true,false,false,false};
        const auto gate=a::m11_frozen::assess_native_fixed_targets(*fixed,amount,requested);
        QVERIFY(gate.valid_current&&!gate.all_requested_targets_met&&gate.corrective[0]);
        canonical::SearchBudget budget;budget.total_attempts=3U;budget.seed_attempts=1U;
        budget.refinement.max_attempts=2U;
        canonical::SeedPermissions allow;allow.allow_ordinary_additions=true;
        allow.allow_payload_change[1]=allow.allow_activation[1]=true;
        const canonical::EngineSeedRequest seedRequest{*base,48000,gate.corrective,0.0,budget,allow,{},{}};
        const auto fixedCost=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,amount,gate.corrective);
        QVERIFY(fixedCost.valid_measured());
        const auto instance=id("be000000-0000-4000-8000-0000000007b0");
        std::optional<v3::MeasuredTonalFeedback> feedback;
        const auto measureSeed=[&](const char* arm,const canonical::AnchoredOrdinarySeed& seed,
            std::size_t active,double proxy,long long analyticUs){
            const std::vector<canonical::SeedStreamEntry> stream{seed.entry};
            std::string detail;
            const auto result=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),*fixed,
                spec,generation,amount,requested,0.0,true,budget,allow,
                [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                    if(selected.candidate_identity!=seed.anchor.center_identity)return {};
                    return seed.anchor;
                },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&detail);
            QVERIFY2(result,detail.c_str());
            QVERIFY(!result->authorizes_apply()&&!result->search.cancelled);
            QCOMPARE(result->host_trial_calls,std::size_t{1});
            QVERIFY(result->fresh_attempts<=1U&&result->search.screen.trials.size()==1U);
            const auto& row=result->search.screen.trials.front();
            qInfo("V3_TONAL_FULL_MATCH case=%s arm=%s cap=32 active=%zu claims=1 measured=%d admitted=%d fresh=%zu verified=%d proxy=%.12g Jfixed=%.12g Jbalanced=%.12g Jtarget=%.12g analytic_us=%lld",
                multi?"three":"single",arm,active,row.measured?1:0,row.admissible?1:0,result->fresh_attempts,
                result->host_verified_proposal_ready()?1:0,proxy,*fixedCost.j_target,
                row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                result->total?result->total->raw_target:std::numeric_limits<double>::quiet_NaN(),analyticUs);
            if(!row.admissible)QVERIFY(!result->host_verified_proposal_ready()&&result->fresh_attempts==0U);
            if(std::string_view{arm}=="V3"){
                const std::atomic<bool> stopped{true};
                QVERIFY(!v3::nominate_measured_tonal_feedback(seedRequest,*fixed,amount,owners,
                    generation,*result,instance,&stopped));
                QVERIFY(!v3::nominate_measured_tonal_feedback(seedRequest,*fixed,amount,owners,
                    generation+"-stale",*result,instance));
                feedback=v3::nominate_measured_tonal_feedback(seedRequest,*fixed,amount,owners,
                    generation,*result,instance);
            }
        };
        auto started=std::chrono::steady_clock::now();
        const auto v2=mb::adaptive_proposal(*fixed,amount,ids);
        const auto v2Us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count();
        std::optional<canonical::AnchoredOrdinarySeed> v2Anchor;
        if(v2){
            const auto seed=canonical::stage_v2_mbeq_seed(seedRequest,v2->parameters,instance);
            v2Anchor=seed;
            QVERIFY(seed);
            measureSeed("V2",*seed,v2->parameters.bands().size(),v2->proxy_cost,v2Us);
        }else qInfo("V3_TONAL_FULL_MATCH case=%s arm=V2 cap=32 unavailable=1",multi?"three":"single");
        started=std::chrono::steady_clock::now();
        const auto v3Fit=v3::refit_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,ids,instance);
        const auto v3Us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-started).count();
        if(!v3Fit){
            qInfo("V3_TONAL_FULL_MATCH case=%s arm=V3 cap=32 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_PRECISION case=%s unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_FEEDBACK case=%s unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_ITERATIVE_NATIVE case=%s cap=5 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_HYBRID case=%s cap=5 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_DIVERSITY case=%s cap=5 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_V2_NATIVE case=%s cap=5 unavailable=1",multi?"three":"single");
            for(const auto* arm:{"V3-measured","V3-model-only","V2-seed-V3-loop"})
                qInfo("V3_TONAL_CALIBRATION case=%s arm=%s cap=5 unavailable=1",multi?"three":"single",arm);
            return;
        }
        QVERIFY(v3Fit->bands<=32U&&v3Fit->guard_excess<=1e-9);
        measureSeed("V3",v3Fit->seed,v3Fit->bands,v3Fit->selected_proxy,v3Us);
        // One host budget for all measured incumbents and just one final
        // fresh replay. Negative empty-store, stale and cancelled paths.
        canonical::HostReceiptStore<canonical::NativeDraftQualification> emptyReceipts(1U);
        QVERIFY(v3Fit->seed.entry.candidate);
        QVERIFY(!v3::nominate_receipt_tonal_feedback(seedRequest,*fixed,amount,owners,generation,
            *v3Fit->seed.entry.candidate,emptyReceipts,"unknown",instance));
        const std::atomic<bool> stopIterative{true};
        QVERIFY(!v3::run_iterative_tonal_feedback(seedRequest,v3Fit->seed,*fixed,amount,owners,
            *pair.value(),spec,generation,instance,5U,&stopIterative));
        QVERIFY(!v3::run_iterative_tonal_feedback(seedRequest,v3Fit->seed,*fixed,amount,owners,
            *pair.value(),spec,generation,instance,6U));
        QVERIFY(!v3::run_iterative_tonal_feedback(seedRequest,v3Fit->seed,*fixed,amount,owners,
            *pair.value(),spec,generation+"-stale",instance,5U));
        const auto iteration=v3::run_iterative_tonal_feedback(seedRequest,v3Fit->seed,*fixed,amount,owners,
            *pair.value(),spec,generation,instance,5U);
        QVERIFY(iteration&&!iteration->authorizes_apply());
        QVERIFY(iteration->claims>=1U&&iteration->claims<=5U&&iteration->trials.size()==iteration->claims);
        QVERIFY(iteration->receipts<=iteration->claims&&iteration->fresh_attempts<=1U);
        std::optional<double> acceptedJ,acceptedTotal;
        std::size_t acceptedCount=0U;
        for(std::size_t i=0;i<iteration->trials.size();++i){
            const auto& row=iteration->trials[i];
            if(row.accepted){
                QVERIFY(row.admitted&&row.measured&&row.balanced_target&&row.diagnostic_total);
                if(acceptedJ)QVERIFY(*row.balanced_target<*acceptedJ&&*row.diagnostic_total<*acceptedTotal);
                acceptedJ=row.balanced_target;acceptedTotal=row.diagnostic_total;++acceptedCount;
            }
            qInfo("V3_TONAL_ITERATION case=%s trial=%zu measured=%d admitted=%d accepted=%d Jbalanced=%.12g Jdiagnostic=%.12g",
                multi?"three":"single",i,row.measured?1:0,row.admitted?1:0,row.accepted?1:0,
                row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                row.diagnostic_total.value_or(std::numeric_limits<double>::quiet_NaN()));
        }
        if(iteration->selected){
            QVERIFY(*iteration->selected<iteration->trials.size()&&iteration->trials[*iteration->selected].accepted);
            QCOMPARE(iteration->fresh_attempts,std::size_t{1});
        }else QCOMPARE(iteration->fresh_attempts,std::size_t{0});
        qInfo("V3_TONAL_ITERATIVE_NATIVE case=%s cap=5 claims=%zu receipts=%zu accepted=%zu fresh=%zu verified=%d stop=%d Jbalanced=%.12g",
            multi?"three":"single",iteration->claims,iteration->receipts,acceptedCount,
            iteration->fresh_attempts,iteration->verified()?1:0,static_cast<int>(iteration->stop),
            acceptedJ.value_or(std::numeric_limits<double>::quiet_NaN()));
        // Calibration ablation: same V3 initial seed and probe steps,
        // same real host budget and stopping policy, only the offset
        // changes. V2 initial seed in the same V3 loop is a separate
        // factorial control, NOT a claim about V2 production IDIR.
        const auto reportArm=[&](const char* arm,const v3::IterativeTonalFeedback& run){
            QVERIFY(!run.authorizes_apply()&&run.claims>=1U&&run.claims<=5U);
            QVERIFY(run.trials.size()==run.claims&&run.receipts<=run.claims&&run.fresh_attempts<=1U);
            std::optional<double> j,total;
            std::size_t accepted=0U;
            for(std::size_t i=0;i<run.trials.size();++i){
                const auto& row=run.trials[i];
                if(row.accepted){
                    QVERIFY(row.admitted&&row.measured&&row.balanced_target&&row.diagnostic_total);
                    if(j)QVERIFY(*row.balanced_target<*j&&*row.diagnostic_total<*total);
                    j=row.balanced_target;total=row.diagnostic_total;++accepted;
                }
                qInfo("V3_TONAL_CALIBRATION_TRIAL case=%s arm=%s trial=%zu accepted=%d Jbalanced=%.12g",
                    multi?"three":"single",arm,i,row.accepted?1:0,
                    row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            }
            if(run.selected){
                QVERIFY(*run.selected<run.trials.size()&&run.trials[*run.selected].accepted);
                QCOMPARE(run.fresh_attempts,std::size_t{1});
            }else QCOMPARE(run.fresh_attempts,std::size_t{0});
            qInfo("V3_TONAL_CALIBRATION case=%s arm=%s cap=5 claims=%zu accepted=%zu fresh=%zu verified=%d stop=%d Jbalanced=%.12g",
                multi?"three":"single",arm,run.claims,accepted,run.fresh_attempts,run.verified()?1:0,
                static_cast<int>(run.stop),j.value_or(std::numeric_limits<double>::quiet_NaN()));
        };
        reportArm("V3-measured",*iteration);
        const auto modelOnly=v3::run_iterative_tonal_feedback(seedRequest,v3Fit->seed,*fixed,amount,owners,
            *pair.value(),spec,generation,instance,5U,nullptr,v3::TonalFeedbackCalibration::model_only);
        QVERIFY(modelOnly);
        QVERIFY(modelOnly->trials.front().balanced_target==iteration->trials.front().balanced_target);
        reportArm("V3-model-only",*modelOnly);
        if(v2Anchor){
            const auto v2Feedback=v3::run_iterative_tonal_feedback(seedRequest,*v2Anchor,*fixed,amount,owners,
                *pair.value(),spec,generation,instance,5U);
            QVERIFY(v2Feedback);
            reportArm("V2-seed-V3-loop",*v2Feedback);
        }else qInfo("V3_TONAL_CALIBRATION case=%s arm=V2-seed-V3-loop cap=5 unavailable=1",multi?"three":"single");
        if(v2Anchor){
            const std::array<canonical::AnchoredOrdinarySeed,2> bank{*v2Anchor,v3Fit->seed};
            QVERIFY(!v3::run_tonal_feedback_seed_bank(seedRequest,bank,*fixed,amount,owners,
                *pair.value(),spec,generation,instance,1U));
            const auto hybrid=v3::run_tonal_feedback_seed_bank(seedRequest,bank,*fixed,amount,owners,
                *pair.value(),spec,generation,instance,5U);
            QVERIFY(hybrid&&hybrid->seed_claims==2U&&hybrid->claims<=5U);
            QVERIFY(hybrid->trials.size()==hybrid->claims&&hybrid->fresh_attempts<=1U);
            if(hybrid->selected_seed){
                QVERIFY(*hybrid->selected_seed<2U&&hybrid->trials[*hybrid->selected_seed].accepted);
                const auto& winning=hybrid->trials[*hybrid->selected_seed];
                for(std::size_t k=0;k<2U;++k)
                    if(hybrid->trials[k].admitted&&hybrid->trials[k].balanced_target)
                        QVERIFY(*winning.balanced_target<=*hybrid->trials[k].balanced_target);
            }
            reportArm("hybrid-bank",*hybrid);
            qInfo("V3_TONAL_HYBRID case=%s cap=5 seeds=%zu winner=%d claims=%zu fresh=%zu verified=%d Jbalanced=%.12g",
                multi?"three":"single",hybrid->seed_claims,hybrid->selected_seed?static_cast<int>(*hybrid->selected_seed):-1,
                hybrid->claims,hybrid->fresh_attempts,hybrid->verified()?1:0,
                hybrid->selected?hybrid->trials[*hybrid->selected].balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
            const auto diverse=v3::run_tonal_feedback_seed_bank(seedRequest,bank,*fixed,amount,owners,
                *pair.value(),spec,generation,instance,5U,nullptr,v3::TonalFeedbackCalibration::measured_offset,
                v3::TonalSeedSchedule::diversity_first);
            QVERIFY(diverse&&!diverse->authorizes_apply()&&diverse->seed_claims==2U&&diverse->claims<=5U);
            QVERIFY(diverse->trials.size()==diverse->claims&&diverse->receipts<=diverse->claims&&diverse->fresh_attempts<=1U);
            QVERIFY(diverse->initial_seed==hybrid->initial_seed);
            std::array<std::optional<double>,2> lineageJ,lineageTotal;
            std::array<std::size_t,2> lineageClaims{};
            for(std::size_t k=0;k<diverse->trials.size();++k){
                const auto& row=diverse->trials[k];
                QVERIFY(row.seed_index<2U);++lineageClaims[row.seed_index];
                if(row.accepted){
                    QVERIFY(row.admitted&&row.measured&&row.balanced_target&&row.diagnostic_total);
                    const auto i=row.seed_index;
                    if(lineageJ[i])QVERIFY(*row.balanced_target<*lineageJ[i]&&*row.diagnostic_total<*lineageTotal[i]);
                    lineageJ[i]=row.balanced_target;lineageTotal[i]=row.diagnostic_total;
                }
                qInfo("V3_TONAL_DIVERSITY_TRIAL case=%s trial=%zu family=%zu accepted=%d Jbalanced=%.12g",
                    multi?"three":"single",k,row.seed_index,row.accepted?1:0,
                    row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            }
            if(diverse->selected){
                QVERIFY(diverse->selected_seed&&*diverse->selected_seed<2U);
                QVERIFY(*diverse->selected<diverse->trials.size());
                const auto& row=diverse->trials[*diverse->selected];
                QVERIFY(row.accepted&&row.seed_index==*diverse->selected_seed&&row.balanced_target);
                for(const auto& j:lineageJ)if(j)QVERIFY(*row.balanced_target<=*j);
                QCOMPARE(diverse->fresh_attempts,std::size_t{1});
            }else QCOMPARE(diverse->fresh_attempts,std::size_t{0});
            qInfo("V3_TONAL_DIVERSITY case=%s cap=5 initial=%d final=%d claims=%zu family0=%zu family1=%zu fresh=%zu verified=%d Jbalanced=%.12g",
                multi?"three":"single",diverse->initial_seed?static_cast<int>(*diverse->initial_seed):-1,
                diverse->selected_seed?static_cast<int>(*diverse->selected_seed):-1,diverse->claims,
                lineageClaims[0],lineageClaims[1],diverse->fresh_attempts,diverse->verified()?1:0,
                diverse->selected?diverse->trials[*diverse->selected].balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()):std::numeric_limits<double>::quiet_NaN());
            // Matched cap using the existing canonical V2 search strategy,
            // not a hybrid loop applied to the V2 seed. Same Fixed/owners,
            // same one fresh reserve; seed family and IDIR are V2.
            auto v2Budget=budget;
            v2Budget.total_attempts=6U;v2Budget.seed_attempts=1U;
            v2Budget.refinement.max_attempts=4U;
            v2Budget.refinement.balanced_residual_priority=true;
            v2Budget.refinement.coordinate_pair_blocks=true;
            v2Budget.refinement.finer_second_pass=true;
            QVERIFY(canonical::valid_search_budget(v2Budget));
            const auto allowed=canonical::direct_endpoint_permissions(allow,gate.corrective);
            std::vector<canonical::CoordinateRequest> requests;
            for(const auto& item:v2Anchor->anchor.bindings)requests.push_back(item.request);
            const std::vector<canonical::SeedStreamEntry> v2Stream{v2Anchor->entry};
            std::string v2Detail;
            const auto v2Native=canonical::run_native_search_experiment(*base,v2Stream,owners,*pair.value(),*fixed,
                spec,generation,amount,requested,0.0,true,v2Budget,allowed,
                [&](const canonical::CandidateDraft& selected){
                    return canonical::search_coordinates(*base,selected,requests,48000,allowed);
                },nullptr,nullptr,nullptr,canonical::engine_v2.selection,&v2Detail);
            QVERIFY2(v2Native,v2Detail.c_str());
            QVERIFY(!v2Native->authorizes_apply()&&v2Native->host_trial_calls<=5U&&v2Native->fresh_attempts<=1U);
            qInfo("V3_TONAL_V2_NATIVE case=%s cap=5 claims=%zu fresh=%zu verified=%d Jbalanced=%.12g",
                multi?"three":"single",v2Native->host_trial_calls,v2Native->fresh_attempts,
                v2Native->host_verified_proposal_ready()?1:0,
                v2Native->total?v2Native->total->balanced_target:std::numeric_limits<double>::quiet_NaN());
        }else{
            qInfo("V3_TONAL_HYBRID case=%s cap=5 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_DIVERSITY case=%s cap=5 unavailable=1",multi?"three":"single");
            qInfo("V3_TONAL_V2_NATIVE case=%s cap=5 unavailable=1",multi?"three":"single");
        }



        if(feedback){
            QVERIFY(!feedback->authorizes_apply()&&feedback->cells>0U);
            QVERIFY(feedback->projections<=6U*v3Fit->bands&&feedback->accepted<=feedback->projections);
            QVERIFY(feedback->selected_proxy<=feedback->anchor_proxy);
            qInfo("V3_TONAL_FEEDBACK case=%s cells=%zu projections=%zu accepted=%zu max_model_error=%.12g anchor=%.12g selected=%.12g",
                multi?"three":"single",feedback->cells,feedback->projections,feedback->accepted,
                feedback->max_standardized_model_error,feedback->anchor_proxy,feedback->selected_proxy);
            if(feedback->seed.anchor.center_identity!=v3Fit->seed.anchor.center_identity)
                measureSeed("V3-feedback",feedback->seed,v3Fit->bands,feedback->selected_proxy,0);
            else qInfo("V3_TONAL_FEEDBACK_NATIVE case=%s claims=0 unchanged=1",multi?"three":"single");
        }else qInfo("V3_TONAL_FEEDBACK case=%s unavailable=1",multi?"three":"single");

        // Controlled manual precision ablation: round only the gains to
        // 0.1 dB, keeping band IDs, centers and Q exactly unchanged.
        // This is a separate native control, not a change to the solver.
        QVERIFY(v3Fit->seed.entry.candidate);
        const auto& graph=*v3Fit->seed.entry.candidate;
        const auto it=std::find_if(graph.bindings.begin(),graph.bindings.end(),
            [&](const auto& binding){return binding.instance_id==instance;});
        QVERIFY(it!=graph.bindings.end());
        const auto* eq=std::get_if<dsp::MultiBandEqParameters>(&it->parameters);
        QVERIFY(eq);
        std::vector<dsp::EqBandParameters> rounded;
        double maxDelta=0.0;
        for(const auto& band:eq->bands()){
            const auto* bell=std::get_if<dsp::BellPayload>(&band.payload());QVERIFY(bell);
            auto p=*bell;p.gain_db=std::round(p.gain_db*10.0)/10.0;
            maxDelta=(std::max)(maxDelta,std::abs(p.gain_db-bell->gain_db));
            qInfo("V3_TONAL_PRECISION_BAND case=%s hz=%.12g q=%.12g exact=%.12g rounded=%.12g",
                multi?"three":"single",p.frequency_hz,p.q,bell->gain_db,p.gain_db);
            const auto changed=dsp::EqBandParameters::create(band.band_id(),true,
                dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,p);
            QVERIFY(changed);rounded.push_back(*changed.value());
        }
        qInfo("V3_TONAL_PRECISION case=%s max_delta_db=%.12g",multi?"three":"single",maxDelta);
        if(maxDelta>1e-12){
            const auto roundedEq=dsp::MultiBandEqParameters::create(rounded);QVERIFY(roundedEq);
            const auto roundedSeed=canonical::stage_v2_mbeq_seed(seedRequest,*roundedEq.value(),instance);
            if(roundedSeed){
                const auto& defs=*fixed->original_definition_authority;
                const auto& spectrum=*fixed->measured_fixed_tonal_spectrum;
                const auto& grid=defs.t01.authoritative_primary_grid;
                const auto commonBand=defs.t02_t06.exact_common;
                const auto floor=defs.t02_t06.exact_accepted_density_floor;
                const auto zero=canonical::predict_m20_tonal(spectrum,commonBand,floor,grid);
                const auto pred=v3::predict_fixed_mbeq_tonal(spectrum,commonBand,floor,grid,*roundedEq.value());
                const auto targets=zero?canonical::tonal_prediction_targets(*fixed,amount,*zero):std::nullopt;
                const auto proxy=targets&&pred?canonical::predictive_tonal_loss(*targets,*pred):std::nullopt;
                QVERIFY(proxy);
                measureSeed("rounded-0.1",*roundedSeed,rounded.size(),*proxy,0);
            }else qInfo("V3_TONAL_PRECISION_ROUNDED case=%s unavailable=1",multi?"three":"single");
        }
    }
    void multibandV2NativeFitKnownPeq() {
        namespace m10=a::m10_frozen;
        namespace mb=canonical::mbeq_v2;
        const auto base=canonical_fixture(false,true);QVERIFY(base);
        const auto fs=core::SampleRate::create(48000);
        const auto frames=core::FrameCount::create(48000*12);
        const auto block=core::FrameCount::create(4096);
        QVERIFY(fs&&frames&&block);
        const auto format=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::MONO_C);
        QVERIFY(format);
        auto source=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());
        QVERIFY(source);
        const auto samples=source.value()->mutable_view().channel(0);
        QVERIFY(samples);
        // Broadband deterministic signal and varying envelope. Oracle is
        // the actual PEQ renderer, not the MBEQ predictor or its target grid.
        std::uint32_t rng=0x5d0c29a1U;
        for(std::size_t i=0;i<samples.value()->size();++i){
            rng=1664525U*rng+1013904223U;
            const double noise=2.0*static_cast<double>(rng)/4294967295.0-1.0;
            const double t=static_cast<double>(i)/48000.0;
            const double env=0.72+0.25*std::sin(2.0*std::numbers::pi*0.8*t);
            (*samples.value())[i]=env*(0.17*noise+
                0.07*std::sin(2.0*std::numbers::pi*55.0*t)+
                0.04*std::sin(2.0*std::numbers::pi*440.0*t));
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});
        QVERIFY(empty);
        const auto clean=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(clean);
        auto pcm=render::render_preview(*clean.value(),*base->registry);QVERIFY(pcm);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*pcm.value()));
        const auto oracleBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000790"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3000.0,-3.0,1.4});
        QVERIFY(oracleBand);
        const auto oracleEq=dsp::ParametricEqParameters::create({*oracleBand.value()});QVERIFY(oracleEq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*oracleEq.value(),false};
        const auto oracle=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(oracle);
        const auto goldRequest=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            oracle->chain,oracle->bindings,*block.value());QVERIFY(goldRequest);
        const auto gold=render::render_preview(*goldRequest.value(),*base->registry);QVERIFY(gold);
        const a::OfflineProductOwnerStamp stamp{81U,82U,83U,"mbeq-native-fit","source","mbeq-native-fit","reference"};
        const auto common=a::build_current_native_common_analysis_spec(48000,48000,true);
        QVERIFY(common);
        const auto pair=a::measure_original_prepared_reference_native_once(prepared->buffer(),
            a::native_product_original_identity(stamp,a::OriginalProductRole::prepared),common->prepared,
            gold.value()->buffer(),a::native_product_original_identity(stamp,a::OriginalProductRole::reference),
            common->reference,common->common,1e-12,true,true,true);
        QVERIFY(pair);
        auto spec=common->prepared;
        QVERIFY(a::bind_product_native_fft_metadata(spec,48000U));
        QVERIFY(a::bind_original_pair_profile_common(spec,*pair.value()));
        m10::NativeDefinitionPolicy definitions;
        definitions.exact_density_floor=1e-12;
        definitions.exact_current_registry_and_phase6_policy_attested=true;
        for(std::size_t i=0;i<definitions.records.size();++i){
            const auto& binding=a::m07_frozen::kBindings[i];
            definitions.records[i]={std::string(binding.binding_id),std::string(binding.source_feature_id),
                "mbeq-native-fit-"+std::to_string(i)};
        }
        definitions.records[9].exact_dependency=definitions.records[8].exact_dependency;
        const m10::P2NativeProductWorkerScope owners{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const std::string generation="mbeq-native-fit-generation",fixedTicket="mbeq-native-fit-fixed";
        const auto fixed=m10::measure_current_product_fixed(owners,*pair.value(),spec,generation,
            fixedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,fixedTicket,spec);
            });
        QVERIFY(fixed);
        QVERIFY(fixed->measured_fixed_tonal_spectrum&&fixed->measured_fixed_spectral_energy);
        const a::m08_frozen::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
        std::vector<core::Uuid> ids;
        for(std::size_t i=0;i<32U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xfa;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);ids.emplace_back(bytes);
        }
        // Solver receives only authenticated Fixed and owner IDs, never
        // the oracle graph or parameters.
        const auto fit=mb::fit(*fixed,amount,std::span<const core::Uuid>{ids}.first(6U));
        QVERIFY2(fit,"authenticated native MBEQ fit unavailable");
        qInfo("MBEQ native known PEQ fit: zero=%.12g fit=%.12g guard=%.12g calls=%zu",
            fit->zero_loss,fit->loss,fit->guard_excess,fit->evaluations);
        QVERIFY(fit->payload&&fit->loss<fit->zero_loss&&!fit->authorizes_apply());
        const auto projection=mb::project_d10(*fixed,amount,*fit,0.5);
        QVERIFY2(projection,"authenticated native D10 projection unavailable");
        QVERIFY(std::isfinite(projection->tonal_loss)&&std::isfinite(projection->max_d10_excess));
        const auto adaptive=mb::adaptive_proposal(*fixed,amount,ids);
        QVERIFY2(adaptive,"known-PEQ adaptive proposal unavailable");
        const auto restricted=mb::adaptive_proposal(*fixed,amount,ids,nullptr,6U);
        QVERIFY(restricted&&restricted->fitted.cap<=6U&&restricted->parameters.bands().size()<=6U);
        QVERIFY(restricted->proxy_cost<restricted->fitted.zero_loss);
        const auto single=mb::fit(*fixed,amount,std::span<const core::Uuid>{ids}.first(1U));
        QVERIFY(single&&single->cap==1U);
        if(single->payload)QVERIFY(single->payload->bands().size()==1U);
        QVERIFY(!mb::adaptive_proposal(*fixed,amount,ids,nullptr,0U));
        QVERIFY(!mb::adaptive_proposal(*fixed,amount,ids,nullptr,33U));
        QVERIFY(!adaptive->authorizes_apply()&&adaptive->proxy_cost<adaptive->fitted.zero_loss);
        QVERIFY(adaptive->projected.tonal_excess<=1e-9&&adaptive->projected.max_d10_excess<=1e-9);
        for(const auto& band:adaptive->parameters.bands())
            QVERIFY(std::find(ids.begin(),ids.end(),band.band_id())!=ids.end());
        auto forged=*fixed;
        QVERIFY(!forged.exact_definition_authority_content.empty());
        forged.exact_definition_authority_content.back()^=0x01;
        QVERIFY(!mb::adaptive_proposal(forged,amount,ids));
        auto duplicate=ids;duplicate.back()=duplicate.front();
        QVERIFY(!mb::adaptive_proposal(*fixed,amount,duplicate));
        const std::atomic<bool> cancelled{true};
        QVERIFY(!mb::adaptive_proposal(*fixed,amount,ids,&cancelled));
        qInfo("MBEQ native adaptive cap=%zu active=%zu strength=%.6g cost=%.12g; proposal only",
            adaptive->fitted.cap,adaptive->parameters.bands().size(),adaptive->projected.strength,adaptive->proxy_cost);
        // Schedule the same algorithm with the ordinary V2 host adapter,
        // render its actual candidate once and obtain native evidence.
        // A genuine veto is not a successful Apply and cannot be waived.
        const std::array<bool,4> requested{true,false,false,false};
        const auto gate=a::m11_frozen::assess_native_fixed_targets(*fixed,amount,requested);
        QVERIFY(gate.valid_current&&!gate.all_requested_targets_met&&gate.corrective[0]);
        canonical::SearchBudget budget;budget.total_attempts=7U;budget.seed_attempts=4U;
        budget.refinement.max_attempts=2U;
        canonical::SeedPermissions allow;allow.allow_ordinary_additions=true;
        allow.allow_payload_change[1]=allow.allow_activation[1]=true;
        const canonical::EngineSeedRequest seedRequest{*base,48000,gate.corrective,0.0,budget,allow,{},{}};
        // V3 pilot: one measured Fixed anchor, residual-directed bounded
        // analytic bank, at most one actual candidate and one fresh replay.
        namespace v3=a::engine_v3;
        const auto v3Band=uuid("be000000-0000-4000-8000-0000000007a1");
        const auto v3Instance=id("be000000-0000-4000-8000-0000000007a2");
        QVERIFY(!v3::nominate_fixed_tonal_bell(seedRequest,forged,amount,owners,generation,v3Band,v3Instance));
        QVERIFY(!v3::nominate_fixed_tonal_bell(seedRequest,*fixed,amount,owners,generation,v3Band,v3Instance,&cancelled));
        QVERIFY(!v3::nominate_fixed_tonal_bell(seedRequest,*fixed,amount,owners,generation+"-stale",v3Band,v3Instance));
        const auto nomination=v3::nominate_fixed_tonal_bell(seedRequest,*fixed,amount,owners,generation,v3Band,v3Instance);
        QVERIFY2(nomination,"V3 authenticated signed residual bell nomination unavailable");
        QVERIFY(!nomination->authorizes_apply()&&nomination->projections>0U&&nomination->projections<=24U);
        QVERIFY(nomination->gain_db*nomination->signed_residual_db>0.0);
        QVERIFY(nomination->selected_proxy<nomination->zero_proxy&&nomination->guard_excess<=1e-9);
        qInfo("V3_FIXED_TONAL_NOMINATION projections=%zu cell=%zu hz=%.12g residual=%.12g gain=%.12g zero=%.12g predicted=%.12g guard=%.12g",
            nomination->projections,nomination->component,nomination->frequency_hz,nomination->signed_residual_db,
            nomination->gain_db,nomination->zero_proxy,nomination->selected_proxy,nomination->guard_excess);
        const std::vector<canonical::SeedStreamEntry> v3Stream{nomination->seed.entry};
        auto v3Budget=budget;v3Budget.total_attempts=3U;v3Budget.seed_attempts=1U;
        std::string v3Refusal;
        const auto v3Run=canonical::run_native_search_experiment(*base,v3Stream,owners,*pair.value(),*fixed,
            spec,generation,amount,requested,0.0,true,v3Budget,allow,
            [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                if(selected.candidate_identity!=nomination->seed.anchor.center_identity)return {};
                return nomination->seed.anchor;
            },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&v3Refusal);
        QVERIFY2(v3Run,v3Refusal.c_str());
        QVERIFY(!v3Run->authorizes_apply()&&!v3Run->search.cancelled);
        QCOMPARE(v3Run->host_trial_calls,std::size_t{1});
        QVERIFY(v3Run->fresh_attempts<=1U&&v3Run->search.screen.trials.size()==1U);
        const auto& v3Trial=v3Run->search.screen.trials.front();
        qInfo("V3_FIXED_TONAL_NATIVE claims=%zu measured=%d admitted=%d fresh=%zu verified=%d Jbalanced=%.12g",
            v3Run->host_trial_calls,v3Trial.measured?1:0,v3Trial.admissible?1:0,v3Run->fresh_attempts,
            v3Run->host_verified_proposal_ready()?1:0,v3Trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
        if(!v3Trial.admissible)QVERIFY(!v3Run->host_verified_proposal_ready()&&v3Run->fresh_attempts==0U);
        const std::array<core::Uuid,4> cascadeIds{v3Band,
            uuid("be000000-0000-4000-8000-0000000007a3"),
            uuid("be000000-0000-4000-8000-0000000007a4"),
            uuid("be000000-0000-4000-8000-0000000007a5")};
        auto duplicateCascade=cascadeIds;duplicateCascade[3]=duplicateCascade[0];
        QVERIFY(!v3::nominate_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,duplicateCascade,v3Instance));
        QVERIFY(!v3::nominate_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,cascadeIds,v3Instance,&cancelled));
        const auto cascade=v3::nominate_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,cascadeIds,v3Instance);
        QVERIFY(cascade&&!cascade->authorizes_apply());
        QVERIFY(!cascade->steps.empty()&&cascade->steps.size()<=cascadeIds.size()&&cascade->projections<=96U);
        QVERIFY(cascade->steps.front().seed.anchor.center_identity==nomination->seed.anchor.center_identity);
        QCOMPARE(cascade->steps.front().selected_proxy,nomination->selected_proxy);
        for(std::size_t k=0;k<cascade->steps.size();++k){
            const auto& step=cascade->steps[k];
            QVERIFY(step.selected_proxy<step.zero_proxy&&step.guard_excess<=1e-9);
            QVERIFY(step.gain_db*step.signed_residual_db>0.0);
            if(k)QCOMPARE(step.zero_proxy,cascade->steps[k-1U].selected_proxy);
            qInfo("V3_TONAL_CASCADE_STEP round=%zu cell=%zu hz=%.12g residual=%.12g gain=%.12g proxy=%.12g",
                k+1U,step.component,step.frequency_hz,step.signed_residual_db,step.gain_db,step.selected_proxy);
        }
        QVERIFY(cascade->seed.entry.candidate);
        QCOMPARE(cascade->seed.anchor.bindings.size(),cascade->steps.size());
        const std::vector<canonical::SeedStreamEntry> cascadeStream{cascade->seed.entry};
        std::string cascadeRefusal;
        const auto cascadeRun=canonical::run_native_search_experiment(*base,cascadeStream,owners,*pair.value(),*fixed,
            spec,generation,amount,requested,0.0,true,v3Budget,allow,
            [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                if(selected.candidate_identity!=cascade->seed.anchor.center_identity)return {};
                return cascade->seed.anchor;
            },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&cascadeRefusal);
        QVERIFY2(cascadeRun,cascadeRefusal.c_str());
        QVERIFY(!cascadeRun->authorizes_apply()&&!cascadeRun->search.cancelled);
        QCOMPARE(cascadeRun->host_trial_calls,std::size_t{1});
        QVERIFY(cascadeRun->fresh_attempts<=1U&&cascadeRun->search.screen.trials.size()==1U);
        const auto& cascadeTrial=cascadeRun->search.screen.trials.front();
        qInfo("V3_TONAL_CASCADE_NATIVE bands=%zu projections=%zu claims=%zu measured=%d admitted=%d fresh=%zu verified=%d proxy=%.12g Jbalanced=%.12g",
            cascade->steps.size(),cascade->projections,cascadeRun->host_trial_calls,cascadeTrial.measured?1:0,cascadeTrial.admissible?1:0,
            cascadeRun->fresh_attempts,cascadeRun->host_verified_proposal_ready()?1:0,cascade->steps.back().selected_proxy,
            cascadeTrial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
        if(!cascadeTrial.admissible)QVERIFY(!cascadeRun->host_verified_proposal_ready()&&cascadeRun->fresh_attempts==0U);
        // Coupled first-band perturbation plus new band, with final
        // full-curve guard only. No intermediate graph can reach the host.
        const std::array<core::Uuid,2> pairIds{cascadeIds[0],cascadeIds[1]};
        const auto escape=v3::nominate_fixed_tonal_pair_escape(seedRequest,*fixed,amount,owners,generation,pairIds,v3Instance);
        QVERIFY(escape&&!escape->authorizes_apply());
        QVERIFY(escape->projections<=192U&&escape->guard_rejections+escape->loss_rejections<=escape->projections);
        QVERIFY(escape->selected_proxy<=escape->anchor_proxy&&escape->guard_excess<=1e-9);
        QVERIFY(!v3::nominate_fixed_tonal_pair_escape(seedRequest,*fixed,amount,owners,generation,pairIds,v3Instance,&cancelled));
        qInfo("V3_TONAL_PAIR_ESCAPE projections=%zu guard_refused=%zu loss_refused=%zu changed=%d anchor=%.12g selected=%.12g first_gain=%.12g second_hz=%.12g second_gain=%.12g",
            escape->projections,escape->guard_rejections,escape->loss_rejections,escape->changed?1:0,
            escape->anchor_proxy,escape->selected_proxy,escape->first_gain_db,escape->second_hz,escape->second_gain_db);
        if(escape->changed){
            QVERIFY(escape->selected_proxy<escape->anchor_proxy);
            QVERIFY(escape->second_gain_db*escape->second_residual_db>0.0);
            QCOMPARE(escape->seed.anchor.bindings.size(),std::size_t{2});
            const std::vector<canonical::SeedStreamEntry> escapeStream{escape->seed.entry};
            std::string escapeRefusal;
            const auto escapeRun=canonical::run_native_search_experiment(*base,escapeStream,owners,*pair.value(),*fixed,
                spec,generation,amount,requested,0.0,true,v3Budget,allow,
                [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                    if(selected.candidate_identity!=escape->seed.anchor.center_identity)return {};
                    return escape->seed.anchor;
                },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&escapeRefusal);
            QVERIFY2(escapeRun,escapeRefusal.c_str());
            QVERIFY(!escapeRun->authorizes_apply()&&!escapeRun->search.cancelled);
            QCOMPARE(escapeRun->host_trial_calls,std::size_t{1});
            QVERIFY(escapeRun->fresh_attempts<=1U&&escapeRun->search.screen.trials.size()==1U);
            const auto& trial=escapeRun->search.screen.trials.front();
            qInfo("V3_TONAL_PAIR_NATIVE claims=%zu measured=%d admitted=%d fresh=%zu verified=%d Jbalanced=%.12g",
                escapeRun->host_trial_calls,trial.measured?1:0,trial.admissible?1:0,escapeRun->fresh_attempts,
                escapeRun->host_verified_proposal_ready()?1:0,trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            if(!trial.admissible)QVERIFY(!escapeRun->host_verified_proposal_ready()&&escapeRun->fresh_attempts==0U);
        }else{
            QCOMPARE(escape->selected_proxy,escape->anchor_proxy);
            qInfo("V3_TONAL_PAIR_NATIVE claims=0 unchanged=1");
        }
        // Isolate step resolution from coupled-search effects. Same
        // first band, same directions, same Fixed, same final host cap.
        const auto fineStarted=std::chrono::steady_clock::now();
        const auto fine=v3::nominate_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,
            cascadeIds,v3Instance,nullptr,v3::TonalCascadeResolution::fine);
        const auto fineUs=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-fineStarted).count();
        QVERIFY(fine&&!fine->authorizes_apply());
        QVERIFY(!fine->steps.empty()&&fine->steps.size()<=4U&&fine->projections<=192U);
        QVERIFY(fine->steps.front().seed.anchor.center_identity==nomination->seed.anchor.center_identity);
        for(std::size_t k=0;k<fine->steps.size();++k){
            const auto& step=fine->steps[k];
            QVERIFY(step.selected_proxy<step.zero_proxy&&step.guard_excess<=1e-9);
            if(k)QCOMPARE(step.zero_proxy,fine->steps[k-1U].selected_proxy);
            qInfo("V3_TONAL_FINE_STEP round=%zu hz=%.12g gain=%.12g proxy=%.12g",
                k+1U,step.frequency_hz,step.gain_db,step.selected_proxy);
        }
        // Matched CAP, not necessarily equal realized active bands.
        // V2 fit and strength selection are unmodified; no measured IDIR
        // in either arm. Both receive the same host seed/fresh budget.
        const auto v2FitStarted=std::chrono::steady_clock::now();
        const auto v2Matched=mb::adaptive_proposal(*fixed,amount,ids,nullptr,4U);
        const auto v2FitUs=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-v2FitStarted).count();
        QVERIFY(v2Matched&&v2Matched->parameters.bands().size()<=4U);
        const auto matchedSeed=canonical::stage_v2_mbeq_seed(seedRequest,v2Matched->parameters,
            id("be000000-0000-4000-8000-0000000007a6"));
        QVERIFY(matchedSeed);
        const auto compareSeed=[&](const char* engineName,const canonical::AnchoredOrdinarySeed& seed,
            std::size_t bandCount,long long analyticUs,double proxy){
            const std::vector<canonical::SeedStreamEntry> singleStream{seed.entry};
            std::string detail;
            const auto run=canonical::run_native_search_experiment(*base,singleStream,owners,*pair.value(),*fixed,
                spec,generation,amount,requested,0.0,true,v3Budget,allow,
                [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                    if(selected.candidate_identity!=seed.anchor.center_identity)return {};
                    return seed.anchor;
                },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&detail);
            QVERIFY2(run,detail.c_str());
            QVERIFY(!run->authorizes_apply()&&!run->search.cancelled);
            QCOMPARE(run->host_trial_calls,std::size_t{1});
            QVERIFY(run->fresh_attempts<=1U&&run->search.screen.trials.size()==1U);
            const auto& trial=run->search.screen.trials.front();
            qInfo("V3_TONAL_MATCHED_CAP engine=%s cap=4 bands=%zu claims=%zu measured=%d admitted=%d fresh=%zu verified=%d proxy=%.12g Jbalanced=%.12g Jtarget=%.12g analytic_us=%lld",
                engineName,bandCount,run->host_trial_calls,trial.measured?1:0,trial.admissible?1:0,run->fresh_attempts,
                run->host_verified_proposal_ready()?1:0,proxy,
                trial.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()),
                run->total?run->total->raw_target:std::numeric_limits<double>::quiet_NaN(),analyticUs);
            if(!trial.admissible)QVERIFY(!run->host_verified_proposal_ready()&&run->fresh_attempts==0U);
        };
        compareSeed("V3",fine->seed,fine->steps.size(),fineUs,fine->steps.back().selected_proxy);
        compareSeed("V2",*matchedSeed,v2Matched->parameters.bands().size(),v2FitUs,v2Matched->proxy_cost);
        // Full MBEQ capacity: preserve the first four owner IDs, compare
        // typed response to the PEQ control, and exercise a true 32-band
        // payload even if the native search stops with fewer bands.
        std::vector<core::Uuid> fullIds(cascadeIds.begin(),cascadeIds.end());
        for(std::size_t k=4U;k<32U;++k)fullIds.push_back(ids[k]);
        const auto fullCascade=v3::nominate_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,
            fullIds,v3Instance,nullptr,v3::TonalCascadeResolution::fine);
        QVERIFY(fullCascade&&fullCascade->steps.size()>=fine->steps.size()&&fullCascade->steps.size()<=32U);
        QVERIFY(fullCascade->projections<=24U+31U*56U);
        for(std::size_t k=0;k<fine->steps.size();++k)
            QVERIFY(fullCascade->steps[k].seed.anchor.center_identity==fine->steps[k].seed.anchor.center_identity);
        const auto& fixedSpectrum=*fixed->measured_fixed_tonal_spectrum;
        const auto& defs=*fixed->original_definition_authority;
        const auto& tonalGrid=defs.t01.authoritative_primary_grid;
        const auto tonalCommon=defs.t02_t06.exact_common;
        const auto tonalFloor=defs.t02_t06.exact_accepted_density_floor;
        const auto& fineGraph=*fine->seed.entry.candidate;
        const auto fineBinding=std::find_if(fineGraph.bindings.begin(),fineGraph.bindings.end(),
            [&](const auto& binding){return binding.instance_id==v3Instance;});
        QVERIFY(fineBinding!=fineGraph.bindings.end());
        const auto* fineEq=std::get_if<dsp::MultiBandEqParameters>(&fineBinding->parameters);
        QVERIFY(fineEq);
        const auto asPeq=dsp::ParametricEqParameters::create(fineEq->bands());QVERIFY(asPeq);
        const auto peqPrediction=canonical::predict_m20_tonal(fixedSpectrum,tonalCommon,tonalFloor,tonalGrid,&*asPeq.value());
        const auto mbPrediction=v3::predict_fixed_mbeq_tonal(fixedSpectrum,tonalCommon,tonalFloor,tonalGrid,*fineEq);
        QVERIFY(peqPrediction&&mbPrediction);
        auto padded=fineEq->bands();
        for(std::size_t k=padded.size();k<32U;++k){
            const auto band=mb::payload({fullIds[k],400.0+100.0*static_cast<double>(k),0.0,1.4});
            QVERIFY(band);padded.push_back(*band.value());
        }
        const auto paddedEq=dsp::MultiBandEqParameters::create(padded);QVERIFY(paddedEq);
        const auto paddedPrediction=v3::predict_fixed_mbeq_tonal(fixedSpectrum,tonalCommon,tonalFloor,tonalGrid,*paddedEq.value());
        QVERIFY(paddedPrediction);
        double maxDelta=0.0;
        for(std::size_t k=0;k<tonalGrid.size();++k){
            const auto x=peqPrediction->t01_db[k],y=mbPrediction->t01_db[k],z=paddedPrediction->t01_db[k];
            QVERIFY(x.has_value()==y.has_value()&&x.has_value()==z.has_value());
            if(x)maxDelta=(std::max)({maxDelta,std::abs(*x-*y),std::abs(*x-*z)});
        }
        QVERIFY(maxDelta<1e-8);
        qInfo("V3_TONAL_FULL_CAP cap=32 active=%zu projections=%zu parity_db=%.12g",
            fullCascade->steps.size(),fullCascade->projections,maxDelta);
        const auto refit=v3::refit_fixed_tonal_cascade(seedRequest,*fixed,amount,owners,generation,fullIds,v3Instance);
        QVERIFY(refit&&!refit->authorizes_apply());
        QVERIFY(refit->bands==fullCascade->steps.size()&&refit->projections<=18U*refit->bands);
        QVERIFY(refit->selected_proxy<=refit->anchor_proxy&&refit->guard_excess<=1e-9);
        qInfo("V3_TONAL_SHAPE_REFIT bands=%zu projections=%zu accepted=%zu anchor=%.12g selected=%.12g",
            refit->bands,refit->projections,refit->accepted,refit->anchor_proxy,refit->selected_proxy);
        if(refit->seed.anchor.center_identity!=fine->seed.anchor.center_identity){
            const std::vector<canonical::SeedStreamEntry> refitStream{refit->seed.entry};
            std::string refitDetail;
            const auto refitRun=canonical::run_native_search_experiment(*base,refitStream,owners,*pair.value(),*fixed,
                spec,generation,amount,requested,0.0,true,v3Budget,allow,
                [&](const canonical::CandidateDraft& selected)->std::optional<canonical::CoordinateInventory>{
                    if(selected.candidate_identity!=refit->seed.anchor.center_identity)return {};
                    return refit->seed.anchor;
                },nullptr,nullptr,nullptr,canonical::engine_seed.selection,&refitDetail);
            QVERIFY2(refitRun,refitDetail.c_str());
            QVERIFY(!refitRun->authorizes_apply()&&refitRun->host_trial_calls==1U&&refitRun->fresh_attempts<=1U);
            QVERIFY(refitRun->search.screen.trials.size()==1U);
            const auto& row=refitRun->search.screen.trials.front();
            qInfo("V3_TONAL_SHAPE_NATIVE claims=1 measured=%d admitted=%d verified=%d Jbalanced=%.12g",
                row.measured?1:0,row.admissible?1:0,refitRun->host_verified_proposal_ready()?1:0,
                row.balanced_target.value_or(std::numeric_limits<double>::quiet_NaN()));
            if(!row.admissible)QVERIFY(!refitRun->host_verified_proposal_ready()&&refitRun->fresh_attempts==0U);
        }else qInfo("V3_TONAL_SHAPE_NATIVE claims=0 unchanged=1");

        canonical::MixedOrdinarySeedStream stream;
        unsigned serial=0U;
        const auto allocator=[&]{
            core::Uuid::Bytes bytes{};bytes[0]=0xfb;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(++serial);return core::Uuid{bytes};
        };
        QVERIFY(canonical::insert_v2_mbeq_seed(seedRequest,stream,*fixed,amount,allocator));
        QVERIFY(stream.mbeq_audit.state==canonical::MbeqSeedState::inserted&&stream.mbeq_audit.stream_index==0U);
        QCOMPARE(stream.entries.size(),std::size_t{1});
        QCOMPARE(stream.additive,std::size_t{1});
        QCOMPARE(serial,33U);
        QVERIFY(canonical::valid_host_seed_output(seedRequest,stream));
        const auto& candidate=*stream.entries.front().candidate;
        const auto job=canonical::NativeDraftJob::recreate(*base,candidate,owners);
        QVERIFY(job);
        std::string refusal;
        const auto observed=canonical::qualify_native_draft(*job,owners,*pair.value(),*fixed,spec,
            generation,amount,requested,0.0,true,nullptr,canonical::QualificationPass::candidate,&refusal);
        QVERIFY2(observed,refusal.c_str());
        QVERIFY(observed->target.valid_measured()&&observed->proximity.canonical_population_current);
        QVERIFY(observed->candidate_identity==candidate.candidate_identity&&!observed->authorizes_apply());
        const auto baseCost=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,amount,gate.corrective);
        QVERIFY(baseCost.valid_measured());
        qInfo("MBEQ real candidate: fixed_J=%.12g candidate_J=%.12g strict=%d",
            *baseCost.j_target,*observed->target.j_target,observed->admissible_diagnostic());
        if(observed->admissible_diagnostic()){
            const auto total=canonical::canonical_diagnostic_total(*base,candidate,candidate,*observed,*fixed,stream.anchors.front());
            QVERIFY(total&&total->delta.mbeq&&total->delta.bands==stream.mbeq_audit.active_bands);
        }
        // Complete the same host search with one actual MBEQ seed,
        // measured IDIR and independent fresh replay. This intentionally
        // does not claim Product publication or full mixed-pool victory.
        const auto engine=canonical::resolve_engine("V2",1U,canonical::EngineScope::qualification);
        QVERIFY(engine);
        const auto full=canonical::run_native_search_experiment(*base,stream.entries,owners,*pair.value(),*fixed,
            spec,generation,amount,requested,0.0,true,budget,allow,
            [&](const canonical::CandidateDraft& selected){return stream.anchor_for(selected);},
            nullptr,nullptr,nullptr,*engine);
        QVERIFY(full);
        QVERIFY(full->host_summary().reconciled());
        QVERIFY(full->host_verified_proposal_ready());
        QCOMPARE(full->fresh_attempts,std::size_t{1});
        QVERIFY(full->fresh&&full->fresh->conformance().native_numerical_evidence_passed());
        QVERIFY(full->selected_candidate&&full->total&&full->total->delta.mbeq);
        QVERIFY(full->total_attempts()<=budget.total_attempts&&!full->authorizes_apply());
        qInfo("MBEQ native full host route: attempts=%zu fresh PASS J=%.12g",
            full->total_attempts(),full->total->raw_target);
        // Actual PCM veto witness, not a forged observation: construct a
        // deliberately over-corrective positive bell (opposite direction
        // to the oracle), in addition to the useful fitted curve.
        // Then use a deterministic sweep of strict-veto strengths to
        // find a genuine rejected graph with a recoverable residual.
        // Every parent and every repair goes through the same native
        // evaluator; the witness does not alter runtime policy or gates.
        const auto measure=[&](const canonical::CandidateDraft& graph){
            const auto candidateJob=canonical::NativeDraftJob::recreate(*base,graph,owners);
            if(!candidateJob)return std::optional<canonical::NativeDraftQualification>{};
            return canonical::qualify_native_draft(*candidateJob,owners,*pair.value(),*fixed,spec,
                generation,amount,requested,0.0,true,nullptr,canonical::QualificationPass::candidate);
        };
        bool observedVeto=false,recoveredVeto=false;
        std::size_t parentCalls=0U,repairCalls=0U;
        // A broad erroneous boost across the high-bass band can violate
        // protected cells. Use only bounded typed stereo bell parameters
        // with fresh owner IDs; preserve the positive reference witness.
        for(double gain:{1.0,2.0,3.0}){
            if(recoveredVeto)break;
            auto bands=adaptive->parameters.bands();
            const auto extra=mb::payload({uuid("be000000-0000-4000-8000-000000000791"),350.0,gain,1.4});
            QVERIFY(extra);bands.push_back(*extra.value());
            const auto exaggerated=dsp::MultiBandEqParameters::create(bands);QVERIFY(exaggerated);
            const auto bad=canonical::stage_v2_mbeq_seed(seedRequest,*exaggerated.value(),
                id("be000000-0000-4000-8000-000000000789"));
            QVERIFY(bad&&bad->entry.candidate);
            const std::vector<canonical::SeedStreamEntry> badStream{bad->entry};
            auto screened=canonical::screen_canonical_seeds(badStream,baseCost,1U,measure);
            ++parentCalls;QVERIFY(screened&&screened->trials.size()==1U);
            const auto& parent=screened->trials.front();
            QVERIFY(parent.measured&&parent.observation);
            if(parent.admissible||(parent.observation->peak_pass&&parent.observation->protected_pass&&parent.observation->stereo_pass))continue;
            observedVeto=true;
            const auto repaired=canonical::evaluate_mbeq_repairs(*base,badStream,*screened,baseCost,
                48000,allow,requested,2U,measure);
            QVERIFY(repaired&&repaired->attempts.size()<=2U);
            repairCalls+=repaired->attempts.size();
            for(const auto& item:repaired->attempts){
                QVERIFY(item.trial.measured&&item.trial.observation);
                qInfo("MBEQ actual veto repair: parent gain=%.3g fraction=%.3g strict=%d",
                    gain,item.proposal.strength,item.trial.admissible);
            }
            if(repaired->winner){
                const auto& best=repaired->attempts[*repaired->winner];
                QVERIFY(repaired->evidence&&repaired->evidence->admissible_diagnostic());
                QVERIFY(repaired->evidence->candidate_identity==best.proposal.draft.candidate_identity);
                recoveredVeto=true;
            }
        }
        // Record the bounded real witness honestly; a failed strict gate
        // is not a test failure just because backoff cannot rescue it.
        qInfo("MBEQ actual repair witness: parent_calls=%zu repair_calls=%zu veto=%d recovered=%d",
            parentCalls,repairCalls,observedVeto,recoveredVeto);



    }
    void canonicalM20PredictorUsesNativePsdAndScalarDefinitions() {
        // A protected cell's native interval is not a weighted average.
        // Predicted excursions beyond it add a separate proxy penalty.
        a::m11_frozen::ProtectedComponent guard;
        guard.required_in_frozen_k=true;guard.protected_by_m11_mask=true;guard.exact_current=true;
        guard.frozen_deadband=0.5;
        canonical::TonalPredictionCell guarded{0U,0U,0.0,0.0,1.0,1.0,guard};
        const auto inside=canonical::predictive_tonal_guard_excess(guarded,0.25);
        const auto outside=canonical::predictive_tonal_guard_excess(guarded,0.75);
        QVERIFY(inside&&outside);QCOMPARE(*inside,0.0);QCOMPARE(*outside,0.25);
        canonical::PredictedM20Tonal proxy;proxy.t01_db={0.75};
        const std::array<canonical::TonalPredictionCell,1> guardedCells{guarded};
        const auto guardedLoss=canonical::predictive_tonal_loss(guardedCells,proxy);
        const auto maxExcess=canonical::predictive_tonal_max_guard_excess(guardedCells,proxy);
        QVERIFY(maxExcess);QCOMPARE(*maxExcess,0.25);
        auto insideProxy=proxy;insideProxy.t01_db={0.25};
        const auto safeExcess=canonical::predictive_tonal_max_guard_excess(guardedCells,insideProxy);
        QVERIFY(safeExcess);QCOMPARE(*safeExcess,0.0);

        guarded.guard.reset();
        const std::array<canonical::TonalPredictionCell,1> plainCells{guarded};
        const auto plainLoss=canonical::predictive_tonal_loss(plainCells,proxy);
        QVERIFY(guardedLoss&&plainLoss);
        QVERIFY(std::abs(*guardedLoss-*plainLoss-1.0)<1e-12);

        const auto geometry=analysis::native_tonal_frame_geometry(48000U);QVERIFY(geometry);
        const auto common=analysis::native_tonal_measurement_bandwidth(48000U);QVERIFY(common);
        analysis::TonalStereoAnalysisResult source;
        source.sample_rate_hz=48000;source.channel_count=2U;
        source.complete_spectral_windows=source.selected_spectral_windows=1U;
        source.spectrum_state=analysis::TonalStereoMetricState::AVAILABLE;
        source.mean_linear_psd.assign(static_cast<std::size_t>(geometry->fft/2U+1U),1e-6);
        source.primary_bands_1_12=analysis::native_tonal_fractional_grid(48000U,12);
        std::vector<a::m05m06_real::T01ConfiguredBand> grid;
        for(const auto& b:source.primary_bands_1_12)
            if(b.fully_supported&&b.low_hz>=common->low_hz&&b.high_hz<=common->high_hz)
                grid.push_back({b.band_index,b.low_hz,b.center_hz,b.high_hz});
        QVERIFY(!grid.empty());
        const a::m05m06_real::CommonTonalBandwidth interval{common->low_hz,common->high_hz};
        const auto fixed=canonical::predict_m20_tonal(source,interval,1e-15,grid);
        QVERIFY(fixed&&fixed->t01_db.size()==grid.size());
        for(const auto& scalar:fixed->t02_t06)QVERIFY(scalar.has_value());
        QVERIFY(std::abs(*fixed->t02_t06[0])<1e-8);
        QVERIFY(std::abs(*fixed->t02_t06[4])<1e-8);
        double fractions=0.0;
        for(const auto& z:fixed->t01_db){QVERIFY(z);fractions+=std::pow(10.0,*z/10.0);}
        QVERIFY(std::abs(fractions-1.0)<1e-10);
        const auto id=uuid("be000000-0000-4000-8000-000000000604");
        const auto band=dsp::EqBandParameters::create(id,true,dsp::EqFilterType::HIGH_SHELF,
            dsp::EqRouting::STEREO,dsp::ShelfPayload{4000.0,3.0,0.5});QVERIFY(band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
        const auto boosted=canonical::predict_m20_tonal(source,interval,1e-15,grid,eq.value());
        QVERIFY(boosted&&boosted->common_energy>fixed->common_energy);
        QVERIFY(boosted->t02_t06[1]&&*boosted->t02_t06[1]>*fixed->t02_t06[1]);
        QVERIFY(boosted->t02_t06[0]&&*boosted->t02_t06[0]>*fixed->t02_t06[0]);
        const auto unchanged=canonical::predict_m20_tonal(source,interval,1e-15,grid,eq.value(),eq.value());
        QVERIFY(unchanged);
        QVERIFY(unchanged->t01_db==fixed->t01_db);
        QCOMPARE(unchanged->common_energy,fixed->common_energy);
        QVERIFY(unchanged->t02_t06==fixed->t02_t06);
        const auto removed=canonical::predict_m20_tonal(source,interval,1e-15,grid,nullptr,eq.value());
        QVERIFY(removed&&removed->common_energy<fixed->common_energy);
        QVERIFY(removed->t02_t06[1]&&*removed->t02_t06[1]<*fixed->t02_t06[1]);
        const auto side=dsp::EqBandParameters::create(id,true,dsp::EqFilterType::HIGH_SHELF,
            dsp::EqRouting::SIDE,dsp::ShelfPayload{4000.0,3.0,0.5});QVERIFY(side);
        const auto sideEq=dsp::ParametricEqParameters::create({*side.value()});QVERIFY(sideEq);
        QVERIFY(!canonical::predict_m20_tonal(source,interval,1e-15,grid,sideEq.value()));
        QCOMPARE(source.mean_linear_psd.front(),1e-6); // source immutable
    }
    void canonicalM20PriorityUsesMeasuredBandOverlap() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto lowId=uuid("be000000-0000-4000-8000-000000000602");
        const auto highId=uuid("be000000-0000-4000-8000-000000000603");
        const auto low=dsp::EqBandParameters::create(lowId,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{125.0,1.0,0.707});
        const auto high=dsp::EqBandParameters::create(highId,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{4000.0,1.0,0.707});
        QVERIFY(low&&high);
        const auto eq=dsp::ParametricEqParameters::create({*low.value(),*high.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> requests{{
            {canonical::Slot::peq,edit.instance,F::gain_db,lowId,{},{}},
            {canonical::Slot::peq,edit.instance,F::gain_db,highId,{},{}}}};
        const auto inventory=canonical::coordinate_inventory(*base,*center,requests,48000);QVERIFY(inventory);
        const std::array<canonical::M20LocatedLoss,2> highLoss{{{125.0,0.1},{4000.0,2.0}}};
        const std::array<canonical::M20LocatedLoss,2> lowLoss{{{125.0,2.0},{4000.0,0.1}}};
        const auto highFirst=canonical::m20_tonal_probe_order(*center,*inventory,highLoss);
        const auto lowFirst=canonical::m20_tonal_probe_order(*center,*inventory,lowLoss);
        QVERIFY(highFirst.size()==2U&&highFirst.front()==1U);
        QVERIFY(lowFirst.size()==2U&&lowFirst.front()==0U);
        bool used=false;
        QVERIFY(canonical::m20_tonal_probe_order(*center,*inventory,highLoss,canonical::Slot::peq,&used)==highFirst&&used);
        QVERIFY(canonical::m20_tonal_probe_order(*center,*inventory,{},canonical::Slot::peq,&used)==lowFirst&&!used);
        const std::array<canonical::M20LocatedLoss,2> signedLoss{{
            {125.0,2.0,dsp::EqRouting::STEREO,1.0},{4000.0,2.0,dsp::EqRouting::STEREO,-1.0}}};
        const auto vector=canonical::m20_tonal_vector_pair(*base,*center,*inventory,signedLoss,0.125,{});
        QCOMPARE(vector.size(),std::size_t{2});
        const auto lowPlus=canonical::bind_coordinate(vector[0],requests[0],48000);
        const auto highPlus=canonical::bind_coordinate(vector[0],requests[1],48000);
        const auto lowMinus=canonical::bind_coordinate(vector[1],requests[0],48000);
        const auto highMinus=canonical::bind_coordinate(vector[1],requests[1],48000);
        QVERIFY(lowPlus&&highPlus&&lowMinus&&highMinus);
        QVERIFY(lowPlus->initial_physical>1.0&&highPlus->initial_physical<1.0);
        QVERIFY(lowMinus->initial_physical<1.0&&highMinus->initial_physical>1.0);
        const std::vector<a::m10_frozen::ExactCacheBytes> seenVector{vector[0].candidate_identity};
        const auto remainingVector=canonical::m20_tonal_vector_pair(*base,*center,*inventory,signedLoss,0.125,seenVector);
        QCOMPARE(remainingVector.size(),std::size_t{1});
        QVERIFY(remainingVector.front().candidate_identity==vector[1].candidate_identity);
        QVERIFY(canonical::m20_tonal_vector_pair(*base,*center,*inventory,highLoss,0.125,{}).empty());
        // Same spatial preference for dynamic EQ, not a dynamic gain model.
        dsp::DynamicEqBandSpec lowSpec;lowSpec.band_id=lowId;
        lowSpec.shape=dsp::DynamicEqBellShape{125.0,0.707};lowSpec.control.range_db=-2.0;
        auto highSpec=lowSpec;highSpec.band_id=highId;highSpec.shape=dsp::DynamicEqBellShape{4000.0,0.707};
        const auto lowDeq=dsp::DynamicEqBandParameters::create(lowSpec);
        const auto highDeq=dsp::DynamicEqBandParameters::create(highSpec);
        QVERIFY(lowDeq&&highDeq);
        const auto deq=dsp::DynamicEqParameters::create({*lowDeq.value(),*highDeq.value()});QVERIFY(deq);
        const canonical::SlotEdit deqEdit{canonical::Slot::dynamic_eq,base->bindings[2].instance_id,*deq.value(),false};
        const auto deqCenter=canonical::draft(*base,std::span<const canonical::SlotEdit>{&deqEdit,1});QVERIFY(deqCenter);
        const std::array<canonical::CoordinateRequest,2> deqRequests{{
            {canonical::Slot::dynamic_eq,deqEdit.instance,F::range_db,lowId,{},{}},
            {canonical::Slot::dynamic_eq,deqEdit.instance,F::range_db,highId,{},{}}}};
        const auto deqInventory=canonical::coordinate_inventory(*base,*deqCenter,deqRequests,48000);QVERIFY(deqInventory);
        const auto deqHigh=canonical::m20_tonal_probe_order(*deqCenter,*deqInventory,highLoss,canonical::Slot::dynamic_eq,&used);
        QVERIFY(deqHigh.size()==2U&&deqHigh.front()==1U&&used);
        const auto deqLow=canonical::m20_tonal_probe_order(*deqCenter,*deqInventory,lowLoss,canonical::Slot::dynamic_eq,&used);
        QVERIFY(deqLow.size()==2U&&deqLow.front()==0U&&used);
        // Same-frequency losses in different routes are not interchangeable.
        const auto sideBand=dsp::EqBandParameters::create(highId,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::SIDE,dsp::BellPayload{125.0,1.0,0.707});
        QVERIFY(sideBand);
        const auto routedEq=dsp::ParametricEqParameters::create({*low.value(),*sideBand.value()});QVERIFY(routedEq);
        const canonical::SlotEdit routedEdit{canonical::Slot::peq,edit.instance,*routedEq.value(),false};
        const auto routedCenter=canonical::draft(*base,std::span<const canonical::SlotEdit>{&routedEdit,1});QVERIFY(routedCenter);
        const auto routedInventory=canonical::coordinate_inventory(*base,*routedCenter,requests,48000);QVERIFY(routedInventory);
        const std::array<canonical::M20LocatedLoss,1> sideLoss{{{125.0,2.0,dsp::EqRouting::SIDE}}};
        const auto sideFirst=canonical::m20_tonal_probe_order(*routedCenter,*routedInventory,sideLoss,canonical::Slot::peq,&used);
        QVERIFY(sideFirst.size()==2U&&sideFirst.front()==1U&&used);
        const auto tonalFirst=canonical::m20_tonal_probe_order(*routedCenter,*routedInventory,lowLoss,canonical::Slot::peq,&used);
        QVERIFY(tonalFirst.size()==2U&&tonalFirst.front()==0U&&used);
        const std::array<canonical::M20LocatedLoss,2> mixedLoss{{
            {125.0,0.1,dsp::EqRouting::STEREO},{125.0,20.0,dsp::EqRouting::SIDE}}};
        const auto mixed=canonical::m20_tonal_probe_order(*routedCenter,*routedInventory,mixedLoss,canonical::Slot::peq,&used);
        QVERIFY(mixed.size()==2U&&mixed.front()==1U&&used);
        const auto focused=canonical::m20_domain_probe_order(*routedCenter,*routedInventory,mixedLoss,canonical::Slot::peq,0U,&used);
        QVERIFY(focused.size()==2U&&focused.front()==0U&&used);
        QVERIFY(canonical::m20_domain_probe_order(*routedCenter,*routedInventory,mixedLoss,canonical::Slot::peq,2U,&used)==mixed&&used);
        QVERIFY(canonical::m20_domain_probe_order(*routedCenter,*routedInventory,sideLoss,canonical::Slot::peq,0U,&used)==sideFirst&&used);
        QVERIFY(canonical::m20_domain_probe_order(*routedCenter,*routedInventory,mixedLoss,canonical::Slot::peq,std::nullopt,&used)==mixed&&used);
        canonical::PairCursor cursor;
        const auto pair=canonical::next_slot_pair(*base,*center,*inventory,canonical::Slot::peq,
            0.125,cursor,{},highFirst);
        QVERIFY(pair&&pair->coordinate_index==std::optional<std::size_t>{1U}&&pair->drafts.size()==2U);
        const std::array<std::size_t,2> invalid{1U,1U};
        QVERIFY(!canonical::next_slot_pair(*base,*center,*inventory,canonical::Slot::peq,0.125,cursor,{},invalid));
    }
    void canonicalPairCursorRotatesWithinSpectralSlot() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto bandId=uuid("be000000-0000-4000-8000-000000000601");
        const auto band=dsp::EqBandParameters::create(bandId,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,1.0,0.707});
        QVERIFY(band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> requests{{
            {canonical::Slot::peq,edit.instance,F::q,bandId,{},{}},
            {canonical::Slot::peq,edit.instance,F::gain_db,bandId,{},{}}}};
        const auto inventory=canonical::coordinate_inventory(*base,*center,requests,48000);QVERIFY(inventory);
        canonical::PairCursor cursor;
        const auto first=canonical::next_slot_pair(*base,*center,*inventory,canonical::Slot::peq,0.125,cursor,{});
        QVERIFY(first&&first->coordinate_index==std::optional<std::size_t>{1U}&&first->drafts.size()==2U);
        const auto second=canonical::next_slot_pair(*base,*center,*inventory,canonical::Slot::peq,0.125,cursor,{});
        QVERIFY(second&&second->coordinate_index==std::optional<std::size_t>{0U}&&second->drafts.size()==2U);
        for(const auto& trial:first->drafts) {
            const auto& actual=std::get<dsp::BellPayload>(
                std::get<dsp::ParametricEqParameters>(trial.bindings[1].parameters).bands()[0].payload());
            QCOMPARE(actual.q,0.707);
        }
    }
    void canonicalIdirComparisonUsesIndependentCenters() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto eval=[](const canonical::CandidateDraft& trial) {
            const auto gain=std::get<dsp::GainParameters>(trial.bindings[0].parameters).gain_db();
            const auto delta=gain-4.5;
            return std::optional{canonical_scheduler_fixture_evidence(trial,delta*delta)};
        };
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;
        const auto first=canonical::compare_idir_schedules(*base,*center,*eval(*center),
            canonical_loudness_cost(20.25),*inventory,policy,eval);
        const auto reversed=canonical::compare_idir_schedules(*base,*center,*eval(*center),
            canonical_loudness_cost(20.25),*inventory,policy,eval,true);
        QVERIFY(first&&reversed&&first->same_attempt_count);
        QVERIFY(first->whole_block_elapsed_us>=0&&first->coordinate_pair_elapsed_us>=0);
        QVERIFY(reversed->whole_block_elapsed_us>=0&&reversed->coordinate_pair_elapsed_us>=0);
        QVERIFY(first->whole_block.ledger.attempts.front().center_identity==center->candidate_identity);
        QVERIFY(first->coordinate_pair.ledger.attempts.front().center_identity==center->candidate_identity);
        QVERIFY(first->whole_block.incumbent.candidate_identity==reversed->whole_block.incumbent.candidate_identity);
        QVERIFY(first->coordinate_pair.incumbent.candidate_identity==reversed->coordinate_pair.incumbent.candidate_identity);
        QVERIFY(!first->authorizes_apply());
    }
    void canonicalJoinedIdirMatchesSerialCenterAndBudget() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto eval=[](const canonical::CandidateDraft& trial){
            const auto gain=std::get<dsp::GainParameters>(trial.bindings[0].parameters).gain_db();
            const auto delta=gain-4.5;
            return std::optional{canonical_scheduler_fixture_evidence(trial,delta*delta)};
        };
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;
        policy.coordinate_pair_blocks=true;
        const auto serial=canonical::run_idir_experiment(*base,*center,*eval(*center),
            canonical_loudness_cost(20.25),*inventory,policy,eval);
        QVERIFY(serial&&serial->ledger.attempts.size()==2U);
        for(const bool memoryAllowed:{true,false}){
            canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
            canonical::SeedParallelContext ctx{runtime,{},[memoryAllowed]{
                const auto now=canonical::SeedBatchRuntime::Clock::now();
                const auto capacity=memoryAllowed?1024U:1U;
                return std::optional{canonical::SeedBatchRuntime::Sample{now,{capacity,capacity},{0U,0U},true}};
            }};
            std::atomic<unsigned> calls{0U};
            const canonical::IDIRBatchEvaluator batch=[&](std::span<const canonical::CandidateDraft> drafts){
                return canonical::evaluate_joined_idir_batch(drafts,[&](const canonical::CandidateDraft& trial){
                    calls.fetch_add(1U,std::memory_order_relaxed);return eval(trial);
                },ctx);
            };
            const auto joined=canonical::run_idir_experiment(*base,*center,*eval(*center),
                canonical_loudness_cost(20.25),*inventory,policy,eval,nullptr,{},nullptr,nullptr,{},batch);
            QVERIFY(joined&&joined->ledger.reconciled()&&runtime.clean());
            QCOMPARE(calls.load(),2U);
            QCOMPARE(joined->ledger.joined_attempts,std::size_t{2});
            QCOMPARE(joined->ledger.companion_completed,memoryAllowed?std::size_t{1}:std::size_t{0});
            QVERIFY(joined->incumbent.candidate_identity==serial->incumbent.candidate_identity);
            for(std::size_t i=0;i<2U;++i){
                QVERIFY(joined->ledger.attempts[i].trial_identity==serial->ledger.attempts[i].trial_identity);
                QCOMPARE(joined->ledger.attempts[i].accepted,serial->ledger.attempts[i].accepted);
            }
        }
    }
    void canonicalIdirPairScheduleReportsBoundedSweep() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        canonical::IDIRPolicy policy;policy.max_passes=1U;policy.coordinate_pair_blocks=true;
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,1.0),canonical_loudness_cost(4.0),*inventory,policy,
            [](const canonical::CandidateDraft& trial){
                return std::optional{canonical_scheduler_fixture_evidence(trial,2.0)};
            });
        QVERIFY(result&&result->ledger.stop==canonical::IDIRStop::pass_limit);
        QCOMPARE(result->ledger.accepted_count(),std::size_t{0});
        QVERIFY(result->incumbent.candidate_identity==center->candidate_identity);
    }
    void canonicalIdirComparisonCancellationDiscardsPartialArm() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        std::atomic<bool> cancellation{false};
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;
        std::size_t calls=0;
        const auto result=canonical::compare_idir_schedules(*base,*center,
            canonical_scheduler_fixture_evidence(*center,1.0),canonical_loudness_cost(4.0),*inventory,policy,
            [&](const canonical::CandidateDraft& trial) {
                if(++calls==3U)cancellation.store(true,std::memory_order_release);
                return std::optional{canonical_scheduler_fixture_evidence(trial,0.5)};
            },false,&cancellation);
        QVERIFY(!result);QCOMPARE(calls,std::size_t{3});
    }
    void canonicalComponentFrequencyRequiresExactGrid() {
        a::m11_frozen::NativeFixedPopulation fixed;
        fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
        fixed.measured_fixed.resize(a::m07_frozen::kBindings.size());
        const auto& binding=a::m07_frozen::kBindings[15];
        auto& slot=fixed.measured_fixed[15];
        slot.binding_id=std::string(binding.binding_id);slot.source_feature_id=std::string(binding.source_feature_id);
        slot.exact_feature_dependency="fixture";slot.feature_authority_attested=true;
        slot.configured.resize(1U);slot.configured[0].candidate_native.selector="0";
        const a::NativeComponentPriority cell{15U,0U,"0",-1.0,2.0};
        QVERIFY(!a::locate_native_residual_frequency(fixed,cell));
        auto carrier=std::make_shared<a::NativeSpectralSeedCarrier>();
        carrier->grid.push_back({0,970.0,1030.0});
        fixed.measured_fixed_spectral_energy=carrier;
        const auto hz=a::locate_native_residual_frequency(fixed,cell);QVERIFY(hz);
        QCOMPARE(hz->center_hz,1000.0);
        auto wrong=cell;wrong.selector="1";
        QVERIFY(!a::locate_native_residual_frequency(fixed,wrong));
        wrong=cell;wrong.component_index=1U;
        QVERIFY(!a::locate_native_residual_frequency(fixed,wrong));
        carrier->grid[0].low_hz=1100.0;
        QVERIFY(!a::locate_native_residual_frequency(fixed,cell));
    }
    void canonicalPairScheduleCannotSpendPartialBudget() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        canonical::IDIRPolicy policy;policy.coordinate_pair_blocks=true;policy.balanced_residual_priority=true;
        policy.max_attempts=1U;
        std::size_t calls=0;
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,1.0),canonical_loudness_cost(4.0),*inventory,policy,
            [&](const canonical::CandidateDraft& trial){
                ++calls;return std::optional{canonical_scheduler_fixture_evidence(trial,0.0)};
            });
        QVERIFY(result&&result->ledger.stop==canonical::IDIRStop::budget_exhausted);
        QCOMPARE(calls,std::size_t{0});
        QVERIFY(result->incumbent.candidate_identity==center->candidate_identity);
    }
    void canonicalPairScheduleCanUseSmallSpectralBudget() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto bandId=uuid("be000000-0000-4000-8000-000000000602");
        const auto band=dsp::EqBandParameters::create(bandId,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,1.0,0.707});
        QVERIFY(band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> requests{{
            {canonical::Slot::peq,edit.instance,F::q,bandId,{},{}},
            {canonical::Slot::peq,edit.instance,F::gain_db,bandId,{},{}}}};
        const auto inventory=canonical::coordinate_inventory(*base,*center,requests,48000);QVERIFY(inventory);
        const auto evidence=[](const canonical::CandidateDraft& trial) {
            const auto& bell=std::get<dsp::BellPayload>(
                std::get<dsp::ParametricEqParameters>(trial.bindings[1].parameters).bands()[0].payload());
            const double delta=bell.gain_db-1.75;
            auto e=canonical_scheduler_fixture_evidence(trial,delta*delta);
            e.target.domain_loss[0]=e.target.domain_loss[3];e.target.domain_loss[3].reset();
            e.target.effective_coverage[0]=1.0;e.target.effective_coverage[3].reset();
            e.residuals[0]=e.residuals[24];e.residuals[24]={};
            return std::optional{e};
        };
        auto fixed=evidence(*center)->target;
        fixed.j_target=4.0;fixed.domain_loss[0]=4.0;
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;
        const auto compared=canonical::compare_idir_schedules(*base,*center,*evidence(*center),
            fixed,*inventory,policy,evidence);
        QVERIFY(compared&&!compared->same_attempt_count);
        QCOMPARE(compared->whole_block.ledger.attempts.size(),std::size_t{0});
        QCOMPARE(compared->coordinate_pair.ledger.attempts.size(),std::size_t{2});
        QCOMPARE(compared->coordinate_pair.ledger.accepted_count(),std::size_t{1});
        QCOMPARE(compared->coordinate_pair.score.balanced_target,0.0);
    }
    void canonicalComponentResidualZeroLossMassRetained() {
        a::BindingResiduals residuals{};
        auto fixed=canonical_loudness_cost(8.0),current=canonical_loudness_cost(2.0);
        residuals[24].residual_mass=1.0;residuals[24].weighted_loss=2.0;
        std::vector<a::NativeComponentResidual> components{
            {24U,0U,"a",0.0,0.5,0.0},{24U,1U,"b",2.0,0.5,2.0}};
        const auto ranked=a::rank_native_component_residuals(components,residuals,fixed,current);
        QVERIFY(ranked&&ranked->size()==1U);
        QCOMPARE(ranked->front().contribution,2.0);
        components.erase(components.begin());
        QVERIFY(!a::rank_native_component_residuals(components,residuals,fixed,current));
    }
    void canonicalSpectralCoordinatePriorityIsStable() {
        using F=a::m09_frozen::NativeField;
        QVERIFY(canonical::coordinate_probe_rank(F::range_db)<canonical::coordinate_probe_rank(F::threshold_dbfs));
        QVERIFY(canonical::coordinate_probe_rank(F::threshold_dbfs)<canonical::coordinate_probe_rank(F::frequency_hz));
        QVERIFY(canonical::coordinate_probe_rank(F::gain_db)<canonical::coordinate_probe_rank(F::q));
        QVERIFY(canonical::coordinate_probe_rank(F::p2_drive_db)<canonical::coordinate_probe_rank(F::p2_ceiling_db_tp));
    }
    void canonicalOptionalP2DoesNotInventTerminal() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        QVERIFY(base->inventory.usable()&&!base->inventory.has_p2());
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto gain=canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::input_gain,allow);
        QVERIFY(gain);
        QVERIFY(!canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::p2_drive,allow));
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&*gain,1});
        QVERIFY(center&&center->bindings.size()==6U);
        const canonical::CoordinateRequest unavailable{canonical::Slot::p2,base->bindings[0].instance_id,
            a::m09_frozen::NativeField::p2_drive_db,{},{},{}};
        QVERIFY(!canonical::bind_coordinate(*center,unavailable,48000));
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const std::array<double,1> u{0.75};
        const auto decoded=canonical::decode_coordinates(*base,*center,*inventory,u);
        QVERIFY(decoded&&decoded->bindings.size()==6U);
        QCOMPARE(std::get<dsp::GainParameters>(decoded->bindings[0].parameters).gain_db(),3.0);
    }
    void canonicalOptionalP2SeedStreamPreservesAvailability() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
        m09::NativeFamilySeedBank bank;
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),2.0,-3.0,false,false};
        m09::AbstractFamilyChoice ordinary;ordinary.loudness=m09::LoudnessMode::gain;
        auto limited=ordinary;limited.loudness=m09::LoudnessMode::gain_with_terminal_limiter;
        const std::array<canonical::SeedRequest,3> requests{{
            {ordinary,canonical::GainDestination::input_gain},{ordinary,canonical::GainDestination::p2_drive},
            {limited,canonical::GainDestination::input_gain}}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto stream=canonical::canonical_seed_stream(*base,bank,requests,allow,3U);
        QVERIFY(stream&&stream->size()==3U);
        QVERIFY((*stream)[0].disposition==canonical::SeedDisposition::ready);
        QVERIFY((*stream)[0].candidate&&(*stream)[0].candidate->bindings.size()==6U);
        QVERIFY((*stream)[1].disposition==canonical::SeedDisposition::not_available);
        QVERIFY((*stream)[2].disposition==canonical::SeedDisposition::not_available);
    }
    void canonicalOptionalP2PresenceIsImmutable() {
        const auto six=canonical_fixture(false),seven=canonical_fixture();QVERIFY(six&&seven);
        const auto draftSix=canonical_gain_fixture_draft(*six,3.0),draftSeven=canonical_gain_fixture_draft(*seven,3.0);
        QVERIFY(draftSix&&draftSeven);
        QVERIFY(!canonical::exact_draft_current(*six,*draftSeven,six->chain,six->bindings));
        QVERIFY(!canonical::exact_draft_current(*seven,*draftSix,seven->chain,seven->bindings));
        QVERIFY(!canonical::exact_draft_current(*six,*draftSix,seven->chain,seven->bindings));
    }
    void canonicalDirectEndpointAuthorityIsDomainScoped() {
        canonical::SeedPermissions all;
        all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const std::array<std::array<bool,7>,4> expected{{
            {false,true,true,false,false,false,false},
            {false,false,true,true,true,false,false},
            {false,true,false,false,false,true,false},
            {true,false,false,false,false,false,true}}};
        for(std::size_t d=0;d<4;++d){
            std::array<bool,4> mask{};mask[d]=true;
            const auto limited=canonical::direct_endpoint_permissions(all,mask);
            QVERIFY(limited.allow_payload_change==expected[d]);
            QVERIFY(limited.allow_activation==expected[d]);
            QVERIFY(limited.allow_ordinary_additions);
        }
        const auto joint=canonical::direct_endpoint_permissions(all,{true,true,true,true});
        QVERIFY(joint.allow_payload_change==all.allow_payload_change);
        QVERIFY(joint.allow_activation==all.allow_activation);
        all.allow_payload_change[6]=false;all.allow_activation[0]=false;
        const auto loudness=canonical::direct_endpoint_permissions(all,{false,false,false,true});
        QVERIFY(!loudness.allow_payload_change[6]&&!loudness.allow_activation[0]);
        QVERIFY(loudness.allow_activation[6]&&loudness.allow_payload_change[0]);
    }
    void canonicalLegacyFiveRoleGraphTranslatesAndRendersExactly() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto registry=a::freeze_native_automatch_execution_registry(base->registry);
        QVERIFY(registry&&*registry);
        const auto tonal=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000801"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        const auto side=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000802"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2200.0,0.75,0.707});
        QVERIFY(tonal&&side);
        const auto peq=dsp::ParametricEqParameters::create({*tonal.value()});
        const auto sideEq=dsp::ParametricEqParameters::create({*side.value()});
        dsp::DynamicEqBandSpec spec;
        spec.band_id=uuid("be000000-0000-4000-8000-000000000803");
        spec.shape=dsp::DynamicEqBellShape{95.0,0.7};
        spec.control={0.0,1.0,-23.0,1.5,50.0,30.0,200.0};
        const auto band=dsp::DynamicEqBandParameters::create(spec);QVERIFY(band);
        const auto deq=dsp::DynamicEqParameters::create({*band.value()});
        const auto gain=dsp::GainParameters::create(3.0);
        const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,1.0,5);
        QVERIFY(peq&&sideEq&&deq&&gain&&p2);
        m09::AbstractFamilyChoice family;
        family.tonal_eq_prefix=1U;family.spectral_dynamic_eq_prefix=1U;
        family.stereo_side_eq_prefix=1U;family.loudness=m09::LoudnessMode::gain_with_terminal_limiter;
        const std::vector<m09::NativeRoleSeed> roles{
            {m09::IntentRole::tonal_eq,id("be000000-0000-4000-8000-000000000811"),uuid("be000000-0000-4000-8000-000000000821"),*peq.value()},
            {m09::IntentRole::spectral_dynamic_eq,id("be000000-0000-4000-8000-000000000812"),uuid("be000000-0000-4000-8000-000000000822"),*deq.value()},
            {m09::IntentRole::stereo_side_eq,id("be000000-0000-4000-8000-000000000813"),uuid("be000000-0000-4000-8000-000000000823"),*sideEq.value()},
            {m09::IntentRole::loudness_gain,id("be000000-0000-4000-8000-000000000814"),uuid("be000000-0000-4000-8000-000000000824"),*gain.value()},
            {m09::IntentRole::terminal_limiter,id("be000000-0000-4000-8000-000000000815"),uuid("be000000-0000-4000-8000-000000000825"),*p2.value()}};
        const auto legacy=m09::assemble_native_artistic_role_graph(**registry,family,roles,1U);
        QVERIFY(legacy);
        const std::array<dsp::ModuleInstanceId,5> newIds{
            id("be000000-0000-4000-8000-000000000831"),id("be000000-0000-4000-8000-000000000832"),
            id("be000000-0000-4000-8000-000000000833"),id("be000000-0000-4000-8000-000000000834"),
            id("be000000-0000-4000-8000-000000000835")};
        std::string bridgeDiagnostic;
        const auto bridge=canonical::stage_legacy_correction_as_ordinary(base->registry,base->chain,base->bindings,
            legacy->linked,legacy->bindings,newIds,{},&bridgeDiagnostic);
        QVERIFY2(bridge&&bridge->additions.size()==5U,bridgeDiagnostic.c_str());
        QVERIFY(bridgeDiagnostic.empty());
        auto duplicateIds=newIds;duplicateIds[1]=duplicateIds[0];
        QVERIFY(!canonical::stage_legacy_correction_as_ordinary(base->registry,base->chain,base->bindings,
            legacy->linked,legacy->bindings,duplicateIds,{},&bridgeDiagnostic));
        QVERIFY(bridgeDiagnostic=="ADDITIONS_INSTANCE_ID_COLLISION");
        const auto& staged=bridge->staged;
        for(std::size_t k=0;k<base->bindings.size();++k)QVERIFY(staged.bindings[k]==base->bindings[k]);
        for(std::size_t k=0;k<newIds.size();++k){
            const auto i=base->bindings.size()+k;
            QVERIFY(staged.chain.instances()[i].instance_id()==newIds[k]);
            QVERIFY(staged.bindings[i].parameters==legacy->bindings[k].parameters);
        }
        // Render both complete paths on the same short PREPARED fixture.
        // This isolates the bridge; musical optimizer/metric equivalence
        // is independently required by the full replay.
        const auto rate=core::SampleRate::create(44100);
        const auto block=core::FrameCount::create(1024);
        const auto frames=core::FrameCount::create(8192);
        QVERIFY(rate&&block&&frames);
        const auto fmt=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::STEREO_LR);QVERIFY(fmt);
        auto source=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());QVERIFY(source);
        for(std::size_t ch=0;ch<2U;++ch){
            const auto plane=source.value()->mutable_view().channel(ch);QVERIFY(plane);
            for(std::size_t i=0;i<plane.value()->size();++i)
                (*plane.value())[i]=0.28*std::sin(static_cast<double>(i)*(ch==0U?0.071:0.113));
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});QVERIFY(empty);
        const auto req=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(req);
        auto pcm=render::render_preview(*req.value(),*base->registry);QVERIFY(pcm);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*pcm.value()));
        const a::OfflineProductOwnerStamp stamp{1U,2U,3U,"source","prepared","reference","gold"};
        const auto oldJob=a::M10P2RealNativeProductJob::create_preserving_user_terminal(stamp,prepared,*registry,
            base->chain,base->bindings,legacy->linked,legacy->bindings,"bridge-fixture",*block.value(),true);
        QVERIFY(oldJob);
        const a::m10_frozen::P2NativeProductWorkerScope scope{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const auto newJob=canonical::NativeDraftJob::create_additions(*base,bridge->additions,scope);
        QVERIFY(newJob&&newJob->candidate().candidate_identity==staged.after_identity);
        const auto prior=oldJob.value()->execute(),next=newJob->execute();
        QVERIFY(prior&&next&&newJob->result_has_expected_scope(*next.value()));
        const auto cmp=canonical::compare_pcm(prior.value()->view(),next.value()->view());
        QVERIFY(cmp&&cmp->bit_identical());
        const auto measured=analysis::measure_true_peak_full_resource(next.value()->buffer());
        QVERIFY(measured&&measured.value()->global_linear_peak()<=std::pow(10.0,-1.0/20.0));
    }
    void canonicalOrdinaryP2InsertionUsesSameFamilyPermission() {
        auto missing=dsp::ModuleRegistry::create_dsp_package_v1();QVERIFY(missing);
        auto de=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*missing.value()));QVERIFY(de);
        auto ts=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*de.value()));QVERIFY(ts);
        QVERIFY(!canonical::ordinary_streaming_registry_complete(*ts.value()));
        auto complete=dsp::ModuleRegistry::with_streaming_true_peak_automatch(std::move(*ts.value()));QVERIFY(complete);
        QVERIFY(canonical::ordinary_streaming_registry_complete(*complete.value()));
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,2.0,5);
        QVERIFY(p2);
        const auto extra=id("be000000-0000-4000-8000-00000000071a");
        const std::vector<canonical::OrdinaryAddition> additions{
            {base->chain.instances().size(),extra,"rgsml.dsp.streaming-true-peak-limiter",*p2.value()}};
        const auto staged=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,additions);
        QVERIFY(staged);
        const canonical::CandidateDraft candidate{staged->registry,staged->chain,staged->bindings,
            staged->before_identity,staged->after_identity};
        canonical::SeedPermissions consent;
        consent.allow_payload_change.fill(true);
        consent.allow_activation.fill(true);
        QVERIFY(!canonical::product_delta_permitted(*base,candidate,consent));
        consent.allow_ordinary_additions=true;
        QVERIFY(canonical::product_delta_permitted(*base,candidate,consent));
        consent.allow_activation[6]=false;
        QVERIFY(!canonical::product_delta_permitted(*base,candidate,consent));
        consent.allow_activation[6]=true;
        consent.allow_payload_change[6]=false;
        QVERIFY(!canonical::product_delta_permitted(*base,candidate,consent));
        QVERIFY(!base->inventory.has_p2());
    }
    void canonicalSequentialAdditionPreservesPreviouslyAcceptedInstances() {
        const auto initial=canonical_fixture(false);QVERIFY(initial);
        const auto gain=dsp::GainParameters::create(2.0);
        const auto limiter=dsp::StreamingTruePeakLimiterParameters::create(-1.0,1.0,2);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(gain&&limiter&&transient);
        const auto gainId=id("be000000-0000-4000-8000-000000000721");
        const auto limiterId=id("be000000-0000-4000-8000-000000000722");
        const auto transientId=id("be000000-0000-4000-8000-000000000723");
        const auto gap=initial->chain.instances().size();
        const std::vector<canonical::OrdinaryAddition> first{
            {gap,gainId,"rgsml.dsp.gain",*gain.value()},
            {gap,limiterId,"rgsml.dsp.streaming-true-peak-limiter",*limiter.value()}};
        const auto accepted=canonical::stage_ordinary_additions(initial->registry,initial->chain,initial->bindings,first);
        QVERIFY(accepted);
        std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
        for(std::size_t k=0;k<6U;++k)primary[k]=initial->bindings[k].instance_id;
        primary[6]=limiterId;
        const auto fixed=canonical::capture_additive_baseline(initial->registry,accepted->chain,accepted->bindings,primary);
        QVERIFY(fixed&&fixed->inventory.has_p2());
        const std::vector<canonical::OrdinaryAddition> second{
            {fixed->chain.instances().size()-1U,transientId,"rgsml.dsp.transient-shaper",*transient.value()}};
        const auto staged=canonical::stage_ordinary_additions(fixed->registry,fixed->chain,fixed->bindings,second);
        QVERIFY(staged);
        const canonical::CandidateDraft candidate{staged->registry,staged->chain,staged->bindings,
            staged->before_identity,staged->after_identity};
        canonical::SeedPermissions all;
        all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const auto dynamics=canonical::direct_endpoint_permissions(all,{false,true,false,false});
        const auto loudness=canonical::direct_endpoint_permissions(all,{false,false,false,true});
        QVERIFY(canonical::product_delta_permitted(*fixed,candidate,dynamics));
        QVERIFY(!canonical::product_delta_permitted(*fixed,candidate,loudness));
        QVERIFY(!canonical::product_delta_permitted(*initial,candidate,dynamics));
        QCOMPARE(candidate.chain.instances().size(),fixed->chain.instances().size()+1U);
        QVERIFY(candidate.chain.instances().back().instance_id()==limiterId);
        QVERIFY(candidate.bindings.back()==fixed->bindings.back());
        QVERIFY(candidate.bindings[gap]==fixed->bindings[gap]);
        const auto rebuilt=canonical::reconstruct_ordinary_additions(fixed->registry,fixed->chain,fixed->bindings,
            candidate.chain,candidate.bindings);
        QVERIFY(rebuilt&&rebuilt->size()==1U&&rebuilt->front().instance==transientId);
        // The extra transient is active while its primary is bypassed.
        // Complexity must count the edited instance, not the primary slot.
        const auto expanded=canonical::capture_additive_baseline(fixed->registry,staged->chain,staged->bindings,primary);
        QVERIFY(expanded);
        const auto adjusted=dsp::TransientShaperParameters::create(2.0,-0.5);
        QVERIFY(adjusted);
        const canonical::SlotEdit edit{canonical::Slot::transient,transientId,*adjusted.value(),false};
        const auto refined=canonical::draft_by_instance(*expanded,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(refined);
        QVERIFY(canonical::product_delta_permitted(*expanded,*refined,dynamics));
        const auto complexity=canonical::delta_complexity(*expanded,*refined);
        QVERIFY(complexity);
        QCOMPARE(complexity->modules,1U);
        QCOMPARE(complexity->bands,0U);
        // Two active gain instances must not disable the entire coupled
        // refinement. Only the persisted primary participates in this block.
        const auto inventory=canonical::seed_strength_coordinates(*expanded,*refined,44100,all,{},true);
        QVERIFY(inventory);
        using Field=a::m09_frozen::NativeField;
        const auto target=std::find_if(inventory->bindings.begin(),inventory->bindings.end(),[&](const auto& bound){
            return bound.request.instance==transientId&&bound.request.field==Field::attack_amount_db;
        });
        QVERIFY(target!=inventory->bindings.end());
        const auto index=static_cast<std::size_t>(target-inventory->bindings.begin());
        const auto coupled=canonical::gain_coupled_proposals(*expanded,*refined,*inventory,index,0.05,{});
        QVERIFY(coupled&&!coupled->empty());
        for(const auto& trial:*coupled){
            QVERIFY(trial.bindings[0]!=refined->bindings[0]);
            QVERIFY(trial.bindings[gap]==refined->bindings[gap]);
            QVERIFY(trial.bindings.back()==refined->bindings.back());
            QVERIFY(canonical::product_delta_permitted(*expanded,trial,all));
        }
        auto tampered=candidate;tampered.bindings[gap].parameters=initial->bindings.front().parameters;
        QVERIFY(!canonical::product_delta_permitted(*fixed,tampered,dynamics));
        const std::vector<canonical::OrdinaryAddition> duplicate{
            {fixed->chain.instances().size(),transientId,"rgsml.dsp.streaming-true-peak-limiter",*limiter.value()}};
        QVERIFY(!canonical::stage_ordinary_additions(fixed->registry,fixed->chain,fixed->bindings,duplicate));
    }
    void canonicalMixedOrdinarySeedsShareCapAndImmutableIdentity() {
        namespace m=a::m09_frozen;
        using F=m::NativeField;
        const auto base=canonical_fixture(false);QVERIFY(base);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const std::array<bool,4> loudness{false,false,false,true};
        const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
        m::NativeFamilySeedBank bank;
        bank.gain=m::NativeLoudnessGainSeed{*gain.value(),2.0,-3.0,false,false};
        bank.owned_p2=m::default_native_owned_p2_seed(-1.0);QVERIFY(bank.owned_p2);
        unsigned issued=0U;
        m::NativeOwnerAllocations allocations([&]{
            core::Uuid::Bytes bytes{};bytes[0]=0xfa;bytes[15]=static_cast<std::uint8_t>(++issued);
            return core::Uuid{bytes};
        });
        canonical::SeedRequest simple;simple.family.loudness=m::LoudnessMode::gain;
        const auto added=canonical::ordinary_addition_family_seed(*base,bank,simple,all,allocations,{});
        QVERIFY(added&&added->chain.instances().size()==7U);
        const auto repeated=canonical::ordinary_addition_family_seed(*base,bank,simple,all,allocations,{});
        QVERIFY(repeated&&repeated->candidate_identity==added->candidate_identity);
        const auto anchor=canonical::ordinary_addition_inventory(*base,*added,48000,all,loudness,bank.owned_p2->policy);
        QVERIFY(anchor&&anchor->bindings.size()==1U);
        const auto& request=anchor->bindings.front().request;
        QVERIFY(request.instance==added->bindings.back().instance_id&&request.field==F::gain_db);
        const canonical::CoordinateRequest forbidden{canonical::Slot::input_gain,base->bindings.front().instance_id,F::gain_db,{},{},{}};
        QVERIFY(!canonical::search_coordinates(*base,*added,std::span<const canonical::CoordinateRequest>{&forbidden,1},48000,all));
        const auto pair=canonical::decode_coordinate_pair(*base,*added,*anchor,0U,0.125,{});
        QVERIFY(pair&&pair->size()==2U);
        for(const auto& proposal:*pair) {
            QVERIFY(canonical::product_delta_permitted(*base,proposal,all));
            for(std::size_t k=0;k<base->bindings.size();++k)QVERIFY(proposal.bindings[k]==base->bindings[k]);
            QVERIFY(proposal.bindings.back().instance_id==request.instance);
            QVERIFY(proposal.bindings.back()!=added->bindings.back());
            const auto cost=canonical::delta_complexity(*base,proposal);
            QVERIFY(cost&&cost->modules==1U&&cost->bands==0U);
        }
        auto denied=all;denied.allow_ordinary_additions=false;
        QVERIFY(!canonical::ordinary_addition_family_seed(*base,bank,simple,denied,allocations,{}));
        QVERIFY(!canonical::search_coordinates(*base,*added,std::span<const canonical::CoordinateRequest>{&request,1},48000,denied));
        canonical::SeedRequest withP2;withP2.family.loudness=m::LoudnessMode::gain_with_terminal_limiter;
        const auto limited=canonical::ordinary_addition_family_seed(*base,bank,withP2,all,allocations,{});
        QVERIFY(limited&&limited->chain.instances().size()==8U);
        const auto limiterAnchor=canonical::ordinary_addition_inventory(*base,*limited,48000,all,loudness,bank.owned_p2->policy);
        QVERIFY(limiterAnchor&&limiterAnchor->bindings.size()==2U);
        const auto limiterPair=canonical::decode_coordinate_pair(*base,*limited,*limiterAnchor,1U,0.125,{});
        QVERIFY(limiterPair&&limiterPair->size()==2U);
        for(const auto& proposal:*limiterPair){
            const auto& p2=std::get<dsp::StreamingTruePeakLimiterParameters>(proposal.bindings.back().parameters);
            QCOMPARE(p2.ceiling_db_tp(),bank.owned_p2->payload.ceiling_db_tp());
            QCOMPARE(p2.margin_percent(),bank.owned_p2->payload.margin_percent());
            QVERIFY(p2.drive_db()!=bank.owned_p2->payload.drive_db());
        }
        const auto existing=canonical::existing_instance_seeds(*base,48000,all,loudness,0.125,2U);
        QVERIFY(existing&&existing->size()==2U);
        const std::vector<canonical::AnchoredOrdinarySeed> additions{
            {{simple,canonical::SeedDisposition::ready,*added},*anchor},
            {{simple,canonical::SeedDisposition::ready,*added},*anchor},
            {{withP2,canonical::SeedDisposition::ready,*limited},*limiterAnchor}};
        const auto merged=canonical::merge_ordinary_seed_streams(*base,*existing,additions,48000,all,loudness,4U,bank.owned_p2->policy);
        QVERIFY(merged&&merged->existing==2U&&merged->additive==2U&&merged->entries.size()==4U);
        for(const auto& entry:merged->entries)QVERIFY(merged->anchor_for(*entry.candidate));
        const auto singleSlotStream=canonical::merge_ordinary_seed_streams(*base,*existing,additions,48000,all,loudness,1U,bank.owned_p2->policy);
        QVERIFY(singleSlotStream&&singleSlotStream->existing==0U&&singleSlotStream->additive==1U);
        const auto screen=canonical::plan_seed_screen(merged->entries,canonical_loudness_cost(1.0),4U);
        QVERIFY(screen&&screen->indices.size()==4U);
        auto tampered=*added;tampered.bindings[0].parameters=*gain.value();
        QVERIFY(!canonical::ordinary_addition_inventory(*base,tampered,48000,all,loudness));
        QVERIFY(!canonical::delta_complexity(*base,tampered));
        auto protectedBase=canonical_fixture(true);QVERIFY(protectedBase);
        QVERIFY(!canonical::ordinary_addition_family_seed(*protectedBase,bank,withP2,all,allocations,{}));
    }
    void canonicalV2MixedSourcesReuseBandsWithinSharedCap() {
        const auto initial=canonical_fixture();QVERIFY(initial);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::peq,initial->bindings[1].instance_id,initial->bindings[1].parameters,false},
            {canonical::Slot::dynamic_eq,initial->bindings[2].instance_id,initial->bindings[2].parameters,false}}};
        const auto active=canonical::draft_by_instance(*initial,edits);QVERIFY(active);
        const auto base=canonical::capture(initial->registry,active->chain,active->bindings);QVERIFY(base);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;all.allow_existing_band_addition=true;
        const std::array<bool,4> domains{true,true,false,false};
        auto budget=canonical::v2_seed_budget();
        const canonical::EngineSeedRequest request{*base,48000,domains,0.0,budget,all,{},{}};
        const auto peq=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000861"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        QVERIFY(peq);
        dsp::DynamicEqBandSpec spec;spec.band_id=uuid("be000000-0000-4000-8000-000000000862");
        spec.shape=dsp::DynamicEqBellShape{65.0,0.707};spec.control.range_db=-2.0;
        const auto deq=dsp::DynamicEqBandParameters::create(spec);QVERIFY(deq);
        const auto p=dsp::ParametricEqParameters::create({*peq.value()});QVERIFY(p);
        const auto q=dsp::DynamicEqParameters::create({*deq.value()});QVERIFY(q);
        const std::array<canonical::OrdinaryAddition,2> additions{{
            {6U,id("be000000-0000-4000-8000-000000000863"),"rgsml.dsp.parametric-eq",*p.value()},
            {6U,id("be000000-0000-4000-8000-000000000864"),"rgsml.dsp.dynamic-eq",*q.value()}}};
        canonical::MixedOrdinarySeedStream ordinary;
        for(const auto& add:additions){
            const auto graph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
                std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(graph);
            const canonical::CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
                graph->before_identity,graph->after_identity};
            const auto anchor=canonical::ordinary_addition_inventory(*base,draft,48000,all,domains);
            QVERIFY(anchor);
            ordinary.entries.push_back({{},canonical::SeedDisposition::ready,draft});
            ordinary.anchors.push_back(*anchor);++ordinary.additive;
        }
        const auto reuse=canonical::build_v2_reuse_seeds(request,ordinary);
        QVERIFY(reuse&&reuse->existing==2U&&reuse->additive==0U);
        // An early PEQ multiband bank has more than two legal reuse
        // alternatives; still retain a DEQ alternative in a two-slot cap.
        const auto extra=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000865"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3100.0,-0.5,0.707});
        QVERIFY(extra);
        const auto multiPayload=dsp::ParametricEqParameters::create({*peq.value(),*extra.value()});
        QVERIFY(multiPayload);
        auto multibandAddition=additions[0];
        multibandAddition.parameters=*multiPayload.value();
        const auto multibandGraph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
            std::span<const canonical::OrdinaryAddition>{&multibandAddition,1});
        QVERIFY(multibandGraph);
        const canonical::CandidateDraft multibandDraft{multibandGraph->registry,multibandGraph->chain,
            multibandGraph->bindings,multibandGraph->before_identity,multibandGraph->after_identity};
        const auto multibandAnchor=canonical::ordinary_addition_inventory(*base,multibandDraft,48000,all,domains);
        QVERIFY(multibandAnchor);
        auto crowded=ordinary;
        crowded.entries[0]={{},canonical::SeedDisposition::ready,multibandDraft};
        crowded.anchors[0]=*multibandAnchor;
        budget.seed_attempts=2U;
        const auto balancedReuse=canonical::build_v2_reuse_seeds(request,crowded);
        QVERIFY(balancedReuse&&balancedReuse->entries.size()==2U);
        QVERIFY(balancedReuse->entries[0].candidate->bindings[1]!=base->bindings[1]);
        QVERIFY(balancedReuse->entries[1].candidate->bindings[2]!=base->bindings[2]);
        budget=canonical::v2_seed_budget();
        for(const auto& item:reuse->entries){
            const auto& draft=*item.candidate;
            QCOMPARE(draft.chain.instances().size(),base->chain.instances().size());
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,draft,all,domains));
            const auto complexity=canonical::delta_complexity(*base,draft);QVERIFY(complexity);
        }
        // A measured joint hypothesis may reuse PEQ and DEQ together;
        // it must reconstruct both edits on the same baseline.
        const auto paired=canonical::build_v2_retained_pair(request,
            *reuse->entries[0].candidate,*reuse->entries[1].candidate);
        QVERIFY(paired&&paired->entry.candidate);
        const auto& pairDraft=*paired->entry.candidate;
        QCOMPARE(pairDraft.chain.instances().size(),base->chain.instances().size());
        QVERIFY(pairDraft.bindings[1]==reuse->entries[0].candidate->bindings[1]);
        QVERIFY(pairDraft.bindings[2]==reuse->entries[1].candidate->bindings[2]);
        QVERIFY(paired->anchor.center_identity==pairDraft.candidate_identity);
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,pairDraft,all,domains));
        const auto recovered=canonical::v2_complement_anchor(request,*reuse,pairDraft,{});
        QVERIFY(recovered&&recovered->center_identity==pairDraft.candidate_identity);
        QVERIFY(recovered->bindings.size()>=paired->anchor.bindings.size());
        QVERIFY(!canonical::v2_complement_anchor(request,*reuse,*reuse->entries[0].candidate,{}));
        std::atomic<bool> anchorCancelled{true};
        QVERIFY(!canonical::v2_complement_anchor(request,*reuse,pairDraft,{},&anchorCancelled));
        QVERIFY(!canonical::build_v2_retained_pair(request,*reuse->entries[0].candidate,*reuse->entries[0].candidate));
        QVERIFY(!canonical::build_v2_retained_pair(request,*reuse->entries[0].candidate,*ordinary.entries[1].candidate));
        const std::array<bool,4> dynamicsOnly{false,true,false,false};
        const canonical::EngineSeedRequest restricted{*base,48000,dynamicsOnly,0.0,budget,all,{},{}};
        QVERIFY(!canonical::build_v2_retained_pair(restricted,*reuse->entries[0].candidate,*reuse->entries[1].candidate));
        const canonical::MixedOrdinarySeedStream empty;
        const auto mixed=canonical::merge_v2_seed_sources(request,ordinary,*reuse,empty);
        QVERIFY(mixed&&mixed->entries.size()==4U&&mixed->existing==2U&&mixed->additive==2U);
        const auto pairs=canonical::build_v2_retained_pair_seeds(request,*reuse,empty,ordinary);
        QVERIFY(pairs&&pairs->existing==1U&&pairs->additive==0U);
        QVERIFY(pairs->entries.front().candidate->candidate_identity==pairDraft.candidate_identity);
        const auto mixedPairs=canonical::merge_v2_seed_sources(request,ordinary,*reuse,empty,nullptr,&*pairs);
        QVERIFY(mixedPairs&&mixedPairs->entries.size()==5U&&mixedPairs->existing==3U&&mixedPairs->additive==2U);
        QVERIFY(canonical::valid_host_seed_output(request,*mixedPairs));
        auto shapeStream=*mixedPairs;
        QVERIFY(canonical::extend_v2_shape_inventories(request,shapeStream));
        QCOMPARE(shapeStream.entries.size(),mixedPairs->entries.size());
        for(std::size_t i=0;i<shapeStream.entries.size();++i){
            QVERIFY(shapeStream.entries[i].candidate->candidate_identity==mixedPairs->entries[i].candidate->candidate_identity);
            QVERIFY(shapeStream.anchors[i].bindings.size()>=mixedPairs->anchors[i].bindings.size());
            QVERIFY(shapeStream.anchors[i].bindings.size()<=a::m10_frozen::kMaxActiveCoordinates);
        }
        QVERIFY(canonical::valid_host_seed_output(request,shapeStream));
        std::atomic<bool> pairCancelled{true};
        QVERIFY(!canonical::extend_v2_shape_inventories(request,shapeStream,&pairCancelled));
        QVERIFY(!canonical::build_v2_retained_pair_seeds(request,*reuse,empty,ordinary,&pairCancelled));
        QVERIFY(mixed->entries.front().candidate->candidate_identity==reuse->entries.front().candidate->candidate_identity);
        const auto dedup=canonical::merge_v2_seed_sources(request,ordinary,*reuse,*reuse);
        QVERIFY(dedup&&dedup->entries.size()==4U);
        budget.seed_attempts=2U;
        const auto bounded=canonical::merge_v2_seed_sources(request,ordinary,*reuse,empty);
        QVERIFY(bounded&&bounded->entries.size()==2U&&bounded->existing==1U&&bounded->additive==1U);
        std::atomic<bool> cancelled{true};
        QVERIFY(!canonical::merge_v2_seed_sources(request,ordinary,*reuse,empty,&cancelled));
        budget=canonical::v2_seed_budget();
        all.allow_existing_band_addition=false;
        const auto denied=canonical::build_v2_reuse_seeds(request,ordinary);
        QVERIFY(denied&&denied->entries.empty());
    }
    void canonicalV2BandGrowthReusesTypedEqInstances() {
        const auto initial=canonical_fixture();QVERIFY(initial);
        // This fixture tests edits on retained active instances, not
        // bypass activation. The general fixture starts Stereo bypassed.
        // Establish the active Stereo baseline before testing a donor.
        const std::array<canonical::SlotEdit,3> edits{{
            {canonical::Slot::peq,initial->bindings[1].instance_id,initial->bindings[1].parameters,false},
            {canonical::Slot::dynamic_eq,initial->bindings[2].instance_id,initial->bindings[2].parameters,false},
            {canonical::Slot::stereo,initial->bindings[5].instance_id,initial->bindings[5].parameters,false}}};
        const auto active=canonical::draft_by_instance(*initial,edits);QVERIFY(active);
        const auto base=canonical::capture(initial->registry,active->chain,active->bindings);QVERIFY(base);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const std::array<bool,4> tonal{true,false,false,false},dynamics{false,true,false,false};
        const canonical::SearchBudget budget{};
        const canonical::EngineSeedRequest t{*base,48000,tonal,0.0,budget,all,{},{}};
        const canonical::EngineSeedRequest d{*base,48000,dynamics,0.0,budget,all,{},{}};
        const auto peq=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000851"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        QVERIFY(peq);
        dsp::DynamicEqBandSpec spec;spec.band_id=uuid("be000000-0000-4000-8000-000000000852");
        spec.shape=dsp::DynamicEqBellShape{65.0,0.707};spec.control.range_db=-2.0;
        const auto deq=dsp::DynamicEqBandParameters::create(spec);QVERIFY(deq);
        QVERIFY(!canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,*peq.value()));
        all.allow_existing_band_addition=true;
        const auto p=canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,*peq.value());
        const auto q=canonical::build_v2_band_growth_seed(d,base->bindings[2].instance_id,*deq.value());
        QVERIFY(p&&q);
        // A complete measured-bank payload must survive independently
        // of the scheduled mixed-stream cap and keep the typed band ID.
        a::m09_frozen::NativeFamilySeedBank tonalBank;
        const auto eqPayload=dsp::ParametricEqParameters::create({*peq.value()});QVERIFY(eqPayload);
        tonalBank.tonal.push_back({*eqPayload.value(),{},{}});
        const std::array<canonical::V2FrequencyAuthority,1> bankAuthority{{
            {canonical::Slot::peq,peq.value()->band_id(),{1000.0,1600.0}}}};
        const auto recovered=canonical::v2_full_tonal_bank_pool(t,tonalBank,bankAuthority);
        QVERIFY(recovered&&recovered->entries.size()==1U&&recovered->existing==1U);
        QVERIFY(recovered->entries.front().candidate->candidate_identity==p->entry.candidate->candidate_identity);
        // Two legal EQ hypotheses overlap the same PEQ instance.
        // Transplant only the pure Tonal donor, retaining actual gain.
        const std::array<bool,4> jointDomains{true,true,true,true};
        const canonical::EngineSeedRequest jointRequest{*base,48000,jointDomains,0.0,budget,all,{},{}};
        const auto otherBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000855"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{2000.0,-0.5,0.707});
        QVERIFY(otherBand);
        const auto other=canonical::build_v2_band_growth_seed(jointRequest,base->bindings[1].instance_id,*otherBand.value());
        const auto gain=canonical_gain_fixture_draft(*base,0.5);QVERIFY(other&&gain);
        const auto parent=canonical::build_v2_retained_pair(jointRequest,*other->entry.candidate,*gain);QVERIFY(parent);
        const auto transplant=canonical::merge_v2_tonal_transplant(*base,*parent->entry.candidate,*p->entry.candidate,all,jointDomains);
        QVERIFY(transplant);
        QVERIFY(transplant->bindings[0]==gain->bindings[0]);
        QVERIFY(transplant->bindings[1]==p->entry.candidate->bindings[1]);
        QVERIFY(!canonical::merge_disjoint_seed_drafts(*base,*parent->entry.candidate,*p->entry.candidate,all));
        canonical::MixedOrdinarySeedStream transplantSource;
        transplantSource.entries={parent->entry,p->entry};transplantSource.anchors={parent->anchor,p->anchor};transplantSource.existing=2U;
        const auto transplantAnchor=canonical::v2_complement_anchor(jointRequest,transplantSource,*transplant,bankAuthority);
        QVERIFY(transplantAnchor&&transplantAnchor->center_identity==transplant->candidate_identity);
        const auto sideBand=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000856"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,-0.5,0.707});
        QVERIFY(sideBand);
        const auto sideSeed=canonical::build_v2_band_growth_seed(jointRequest,base->bindings[1].instance_id,*sideBand.value());
        QVERIFY(sideSeed);
        const auto sideParent=canonical::build_v2_retained_pair(jointRequest,*sideSeed->entry.candidate,*gain);
        QVERIFY(sideParent);
        const auto mixedTransplant=canonical::merge_v2_tonal_transplant(*base,*sideParent->entry.candidate,*p->entry.candidate,all,jointDomains);
        QVERIFY(mixedTransplant);
        QVERIFY(mixedTransplant->bindings[0]==gain->bindings[0]);
        const auto& mixedBands=std::get<dsp::ParametricEqParameters>(mixedTransplant->bindings[1].parameters).bands();
        const auto& fixedBands=std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters).bands();
        QCOMPARE(mixedBands.size(),fixedBands.size()+2U);
        QVERIFY(mixedBands[fixedBands.size()]==*sideBand.value());
        QVERIFY(mixedBands.back()==*peq.value());
        const std::array<bool,4> noStereo{true,true,false,true};
        QVERIFY(!canonical::merge_v2_tonal_transplant(*base,*sideParent->entry.candidate,*p->entry.candidate,all,noStereo));
        canonical::MixedOrdinarySeedStream mixedSource;
        mixedSource.entries={sideParent->entry,p->entry};mixedSource.anchors={sideParent->anchor,p->anchor};mixedSource.existing=2U;
        const auto mixedAnchor=canonical::v2_complement_anchor(jointRequest,mixedSource,*mixedTransplant,bankAuthority);
        QVERIFY(mixedAnchor&&mixedAnchor->center_identity==mixedTransplant->candidate_identity);
        // Symmetric stereo donor recovery preserves the incumbent Tonal
        // bands and input gain, including a donor Stereo Imager edit.
        const auto msPayload=dsp::StereoMsParameters::create(0.0,0.5);QVERIFY(msPayload);
        const canonical::SlotEdit msEdit{canonical::Slot::stereo,base->bindings[5].instance_id,*msPayload.value(),false};
        const auto msDraft=canonical::draft(*base,std::span<const canonical::SlotEdit>{&msEdit,1});QVERIFY(msDraft);
        QVERIFY(base->chain.instances()[5].active());
        QVERIFY(!all.allow_existing_activation);
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*msDraft,all,jointDomains));
        const auto stereoDonor=canonical::build_v2_retained_pair(jointRequest,*sideSeed->entry.candidate,*msDraft);
        QVERIFY(stereoDonor);
        const auto stereoRecovered=canonical::merge_v2_stereo_transplant(*base,*parent->entry.candidate,*stereoDonor->entry.candidate,all,jointDomains);
        QVERIFY(stereoRecovered);
        QVERIFY(stereoRecovered->bindings[0]==gain->bindings[0]);
        QVERIFY(stereoRecovered->bindings[5]==msDraft->bindings[5]);
        const auto& stereoBands=std::get<dsp::ParametricEqParameters>(stereoRecovered->bindings[1].parameters).bands();
        QCOMPARE(stereoBands.size(),fixedBands.size()+2U);
        QVERIFY(stereoBands[fixedBands.size()]==*otherBand.value());
        QVERIFY(stereoBands.back()==*sideBand.value());
        QVERIFY(!canonical::merge_v2_stereo_transplant(*base,*parent->entry.candidate,*stereoDonor->entry.candidate,all,noStereo));
        QVERIFY(!canonical::merge_v2_stereo_transplant(*base,*parent->entry.candidate,*p->entry.candidate,all,jointDomains));
        canonical::MixedOrdinarySeedStream stereoSource;
        stereoSource.entries={parent->entry,stereoDonor->entry};
        stereoSource.anchors={parent->anchor,stereoDonor->anchor};stereoSource.existing=2U;
        const auto stereoAnchor=canonical::v2_complement_anchor(jointRequest,stereoSource,*stereoRecovered,bankAuthority);
        QVERIFY(stereoAnchor&&stereoAnchor->center_identity==stereoRecovered->candidate_identity);
        const std::vector<canonical::SeedStreamEntry> stereoStream{parent->entry,p->entry,stereoDonor->entry};
        auto stereoScreen=canonical::screen_canonical_seeds(stereoStream,canonical_loudness_cost(9.0),3U,
            [&](const canonical::CandidateDraft& trial){
                return std::optional{canonical_scheduler_fixture_evidence(trial,
                    trial.candidate_identity==parent->entry.candidate->candidate_identity?1.0:2.0)};
            });
        QVERIFY(stereoScreen&&stereoScreen->winner&&*stereoScreen->winner==0U);
        for(auto& row:stereoScreen->trials){
            QVERIFY(row.observation&&row.admissible);
            row.observation->domain_proximity={row.stream_index==1U?0.3:0.0,0.4,
                row.stream_index==2U?0.2:0.1,0.4};
        }
        const auto stereoPlan=canonical::plan_seed_complements(*base,stereoStream,*stereoScreen,all,jointDomains,2U,{},true);
        QVERIFY(stereoPlan&&stereoPlan->size()==2U);
        QVERIFY(stereoPlan->front().tonal_transplant&&stereoPlan->back().stereo_transplant);
        QVERIFY(stereoPlan->back().draft.candidate_identity==stereoRecovered->candidate_identity);
        const auto coexistenceBudget=canonical::v2_joint_complement_budget(canonical::v2_seed_budget(),true);
        QCOMPARE(coexistenceBudget.complement_attempts,3U);
        QCOMPARE(coexistenceBudget.total_attempts,32U);
        QCOMPARE(coexistenceBudget.reserved_fresh_attempts,1U);
        QVERIFY(canonical::valid_search_budget(coexistenceBudget));
        const auto coexistence=canonical::merge_v2_spectral_coexistence(*base,*parent->entry.candidate,
            *p->entry.candidate,*stereoDonor->entry.candidate,all,jointDomains);
        QVERIFY(coexistence);
        QVERIFY(coexistence->bindings[0]==gain->bindings[0]);
        QVERIFY(coexistence->bindings[5]==msDraft->bindings[5]);
        const auto& coexistenceBands=std::get<dsp::ParametricEqParameters>(coexistence->bindings[1].parameters).bands();
        QCOMPARE(coexistenceBands.size(),fixedBands.size()+2U);
        QVERIFY(coexistenceBands[fixedBands.size()]==*peq.value());
        QVERIFY(coexistenceBands.back()==*sideBand.value());
        QVERIFY(!canonical::merge_v2_spectral_coexistence(*base,*parent->entry.candidate,
            *p->entry.candidate,*stereoDonor->entry.candidate,all,noStereo));
        const canonical::EngineSeedRequest coexistenceRequest{*base,48000,jointDomains,0.0,coexistenceBudget,all,{},{}};
        canonical::MixedOrdinarySeedStream coexistenceSource;
        coexistenceSource.entries=stereoStream;
        coexistenceSource.anchors={parent->anchor,p->anchor,stereoDonor->anchor};
        coexistenceSource.existing=3U;
        const auto coexistenceAnchor=canonical::v2_complement_anchor(coexistenceRequest,coexistenceSource,*coexistence,bankAuthority);
        QVERIFY(coexistenceAnchor&&coexistenceAnchor->center_identity==coexistence->candidate_identity);
        QVERIFY(canonical::has_mixed_spectral_gain_coordinates(*coexistence,*coexistenceAnchor));
        QVERIFY(!canonical::has_mixed_spectral_gain_coordinates(*p->entry.candidate,p->anchor));
        QVERIFY(!canonical::has_mixed_spectral_gain_coordinates(*sideSeed->entry.candidate,sideSeed->anchor));
        QVERIFY(!canonical::has_mixed_spectral_gain_coordinates(*coexistence,p->anchor));
        const auto coexistencePlan=canonical::plan_seed_complements(*base,stereoStream,*stereoScreen,all,jointDomains,3U,
            [&](const canonical::CandidateDraft& candidate){
                return canonical::v2_complement_anchor(coexistenceRequest,coexistenceSource,candidate,bankAuthority).has_value();
            },true);
        QVERIFY(coexistencePlan&&coexistencePlan->size()==3U);
        QVERIFY(coexistencePlan->back().coexistence_stereo_donor);
        QCOMPARE(*coexistencePlan->back().coexistence_stereo_donor,std::size_t{2});
        QVERIFY(coexistencePlan->back().draft.candidate_identity==coexistence->candidate_identity);
        for(std::size_t i=0;i<2U;++i)
            QVERIFY((*coexistencePlan)[i].draft.candidate_identity==(*stereoPlan)[i].draft.candidate_identity);
        // M19 compensation may differ from the incumbent gain. The
        // new hypothesis must retain the incumbent's exact gain payload.
        const auto donorGain=canonical_gain_fixture_draft(*base,0.25);QVERIFY(donorGain);
        const auto compensated=canonical::build_v2_retained_pair(jointRequest,*p->entry.candidate,*donorGain);
        QVERIFY(compensated);
        const auto recoveredMixed=canonical::merge_v2_tonal_transplant(*base,*sideParent->entry.candidate,*compensated->entry.candidate,all,jointDomains);
        QVERIFY(recoveredMixed);
        QVERIFY(recoveredMixed->candidate_identity==mixedTransplant->candidate_identity);
        QVERIFY(recoveredMixed->bindings[0]==gain->bindings[0]);
        canonical::MixedOrdinarySeedStream compensatedSource;
        compensatedSource.entries={sideParent->entry,compensated->entry};
        compensatedSource.anchors={sideParent->anchor,compensated->anchor};compensatedSource.existing=2U;
        const auto compensatedAnchor=canonical::v2_complement_anchor(jointRequest,compensatedSource,*recoveredMixed,bankAuthority);
        QVERIFY(compensatedAnchor&&compensatedAnchor->center_identity==recoveredMixed->candidate_identity);
        const std::vector<canonical::SeedStreamEntry> donorStream{sideParent->entry,p->entry,compensated->entry};
        auto donorScreen=canonical::screen_canonical_seeds(donorStream,canonical_loudness_cost(9.0),3U,
            [&](const canonical::CandidateDraft& trial){
                return std::optional{canonical_scheduler_fixture_evidence(trial,
                    trial.candidate_identity==sideParent->entry.candidate->candidate_identity?1.0:2.0)};
            });
        QVERIFY(donorScreen&&donorScreen->winner&&*donorScreen->winner==0U);
        for(auto& row:donorScreen->trials){
            QVERIFY(row.observation&&row.admissible);
            row.observation->domain_proximity={0.1+0.1*static_cast<double>(row.stream_index),0.4,0.4,0.4};
        }
        const auto donorPlan=canonical::plan_seed_complements(*base,donorStream,*donorScreen,all,jointDomains,2U,{},true);
        QVERIFY(donorPlan&&donorPlan->size()==1U);
        QCOMPARE(donorPlan->front().complement_index,std::size_t{2});
        QVERIFY(donorPlan->front().draft.candidate_identity==mixedTransplant->candidate_identity);
        const auto half=canonical::v2_backoff_tonal_gain(t,*p->entry.candidate,p->anchor,0.5);
        QVERIFY(half);
        const auto& halfBands=std::get<dsp::ParametricEqParameters>(half->bindings[1].parameters).bands();
        QCOMPARE(halfBands.size(),std::size_t{2});
        QVERIFY(halfBands.front()==std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters).bands().front());
        QVERIFY(halfBands.back().band_id()==peq.value()->band_id());
        const auto& halfBell=std::get<dsp::BellPayload>(halfBands.back().payload());
        QVERIFY(std::abs(halfBell.gain_db-0.5)<1e-12);
        QCOMPARE(halfBell.frequency_hz,1200.0);
        QVERIFY(!canonical::v2_backoff_tonal_gain(t,*p->entry.candidate,p->anchor,1.0));
        auto reduced=*recovered;
        reduced.predictive_tonal=canonical::PredictiveTonalWitness{0U,2.0,1.0,0.0};
        QVERIFY(canonical::insert_v2_backoff_tonal_seed(t,reduced));
        QCOMPARE(reduced.entries.size(),std::size_t{2});
        QVERIFY(reduced.predictive_tonal->backoff_stream_index==1U);
        QVERIFY(reduced.entries[1].candidate->candidate_identity==half->candidate_identity);
        QVERIFY(std::any_of(recovered->anchors.front().bindings.begin(),recovered->anchors.front().bindings.end(),
            [&](const auto& item){return item.request.field==a::m09_frozen::NativeField::frequency_hz&&item.request.band==peq.value()->band_id();}));
        const auto unrelated=canonical::v2_full_tonal_bank_pool(d,tonalBank,bankAuthority);
        QVERIFY(unrelated&&unrelated->entries.empty());
        std::atomic<bool> bankCancelled{true};
        QVERIFY(!canonical::v2_full_tonal_bank_pool(t,tonalBank,bankAuthority,&bankCancelled));
        const auto& pc=*p->entry.candidate;const auto& qc=*q->entry.candidate;
        using Field=a::m09_frozen::NativeField;
        const auto shape=canonical::v2_shape_inventory(t,pc,p->anchor);
        QVERIFY(shape&&shape->center_identity==pc.candidate_identity);
        const auto dynamicShape=canonical::v2_shape_inventory(d,qc,q->anchor);
        QVERIFY(dynamicShape);
        QVERIFY(std::any_of(dynamicShape->bindings.begin(),dynamicShape->bindings.end(),[&](const auto& item){
            return item.request.field==Field::q&&item.request.band==deq.value()->spec().band_id;
        }));
        const auto hasShape=std::find_if(shape->bindings.begin(),shape->bindings.end(),[&](const auto& item){
            return item.request.field==Field::q&&item.request.band==peq.value()->band_id();
        });
        QVERIFY(hasShape!=shape->bindings.end());
        QVERIFY(std::none_of(shape->bindings.begin(),shape->bindings.end(),[](const auto& item){
            return item.request.field==Field::frequency_hz;
        }));
        // Synthetic interval fixture, not evidence about musical fit.
        canonical::MixedOrdinarySeedStream frequencyStream;
        frequencyStream.entries.push_back(p->entry);frequencyStream.anchors.push_back(*shape);
        frequencyStream.existing=1U;
        QVERIFY(canonical::extend_v2_frequency_inventories(t,frequencyStream,{}));
        QCOMPARE(frequencyStream.anchors.front().bindings.size(),shape->bindings.size());
        const std::array<canonical::V2FrequencyAuthority,1> authority{{
            {canonical::Slot::peq,peq.value()->band_id(),{1000.0,1600.0}}}};
        QVERIFY(canonical::extend_v2_frequency_inventories(t,frequencyStream,authority));
        const auto& frequencyAnchor=frequencyStream.anchors.front();
        const auto frequency=std::find_if(frequencyAnchor.bindings.begin(),frequencyAnchor.bindings.end(),[](const auto& item){
            return item.request.field==Field::frequency_hz;
        });
        QVERIFY(frequency!=frequencyAnchor.bindings.end());
        QCOMPARE(frequency->transform.lower(),1000.0);
        QCOMPARE(frequency->transform.upper(),1600.0);
        std::vector<double> frequencyValues;
        for(const auto& item:frequencyAnchor.bindings)frequencyValues.push_back(item.initial_u);
        frequencyValues[static_cast<std::size_t>(frequency-frequencyAnchor.bindings.begin())]=0.75;
        const auto moved=canonical::decode_coordinates(*base,pc,frequencyAnchor,frequencyValues);
        QVERIFY(moved&&canonical::direct_endpoint_candidate_permitted(*base,*moved,all,tonal));
        std::vector<double> shapeValues;
        for(const auto& item:shape->bindings)shapeValues.push_back(item.initial_u);
        const auto shapeIndex=static_cast<std::size_t>(hasShape-shape->bindings.begin());
        shapeValues[shapeIndex]=std::clamp(shapeValues[shapeIndex]+0.1,0.0,1.0);
        const auto shaped=canonical::decode_coordinates(*base,pc,*shape,shapeValues);
        QVERIFY(shaped&&shaped->candidate_identity!=pc.candidate_identity);
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*shaped,all,tonal));
        QCOMPARE(pc.chain.instances().size(),base->chain.instances().size());
        QCOMPARE(qc.chain.instances().size(),base->chain.instances().size());
        const auto& pb=std::get<dsp::ParametricEqParameters>(pc.bindings[1].parameters).bands();
        const auto& qb=std::get<dsp::DynamicEqParameters>(qc.bindings[2].parameters).bands();
        QCOMPARE(pb.size(),std::size_t{2});QCOMPARE(qb.size(),std::size_t{2});
        QVERIFY(pb.front()==std::get<dsp::ParametricEqParameters>(base->bindings[1].parameters).bands().front());
        QVERIFY(qb.front()==std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front());
        for(std::size_t i=0;i<base->bindings.size();++i){
            QVERIFY(pc.chain.instances()[i]==base->chain.instances()[i]);
            QVERIFY(qc.chain.instances()[i]==base->chain.instances()[i]);
            if(i!=1)QVERIFY(pc.bindings[i]==base->bindings[i]);
            if(i!=2)QVERIFY(qc.bindings[i]==base->bindings[i]);
        }
        QVERIFY(!canonical::build_v2_band_growth_seed(d,base->bindings[1].instance_id,*peq.value()));
        const auto old=all;all.allow_existing_band_addition=false;
        QVERIFY(!canonical::direct_endpoint_candidate_permitted(*base,pc,all,tonal));
        QVERIFY(!canonical::direct_endpoint_candidate_permitted(*base,qc,all,dynamics));
        all=old;
        const std::array<core::Uuid,1> collision{peq.value()->band_id()};
        const canonical::EngineSeedRequest blocked{*base,48000,tonal,0.0,budget,all,collision,{}};
        QVERIFY(!canonical::build_v2_band_growth_seed(blocked,base->bindings[1].instance_id,*peq.value()));
        const auto second=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000853"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{3200.0,-1.0,0.707});
        QVERIFY(second);
        const std::array<canonical::V2BandProposal,2> group{*peq.value(),*second.value()};
        const auto multi=canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{group});
        QVERIFY(multi);
        const auto& combined=*multi->entry.candidate;
        const auto& bands=std::get<dsp::ParametricEqParameters>(combined.bindings[1].parameters).bands();
        QCOMPARE(bands.size(),std::size_t{3});
        QVERIFY(bands[0]==pb[0]&&bands[1]==*peq.value()&&bands[2]==*second.value());
        QVERIFY(combined.chain.instances().size()==base->chain.instances().size());
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,combined,all,tonal));
        const std::array<canonical::V2BandProposal,2> duplicate{*peq.value(),*peq.value()};
        QVERIFY(!canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{duplicate}));
        QVERIFY(!canonical::build_v2_band_growth_seed(blocked,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{group}));
        const std::array<canonical::V2BandProposal,2> mixedType{*peq.value(),*deq.value()};
        QVERIFY(!canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{mixedType}));
        // Dynamic EQ uses the same atomic append contract and preserves
        // existing typed dynamics payloads, not just the module UUID.
        auto secondDynamic=spec;
        secondDynamic.band_id=uuid("be000000-0000-4000-8000-000000000854");
        secondDynamic.shape=dsp::DynamicEqBellShape{180.0,0.707};
        const auto deq2=dsp::DynamicEqBandParameters::create(secondDynamic);QVERIFY(deq2);
        const std::array<canonical::V2BandProposal,2> dynamicGroup{*deq.value(),*deq2.value()};
        const auto dynamicMulti=canonical::build_v2_band_growth_seed(d,base->bindings[2].instance_id,
            std::span<const canonical::V2BandProposal>{dynamicGroup});
        QVERIFY(dynamicMulti);
        const auto& dynamicDraft=*dynamicMulti->entry.candidate;
        const auto& dynamicBands=std::get<dsp::DynamicEqParameters>(dynamicDraft.bindings[2].parameters).bands();
        QCOMPARE(dynamicBands.size(),std::size_t{3});
        QVERIFY(dynamicBands[0]==qb[0]&&dynamicBands[1]==*deq.value()&&dynamicBands[2]==*deq2.value());
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,dynamicDraft,all,dynamics));
        // DEQ is authorized for Tonal AND Dynamics. Stereo-only is
        // the actual negative control for the same typed payload.
        QVERIFY(canonical::build_v2_band_growth_seed(t,base->bindings[2].instance_id,
            std::span<const canonical::V2BandProposal>{dynamicGroup}));
        const std::array<bool,4> stereoOnly{false,false,true,false};
        const canonical::EngineSeedRequest stereoRequest{*base,48000,stereoOnly,0.0,budget,all,{},{}};
        QVERIFY(!canonical::build_v2_band_growth_seed(stereoRequest,base->bindings[2].instance_id,
            std::span<const canonical::V2BandProposal>{dynamicGroup}));
        const std::array<canonical::V2BandProposal,6> overflow{*peq.value(),*peq.value(),*peq.value(),
            *peq.value(),*peq.value(),*peq.value()};
        QVERIFY(!canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{overflow}));
        QVERIFY(!canonical::build_v2_band_growth_seed(t,base->bindings[1].instance_id,
            std::span<const canonical::V2BandProposal>{}));
    }
    void canonicalV2BankActivationUsesDefaultRetainedDsp() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        const auto ts=dsp::TransientShaperParameters::create(1.0,-0.5);
        const auto ms=dsp::StereoMsParameters::create(0.0,0.5);
        dsp::DynamicEqBandSpec spec;spec.band_id=uuid("be000000-0000-4000-8000-000000000871");
        spec.shape=dsp::DynamicEqBellShape{65.0,0.707};spec.control.range_db=-2.0;
        const auto band=dsp::DynamicEqBandParameters::create(spec);
        QVERIFY(comp&&ts&&ms&&band);
        const auto deq=dsp::DynamicEqParameters::create({*band.value()});QVERIFY(deq);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;all.allow_existing_activation=true;
        const std::array<bool,4> domains{false,true,true,false};
        const auto budget=canonical::v2_seed_budget();
        const canonical::EngineSeedRequest request{*base,48000,domains,0.0,budget,all,{},{}};
        const std::array<canonical::OrdinaryAddition,4> additions{{
            {6U,id("be000000-0000-4000-8000-000000000872"),std::string(canonical::slot_types[2]),*deq.value()},
            {6U,id("be000000-0000-4000-8000-000000000873"),std::string(canonical::slot_types[3]),*ts.value()},
            {6U,id("be000000-0000-4000-8000-000000000874"),std::string(canonical::slot_types[4]),*comp.value()},
            {6U,id("be000000-0000-4000-8000-000000000875"),std::string(canonical::slot_types[5]),*ms.value()}}};
        canonical::MixedOrdinarySeedStream ordinary;
        for(const auto& add:additions){
            const auto graph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
                std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(graph);
            const canonical::CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
                graph->before_identity,graph->after_identity};
            const auto anchor=canonical::ordinary_addition_inventory(*base,draft,48000,all,domains);
            QVERIFY(anchor);
            ordinary.entries.push_back({{},canonical::SeedDisposition::ready,draft});
            ordinary.anchors.push_back(*anchor);++ordinary.additive;
        }
        const canonical::MixedOrdinarySeedStream neutral;
        const auto proposed=canonical::build_v2_bank_activation_seeds(request,ordinary,neutral);
        QVERIFY(proposed&&proposed->existing==4U&&proposed->additive==0U);
        for(std::size_t j=0;j<proposed->entries.size();++j){
            const auto& draft=*proposed->entries[j].candidate;
            const auto k=j+2U;
            QVERIFY(draft.chain.instances()[k].active());
            QVERIFY(draft.bindings[k].instance_id==base->bindings[k].instance_id);
            QVERIFY(draft.bindings[k]!=base->bindings[k]);
            for(std::size_t i=0;i<base->bindings.size();++i)
                if(i!=k)QVERIFY(draft.bindings[i]==base->bindings[i]&&draft.chain.instances()[i]==base->chain.instances()[i]);
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,draft,all,domains));
        }
        const auto& deqDraft=*proposed->entries.front().candidate;
        const auto& retained=std::get<dsp::DynamicEqParameters>(deqDraft.bindings[2].parameters);
        QVERIFY(retained.bands().front().spec().band_id==
            std::get<dsp::DynamicEqParameters>(base->bindings[2].parameters).bands().front().spec().band_id);
        QVERIFY(!canonical::v2_default_activation_payload(canonical::Slot::transient,
            dsp::ModuleParameterPayload{*ts.value()},dsp::ModuleParameterPayload{*ts.value()}));
        // All four families fit the tight screen: retain independent
        // probes instead of spending two slots on DEQ placements.
        auto tightBudget=budget;tightBudget.seed_attempts=4U;
        const canonical::EngineSeedRequest tight{*base,48000,domains,0.0,tightBudget,all,{},{}};
        const auto covered=canonical::merge_v2_seed_sources(tight,ordinary,neutral,*proposed,nullptr,nullptr,true);
        QVERIFY(covered&&covered->existing==4U&&covered->additive==0U);
        for(std::size_t family=2U;family<=5U;++family){
            QVERIFY(std::any_of(covered->entries.begin(),covered->entries.end(),[&](const auto& entry){
                return entry.candidate->chain.instances()[family].active()&&
                    entry.candidate->bindings[family]!=base->bindings[family];
            }));
        }
        using Field=a::m09_frozen::NativeField;
        for(const std::size_t k:{0U,2U}){
            const auto& draft=*proposed->entries[k].candidate;
            const auto inventory=canonical::v2_shape_inventory(request,draft,proposed->anchors[k]);
            QVERIFY(inventory);
            for(const auto field:{Field::attack_ms,Field::release_ms}){
                QVERIFY(std::any_of(inventory->bindings.begin(),inventory->bindings.end(),[&](const auto& coordinate){
                    return coordinate.request.field==field&&coordinate.request.instance==base->bindings[k+2U].instance_id;
                }));
            }
            const auto timing=std::find_if(inventory->bindings.begin(),inventory->bindings.end(),[](const auto& coordinate){
                return coordinate.request.field==Field::attack_ms;
            });
            QVERIFY(timing!=inventory->bindings.end());
            std::vector<double> values;
            for(const auto& coordinate:inventory->bindings)values.push_back(coordinate.initial_u);
            const auto axis=static_cast<std::size_t>(timing-inventory->bindings.begin());
            values[axis]=std::clamp(values[axis]+0.1,0.0,1.0);
            const auto changed=canonical::decode_coordinates(*base,draft,*inventory,values);
            QVERIFY(changed&&changed->candidate_identity!=draft.candidate_identity);
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*changed,all,domains));
            QCOMPARE(changed->chain.instances().size(),base->chain.instances().size());
        }
        all.allow_activation[4]=false;
        const auto denied=canonical::build_v2_bank_activation_seeds(request,ordinary,neutral);
        QVERIFY(denied&&denied->existing==3U);
    }
    void canonicalV2AdditiveStereoBackoffReachesBoundedScreen() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto ms=dsp::StereoMsParameters::create(-1.0,1.0);QVERIFY(ms);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;all.allow_existing_activation=true;
        const std::array<bool,4> stereo{false,false,true,false};
        auto budget=canonical::v2_seed_budget();budget.seed_attempts=3U;
        const canonical::EngineSeedRequest request{*base,48000,stereo,0.0,budget,all,{},{}};
        const canonical::OrdinaryAddition add{6U,id("be000000-0000-4000-8000-000000000876"),
            std::string(canonical::slot_types[5]),*ms.value()};
        const auto graph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,
            std::span<const canonical::OrdinaryAddition>{&add,1});QVERIFY(graph);
        const canonical::CandidateDraft draft{graph->registry,graph->chain,graph->bindings,
            graph->before_identity,graph->after_identity};
        const auto anchor=canonical::ordinary_addition_inventory(*base,draft,48000,all,stereo);QVERIFY(anchor);
        canonical::MixedOrdinarySeedStream ordinary;
        ordinary.entries.push_back({{},canonical::SeedDisposition::ready,draft});
        ordinary.anchors.push_back(*anchor);++ordinary.additive;
        const auto backed=canonical::build_v2_additive_stereo_backoff(request,ordinary);
        QVERIFY(backed&&backed->additive==3U&&backed->existing==0U);
        const canonical::MixedOrdinarySeedStream empty;
        const auto screen=canonical::merge_v2_seed_sources(request,*backed,empty,empty,nullptr,nullptr,true);
        QVERIFY(screen&&screen->additive==3U);
        constexpr std::array<double,3> strength{1.0,0.25,0.5};
        for(std::size_t k=0;k<strength.size();++k){
            const auto& candidate=*screen->entries[k].candidate;
            const auto restored=canonical::reconstruct_ordinary_additions(base->registry,base->chain,base->bindings,
                candidate.chain,candidate.bindings);
            QVERIFY(restored&&restored->size()==1U);
            const auto& edit=restored->front();
            QVERIFY(edit.instance==add.instance);
            const auto& payload=std::get<dsp::StereoMsParameters>(edit.parameters);
            QCOMPARE(payload.mid_gain_db(),-strength[k]);
            QCOMPARE(payload.side_gain_db(),strength[k]);
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,candidate,all,stereo));
        }
        auto tight=budget;tight.seed_attempts=2U;
        const canonical::EngineSeedRequest tightRequest{*base,48000,stereo,0.0,tight,all,{},{}};
        const auto unchanged=canonical::build_v2_additive_stereo_backoff(tightRequest,ordinary);
        QVERIFY(unchanged&&unchanged->additive==1U);
        std::atomic<bool> cancelled{true};
        QVERIFY(!canonical::build_v2_additive_stereo_backoff(request,ordinary,&cancelled));
    }
    void canonicalV2StereoStrengthBackoffPreservesTopology() {
        const auto full=dsp::StereoMsParameters::create(-1.0,1.0,false,dsp::MonoBassMode::LR24,120.0,40.0);
        QVERIFY(full);
        const auto half=canonical::v2_stereo_strength_backoff(*full.value(),0.5);
        const auto quarter=canonical::v2_stereo_strength_backoff(*full.value(),0.25);
        QVERIFY(half&&quarter);
        QCOMPARE(half->mid_gain_db(),-0.5);
        QCOMPARE(half->side_gain_db(),0.5);
        QCOMPARE(half->low_band_width_percent(),70.0);
        QCOMPARE(quarter->low_band_width_percent(),85.0);
        QVERIFY(half->mono_bass_mode()==full.value()->mono_bass_mode());
        QCOMPARE(half->mono_bass_cutoff_hz(),full.value()->mono_bass_cutoff_hz());
        QVERIFY(!half->side_muted());
        QVERIFY(!canonical::v2_stereo_strength_backoff(*full.value(),0.0));
        QVERIFY(!canonical::v2_stereo_strength_backoff(*full.value(),1.0));
        const auto mute=dsp::StereoMsParameters::create(0.0,0.0,true);
        QVERIFY(mute);
        QVERIFY(!canonical::v2_stereo_strength_backoff(*mute.value(),0.5));
        const auto neutral=dsp::StereoMsParameters::create_default();
        QVERIFY(neutral);
        QVERIFY(!canonical::v2_stereo_strength_backoff(*neutral.value(),0.5));
    }
    void canonicalV2ActivationPreservesIdentityPermissionsAndP2() {
        using T=a::m10_frozen::Transform;
        const auto base=canonical_fixture();QVERIFY(base);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const std::array<bool,4> loudness{false,false,false,true};
        const a::m09_frozen::NativeP2CoordinatePolicy p2Policy{
            {T::additive_or_linear,-12.0,0.0,-1.0,1.0},
            {T::additive_or_linear,-6.0,6.0,0.0,1.0}};
        const canonical::SearchBudget budget{};
        const canonical::EngineSeedRequest request{*base,48000,loudness,0.0,budget,all,{},p2Policy};
        QVERIFY(!canonical::build_v2_activation_seeds(request));
        all.allow_existing_activation=true;
        const auto stream=canonical::build_v2_activation_seeds(request);
        QVERIFY(stream&&!stream->entries.empty()&&stream->additive==0U);
        QVERIFY(canonical::valid_host_seed_output(request,*stream));
        const auto& original=std::get<dsp::StreamingTruePeakLimiterParameters>(base->bindings.back().parameters);
        bool coupled=false,drive=false;
        for(const auto& entry:stream->entries){
            const auto& candidate=*entry.candidate;
            QVERIFY(candidate.chain.instances().back().active());
            QCOMPARE(candidate.chain.instances().size(),base->chain.instances().size());
            QVERIFY(candidate.chain.instances().back().instance_id()==base->chain.instances().back().instance_id());
            const auto& p2=std::get<dsp::StreamingTruePeakLimiterParameters>(candidate.bindings.back().parameters);
            QCOMPARE(p2.ceiling_db_tp(),original.ceiling_db_tp());
            QCOMPARE(p2.margin_percent(),original.margin_percent());
            drive|=candidate.bindings.back()!=base->bindings.back();
            coupled|=candidate.bindings.front()!=base->bindings.front()&&candidate.bindings.back()!=base->bindings.back();
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,candidate,all,loudness));
            auto old=all;old.allow_existing_activation=false;
            QVERIFY(!canonical::direct_endpoint_candidate_permitted(*base,candidate,old,loudness));
            for(std::size_t i=1;i+1<base->bindings.size();++i)
                QVERIFY(candidate.bindings[i]==base->bindings[i]&&candidate.chain.instances()[i]==base->chain.instances()[i]);
        }
        QVERIFY(drive&&coupled);
        all.allow_activation[6]=false;
        const auto denied=canonical::build_v2_activation_seeds(request);
        QVERIFY(denied&&denied->entries.empty());
    }
    void canonicalExistingInstanceSeedsRespectDomainIdentityAndP2() {
        using F=a::m09_frozen::NativeField;
        using T=a::m10_frozen::Transform;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto tonal=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000841"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1200.0,1.0,0.707});
        const auto side=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000842"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2200.0,0.5,0.707});
        const auto user=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000843"),
            true,dsp::EqFilterType::NOTCH,dsp::EqRouting::MID,dsp::NotchPayload{750.0,1.1});
        QVERIFY(tonal&&side&&user);
        const auto eq=dsp::ParametricEqParameters::create({*tonal.value(),*side.value(),*user.value()});
        const auto gain=dsp::GainParameters::create(2.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        const auto limiter=dsp::StreamingTruePeakLimiterParameters::create(-1.0,1.0,2);
        QVERIFY(eq&&gain&&transient&&limiter);
        const auto eqId=id("be000000-0000-4000-8000-000000000844");
        const auto gainId=id("be000000-0000-4000-8000-000000000845");
        const auto transientId=id("be000000-0000-4000-8000-000000000846");
        const auto limiterId=id("be000000-0000-4000-8000-000000000847");
        const auto gap=base->chain.instances().size();
        const std::vector<canonical::OrdinaryAddition> additions{
            {gap,eqId,"rgsml.dsp.parametric-eq",*eq.value()},
            {gap,gainId,"rgsml.dsp.gain",*gain.value()},
            {gap,transientId,"rgsml.dsp.transient-shaper",*transient.value()},
            {gap,limiterId,"rgsml.dsp.streaming-true-peak-limiter",*limiter.value()}};
        const auto staged=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,additions);
        QVERIFY(staged);
        std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
        for(std::size_t k=0;k<6U;++k)primary[k]=base->bindings[k].instance_id;
        primary[6]=limiterId;
        const auto fixed=canonical::capture_additive_baseline(base->registry,staged->chain,staged->bindings,primary);
        QVERIFY(fixed);
        canonical::SeedPermissions all;all.allow_payload_change.fill(true);all.allow_activation.fill(true);
        all.allow_ordinary_additions=true;
        const a::m09_frozen::NativeP2CoordinatePolicy p2Policy{
            {T::additive_or_linear,-12.0,0.0,-1.0,1.0},
            {T::additive_or_linear,-6.0,6.0,0.0,1.0}};
        const std::array<bool,4> tonalOnly{true,false,false,false},stereoOnly{false,false,true,false},
            dynamicsOnly{false,true,false,false},loudnessOnly{false,false,false,true};
        const auto t=canonical::existing_instance_coordinates(*fixed,48000,all,tonalOnly,p2Policy);
        const auto s=canonical::existing_instance_coordinates(*fixed,48000,all,stereoOnly,p2Policy);
        const auto d=canonical::existing_instance_coordinates(*fixed,48000,all,dynamicsOnly,p2Policy);
        const auto l=canonical::existing_instance_coordinates(*fixed,48000,all,loudnessOnly,p2Policy);
        QVERIFY(t&&s&&d&&l);
        QCOMPARE(t->size(),std::size_t{1});QCOMPARE(s->size(),std::size_t{1});
        QCOMPARE(d->size(),std::size_t{2});QCOMPARE(l->size(),std::size_t{3});
        QVERIFY(t->front().request.instance==eqId&&t->front().request.band==tonal.value()->band_id());
        QVERIFY(s->front().request.instance==eqId&&s->front().request.band==side.value()->band_id());
        for(const auto& item:*d)QVERIFY(item.request.instance==transientId);
        QVERIFY(l->at(0).request.instance==*primary[0]);
        QVERIFY(l->at(1).request.instance==gainId);
        QVERIFY(l->at(2).request.instance==limiterId&&l->at(2).request.field==F::p2_drive_db);
        const auto noP2=canonical::existing_instance_coordinates(*fixed,48000,all,loudnessOnly);
        QVERIFY(noP2&&noP2->size()==2U);
        auto denied=all;denied.allow_payload_change[6]=false;
        const auto deniedP2=canonical::existing_instance_coordinates(*fixed,48000,denied,loudnessOnly,p2Policy);
        QVERIFY(deniedP2&&deniedP2->size()==2U);
        QVERIFY(!canonical::existing_instance_coordinates(*fixed,32000,all,loudnessOnly,p2Policy));
        const auto seeds=canonical::existing_instance_seeds(*fixed,48000,all,loudnessOnly,0.125,6U,p2Policy);
        QVERIFY(seeds&&seeds->size()==6U);
        const auto scoped=canonical::direct_endpoint_permissions(all,loudnessOnly);
        for(const auto& seed:*seeds) {
            QVERIFY(canonical::product_delta_permitted(*fixed,seed.candidate,scoped));
            const auto delta=canonical::draft_delta(*fixed,seed.candidate);
            QVERIFY(delta&&delta->size()==1U&&delta->front().instance==seed.coordinate.instance);
            const auto anchor=canonical::existing_instance_refinement_inventory(*fixed,seed,48000,all,loudnessOnly,p2Policy);
            QVERIFY(anchor&&anchor->bindings.size()==3U);
            QVERIFY(canonical::same_coordinate(anchor->bindings.front().request,seed.coordinate));
            auto tamperedSeed=seed;tamperedSeed.target_u=std::numeric_limits<double>::quiet_NaN();
            QVERIFY(!canonical::existing_instance_refinement_inventory(*fixed,tamperedSeed,48000,all,loudnessOnly,p2Policy));
            QVERIFY(seed.candidate.chain.instances().size()==fixed->chain.instances().size());
            for(std::size_t i=0;i<fixed->bindings.size();++i)
                if(fixed->bindings[i].instance_id!=seed.coordinate.instance)
                    QVERIFY(seed.candidate.bindings[i]==fixed->bindings[i]);
            const auto& p2=std::get<dsp::StreamingTruePeakLimiterParameters>(seed.candidate.bindings.back().parameters);
            QCOMPARE(p2.ceiling_db_tp(),limiter.value()->ceiling_db_tp());
            QCOMPARE(p2.margin_percent(),limiter.value()->margin_percent());
        }
        const auto tonalSeeds=canonical::existing_instance_seeds(*fixed,48000,all,tonalOnly,0.125,2U,p2Policy);
        QVERIFY(tonalSeeds&&tonalSeeds->size()==2U);
        for(const auto& seed:*tonalSeeds){
            const auto& bands=std::get<dsp::ParametricEqParameters>(seed.candidate.bindings[gap].parameters).bands();
            QVERIFY(bands[1]==*side.value()&&bands[2]==*user.value());
        }
        // Final direct Apply authority independently rejects a valid
        // typed graph whose changed band belongs to the other domain.
        for(const auto& seed:*tonalSeeds) {
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,tonalOnly));
            QVERIFY(!canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,stereoOnly));
        }
        const auto stereoSeeds=canonical::existing_instance_seeds(*fixed,48000,all,stereoOnly,0.125,2U,p2Policy);
        QVERIFY(stereoSeeds&&stereoSeeds->size()==2U);
        for(const auto& seed:*stereoSeeds) {
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,stereoOnly));
            QVERIFY(!canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,tonalOnly));
        }
        for(const auto& seed:*seeds) {
            QVERIFY(canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,loudnessOnly));
            QVERIFY(!canonical::direct_endpoint_candidate_permitted(*fixed,seed.candidate,all,dynamicsOnly));
        }
        const auto changedLimit=dsp::StreamingTruePeakLimiterParameters::create(-2.0,1.0,2);
        QVERIFY(changedLimit);
        const canonical::SlotEdit unsafeP2{canonical::Slot::p2,limiterId,*changedLimit.value(),false};
        const auto p2Draft=canonical::draft_by_instance(*fixed,std::span<const canonical::SlotEdit>{&unsafeP2,1});
        // The candidate constructor already prohibits a ceiling/margin edit.
        // Do not require an unsafe draft to pass an earlier production gate.
        QVERIFY(!p2Draft);
        // Independently challenge Apply with a self-consistent graph identity
        // and a forbidden payload, not just a stale/tampered hash.
        auto forged=seeds->back().candidate;
        forged.bindings.back().parameters=*changedLimit.value();
        const auto forgedIdentity=a::m10_frozen::exact_native_graph_content(
            forged.chain,forged.bindings,*fixed->registry);
        QVERIFY(forgedIdentity);
        forged.candidate_identity=*forgedIdentity;
        QVERIFY(!canonical::product_delta_permitted(*fixed,forged,scoped));
        QVERIFY(!canonical::direct_endpoint_candidate_permitted(*fixed,forged,all,loudnessOnly));
        const auto changedMargin=dsp::StreamingTruePeakLimiterParameters::create(-1.0,1.0,5);
        QVERIFY(changedMargin);
        const canonical::SlotEdit unsafeMargin{canonical::Slot::p2,limiterId,*changedMargin.value(),false};
        QVERIFY(!canonical::draft_by_instance(*fixed,std::span<const canonical::SlotEdit>{&unsafeMargin,1}));
        const auto sidePayload=dsp::ParametricEqParameters::create({*side.value()});QVERIFY(sidePayload);
        const std::vector<canonical::OrdinaryAddition> sideAddition{
            {base->chain.instances().size(),eqId,"rgsml.dsp.parametric-eq",*sidePayload.value()}};
        const auto sideGraph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,sideAddition);
        QVERIFY(sideGraph);
        const canonical::CandidateDraft sideDraft{sideGraph->registry,sideGraph->chain,sideGraph->bindings,
            sideGraph->before_identity,sideGraph->after_identity};
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,sideDraft,all,stereoOnly));
        QVERIFY(!canonical::direct_endpoint_candidate_permitted(*base,sideDraft,all,tonalOnly));
        const auto tooSmall=canonical::existing_instance_seeds(*fixed,48000,all,loudnessOnly,0.125,1U,p2Policy);
        QVERIFY(tooSmall&&tooSmall->empty());
        QVERIFY(!canonical::existing_instance_seeds(*fixed,48000,all,loudnessOnly,0.0,6U,p2Policy));
    }
    void canonicalExpandedDraftEditsExactInstanceNotFamilyPosition() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(2.0);
        const auto updated=dsp::GainParameters::create(3.0);
        const auto limiter=dsp::StreamingTruePeakLimiterParameters::create(-1.0,1.0,2);
        QVERIFY(gain&&updated&&limiter);
        const auto extra=id("be000000-0000-4000-8000-000000000724");
        const std::vector<canonical::OrdinaryAddition> additions{
            {6U,extra,"rgsml.dsp.gain",*gain.value()}};
        const auto graph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,additions);
        QVERIFY(graph);
        std::array<std::optional<dsp::ModuleInstanceId>,7> primary{};
        for(std::size_t k=0;k<7U;++k)primary[k]=base->bindings[k].instance_id;
        const auto fixed=canonical::capture_additive_baseline(base->registry,graph->chain,graph->bindings,primary);
        QVERIFY(fixed&&fixed->inventory.positions[6]==7U);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,extra,*updated.value(),false},
            {canonical::Slot::p2,*primary[6],*limiter.value(),false}}};
        const auto changed=canonical::draft_by_instance(*fixed,edits);
        QVERIFY(changed);
        QVERIFY(!canonical::draft(*fixed,edits)); // legacy singleton API stays strict
        QVERIFY(changed->chain.instances()[6].instance_id()==extra);
        QVERIFY(changed->bindings[0]==fixed->bindings[0]);
        QVERIFY(changed->bindings[6].parameters==dsp::ModuleParameterPayload{*updated.value()});
        QVERIFY(changed->bindings[7].parameters==dsp::ModuleParameterPayload{*limiter.value()});
        for(std::size_t k=0;k<6U;++k)QVERIFY(changed->chain.instances()[k]==fixed->chain.instances()[k]);
        auto wrong=edits;wrong[0].slot=canonical::Slot::peq;
        QVERIFY(!canonical::draft_by_instance(*fixed,wrong));
        wrong=edits;wrong[1]=wrong[0];
        QVERIFY(!canonical::draft_by_instance(*fixed,wrong));
        const auto unsafe=dsp::StreamingTruePeakLimiterParameters::create(-2.0,1.0,2);
        QVERIFY(unsafe);wrong=edits;wrong[1].payload=*unsafe.value();
        QVERIFY(!canonical::draft_by_instance(*fixed,wrong));
        canonical::SeedPermissions consent;
        consent.allow_payload_change.fill(true);consent.allow_activation.fill(true);
        consent.allow_ordinary_additions=true;
        const auto loudness=canonical::direct_endpoint_permissions(consent,{false,false,false,true});
        QVERIFY(canonical::instance_delta_permitted(*fixed,*changed,loudness));
        QVERIFY(canonical::exact_draft_current(*fixed,*changed,fixed->chain,fixed->bindings));
        const auto delta=canonical::draft_delta(*fixed,*changed);
        QVERIFY(delta&&delta->size()==2U);
        QVERIFY(delta->front().slot==canonical::Slot::input_gain&&delta->front().instance==extra);
        QVERIFY(delta->back().slot==canonical::Slot::p2&&delta->back().instance==*primary[6]);
        const auto reconstructed=canonical::reconstruct_delta(*fixed,*delta);
        QVERIFY(reconstructed&&reconstructed->candidate_identity==changed->candidate_identity);
        QVERIFY(canonical::product_delta_permitted(*fixed,*changed,loudness));
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> requests{{
            {canonical::Slot::input_gain,*primary[0],F::gain_db,{},{},{}},
            {canonical::Slot::input_gain,extra,F::gain_db,{},{},{}}}};
        const auto coordinates=canonical::search_coordinates(*fixed,*changed,requests,44100,loudness);
        QVERIFY(coordinates);
        // The automatically generated inventory must include both active
        // gain instances, without duplicating the changed secondary gain.
        const auto automatic=canonical::seed_strength_coordinates(*fixed,*changed,44100,loudness,{},true);
        QVERIFY(automatic&&automatic->bindings.size()==2U);
        for(const auto& req:requests)
            QCOMPARE(std::count_if(automatic->bindings.begin(),automatic->bindings.end(),
                [&](const auto& bound){return canonical::same_coordinate(req,bound.request);}),1);
        const auto changedOnly=canonical::seed_strength_coordinates(*fixed,*changed,44100,loudness);
        QVERIFY(changedOnly&&changedOnly->bindings.size()==1U);
        QVERIFY(changedOnly->bindings.front().request.instance==extra);
        const std::array<double,2> values{0.75,1.0};
        const auto decoded=canonical::decode_coordinates(*fixed,*changed,*coordinates,values);
        QVERIFY(decoded);
        const auto first=dsp::GainParameters::create(3.0);
        const auto second=dsp::GainParameters::create(6.0);
        QVERIFY(first&&second);
        QVERIFY(decoded->bindings[0].parameters==dsp::ModuleParameterPayload{*first.value()});
        QVERIFY(decoded->bindings[6].parameters==dsp::ModuleParameterPayload{*second.value()});
        for(std::size_t i=1;i<decoded->bindings.size();++i)
            if(i!=6U)QVERIFY(decoded->bindings[i]==changed->bindings[i]);
        QVERIFY(canonical::product_delta_permitted(*fixed,*decoded,loudness));
        auto oldPolicy=loudness;oldPolicy.allow_ordinary_additions=false;
        QVERIFY(!canonical::product_delta_permitted(*fixed,*changed,oldPolicy));
        QVERIFY(!canonical::instance_delta_permitted(*fixed,*changed,
            canonical::direct_endpoint_permissions(consent,{false,true,false,false})));
        auto denied=loudness;denied.allow_payload_change[6]=false;
        QVERIFY(!canonical::instance_delta_permitted(*fixed,*changed,denied));
        denied=loudness;denied.allow_activation[6]=false;
        QVERIFY(!canonical::instance_delta_permitted(*fixed,*changed,denied));
        auto tampered=*changed;tampered.bindings[0].parameters=*updated.value();
        QVERIFY(!canonical::instance_delta_permitted(*fixed,tampered,loudness));
        QVERIFY(!canonical::instance_delta_permitted(*base,*changed,loudness));
        QVERIFY(!changed->authorizes_apply());
    }
    void canonicalExpandedDeltaRequiresExplicitFamilyPermission() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
        const auto extra=id("be000000-0000-4000-8000-000000000719");
        const std::vector<canonical::OrdinaryAddition> additions{
            {6U,extra,"rgsml.dsp.gain",*gain.value()}};
        const auto staged=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,additions);
        QVERIFY(staged);
        const canonical::CandidateDraft candidate{staged->registry,staged->chain,staged->bindings,
            staged->before_identity,staged->after_identity};
        canonical::SeedPermissions consent;consent.allow_payload_change[0]=true;
        consent.allow_activation[0]=true;
        QVERIFY(!canonical::delta_permitted(*base,candidate,consent));
        consent.allow_ordinary_additions=true;
        QVERIFY(canonical::delta_permitted(*base,candidate,consent));
        QVERIFY(canonical::protected_product_p2_unchanged(*base,candidate));
        consent.allow_activation[0]=false;
        QVERIFY(!canonical::delta_permitted(*base,candidate,consent));
        consent.allow_activation[0]=true;
        auto corrupt=candidate;corrupt.bindings.front().parameters=*gain.value();
        QVERIFY(!canonical::delta_permitted(*base,corrupt,consent));
        QVERIFY(!canonical::protected_product_p2_unchanged(*base,corrupt));
        corrupt=candidate;corrupt.candidate_identity.push_back(1U);
        QVERIFY(!canonical::delta_permitted(*base,corrupt,consent));
        const auto decoded=canonical::reconstruct_ordinary_additions(base->registry,base->chain,base->bindings,
            candidate.chain,candidate.bindings);
        QVERIFY(decoded&&decoded->size()==1U&&decoded->front().instance==extra);
    }
    void canonicalDraftDeltaReconstructsExactGraph() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        auto changes=canonical::draft_delta(*base,*center);
        QVERIFY(changes&&changes->size()==1U);
        const auto& item=changes->front();
        QVERIFY(item.slot==canonical::Slot::input_gain&&item.instance==base->bindings[0].instance_id);
        QCOMPARE(std::get<dsp::GainParameters>(item.before).gain_db(),0.0);
        QCOMPARE(std::get<dsp::GainParameters>(item.after).gain_db(),3.0);
        const auto roundtrip=canonical::reconstruct_delta(*base,*changes);
        QVERIFY(roundtrip&&roundtrip->candidate_identity==center->candidate_identity);
        changes->front().prior_bypass=true;
        QVERIFY(!canonical::reconstruct_delta(*base,*changes));
        changes->front().prior_bypass=false;
        changes->push_back(changes->front());
        QVERIFY(!canonical::reconstruct_delta(*base,*changes));
    }
    void canonicalDeltaPermissionDoesNotImplicitlyActivateOrDisable() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto transient=dsp::TransientShaperParameters::create(1.0,0.0);QVERIFY(transient);
        const canonical::SlotEdit edit{canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(candidate);
        canonical::SeedPermissions allow;
        allow.allow_payload_change[3]=true;
        QVERIFY(!canonical::delta_permitted(*base,*candidate,allow));
        allow.allow_activation[3]=true;
        QVERIFY(canonical::delta_permitted(*base,*candidate,allow));
        allow.allow_payload_change[3]=false;
        QVERIFY(!canonical::delta_permitted(*base,*candidate,allow));
        const canonical::SlotEdit disable{canonical::Slot::input_gain,base->bindings[0].instance_id,
            base->bindings[0].parameters,true};
        const auto disabled=canonical::draft(*base,std::span<const canonical::SlotEdit>{&disable,1});QVERIFY(disabled);
        allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        QVERIFY(!canonical::delta_permitted(*base,*disabled,allow));
    }
    void canonicalDeltaComplexityCountsActualChangedBands() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto enabled=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000701"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,1.0,0.707});
        const auto disabled=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000702"),
            false,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,1.0,0.707});
        QVERIFY(enabled&&disabled);
        const auto eq=dsp::ParametricEqParameters::create({*enabled.value(),*disabled.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(candidate);
        const auto cost=canonical::delta_complexity(*base,*candidate);QVERIFY(cost);
        QCOMPARE(cost->modules,1U);QCOMPARE(cost->bands,1U);
        const auto gain=canonical_gain_fixture_draft(*base,2.0);QVERIFY(gain);
        const auto gainCost=canonical::delta_complexity(*base,*gain);QVERIFY(gainCost);
        QCOMPARE(gainCost->modules,1U);QCOMPARE(gainCost->bands,0U);
    }
    void canonicalLegacyRetirementRequiresExplicitPermission() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
        m09::AbstractFamilyChoice family;family.loudness=m09::LoudnessMode::gain;
        const std::vector<m09::NativeRoleSeed> roles{
            {m09::IntentRole::loudness_gain,id("be000000-0000-4000-8000-000000000703"),
                uuid("be000000-0000-4000-8000-000000000704"),*gain.value()}};
        const auto graph=m09::assemble_native_artistic_role_graph(*base->registry,family,roles,1U);QVERIFY(graph);
        QVERIFY(!canonical::stage_legacy_retirement(base->registry,graph->linked,graph->bindings,false));
        const auto staged=canonical::stage_legacy_retirement(base->registry,graph->linked,graph->bindings,true);
        QVERIFY(staged&&!staged->authorizes_apply());
        QVERIFY(staged->previous.instances().size()==1U&&staged->proposed.instances().empty());
        QVERIFY(staged->previous_bindings==graph->bindings);
        QVERIFY(staged->matches(graph->linked,graph->bindings));
        QVERIFY(!staged->matches(staged->proposed,{}));
        QCOMPARE(staged->proposed.revision(),graph->linked.revision()+1U);
        QVERIFY(!canonical::stage_legacy_retirement(base->registry,base->chain,base->bindings,true));
    }
    void canonicalFreshConformanceRejectsReusedEvidence() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto candidate=canonical_gain_fixture_draft(*base,3.0);QVERIFY(candidate);
        auto accepted=canonical_scheduler_fixture_evidence(*candidate,1.0);
        auto fresh=accepted;fresh.pass=canonical::QualificationPass::fresh_replay;
        const auto copied=canonical::compare_fresh_canonical_evidence(accepted,fresh);
        QVERIFY(!copied.independent_ticket&&!copied.native_numerical_evidence_passed());
        fresh.ticket="different-ticket";
        const auto noContext=canonical::compare_fresh_canonical_evidence(accepted,fresh);
        QVERIFY(noContext.independent_ticket&&!noContext.same_context&&!noContext.native_numerical_evidence_passed());
        QVERIFY(!noContext.authorizes_apply()&&!noContext.authorizes_verified());
    }
    void canonicalIdirPolicyRejectsUnboundedWork() {
        canonical::IDIRPolicy policy;
        QVERIFY(canonical::valid_idir_policy(policy));
        policy.max_attempts=801U;QVERIFY(!canonical::valid_idir_policy(policy));
        policy.max_attempts=12U;policy.max_passes=3U;QVERIFY(!canonical::valid_idir_policy(policy));
        policy.max_passes=2U;policy.step=0.0;QVERIFY(!canonical::valid_idir_policy(policy));
        policy.step=0.125;policy.minimum_improvement=-1.0;QVERIFY(!canonical::valid_idir_policy(policy));
        policy.minimum_improvement=1e-6;
        QCOMPARE(canonical::idir_pass_step(policy,1U),0.125);
        policy.finer_second_pass=true;
        QCOMPARE(canonical::idir_pass_step(policy,0U),0.125);
        QCOMPARE(canonical::idir_pass_step(policy,1U),0.0625);
    }
    void canonicalIdirReservedFinePassRespectsTotalBudget() {
        canonical::IDIRPolicy policy;policy.reserve_second_pass=true;
        QVERIFY(!canonical::valid_idir_policy(policy));
        policy.coordinate_pair_blocks=true;policy.finer_second_pass=true;
        QVERIFY(canonical::valid_idir_policy(policy));
        policy.max_attempts=7U;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),5U);
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,1U),7U);
        policy.gain_coupled_second_pass=true;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),3U);
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,1U),7U);
        policy.max_attempts=5U;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),1U);
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,1U),5U);
        policy.max_attempts=4U;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),0U);
        policy.max_attempts=3U;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),3U);
        policy.reserve_second_pass=false;
        policy.max_attempts=7U;
        QCOMPARE(canonical::idir_pass_attempt_limit(policy,0U),7U);
        policy.reserve_second_pass=true;policy.max_passes=1U;
        QVERIFY(!canonical::valid_idir_policy(policy));
    }
    void canonicalIdirRebindPreservesImmutableAnchors() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto initial=canonical_gain_fixture_draft(*base,3.0);
        const auto next=canonical_gain_fixture_draft(*base,6.0);QVERIFY(initial&&next);
        const auto original=canonical_gain_fixture_inventory(*base,*initial);QVERIFY(original);
        const auto current=canonical::idir_rebind_inventory(*base,*next,*original);QVERIFY(current);
        QCOMPARE(original->bindings[0].initial_u,0.75);
        QCOMPARE(current->bindings[0].initial_u,1.0);
        const auto distance=canonical::idir_reference_distance(*original,*current);
        QVERIFY(distance);QCOMPARE(*distance,0.25);
        auto tampered=*original;tampered.bindings[0].weight+=1.0;
        QVERIFY(!canonical::idir_rebind_inventory(*base,*next,tampered));
    }
    void canonicalIdirBlockDeduplicatesAndReportsIncompleteBudget() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        std::vector<a::m10_frozen::ExactCacheBytes> seen{center->candidate_identity};
        const auto tooSmall=canonical::idir_decode_block(*base,*center,*inventory,canonical::Slot::input_gain,0.125,1U,seen);
        QVERIFY(tooSmall&&tooSmall->size()==2U);
        seen.push_back(tooSmall->front().candidate_identity);
        const auto remaining=canonical::idir_decode_block(*base,*center,*inventory,canonical::Slot::input_gain,0.125,1U,seen);
        QVERIFY(remaining&&remaining->size()==1U);
        QVERIFY(remaining->front().candidate_identity==tooSmall->back().candidate_identity);
    }
    void canonicalIdirEvidenceRequiresSamePopulationAndGraph() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        auto evidence=canonical_scheduler_fixture_evidence(*center,1.0);
        const auto fixed=canonical_loudness_cost(4.0);
        QVERIFY(canonical::idir_diagnostic_score(*center,evidence,fixed,*inventory,*inventory));
        evidence.target.effective_coverage[3]=0.9;
        QVERIFY(!canonical::idir_diagnostic_score(*center,evidence,fixed,*inventory,*inventory));
        evidence=canonical_scheduler_fixture_evidence(*center,1.0);evidence.candidate_identity.push_back(1);
        QVERIFY(!canonical::idir_diagnostic_score(*center,evidence,fixed,*inventory,*inventory));
        evidence=canonical_scheduler_fixture_evidence(*center,1.0);evidence.residuals[24].weighted_loss=2.0;
        QVERIFY(!canonical::idir_diagnostic_score(*center,evidence,fixed,*inventory,*inventory));
    }
    void canonicalIdirAcceptsOnlyMeasuredStrictImprovement() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto evaluate=[](const canonical::CandidateDraft& draft) {
            const double error=std::get<dsp::GainParameters>(draft.bindings[0].parameters).gain_db()-4.5;
            return std::optional{canonical_scheduler_fixture_evidence(draft,error*error)};
        };
        const auto result=canonical::run_idir_experiment(*base,*center,*evaluate(*center),
            canonical_loudness_cost(20.25),*inventory,canonical::IDIRPolicy{},evaluate);
        QVERIFY(result&&result->ledger.reconciled());
        QVERIFY(!result->authorizes_apply());
        QCOMPARE(std::get<dsp::GainParameters>(result->incumbent.bindings[0].parameters).gain_db(),4.5);
        QCOMPARE(result->ledger.accepted_count(),std::size_t{1});
        QVERIFY(result->ledger.attempts.size()<=12U);
        QCOMPARE(result->score.balanced_target,0.0);
        QVERIFY(base->matches(base->chain,base->bindings));
    }
    void canonicalIdirCoupledLedgerRejectsImpossibleAcceptance() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);QVERIFY(inv);
        const auto runs=canonical::gain_coupled_proposals(*base,*center,*inv,1U,0.0625,{});
        QVERIFY(runs&&runs->size()==4U);
        canonical::IDIRLedger ledger;
        for(const auto& trial:*runs) {
            canonical::IDIRAttempt event{canonical::Slot::transient,center->candidate_identity,trial.candidate_identity};
            event.gain_coupled=true;event.measured=true;
            ledger.attempts.push_back(std::move(event));
        }
        QVERIFY(ledger.reconciled());QCOMPARE(ledger.accepted_count(),std::size_t{0});
        ledger.attempts[0].accepted=true;
        QVERIFY(!ledger.reconciled());
        ledger.attempts[0].accepted=false;
        ledger.attempts[0].block=canonical::Slot::input_gain;
        QVERIFY(!ledger.reconciled());
        canonical::IDIRPolicy policy;policy.gain_coupled_second_pass=true;
        QVERIFY(!canonical::valid_idir_policy(policy));
        policy.coordinate_pair_blocks=true;
        QVERIFY(canonical::valid_idir_policy(policy));
        policy.max_passes=1U;
        QVERIFY(!canonical::valid_idir_policy(policy));
    }
    void canonicalJointProbeDoesNotRequireNovelStandaloneGraph() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);QVERIFY(inv);
        const auto ordinary=canonical::decode_coordinate_pair(*base,*center,*inv,1U,0.0625,{});
        QVERIFY(ordinary&&!ordinary->empty());
        std::vector<a::m10_frozen::ExactCacheBytes> seen;
        for(const auto& item:*ordinary)seen.push_back(item.candidate_identity);
        const auto exhausted=canonical::decode_coordinate_pair(*base,*center,*inv,1U,0.0625,seen);
        QVERIFY(exhausted&&exhausted->empty());
        const auto joint=canonical::next_gain_coupled_block(*base,*center,*inv,
            canonical::Slot::transient,0.0625,0U,4U,seen);
        QVERIFY(joint&&joint->drafts.size()==4U);
        QCOMPARE(joint->proposed_blocks,std::size_t{1});
        const std::array<std::size_t,1> preferred{1U},invalid{0U};
        const auto guided=canonical::next_gain_coupled_block(*base,*center,*inv,
            canonical::Slot::transient,0.0625,0U,4U,seen,preferred);
        QVERIFY(guided&&guided->drafts.size()==joint->drafts.size());
        for(std::size_t i=0;i<joint->drafts.size();++i)
            QVERIFY(guided->drafts[i].candidate_identity==joint->drafts[i].candidate_identity);
        QVERIFY(!canonical::next_gain_coupled_block(*base,*center,*inv,
            canonical::Slot::transient,0.0625,0U,4U,seen,invalid));
        const auto limited=canonical::next_gain_coupled_block(*base,*center,*inv,
            canonical::Slot::transient,0.0625,0U,3U,seen);
        QVERIFY(limited&&limited->drafts.empty());
        QCOMPARE(limited->proposed_blocks,std::size_t{1});
        for(const auto& item:joint->drafts)seen.push_back(item.candidate_identity);
        const auto repeated=canonical::next_gain_coupled_block(*base,*center,*inv,
            canonical::Slot::transient,0.0625,0U,4U,seen);
        QVERIFY(repeated&&repeated->drafts.empty()&&repeated->proposed_blocks==0U);
    }
    void canonicalIdirFinerSecondPassCanImproveAfterCoarseRejection() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto eval=[](const canonical::CandidateDraft& d) {
            const auto x=std::get<dsp::GainParameters>(d.bindings[0].parameters).gain_db()-3.75;
            return std::optional{canonical_scheduler_fixture_evidence(d,x*x)};
        };
        canonical::IDIRPolicy policy;policy.max_attempts=4U;policy.coordinate_pair_blocks=true;
        const auto coarse=canonical::run_idir_experiment(*base,*center,*eval(*center),canonical_loudness_cost(9.0),*inventory,policy,eval);
        QVERIFY(coarse&&coarse->ledger.accepted_count()==0U);
        policy.finer_second_pass=true;
        const auto fine=canonical::run_idir_experiment(*base,*center,*eval(*center),canonical_loudness_cost(9.0),*inventory,policy,eval);
        QVERIFY(fine&&fine->ledger.reconciled()&&fine->ledger.accepted_count()==1U);
        QCOMPARE(std::get<dsp::GainParameters>(fine->incumbent.bindings[0].parameters).gain_db(),3.75);
        QCOMPARE(fine->ledger.attempts.size(),std::size_t{4});
    }
    void canonicalIdirReservedCoupledPassRetainsFourJointTrials() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);QVERIFY(inv);
        const auto eval=[](const canonical::CandidateDraft& d){
            auto e=canonical_scheduler_fixture_evidence(d,2.0);
            e.target.domain_loss[1]=1.0;e.target.effective_coverage[1]=1.0;
            e.residuals[12].residual_mass=1.0;e.residuals[12].weighted_loss=1.0;
            e.target.j_target=1.5;
            return std::optional{e};
        };
        auto fixed=eval(*center)->target;
        fixed.domain_loss[1]=4.0;fixed.domain_loss[3]=4.0;fixed.j_target=4.0;
        canonical::IDIRPolicy policy;policy.max_attempts=7U;policy.coordinate_pair_blocks=true;
        policy.finer_second_pass=true;policy.gain_coupled_second_pass=true;policy.reserve_second_pass=true;
        const auto result=canonical::run_idir_experiment(*base,*center,*eval(*center),fixed,*inv,policy,eval);
        QVERIFY(result&&result->ledger.reconciled());
        QCOMPARE(result->ledger.passes,2U);
        QCOMPARE(result->ledger.attempts.size(),std::size_t{6});
        QCOMPARE(result->ledger.accepted_count(),std::size_t{0});
        QCOMPARE(std::count_if(result->ledger.attempts.begin(),result->ledger.attempts.end(),
            [](const auto& a){return a.gain_coupled;}),std::ptrdiff_t{4});
        QCOMPARE(std::count_if(result->ledger.attempts.begin(),result->ledger.attempts.end(),
            [](const auto& a){return a.pass_index==0U;}),std::ptrdiff_t{2});
        QVERIFY(std::all_of(result->ledger.attempts.begin(),result->ledger.attempts.end(),
            [](const auto& a){return !a.gain_coupled||a.pass_index==1U;}));
        auto invalid=result->ledger;invalid.attempts.back().pass_index=0U;
        QVERIFY(!invalid.reconciled());
        QVERIFY(result->incumbent.candidate_identity==center->candidate_identity);
        // Two repairs leave five attempts for refinement; the complete
        // four-member joint block must still have a chance to run.
        policy.max_attempts=5U;
        const auto tight=canonical::run_idir_experiment(*base,*center,*eval(*center),fixed,*inv,policy,eval);
        QVERIFY(tight&&tight->ledger.reconciled());
        QCOMPARE(tight->ledger.passes,2U);
        QCOMPARE(std::count_if(tight->ledger.attempts.begin(),tight->ledger.attempts.end(),
            [](const auto& a){return a.gain_coupled;}),std::ptrdiff_t{4});
        QVERIFY(tight->ledger.attempts.size()<=5U);
    }
    void canonicalIdirReservedFinePassExecutesCompletePairs() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto eval=[](const canonical::CandidateDraft& d) {
            const auto x=std::get<dsp::GainParameters>(d.bindings[0].parameters).gain_db()-3.75;
            return std::optional{canonical_scheduler_fixture_evidence(d,x*x)};
        };
        canonical::IDIRPolicy policy;policy.max_attempts=4U;policy.coordinate_pair_blocks=true;
        policy.finer_second_pass=true;policy.reserve_second_pass=true;
        const auto result=canonical::run_idir_experiment(*base,*center,*eval(*center),
            canonical_loudness_cost(9.0),*inventory,policy,eval);
        QVERIFY(result&&result->ledger.reconciled());
        QCOMPARE(result->ledger.passes,2U);
        QCOMPARE(result->ledger.attempts.size(),std::size_t{4});
        QCOMPARE(result->ledger.accepted_count(),std::size_t{1});
        QCOMPARE(std::get<dsp::GainParameters>(result->incumbent.bindings[0].parameters).gain_db(),3.75);
        policy.max_attempts=1U;
        const auto limited=canonical::run_idir_experiment(*base,*center,*eval(*center),
            canonical_loudness_cost(9.0),*inventory,policy,eval);
        QVERIFY(limited&&limited->ledger.stop==canonical::IDIRStop::budget_exhausted);
        QVERIFY(limited->ledger.attempts.empty());
    }
    void canonicalIdirInsufficientBudgetNeverStartsPartialBlock() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        std::size_t calls=0;
        const auto evaluate=[&](const canonical::CandidateDraft& trial){
            ++calls;return std::optional{canonical_scheduler_fixture_evidence(trial,0.0)};
        };
        canonical::IDIRPolicy policy;policy.max_attempts=1U;
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,4.0),canonical_loudness_cost(9.0),*inventory,policy,evaluate);
        QVERIFY(result&&result->ledger.stop==canonical::IDIRStop::budget_exhausted);
        QCOMPARE(calls,std::size_t{0});QVERIFY(result->incumbent.candidate_identity==center->candidate_identity);
    }
    void canonicalIdirCancellationKeepsPreviousIncumbent() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        std::atomic<bool> cancellation{false};
        const auto evaluate=[&](const canonical::CandidateDraft& trial){
            cancellation.store(true,std::memory_order_release);
            return std::optional{canonical_scheduler_fixture_evidence(trial,0.0)};
        };
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,4.0),canonical_loudness_cost(9.0),*inventory,
            canonical::IDIRPolicy{},evaluate,&cancellation);
        QVERIFY(result&&result->ledger.stop==canonical::IDIRStop::cancelled);
        QCOMPARE(result->ledger.attempts.size(),std::size_t{1});
        QCOMPARE(result->ledger.accepted_count(),std::size_t{0});
        QVERIFY(result->incumbent.candidate_identity==center->candidate_identity);
    }
    void canonicalIdirSafetyRefusalCannotWin() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto center=canonical_gain_fixture_draft(*base,3.0);QVERIFY(center);
        const auto inventory=canonical_gain_fixture_inventory(*base,*center);QVERIFY(inventory);
        const auto evaluate=[](const canonical::CandidateDraft& trial){
            auto e=canonical_scheduler_fixture_evidence(trial,0.0);
            e.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
            return std::optional{e};
        };
        const auto result=canonical::run_idir_experiment(*base,*center,
            canonical_scheduler_fixture_evidence(*center,4.0),canonical_loudness_cost(9.0),*inventory,
            canonical::IDIRPolicy{},evaluate);
        QVERIFY(result&&result->ledger.reconciled()&&result->ledger.stop==canonical::IDIRStop::converged);
        QCOMPARE(result->ledger.attempts.size(),std::size_t{2});QCOMPARE(result->ledger.accepted_count(),std::size_t{0});
        QVERIFY(std::all_of(result->ledger.attempts.begin(),result->ledger.attempts.end(),[](const auto& event){
            return event.measured&&!event.admissible;
        }));
    }
    void canonicalIdirLedgerRejectsImpossibleAccounting() {
        canonical::IDIRLedger ledger;
        ledger.attempts.push_back({canonical::Slot::input_gain,{1},{2},true,true,true});
        QVERIFY(ledger.reconciled());
        ledger.attempts.push_back({canonical::Slot::input_gain,{2},{3},false,false,true});
        QVERIFY(!ledger.reconciled());
        ledger.attempts.back().accepted=false;
        QVERIFY(ledger.reconciled());
        ledger.attempts.back().trial_identity={2};ledger.attempts.back().center_identity={1};
        QVERIFY(!ledger.reconciled());
    }
    void canonicalSeedGainDestinationsRemainDistinct() {
        const auto base=canonical_fixture();QVERIFY(base);
        canonical::SeedPermissions allow;
        QVERIFY(!canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::input_gain,allow));
        allow.allow_payload_change[0]=true;
        const auto gain=canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::input_gain,allow);
        QVERIFY(gain&&gain->slot==canonical::Slot::input_gain);
        QCOMPARE(std::get<dsp::GainParameters>(gain->payload).gain_db(),2.0);
        allow.allow_payload_change[6]=true;
        QVERIFY(!canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::p2_drive,allow));
        allow.allow_activation[6]=true;
        const auto p2=canonical::canonical_gain_seed(*base,2.0,canonical::GainDestination::p2_drive,allow);
        QVERIFY(p2&&p2->slot==canonical::Slot::p2);
        const auto& p=std::get<dsp::StreamingTruePeakLimiterParameters>(p2->payload);
        QCOMPARE(p.drive_db(),2.0);QCOMPARE(p.ceiling_db_tp(),-1.0);QCOMPARE(p.margin_percent(),2);
        QVERIFY(!canonical::canonical_gain_seed(*base,6.01,canonical::GainDestination::p2_drive,allow));
    }
    void canonicalSeedEqCombinesRoutesWithoutDuplicateModules() {
        const auto mid=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000501"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::MID,dsp::BellPayload{300.0,0.5,0.707});
        const auto tonal=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000502"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,1.0,0.707});
        const auto side=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000503"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,-0.5,0.707});
        QVERIFY(mid&&tonal&&side);
        const auto previous=dsp::ParametricEqParameters::create({*mid.value()});
        const auto t=dsp::ParametricEqParameters::create({*tonal.value()});
        const auto s=dsp::ParametricEqParameters::create({*side.value()});QVERIFY(previous&&t&&s);
        const auto merged=canonical::canonical_eq_seed(*previous.value(),false,&*t.value(),&*s.value());
        QVERIFY(merged&&merged->bands().size()==3U);
        QVERIFY(merged->bands()[0]==*mid.value());
        const auto bypassed=canonical::canonical_eq_seed(*previous.value(),true,&*t.value(),&*s.value());
        QVERIFY(bypassed&&!bypassed->bands()[0].enabled());
        const auto duplicate=dsp::EqBandParameters::create(tonal.value()->band_id(),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,0.5,0.707});
        QVERIFY(duplicate);
        const auto duplicateEq=dsp::ParametricEqParameters::create({*duplicate.value()});QVERIFY(duplicateEq);
        QVERIFY(!canonical::canonical_eq_seed(*previous.value(),false,&*t.value(),&*duplicateEq.value()));
    }
    void canonicalCombinedStereoRequiresExplicitHypothesis() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto side=dsp::EqBandParameters::create(uuid("be000000-0000-4000-8000-000000000725"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,-0.5,0.707});
        QVERIFY(side);
        const auto eq=dsp::ParametricEqParameters::create({*side.value()});
        const auto stereo=dsp::StereoMsParameters::create(0.0,0.5);
        QVERIFY(eq&&stereo);
        m09::NativeFamilySeedBank bank;
        bank.side.push_back({*eq.value(),{},{},{}});
        bank.stereo[0]=m09::NativeStereoSeed{*stereo.value(),0.0,0.5,{},false};
        m09::AbstractFamilyChoice family;family.stereo_side_eq_prefix=1U;family.stereo_mode_index=1U;
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        QVERIFY(!canonical::canonical_seed_family(*base,bank,family,allow));
        const auto combined=canonical::canonical_seed_family(*base,bank,family,allow,
            canonical::GainDestination::input_gain,true);
        QVERIFY(combined&&combined->chain.instances()[1].active()&&combined->chain.instances()[5].active());
        QVERIFY(combined->bindings[1].instance_id==base->bindings[1].instance_id);
        QVERIFY(combined->bindings[5].instance_id==base->bindings[5].instance_id);
        const auto& combinedEq=std::get<dsp::ParametricEqParameters>(combined->bindings[1].parameters);
        QVERIFY(std::find(combinedEq.bands().begin(),combinedEq.bands().end(),*side.value())!=combinedEq.bands().end());
        const auto plan=canonical::seed_strength_coordinates(*base,*combined,48000,allow);
        QVERIFY(plan);
        QVERIFY(std::any_of(plan->bindings.begin(),plan->bindings.end(),[](const auto& item){
            return item.request.slot==canonical::Slot::peq;
        }));
        QVERIFY(std::any_of(plan->bindings.begin(),plan->bindings.end(),[](const auto& item){
            return item.request.slot==canonical::Slot::stereo;
        }));
        bank.standalone_preterminal_observation_required=true;
        QVERIFY(!canonical::canonical_seed_family(*base,bank,family,allow,
            canonical::GainDestination::input_gain,true));
    }
    void canonicalSeedFamilyRetainsOrdinaryDynamicsSlots() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(comp&&transient);
        m09::NativeFamilySeedBank bank;
        bank.macro[0]=m09::NativeCompressorSeed{*comp.value(),0.5,-20.0,false};
        bank.micro[2]=*transient.value();
        m09::AbstractFamilyChoice family;family.macro=m09::MacroMode::linked_max;family.micro=m09::MicroMode::balanced;
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto candidate=canonical::canonical_seed_family(*base,bank,family,allow);
        QVERIFY(candidate&&candidate->chain.instances().size()==7U);
        QVERIFY(candidate->bindings[3].instance_id==base->bindings[3].instance_id);
        QVERIFY(candidate->bindings[4].instance_id==base->bindings[4].instance_id);
        QVERIFY(std::get<dsp::TransientShaperParameters>(candidate->bindings[3].parameters)==*transient.value());
        QVERIFY(std::get<dsp::CompressorParameters>(candidate->bindings[4].parameters)==*comp.value());
        QVERIFY(candidate->chain.instances()[3].active()&&candidate->chain.instances()[4].active());
        allow.allow_activation[4]=false;
        QVERIFY(!canonical::canonical_seed_family(*base,bank,family,allow));
    }
    void canonicalSeedStreamAccountsForEveryRequest() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(2.0);QVERIFY(gain);
        m09::NativeFamilySeedBank bank;
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),2.0,-3.0,false,false};
        m09::AbstractFamilyChoice family;family.loudness=m09::LoudnessMode::gain;
        const std::array<canonical::SeedRequest,5> requests{{
            {family,canonical::GainDestination::input_gain},
            {family,canonical::GainDestination::input_gain},
            {family,canonical::GainDestination::p2_drive},{{},canonical::GainDestination::input_gain},
            {family,canonical::GainDestination::p2_drive}}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto stream=canonical::canonical_seed_stream(*base,bank,requests,allow,1U);
        QVERIFY(stream&&stream->size()==5U);
        QVERIFY((*stream)[0].disposition==canonical::SeedDisposition::ready);
        QVERIFY((*stream)[1].disposition==canonical::SeedDisposition::duplicate);
        QVERIFY((*stream)[2].disposition==canonical::SeedDisposition::budget_excluded);
        QVERIFY((*stream)[3].disposition==canonical::SeedDisposition::not_available);
        QVERIFY((*stream)[4].disposition==canonical::SeedDisposition::duplicate);
    }
    void canonicalHeadroomGainHypothesesRespectFixedPeakAndOrdinaryRange() {
        const auto fractions=canonical::headroom_gain_fractions(std::pow(10.0,-2.0/20.0),0.0,4.0,0.0);
        QVERIFY(fractions&&fractions->size()==2U);
        QVERIFY(std::abs((*fractions)[0]-0.475)<1e-12);
        QVERIFY(std::abs((*fractions)[1]-0.2375)<1e-12);
        const auto full=canonical::headroom_gain_fractions(0.1,0.0,4.0,0.0);
        QVERIFY(full&&full->empty());
        const auto noRoom=canonical::headroom_gain_fractions(1.0,0.0,4.0,0.0);
        QVERIFY(noRoom&&noRoom->empty());
        const auto range=canonical::headroom_gain_fractions(0.1,0.0,4.0,5.0);
        QVERIFY(range&&range->size()==2U&&(*range)[0]==0.25);
        QVERIFY(!canonical::headroom_gain_fractions(0.0,0.0,4.0,0.0));
        QVERIFY(!canonical::headroom_gain_fractions(0.5,0.1,4.0,0.0));
        QVERIFY(!canonical::headroom_gain_fractions(0.5,0.0,-4.0,0.0));
        QVERIFY(!canonical::headroom_gain_fractions(0.5,0.0,4.0,7.0));
    }
    void canonicalHeadroomGainScheduleUsesOnlyLegalPureGainDrafts() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(4.0);QVERIFY(gain);
        m09::NativeFamilySeedBank bank;
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),4.0,-3.0,false,false};
        m09::AbstractFamilyChoice f;f.loudness=m09::LoudnessMode::gain;
        const std::vector<canonical::SeedRequest> original{{f},{f,canonical::GainDestination::p2_drive}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        auto order=original;
        QVERIFY(canonical::insert_headroom_gain_hypotheses(*base,bank,allow,std::pow(10.0,-2.0/20.0),0.0,order));
        QCOMPARE(order.size(),std::size_t{4});
        QVERIFY(order[0].gain_fraction==1.0&&order[3].gain_destination==canonical::GainDestination::p2_drive);
        const auto stream=canonical::canonical_seed_stream(*base,bank,order,allow,3U);QVERIFY(stream);
        for(std::size_t i=0;i<3U;++i) {
            QVERIFY((*stream)[i].candidate);
            QCOMPARE(std::get<dsp::GainParameters>((*stream)[i].candidate->bindings[0].parameters).gain_db(),
                4.0*order[i].gain_fraction);
        }
        QVERIFY(!canonical::insert_headroom_gain_hypotheses(*base,bank,allow,0.5,0.0,order));
        order=original;allow.allow_payload_change[0]=false;
        QVERIFY(canonical::insert_headroom_gain_hypotheses(*base,bank,allow,0.5,0.0,order));
        QCOMPARE(order.size(),original.size());
    }
    void canonicalJointHeadroomGainUsesLegalMultiDspDraft() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(4.0);QVERIFY(gain);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        QVERIFY(comp);
        m09::NativeFamilySeedBank bank;
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),4.0,-3.0,false,false};
        bank.macro[0]=m09::NativeCompressorSeed{*comp.value(),0.5,-20.0,false};
        m09::AbstractFamilyChoice pure;pure.loudness=m09::LoudnessMode::gain;
        auto joint=pure;joint.macro=m09::MacroMode::linked_max;
        const std::vector<canonical::SeedRequest> original{{pure},{joint}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        auto order=original;
        const auto peak=std::pow(10.0,-2.0/20.0);
        QVERIFY(canonical::insert_headroom_gain_hypotheses(*base,bank,allow,peak,0.0,order));
        QCOMPARE(order.size(),std::size_t{4});
        QVERIFY(canonical::insert_joint_headroom_gain_hypothesis(*base,bank,allow,order));
        QCOMPARE(order.size(),std::size_t{5});
        QCOMPARE(order[2].gain_fraction,order[1].gain_fraction);
        QVERIFY(order[2].family.macro==m09::MacroMode::linked_max);
        QVERIFY(order[4].family.macro==m09::MacroMode::linked_max&&order[4].gain_fraction==1.0);
        const auto stream=canonical::canonical_seed_stream(*base,bank,order,allow,3U);QVERIFY(stream);
        const auto& candidate=(*stream)[2].candidate;QVERIFY(candidate);
        QVERIFY(candidate->chain.instances()[0].active()&&candidate->chain.instances()[4].active());
        QVERIFY(candidate->bindings[0].instance_id==base->bindings[0].instance_id);
        QVERIFY(candidate->bindings[4].instance_id==base->bindings[4].instance_id);
        QVERIFY(std::get<dsp::CompressorParameters>(candidate->bindings[4].parameters)==*comp.value());
        QCOMPARE(std::get<dsp::GainParameters>(candidate->bindings[0].parameters).gain_db(),
            4.0*order[2].gain_fraction);
        QVERIFY(!canonical::insert_joint_headroom_gain_hypothesis(*base,bank,allow,order));
        order=original;allow.allow_activation[4]=false;
        QVERIFY(canonical::insert_headroom_gain_hypotheses(*base,bank,allow,peak,0.0,order));
        QVERIFY(canonical::insert_joint_headroom_gain_hypothesis(*base,bank,allow,order));
        QCOMPARE(order.size(),std::size_t{4});
        order=original;
        QVERIFY(canonical::insert_joint_headroom_gain_hypothesis(*base,bank,allow,order));
        QCOMPARE(order.size(),original.size());
    }
    void canonicalBoundedGainHypothesesUseExactOrdinaryDrafts() {
        namespace m09=a::m09_frozen;
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(4.0);QVERIFY(gain);
        m09::NativeFamilySeedBank bank;
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),4.0,-3.0,false,false};
        m09::AbstractFamilyChoice family;family.loudness=m09::LoudnessMode::gain;
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        std::vector<canonical::SeedRequest> requests{{family,canonical::GainDestination::input_gain}};
        QVERIFY(canonical::insert_bounded_input_gain_hypotheses(requests));
        QCOMPARE(requests.size(),std::size_t{3});
        const auto stream=canonical::canonical_seed_stream(*base,bank,requests,allow,3U);
        QVERIFY(stream&&stream->size()==3U);
        for(std::size_t i=0;i<stream->size();++i) {
            QVERIFY((*stream)[i].candidate);
            QCOMPARE(std::get<dsp::GainParameters>((*stream)[i].candidate->bindings[0].parameters).gain_db(),
                4.0*requests[i].gain_fraction);
        }
        QVERIFY((*stream)[0].candidate->candidate_identity!=(*stream)[1].candidate->candidate_identity);
        QVERIFY((*stream)[1].candidate->candidate_identity!=(*stream)[2].candidate->candidate_identity);
        QVERIFY(!canonical::insert_bounded_input_gain_hypotheses(requests));
        QVERIFY(!canonical::canonical_seed_family(*base,bank,family,allow,
            canonical::GainDestination::input_gain,false,0.0));
        QVERIFY(!canonical::canonical_seed_family(*base,bank,family,allow,
            canonical::GainDestination::p2_drive,false,0.5));
        allow.allow_payload_change[0]=false;
        const auto denied=canonical::canonical_seed_stream(*base,bank,requests,allow,3U);
        QVERIFY(denied);
        for(const auto& item:*denied)QVERIFY(!item.candidate);
    }
    void canonicalSeedPlanValidatesBeforeDispatch() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        const auto fixed=canonical_loudness_cost(9.0);
        const auto plan=canonical::plan_seed_screen(stream,fixed,1U);
        QVERIFY(plan&&plan->budget_exhausted&&plan->indices==std::vector<std::size_t>{0U});
        stream[1].candidate=*first;
        QVERIFY(!canonical::plan_seed_screen(stream,fixed,2U));
        QVERIFY(!canonical::plan_seed_screen(stream,fixed,1U)); // validate beyond the physical cap
        stream[1].disposition=canonical::SeedDisposition::not_available;
        QVERIFY(!canonical::plan_seed_screen(stream,fixed,2U));
        QVERIFY(!canonical::plan_seed_screen(stream,fixed,1U));
        stream[1].candidate.reset();
        stream[1].disposition=static_cast<canonical::SeedDisposition>(255U);
        QVERIFY(!canonical::plan_seed_screen(stream,fixed,1U));
        stream[1].disposition=canonical::SeedDisposition::budget_excluded;
        const auto exhausted=canonical::plan_seed_screen(stream,fixed,1U);
        QVERIFY(exhausted&&exhausted->budget_exhausted&&exhausted->indices.size()==1U);
    }
    void canonicalParallelSeedsReduceInStreamOrder() {
        using namespace std::chrono_literals;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
        canonical::SeedParallelContext ctx{runtime,{},[]{
            const auto now=canonical::SeedBatchRuntime::Clock::now();
            return std::optional{canonical::SeedBatchRuntime::Sample{now,{1024U,1024U},{0U,0U},true}};
        }};
        std::atomic<unsigned> arrived{0U};
        std::atomic<bool> secondDone{false},overlap{false};
        const auto result=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial) {
                arrived.fetch_add(1U,std::memory_order_acq_rel);
                const auto deadline=std::chrono::steady_clock::now()+2s;
                while(arrived.load(std::memory_order_acquire)<2U&&std::chrono::steady_clock::now()<deadline)
                    std::this_thread::sleep_for(1ms);
                if(trial.candidate_identity==second->candidate_identity)secondDone.store(true,std::memory_order_release);
                else {
                    while(!secondDone.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)
                        std::this_thread::sleep_for(1ms);
                    overlap.store(secondDone.load(std::memory_order_acquire),std::memory_order_release);
                }
                return std::optional{canonical_scheduler_fixture_evidence(trial,1.0)};
            },ctx);
        QVERIFY(result&&result->screen.winner&&*result->screen.winner==0U);
        QCOMPARE(result->invocations,std::size_t{2});QCOMPARE(result->companion_completed,std::size_t{1});
        QVERIFY(overlap.load(std::memory_order_acquire)&&runtime.clean());
        QVERIFY(!result->authorizes_apply());
        QCOMPARE(result->screen.trials[0].stream_index,std::size_t{0});
        QCOMPARE(result->screen.trials[1].stream_index,std::size_t{1});
    }
    void canonicalProfileSeedBatchesQualifyTwoFourEight() {
        namespace o=rgsml::app::offline;
        const auto base=canonical_fixture();QVERIFY(base);
        std::vector<canonical::SeedStreamEntry> stream;
        for(unsigned i=1;i<=16;++i){
            const auto draft=canonical_gain_fixture_draft(*base,static_cast<double>(i)*0.25);
            QVERIFY(draft);stream.push_back({{},canonical::SeedDisposition::ready,*draft});
        }
        for(const auto profile:{o::ProcessingProfile::background,o::ProcessingProfile::balanced,o::ProcessingProfile::high_performance,o::ProcessingProfile::automatic}){
            const auto width=o::profile_lane_cap(profile);
            canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
            auto request=std::make_shared<o::ProcessingProfileRequest>(profile);
            canonical::SeedParallelContext ctx{runtime,{},[]{
                const auto now=canonical::SeedBatchRuntime::Clock::now();
                return std::optional{canonical::SeedBatchRuntime::Sample{now,{1024U,1024U},{0U,0U},true}};
            },request,[]{return std::optional{o::CpuObservation{o::CpuClock::now(),32U,10000U}};}};
            std::atomic<unsigned> calls{0U};
            const auto result=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),16U,
                [&](const canonical::CandidateDraft& trial){
                    calls.fetch_add(1U,std::memory_order_relaxed);
                    return std::optional{canonical_scheduler_fixture_evidence(trial,1.0)};
                },ctx);
            QVERIFY(result&&result->screen.winner&&*result->screen.winner==0U);
            QCOMPARE(calls.load(),16U);
            QCOMPARE(result->companion_completed,static_cast<std::size_t>(16U-16U/width));
            QCOMPARE(result->serial_fallbacks,std::size_t{0});
            for(std::size_t i=0;i<16U;++i)QCOMPARE(result->screen.trials[i].stream_index,i);
            QVERIFY(runtime.clean());
        }
    }
    void canonicalParallelSeedResourceDenialFallsBackExactlyOnce() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
        canonical::SeedParallelContext ctx{runtime,{},[]{
            return std::optional<canonical::SeedBatchRuntime::Sample>{};
        }};
        const auto owner=std::this_thread::get_id();
        std::atomic<unsigned> calls{0U};std::atomic<bool> companion{false};
        const auto result=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial) {
                calls.fetch_add(1U,std::memory_order_relaxed);
                if(std::this_thread::get_id()!=owner)companion.store(true,std::memory_order_release);
                const bool unsafe=trial.candidate_identity==second->candidate_identity;
                auto evidence=canonical_scheduler_fixture_evidence(trial,unsafe?0.0:1.0);
                if(unsafe)evidence.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
                return std::optional{evidence};
            },ctx);
        QVERIFY(result&&result->screen.winner&&*result->screen.winner==0U);
        QCOMPARE(calls.load(),2U);QCOMPARE(result->companion_completed,std::size_t{0});
        QCOMPARE(result->serial_fallbacks,std::size_t{1});
        QVERIFY(!companion.load()&&runtime.clean());
        QVERIFY(!result->screen.trials[1].admissible);
    }
    void canonicalParallelSeedCancellationDiscardsJoinedBatch() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        canonical::SeedBatchRuntime runtime({64U,64U});QVERIFY(runtime.begin());
        std::atomic<bool> cancelled{false};std::atomic<unsigned> calls{0U},active{0U};
        canonical::SeedParallelContext ctx{runtime,{&cancelled},[]{
            const auto now=canonical::SeedBatchRuntime::Clock::now();
            return std::optional{canonical::SeedBatchRuntime::Sample{now,{1024U,1024U},{0U,0U},true}};
        }};
        const auto result=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial) {
                calls.fetch_add(1U);active.fetch_add(1U);
                cancelled.store(true,std::memory_order_release);
                auto evidence=canonical_scheduler_fixture_evidence(trial,1.0);
                active.fetch_sub(1U);
                return std::optional{evidence};
            },ctx);
        QVERIFY(result&&result->screen.cancelled&&!result->screen.winner&&!result->screen.evidence);
        QCOMPARE(active.load(),0U);
        QCOMPARE(result->invocations,static_cast<std::size_t>(calls.load()));
        QVERIFY(result->invocations>=1U&&result->invocations<=2U&&runtime.clean());
    }
    void canonicalParallelRuntimeRequiresOwnerEpoch() {
        canonical::SeedBatchRuntime runtime({64U,64U});
        QVERIFY(!runtime.ready());
        auto foreign=std::async(std::launch::async,[&runtime]{
            return runtime.begin()||runtime.ready();
        });
        QVERIFY(!foreign.get());
        QVERIFY(runtime.begin()&&runtime.ready());
        QVERIFY(!runtime.begin());
        QVERIFY(runtime.clean());
    }
    void canonicalParallelSeedsRespectTransportAndStaleSample() {
        using namespace std::chrono_literals;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0),second=canonical_gain_fixture_draft(*base,2.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        const auto evaluate=[](const canonical::CandidateDraft& trial){
            return std::optional{canonical_scheduler_fixture_evidence(trial,1.0)};
        };
        canonical::SeedBatchRuntime staleRuntime({64U,64U});QVERIFY(staleRuntime.begin());
        canonical::SeedParallelContext stale{staleRuntime,{},[]{
            const auto time=canonical::SeedBatchRuntime::Clock::now()-2s;
            return std::optional{canonical::SeedBatchRuntime::Sample{time,{1024U,1024U},{0U,0U},true}};
        }};
        const auto rejected=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),2U,evaluate,stale);
        QVERIFY(rejected&&rejected->invocations==2U&&rejected->companion_completed==0U&&rejected->serial_fallbacks==1U);
        QVERIFY(staleRuntime.clean());
        rgsml::app::offline::PlaybackAdmission playback;
        playback.publish(false);
        canonical::SeedBatchRuntime busyRuntime({64U,64U});QVERIFY(busyRuntime.begin());
        canonical::SeedParallelContext busy{busyRuntime,{nullptr,&playback,true},[]{
            const auto time=canonical::SeedBatchRuntime::Clock::now();
            return std::optional{canonical::SeedBatchRuntime::Sample{time,{1024U,1024U},{0U,0U},true}};
        }};
        const auto fallback=canonical::screen_canonical_seeds_parallel(stream,canonical_loudness_cost(9.0),2U,evaluate,busy);
        QVERIFY(fallback&&fallback->invocations==2U&&fallback->companion_completed==0U&&fallback->serial_fallbacks==1U);
        QVERIFY(busyRuntime.clean());
        QVERIFY(fallback->screen.winner==rejected->screen.winner);
    }
    void canonicalSeedScreenRejectsUnsafeBestLoss() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto a1=canonical_gain_fixture_draft(*base,1.0);
        const auto a2=canonical_gain_fixture_draft(*base,2.0);QVERIFY(a1&&a2);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*a1},
            {{},canonical::SeedDisposition::ready,*a2}};
        const auto result=canonical::screen_canonical_seeds(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial){
                const bool unsafe=trial.candidate_identity==a2->candidate_identity;
                auto e=canonical_scheduler_fixture_evidence(trial,unsafe?0.0:1.0);
                if(unsafe)e.safety.protected_k.reason=a::m11_frozen::NoRegressionReason::protected_component_regressed;
                return std::optional{e};
            });
        QVERIFY(result&&result->winner&&*result->winner==0U&&result->evidence);
        QVERIFY(result->trials[0].admissible&&!result->trials[1].admissible);
        QVERIFY(!result->authorizes_apply());
    }
    void canonicalMeasuredPeakRepairIsOnlyNewOrdinaryHypothesis() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(5.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto parent=canonical::draft(*base,edits);QVERIFY(parent);
        auto measured=canonical_scheduler_fixture_evidence(*parent,1.0);
        measured.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
        measured.full_m16_peak=std::pow(10.0,3.0/20.0);
        measured.independent_ceiling=0.0;
        const canonical::SeedScreenEntry trial{0U,true,false,{},canonical::summarize_attempt(measured),0};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto proposed=canonical::propose_peak_repair(*base,*parent,trial,allow,0.0,true);
        QVERIFY(proposed);
        QVERIFY(std::abs(proposed->attenuation_db-3.1)<1e-12);
        QVERIFY(std::abs(std::get<dsp::GainParameters>(proposed->draft.bindings[0].parameters).gain_db()-1.9)<1e-12);
        QVERIFY(proposed->draft.bindings[3]==parent->bindings[3]);
        QVERIFY(proposed->draft.candidate_identity!=parent->candidate_identity);
        QVERIFY(!proposed->draft.authorizes_apply());
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,trial,allow,0.0,false));
        auto protectedFailure=trial;protectedFailure.observation->protected_pass=false;
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,protectedFailure,allow,0.0,true));
        auto stereoFailure=trial;stereoFailure.observation->stereo_pass=false;
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,stereoFailure,allow,0.0,true));
        auto invalidScope=trial;invalidScope.observation->peak_reason=a::m10_frozen::P2ActualM16SafetyReason::unbound_or_invalid_source;
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,invalidScope,allow,0.0,true));
        auto missingCeiling=trial;missingCeiling.observation->independent_ceiling.reset();
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,missingCeiling,allow,0.0,true));
        auto contradictory=trial;contradictory.observation->full_m16_peak=0.9;
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,contradictory,allow,0.0,true));
        auto missingPeak=trial;missingPeak.observation->full_m16_peak.reset();
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,missingPeak,allow,0.0,true));
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,trial,allow,-3.0,true));
        allow.allow_payload_change[0]=false;
        QVERIFY(!canonical::propose_peak_repair(*base,*parent,trial,allow,0.0,true));
    }
    void canonicalPeakRepairRoundUsesFreshIndependentAdmission() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto parent=canonical_gain_fixture_draft(*base,5.0);QVERIFY(parent);
        const std::vector<canonical::SeedStreamEntry> stream{{{},canonical::SeedDisposition::ready,*parent}};
        const auto fixed=canonical_loudness_cost(9.0);
        const auto rejected=[&](const canonical::CandidateDraft& d){
            auto e=canonical_scheduler_fixture_evidence(d,1.0);
            e.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
            e.full_m16_peak=std::pow(10.0,3.0/20.0);e.independent_ceiling=0.0;
            return std::optional{e};
        };
        const auto screen=canonical::screen_canonical_seeds(stream,fixed,1U,rejected);
        QVERIFY(screen&&!screen->winner&&!screen->evidence);
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto unsafe=canonical::evaluate_peak_repairs(*base,stream,*screen,fixed,allow,0.0,true,2U,rejected);
        QVERIFY(unsafe&&unsafe->attempts.size()==1U&&!unsafe->winner&&!unsafe->evidence);
        std::size_t calls=0;
        const auto safe=[&](const canonical::CandidateDraft& d){
            ++calls;
            return std::optional{canonical_scheduler_fixture_evidence(d,2.0)};
        };
        const auto rescued=canonical::evaluate_peak_repairs(*base,stream,*screen,fixed,allow,0.0,true,2U,safe);
        QVERIFY(rescued&&rescued->winner&&rescued->evidence&&rescued->attempts.size()==1U);
        QCOMPARE(calls,std::size_t{1});
        QVERIFY(rescued->evidence->candidate_identity==rescued->attempts[0].proposal.draft.candidate_identity);
        QVERIFY(rescued->evidence->candidate_identity!=parent->candidate_identity);
        std::atomic<bool> cancel{false};
        const auto cancelled=canonical::evaluate_peak_repairs(*base,stream,*screen,fixed,allow,0.0,true,2U,
            [&](const canonical::CandidateDraft& d){cancel.store(true);return safe(d);},&cancel);
        QVERIFY(cancelled&&cancelled->cancelled&&!cancelled->winner&&!cancelled->evidence);
    }
    void canonicalPeakRepairIntegratedSearchUsesSharedCap() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto parent=canonical_gain_fixture_draft(*base,5.0);QVERIFY(parent);
        const std::vector<canonical::SeedStreamEntry> stream{{{},canonical::SeedDisposition::ready,*parent}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        canonical::SearchBudget budget;budget.total_attempts=5U;budget.seed_attempts=1U;
        budget.peak_repair_attempts=1U;budget.refinement.coordinate_pair_blocks=true;
        const auto eval=[&](const canonical::CandidateDraft& d){
            const auto x=std::get<dsp::GainParameters>(d.bindings[0].parameters).gain_db()-1.9;
            auto e=canonical_scheduler_fixture_evidence(d,x*x+1.0);
            if(d.candidate_identity==parent->candidate_identity){
                e.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
                e.full_m16_peak=std::pow(10.0,3.0/20.0);e.independent_ceiling=0.0;
            }
            return std::optional{e};
        };
        const auto coordinates=[&](const canonical::CandidateDraft& d){
            return canonical_gain_fixture_inventory(*base,d);
        };
        const auto result=canonical::run_search_experiment(*base,stream,canonical_loudness_cost(20.0),budget,allow,
            eval,coordinates,nullptr,nullptr,{false,false,false,true},0.0);
        QVERIFY(result&&result->peak_repairs&&result->peak_repairs->winner&&result->refinement);
        QVERIFY(!result->screen.winner&&result->refinement_seed&&result->refinement_evidence);
        QVERIFY(result->refinement_seed->candidate_identity==result->peak_repairs->attempts[0].proposal.draft.candidate_identity);
        QCOMPARE(result->qualification_attempts,1U+result->peak_repairs->attempts.size()+result->refinement->ledger.attempts.size());
        QVERIFY(result->qualification_attempts<=budget.total_attempts-budget.reserved_fresh_attempts);
        QVERIFY(!result->no_improvement);
        QVERIFY(!canonical::run_search_experiment(*base,stream,canonical_loudness_cost(20.0),budget,allow,
            eval,coordinates,nullptr,nullptr,{false,false,false,true}));
    }
    void canonicalPeakRepairPlanDeduplicatesAndNeverReusesRejectedParent() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto parent=canonical_gain_fixture_draft(*base,5.0);QVERIFY(parent);
        auto evidence=canonical_scheduler_fixture_evidence(*parent,1.0);
        evidence.safety.peak.reason=a::m10_frozen::P2ActualM16SafetyReason::exceeded;
        evidence.full_m16_peak=std::pow(10.0,3.0/20.0);
        evidence.independent_ceiling=0.0;
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        canonical::SeedScreenResult screen;
        screen.trials.push_back({0U,true,false,{},canonical::summarize_attempt(evidence),0});
        std::vector<canonical::SeedStreamEntry> stream{{{},canonical::SeedDisposition::ready,*parent}};
        const auto plan=canonical::plan_peak_repairs(*base,stream,screen,allow,0.0,true,2U);
        QVERIFY(plan&&plan->size()==1U);
        QVERIFY(!screen.winner&&!screen.evidence);
        stream.push_back({{},canonical::SeedDisposition::ready,plan->front().draft});
        const auto duplicate=canonical::plan_peak_repairs(*base,stream,screen,allow,0.0,true,2U);
        QVERIFY(duplicate&&duplicate->empty());
        screen.trials.push_back(screen.trials.front());
        QVERIFY(!canonical::plan_peak_repairs(*base,stream,screen,allow,0.0,true,2U));
    }
    void canonicalSeedScreenCancellationClearsWinner() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto first=canonical_gain_fixture_draft(*base,1.0);
        const auto second=canonical_gain_fixture_draft(*base,2.0);QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        std::atomic<bool> cancellation{false};
        std::size_t calls=0;
        const auto result=canonical::screen_canonical_seeds(stream,canonical_loudness_cost(9.0),2U,
            [&](const canonical::CandidateDraft& trial) {
                ++calls;
                if(calls==2U)cancellation.store(true,std::memory_order_release);
                return std::optional{canonical_scheduler_fixture_evidence(trial,1.0)};
            },&cancellation);
        QVERIFY(result&&result->cancelled&&!result->winner&&!result->evidence);
        QCOMPARE(calls,std::size_t{2});
    }
    void canonicalNativeIdirRunsRealGainFixture_data() {
        QTest::addColumn<bool>("includeP2");
        QTest::newRow("bypassed-P2")<<true;
        QTest::newRow("absent-P2")<<false;
    }
    void canonicalNativeIdirRunsRealGainFixture() {
        namespace m10=a::m10_frozen;
        QFETCH(bool,includeP2);
        const auto base=canonical_fixture(includeP2);QVERIFY(base);
        const auto fs=core::SampleRate::create(48000);
        const auto frames=core::FrameCount::create(48000*12);
        const auto block=core::FrameCount::create(4096);
        QVERIFY(fs&&frames&&block);
        const auto format=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::MONO_C);
        QVERIFY(format);
        auto source=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());
        auto gold=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());
        QVERIFY(source&&gold);
        const auto left=source.value()->mutable_view().channel(0);
        const auto right=gold.value()->mutable_view().channel(0);
        QVERIFY(left&&right);
        for(std::size_t i=0;i<left.value()->size();++i) {
            const double t=static_cast<double>(i)/48000.0;
            const double envelope=0.7+0.3*std::sin(2.0*std::numbers::pi*0.8*t);
            const double v=envelope*(0.12*std::sin(2.0*std::numbers::pi*55.0*t)+
                0.08*std::sin(2.0*std::numbers::pi*440.0*t)+0.04*std::sin(2.0*std::numbers::pi*2200.0*t));
            (*left.value())[i]=v;(*right.value())[i]=v*std::pow(10.0,2.0/20.0);
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});
        QVERIFY(empty);
        const auto request=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(request);
        auto pcm=render::render_preview(*request.value(),*base->registry);QVERIFY(pcm);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*pcm.value()));
        const a::OfflineProductOwnerStamp stamp{71U,72U,73U,"canonical-fixture","source","canonical-fixture","reference"};
        const auto common=a::build_current_native_common_analysis_spec(48000,48000,true);
        QVERIFY(common);
        const auto pair=a::measure_original_prepared_reference_native_once(prepared->buffer(),
            a::native_product_original_identity(stamp,a::OriginalProductRole::prepared),common->prepared,
            *gold.value(),a::native_product_original_identity(stamp,a::OriginalProductRole::reference),
            common->reference,common->common,1e-12,true,true,true);
        QVERIFY(pair);
        auto spec=common->prepared;
        QVERIFY(a::bind_product_native_fft_metadata(spec,48000U));
        QVERIFY(a::bind_original_pair_profile_common(spec,*pair.value()));
        m10::NativeDefinitionPolicy definitions;
        definitions.exact_density_floor=1e-12;
        definitions.exact_current_registry_and_phase6_policy_attested=true;
        for(std::size_t i=0;i<definitions.records.size();++i){
            const auto& binding=a::m07_frozen::kBindings[i];
            definitions.records[i]={std::string(binding.binding_id),std::string(binding.source_feature_id),
                "canonical-native-fixture-"+std::to_string(i)};
        }
        definitions.records[9].exact_dependency=definitions.records[8].exact_dependency;
        const m10::P2NativeProductWorkerScope owners{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const std::string generation="canonical-native-fixture-generation",fixedTicket="canonical-native-fixed";
        const auto fixed=m10::measure_current_product_fixed(owners,*pair.value(),spec,generation,
            fixedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,fixedTicket,spec);
            });
        QVERIFY(fixed);
        const a::m08_frozen::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
        const std::array<bool,4> requested{false,false,false,true};
        const auto assessed=a::m11_frozen::assess_native_fixed_targets(*fixed,amount,requested);
        QVERIFY(assessed.valid_current&&!assessed.all_requested_targets_met);
        const auto first=canonical_gain_fixture_draft(*base,0.5);
        const auto second=canonical_gain_fixture_draft(*base,1.0);
        QVERIFY(first&&second);
        const std::vector<canonical::SeedStreamEntry> stream{
            {{},canonical::SeedDisposition::ready,*first},{{},canonical::SeedDisposition::ready,*second}};
        const auto screened=canonical::screen_native_canonical_seeds(*base,stream,owners,*pair.value(),
            *fixed,spec,generation,amount,requested,0.0,true,2U);
        QVERIFY(screened&&screened->winner&&screened->evidence);
        QCOMPARE(screened->trials.size(),std::size_t{2});
        QVERIFY(screened->evidence->admissible_diagnostic());
        const auto fixtureFixedCost=m10::diagnostic_native_target_loss(*fixed,fixed->measured_fixed,amount,assessed.corrective);
        const auto fixtureCells=a::rank_native_component_residuals(screened->evidence->components,
            screened->evidence->residuals,fixtureFixedCost,screened->evidence->target);
        QVERIFY(fixtureCells&&!fixtureCells->empty());
        QVERIFY(std::all_of(fixtureCells->begin(),fixtureCells->end(),[](const auto& cell){
            return a::m07_frozen::kBindings[cell.binding_index].domain==a::m07_frozen::Domain::loudness;
        }));
        const auto& selected=*stream[*screened->winner].candidate;
        const auto coordinates=canonical_gain_fixture_inventory(*base,selected);QVERIFY(coordinates);
        canonical::IDIRPolicy policy;policy.max_attempts=2U;policy.max_passes=1U;
        const auto comparison=canonical::compare_native_idir_schedules(*base,selected,*coordinates,owners,
            *pair.value(),*fixed,spec,generation,amount,requested,0.0,true,policy);
        QVERIFY(comparison&&comparison->same_attempt_count);
        const auto* refined=&comparison->whole_block;
        QVERIFY(refined->ledger.reconciled()&&comparison->coordinate_pair.ledger.reconciled());
        QVERIFY(comparison->coordinate_pair.evidence.admissible_diagnostic());
        QVERIFY(refined->incumbent.candidate_identity==comparison->coordinate_pair.incumbent.candidate_identity);
        qInfo("Canonical real IDIR A/B whole=%zu pair=%zu whole_J=%.12g pair_J=%.12g whole_us=%lld pair_us=%lld",
            refined->ledger.attempts.size(),comparison->coordinate_pair.ledger.attempts.size(),
            refined->score.diagnostic_j,comparison->coordinate_pair.score.diagnostic_j,
            static_cast<long long>(comparison->whole_block_elapsed_us),
            static_cast<long long>(comparison->coordinate_pair_elapsed_us));
        QVERIFY(refined->evidence.admissible_diagnostic());
        QVERIFY(!refined->ledger.attempts.empty()&&refined->ledger.attempts.size()<=2U);
        QVERIFY(!refined->authorizes_apply());
        const auto fresh=canonical::FreshNativeReplay::execute(*base,refined->incumbent,refined->evidence,owners,
            *pair.value(),*fixed,spec,generation,amount,requested,0.0,true);
        QVERIFY(fresh);
        QVERIFY(fresh->evidence().ticket!=refined->evidence.ticket);
        QVERIFY(refined->evidence.fresh_pcm_sha256.empty());
        QCOMPARE(fresh->evidence().fresh_pcm_sha256.size(),std::size_t{64});
        const auto digestJob=canonical::NativeDraftJob::create(*base,refined->incumbent,owners);
        QVERIFY(digestJob);
        const auto digestRender=digestJob->execute();
        QVERIFY(digestRender&&digestJob->result_has_expected_scope(*digestRender.value()));
        QVERIFY(rgsml::app::internal::native_pcm_sha256(digestRender.value()->view()).toStdString()==
            fresh->evidence().fresh_pcm_sha256);
        QVERIFY(fresh->conformance().native_numerical_evidence_passed());
        QVERIFY(!fresh->authorizes_apply()&&!fresh->authorizes_verified());
        const auto total=canonical::canonical_diagnostic_total(*base,selected,refined->incumbent,refined->evidence,*fixed,*coordinates);
        QVERIFY(total&&total->delta.modules==1U&&total->delta.bands==0U);
        QCOMPARE(total->raw_target,*refined->evidence.target.j_target);
        QVERIFY(total->total>=refined->score.diagnostic_j);
        QVERIFY(!total->authorizes_apply());
        auto falseAnchor=*coordinates;falseAnchor.bindings[0].reference_u=0.1;
        QVERIFY(!canonical::canonical_diagnostic_total(*base,selected,refined->incumbent,refined->evidence,*fixed,falseAnchor));
        qInfo("Canonical fresh numerical replay: P2=%d configured=%zu required=%zu",includeP2?1:0,
            fresh->conformance().bindings.configured_components,fresh->conformance().bindings.required_components);
        const auto linked=dsp::ProcessingChain::restore(*base->registry,
            {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{});
        QVERIFY(linked);
        canonical::SeedPermissions allow;allow.allow_payload_change[0]=true;
        const auto staged=canonical::ApplyPreview::stage(*base,refined->incumbent,refined->evidence,*fresh,owners,
            *fixed,generation,amount,requested,0.0,*linked.value(),{},allow,false);
        QVERIFY(staged&&!staged->authorizes_apply());
        QVERIFY(staged->still_current(owners,*fixed,generation,amount,requested,0.0,*linked.value(),{}));
        QVERIFY(staged->transaction_preflight_current(owners,*fixed,generation,amount,requested,0.0,
            *linked.value(),{},allow,false));
        QVERIFY(!staged->transaction_preflight_current(owners,*fixed,generation,amount,requested,0.0,
            *linked.value(),{},canonical::SeedPermissions{},false));
        QVERIFY(staged->ordinary().candidate_identity==refined->incumbent.candidate_identity);
        QVERIFY(staged->fresh_pcm_sha256()==fresh->evidence().fresh_pcm_sha256);
        QVERIFY(staged->legacy().proposed.instances().empty()&&staged->changes().size()==1U);
        auto changedAmount=amount;++changedAmount.independent_amount_revision;
        QVERIFY(!staged->still_current(owners,*fixed,generation,changedAmount,requested,0.0,*linked.value(),{}));
        QVERIFY(!staged->still_current(owners,*fixed,generation,amount,requested,-1.0,*linked.value(),{}));
        QVERIFY(!canonical::ApplyPreview::stage(*base,refined->incumbent,refined->evidence,*fresh,owners,
            *fixed,generation,amount,requested,0.0,*linked.value(),{},canonical::SeedPermissions{},false));
        // Legacy retirement is independently revocable even when the
        // ordinary candidate and all numerical evidence remain current.
        namespace m09=a::m09_frozen;
        const auto legacyGain=dsp::GainParameters::create(2.0);QVERIFY(legacyGain);
        m09::AbstractFamilyChoice legacyFamily;legacyFamily.loudness=m09::LoudnessMode::gain;
        const std::vector<m09::NativeRoleSeed> legacyRoles{
            {m09::IntentRole::loudness_gain,id("be000000-0000-4000-8000-000000000705"),
                uuid("be000000-0000-4000-8000-000000000706"),*legacyGain.value()}};
        const auto legacyGraph=m09::assemble_native_artistic_role_graph(*base->registry,legacyFamily,legacyRoles,1U);
        QVERIFY(legacyGraph);
        const auto legacyStaged=canonical::ApplyPreview::stage(*base,refined->incumbent,refined->evidence,*fresh,owners,
            *fixed,generation,amount,requested,0.0,legacyGraph->linked,legacyGraph->bindings,allow,true);
        QVERIFY(legacyStaged);
        auto collidingRoles=legacyRoles;
        collidingRoles.front().instance=base->bindings.front().instance_id;
        const auto collidingLegacy=m09::assemble_native_artistic_role_graph(*base->registry,legacyFamily,collidingRoles,1U);
        QVERIFY(collidingLegacy);
        QVERIFY(!canonical::ApplyPreview::stage(*base,refined->incumbent,refined->evidence,*fresh,owners,
            *fixed,generation,amount,requested,0.0,collidingLegacy->linked,collidingLegacy->bindings,allow,true));
        QVERIFY(legacyStaged->transaction_preflight_current(owners,*fixed,generation,amount,requested,0.0,
            legacyGraph->linked,legacyGraph->bindings,allow,true));
        QVERIFY(!legacyStaged->transaction_preflight_current(owners,*fixed,generation,amount,requested,0.0,
            legacyGraph->linked,legacyGraph->bindings,allow,false));
        QVERIFY(!legacyStaged->transaction_preflight_current(owners,*fixed,generation,amount,requested,0.0,
            *linked.value(),{},allow,true));
        // One end-to-end isolated canonical search reuses the measured
        // seed, spends a single bounded refinement budget, and replays
        // the winner independently. It is not a Product Apply path.
        canonical::SearchBudget integratedBudget;
        integratedBudget.total_attempts=5U;integratedBudget.seed_attempts=2U;
        integratedBudget.refinement=policy;
        integratedBudget.refinement.coordinate_pair_blocks=true;
        integratedBudget.refinement.balanced_residual_priority=true;
        std::size_t anchorCalls=0U;
        const auto integrated=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),
            *fixed,spec,generation,amount,requested,0.0,true,integratedBudget,allow,
            [&](const canonical::CandidateDraft& seed) {
                ++anchorCalls;return canonical::seed_strength_coordinates(*base,seed,48000,allow);
            });
        QVERIFY(integrated&&integrated->diagnostic_candidate_ready()&&!integrated->authorizes_apply());
        QVERIFY(rgsml::tests::engine_fixture_trace::emit_witness(*base,stream,*integrated));
        QCOMPARE(anchorCalls,std::size_t{1});
        QCOMPARE(integrated->search.screen.trials.size(),std::size_t{2});
        QCOMPARE(integrated->fresh_attempts,std::size_t{1});
        QVERIFY(integrated->fresh_elapsed_us>=0);
        QVERIFY(integrated->search.screen.first_admissible_us&&*integrated->search.screen.first_admissible_us>=0);
        for(const auto& item:integrated->search.screen.trials)QVERIFY(item.elapsed_us>=0);
        for(const auto& item:integrated->search.refinement->ledger.attempts)QVERIFY(item.elapsed_us>=0);
        QVERIFY(integrated->choice==canonical::SearchFinalChoice::refined);
        QVERIFY(integrated->selected_candidate->candidate_identity==refined->incumbent.candidate_identity);
        QVERIFY(integrated->selected_evidence->candidate_identity==integrated->fresh->evidence().candidate_identity);
        QVERIFY(integrated->total_attempts()<=5U);
        QCOMPARE(integrated->host_trial_calls,integrated->search.qualification_attempts);
        const auto hostSummary=integrated->host_summary();
        QVERIFY(hostSummary.reconciled());
        QVERIFY(hostSummary.terminal==canonical::EngineTerminal::verified_candidate);
        QCOMPARE(hostSummary.evaluation_cap,std::size_t{5});
        QCOMPARE(hostSummary.fresh_attempts,std::size_t{1});
        QVERIFY(!hostSummary.authorizes_apply());
        QVERIFY(integrated->host_receipts_retained>0U&&integrated->host_receipts_retained<=integrated->host_trial_calls);
        QCOMPARE(integrated->search.qualification_attempts,
            integrated->search.screen.trials.size()+integrated->search.refinement->ledger.attempts.size());
        QVERIFY(integrated->search.refinement->incumbent.candidate_identity==refined->incumbent.candidate_identity);
        qInfo("Canonical integrated search: P2=%d attempts=%zu fresh=%zu total=%.12g",
            includeP2?1:0,integrated->total_attempts(),integrated->fresh_attempts,integrated->total->total);
        if(!includeP2) {
            // Recover from the immutable receipt rather than trust the
            // engine's mutable copy of a genuinely measured score.
            QVERIFY(integrated->search.screen.evidence&&integrated->search.screen.evidence->context);
            const auto& original=*integrated->search.screen.evidence;
            canonical::HostReceiptStore<canonical::NativeDraftQualification> store(1U);
            QVERIFY(store.retain(original));
            // V3 diagnostic-only projection from an actual native receipt.
            // No additional render: reuse the existing qualified gain seed.
            namespace v3diag=rgsml::app::l3_automatch::engine_v3;
            const auto view=v3diag::project_host_binding_ledger(store,*original.context,*fixed,
                original.candidate_identity,original.ticket);
            QVERIFY(view);QVERIFY(!view->authorizes_apply());
            QVERIFY(view->ledger.authoritative_cost.j_target==original.target.j_target);
            QCOMPARE(view->active_components.size(),original.components.size());
            QVERIFY(!v3diag::project_host_binding_ledger(store,*original.context,*fixed,
                original.candidate_identity,original.ticket+"forged"));
            auto staleContext=*original.context;++staleContext.amount.independent_amount_revision;
            QVERIFY(!v3diag::project_host_binding_ledger(store,staleContext,*fixed,
                original.candidate_identity,original.ticket));
            canonical::HostReceiptStore<canonical::NativeDraftQualification> ambiguous(2U);
            QVERIFY(ambiguous.retain(original));QVERIFY(ambiguous.retain(original));
            QVERIFY(!v3diag::project_host_binding_ledger(ambiguous,*original.context,*fixed,
                original.candidate_identity,original.ticket));
            // PMDC matched pilot: same independently measured Fixed,
            // same gain displacement, same native evaluator and cap.
            // These are exploratory observations, not a selected master.
            const auto pilotGain=dsp::GainParameters::create(1.0);
            const auto pilotComp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
                dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,1.0,50.0,10.0,0.0,100.0,0.0);
            QVERIFY(pilotGain&&pilotComp);
            const std::array<canonical::SlotEdit,2> pilotEdits{{
                {canonical::Slot::input_gain,base->bindings[0].instance_id,*pilotGain.value(),false},
                {canonical::Slot::compressor,base->bindings[4].instance_id,*pilotComp.value(),false}}};
            const auto pilotCenter=canonical::draft(*base,pilotEdits);QVERIFY(pilotCenter);
            using PilotField=a::m09_frozen::NativeField;
            const std::array<canonical::CoordinateRequest,2> pilotReq{{
                {canonical::Slot::input_gain,pilotEdits[0].instance,PilotField::gain_db,{},{},{}},
                {canonical::Slot::compressor,pilotEdits[1].instance,PilotField::threshold_dbfs,{},{},{}}}};
            canonical::SeedPermissions pilotPermissions;
            pilotPermissions.allow_payload_change.fill(true);pilotPermissions.allow_activation.fill(true);
            const auto pilotInventory=canonical::search_coordinates(*base,*pilotCenter,pilotReq,48000,pilotPermissions);
            QVERIFY(pilotInventory);
            // Actual Fixed is Loudness-only; the qualification adapter
            // must not acquire Dynamics edit authority even though the
            // caller supplied broad research permissions.
            auto jointPermission=pilotPermissions;jointPermission.allow_existing_activation=true;
            const std::array<double,2> blockedDirections{-1.0,1.0};
            const auto blockedNative=v3diag::run_native_coordinated_gain_round(*base,*pilotCenter,
                *pilotInventory,0U,1U,blockedDirections,{},owners,*pair.value(),*fixed,spec,
                generation,amount,requested,0.0,true,canonical::SearchBudget{},jointPermission);
            QVERIFY(blockedNative&&!blockedNative->measured&&blockedNative->plan.pairs.empty()&&
                blockedNative->plan.unavailable==blockedDirections.size());
            const auto matched=v3diag::matched_gain_threshold_drafts(*base,*pilotCenter,*pilotInventory,0U,1U,1.0,pilotPermissions);
            QVERIFY(matched);
            canonical::HostTrialBudget pilotBudget(3U);
            const auto pilotMeasure=[&](const canonical::CandidateDraft& d,const char* tag){
                if(!pilotBudget.try_claim()||!canonical::delta_permitted(*base,d,pilotPermissions))
                    return std::optional<canonical::NativeDraftQualification>{};
                auto measured=canonical::evaluate_host_native_trial(*base,d,owners,*pair.value(),*fixed,spec,
                    generation,amount,requested,0.0,true,*original.context);
                if(measured){
                    const auto obs=canonical::summarize_attempt(*measured);
                    qInfo("V3_MATCHED_NATIVE case=%s measured=1 admitted=%d peak_pass=%d protected_pass=%d stereo_pass=%d L01=%.12g M16=%.12g Jtarget=%.12g",
                        tag,measured->admissible_diagnostic()?1:0,obs.peak_pass?1:0,obs.protected_pass?1:0,
                        obs.stereo_pass?1:0,obs.measured_l01_db.value_or(std::numeric_limits<double>::quiet_NaN()),
                        obs.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()),
                        obs.raw_target.value_or(std::numeric_limits<double>::quiet_NaN()));
                    // Preserve the actual strict policy and expose the existing
                    // authenticated shadow rows. Requested-domain changes do
                    // not themselves waive protected components.
                    if(obs.protection_shadow){
                        const auto& shadow=*obs.protection_shadow;
                        for(std::size_t binding=0;binding<shadow.strict_vetoes.size();++binding){
                            if(shadow.strict_vetoes[binding]==0U)continue;
                            const auto& id=a::m07_frozen::kBindings[binding].binding_id;
                            qInfo("V3_MATCHED_VETO case=%s binding=%s count=%zu",
                                tag,std::string(id).c_str(),shadow.strict_vetoes[binding]);
                        }
                        for(std::size_t domain=0;domain<4U;++domain)
                            qInfo("V3_MATCHED_DOMAIN case=%s domain=%zu target=%.12g max_protection_ratio=%.12g",
                                tag,domain,obs.domain_target[domain].value_or(std::numeric_limits<double>::quiet_NaN()),
                                shadow.max_ratio[domain]);
                    }else qInfo("V3_MATCHED_VETO case=%s shadow=unavailable reason=%u",
                        tag,static_cast<unsigned>(obs.protected_reason.reason));
                }else qInfo("V3_MATCHED_NATIVE case=%s measured=0",tag);
                return measured;
            };
            const auto pilotBase=pilotMeasure(*pilotCenter,"anchor");
            const auto pilotUnpaired=pilotMeasure(matched->gain_only,"gain-only");
            const auto pilotPaired=pilotMeasure(matched->translated,"translated");
            QCOMPARE(pilotBudget.issued(),std::size_t{3});QVERIFY(!pilotBudget.denied());
            QVERIFY(pilotBase&&pilotUnpaired&&pilotPaired);
            QVERIFY(pilotBase->target.valid_measured()&&pilotUnpaired->target.valid_measured()&&pilotPaired->target.valid_measured());
            QVERIFY(pilotBase->candidate_identity==pilotCenter->candidate_identity);
            QVERIFY(pilotUnpaired->candidate_identity==matched->gain_only.candidate_identity);
            QVERIFY(pilotPaired->candidate_identity==matched->translated.candidate_identity);
            QVERIFY(pilotUnpaired->ticket!=pilotPaired->ticket);
            // Separate preregistered rescue/control arm, not retroactively
            // counted in the three-claim matched comparison. Known fixture
            // reference is pure +2 dB. Retain the compressor instance and
            // legal automatic coordinate authority; ratio=1 neutralizes GR.
            const std::array<canonical::CoordinateRequest,1> rescueReq{{
                {canonical::Slot::compressor,pilotEdits[1].instance,PilotField::ratio,{},{},{}}}};
            const auto rescueInventory=canonical::search_coordinates(*base,matched->translated,
                rescueReq,48000,pilotPermissions);QVERIFY(rescueInventory);
            const auto neutralRatio=rescueInventory->bindings[0].transform.to_normalized(1.0);QVERIFY(neutralRatio);
            const std::array<double,1> rescueU{*neutralRatio};
            const auto neutral=canonical::decode_coordinates(*base,matched->translated,*rescueInventory,rescueU);
            QVERIFY(neutral&&canonical::delta_permitted(*base,*neutral,pilotPermissions));
            const auto gainOracle=canonical_gain_fixture_draft(*base,2.0);QVERIFY(gainOracle);
            QVERIFY(neutral->candidate_identity!=gainOracle->candidate_identity);
            const auto& neutralComp=std::get<dsp::CompressorParameters>(neutral->bindings[4].parameters);
            QCOMPARE(neutralComp.ratio(),1.0);
            QVERIFY(neutral->chain.instances()[4].active());
            canonical::HostTrialBudget rescueBudget(2U);
            const auto measureRescue=[&](const canonical::CandidateDraft& d,const char* tag){
                if(!rescueBudget.try_claim()||!canonical::delta_permitted(*base,d,pilotPermissions))
                    return std::optional<canonical::NativeDraftQualification>{};
                auto receipt=canonical::evaluate_host_native_trial(*base,d,owners,*pair.value(),*fixed,spec,
                    generation,amount,requested,0.0,true,*original.context);
                if(receipt){
                    const auto obs=canonical::summarize_attempt(*receipt);
                    qInfo("V3_RESCUE_NATIVE case=%s measured=1 admitted=%d peak_pass=%d protected_pass=%d L01=%.12g M16=%.12g Jtarget=%.12g",
                        tag,receipt->admissible_diagnostic()?1:0,obs.peak_pass?1:0,obs.protected_pass?1:0,
                        obs.measured_l01_db.value_or(std::numeric_limits<double>::quiet_NaN()),
                        obs.full_m16_peak.value_or(std::numeric_limits<double>::quiet_NaN()),
                        obs.raw_target.value_or(std::numeric_limits<double>::quiet_NaN()));
                }else qInfo("V3_RESCUE_NATIVE case=%s measured=0",tag);
                return receipt;
            };
            const auto rescued=measureRescue(*neutral,"neutral-compressor");
            const auto oracle=measureRescue(*gainOracle,"gain-oracle");
            QCOMPARE(rescueBudget.issued(),std::size_t{2});QVERIFY(!rescueBudget.denied());
            QVERIFY(rescued&&oracle);
            QVERIFY(rescued->target.valid_measured()&&oracle->target.valid_measured());
            // Known solution is a diagnostic control, not tuning to a
            // particular outcome. Retain actual admission independently.
            QVERIFY(rescued->candidate_identity==neutral->candidate_identity);
            QVERIFY(oracle->candidate_identity==gainOracle->candidate_identity);
            QVERIFY(rescued->ticket!=oracle->ticket);
            // No requirement that either proposal wins or passes all vetoes.
            canonical::SearchExperiment claimed;
            claimed.screen=integrated->search.screen;
            claimed.screen.evidence->target.j_target=12345.0;
            QVERIFY(canonical::restore_host_engine_evidence(claimed,stream,*original.context,store));
            QVERIFY(claimed.screen.evidence->target.j_target==original.target.j_target);
            QVERIFY(claimed.screen.evidence->native_population==original.native_population);
            claimed.screen.evidence->ticket+="forged";
            QVERIFY(!canonical::restore_host_engine_evidence(claimed,stream,*original.context,store));
            QVERIFY(integrated->search.screen.winner);
            const auto& offered=*stream[*integrated->search.screen.winner].candidate;
            const auto offeredCoordinates=canonical::seed_strength_coordinates(*base,offered,48000,allow);
            QVERIFY(offeredCoordinates);
            // A strategy with no IDIR ledger may propose a single measured
            // candidate. The same host validates it without fabricated scores.
            const canonical::EngineFinalProposal single{{offered,original.ticket},
                {offered,original.ticket},*offeredCoordinates};
            const auto accepted=canonical::assess_host_final_proposal(single,*base,owners,
                *fixed,*original.context,allow,store);
            QVERIFY(accepted);
            QCOMPARE(accepted->anchor_total.total,accepted->candidate_total.total);
            QVERIFY(!single.authorizes_apply());
            const canonical::EngineFinalProposal forged{{offered,original.ticket},
                {offered,"forged-ticket"},*offeredCoordinates};
            QVERIFY(!canonical::assess_host_final_proposal(forged,*base,owners,
                *fixed,*original.context,allow,store));
            auto movedAnchor=*offeredCoordinates;
            movedAnchor.bindings.front().reference_u+=0.01;
            const canonical::EngineFinalProposal wrongAnchor{{offered,original.ticket},
                {offered,original.ticket},movedAnchor};
            QVERIFY(!canonical::assess_host_final_proposal(wrongAnchor,*base,owners,
                *fixed,*original.context,allow,store));
            canonical::SeedPermissions revoked;
            QVERIFY(!canonical::assess_host_final_proposal(single,*base,owners,
                *fixed,*original.context,revoked,store));
            store.clear();
            QVERIFY(store.size()==0U);
            QVERIFY(!canonical::assess_host_final_proposal(single,*base,owners,
                *fixed,*original.context,allow,store));
            const auto probe=canonical::resolve_engine("QualificationProbe",1U,canonical::EngineScope::qualification);
            QVERIFY(probe);
            std::size_t probeAnchorCalls=0U;
            const auto probed=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0,true,integratedBudget,allow,
                [&](const canonical::CandidateDraft& seed) {
                    ++probeAnchorCalls;return canonical::seed_strength_coordinates(*base,seed,48000,allow);
                },nullptr,nullptr,nullptr,*probe);
            QVERIFY(probed&&probed->engine.id==canonical::EngineId::qualification_probe);
            QCOMPARE(probed->search.qualification_attempts,std::size_t{1});
            QCOMPARE(probed->search.screen.trials.size(),std::size_t{1});
            QVERIFY(probed->search.screen.trials.front().measured);
            QCOMPARE(probeAnchorCalls,std::size_t{0});
            QVERIFY(!probed->diagnostic_candidate_ready()&&!probed->authorizes_apply());
            QVERIFY(!probed->selected_candidate&&!probed->fresh&&probed->fresh_attempts==0U);
            qInfo("QualificationProbe: one native trial, no refinement or publication; V1 remains default");
            const auto seedEngine=canonical::resolve_engine("QualificationSeed",1U,canonical::EngineScope::qualification);
            QVERIFY(seedEngine);
            const auto seeded=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),
                *fixed,spec,generation,amount,requested,0.0,true,integratedBudget,allow,
                [&](const canonical::CandidateDraft& seed) {
                    return canonical::seed_strength_coordinates(*base,seed,48000,allow);
                },nullptr,nullptr,nullptr,*seedEngine);
            QVERIFY(seeded&&seeded->engine.id==canonical::EngineId::qualification_seed);
            QVERIFY(seeded->host_verified_proposal_ready());
            QVERIFY(seeded->host_summary().reconciled());
            QVERIFY(seeded->host_summary().terminal==canonical::EngineTerminal::verified_candidate);
            QVERIFY(!seeded->host_summary().authorizes_apply());
            QVERIFY(!seeded->diagnostic_candidate_ready()&&!seeded->authorizes_apply());
            QVERIFY(!seeded->search.refinement&&!seeded->search.original_anchor);
            QCOMPARE(seeded->host_trial_calls,std::size_t{2});
            QCOMPARE(seeded->fresh_attempts,std::size_t{1});
            QVERIFY(seeded->selected_candidate->candidate_identity==offered.candidate_identity);
            QVERIFY(seeded->selected_evidence->ticket!=seeded->fresh->evidence().ticket);
            QVERIFY(seeded->choice==canonical::SearchFinalChoice::seed);
            qInfo("QualificationSeed: two native trials plus independent fresh PASS, no IDIR and no Product publication");
        }
        // One short native expanded-graph witness. Reuse the original
        // P/G pair but measure a NEW exact Fixed for the additional gain.
        // No repeated long musical replay and no inferred PCM equivalence.
        if(!includeP2) {
            const auto extraGain=dsp::GainParameters::create(0.0);QVERIFY(extraGain);
            const auto extraId=id("be000000-0000-4000-8000-000000000855");
            const std::vector<canonical::OrdinaryAddition> expandedAdds{
                {base->chain.instances().size(),extraId,"rgsml.dsp.gain",*extraGain.value()}};
            const auto expandedGraph=canonical::stage_ordinary_additions(base->registry,base->chain,base->bindings,expandedAdds);
            QVERIFY(expandedGraph);
            std::array<std::optional<dsp::ModuleInstanceId>,7> expandedPrimary{};
            for(std::size_t k=0;k<6U;++k)expandedPrimary[k]=base->bindings[k].instance_id;
            const auto expandedBase=canonical::capture_additive_baseline(base->registry,expandedGraph->chain,
                expandedGraph->bindings,expandedPrimary);
            QVERIFY(expandedBase);
            const m10::P2NativeProductWorkerScope expandedOwners{stamp,prepared,expandedBase->registry,
                expandedBase->chain,expandedBase->bindings,*block.value(),true};
            const std::string expandedGeneration="canonical-native-fixture-expanded-generation",
                expandedTicket="canonical-native-fixed-expanded";
            const auto expandedFixed=m10::measure_current_product_fixed(expandedOwners,*pair.value(),spec,expandedGeneration,
                expandedTicket,1U,true,true,[&](const a::M10P2FullNativeEvidence& measured){
                    return m10::build_current_native_definitions(definitions,*pair.value(),measured,stamp,expandedTicket,spec);
                });
            QVERIFY(expandedFixed);
            canonical::SearchBudget expandedBudget;
            expandedBudget.total_attempts=7U;expandedBudget.seed_attempts=4U;
            expandedBudget.refinement=integratedBudget.refinement;
            expandedBudget.refinement.step=1.0/12.0;
            auto expandedConsent=allow;expandedConsent.allow_ordinary_additions=true;
            const auto expandedSearch=canonical::run_existing_instance_native_search(*expandedBase,expandedOwners,
                *pair.value(),*expandedFixed,spec,expandedGeneration,amount,requested,0.0,true,expandedBudget,expandedConsent);
            QVERIFY(expandedSearch&&expandedSearch->diagnostic_candidate_ready()&&!expandedSearch->authorizes_apply());
            QVERIFY(expandedSearch->seeds.size()==4U&&expandedSearch->experiment->search.screen.trials.size()==4U);
            QCOMPARE(expandedSearch->experiment->fresh_attempts,std::size_t{1});
            QVERIFY(expandedSearch->experiment->total_attempts()<=7U);
            QVERIFY(expandedSearch->seeds[2].coordinate.instance==extraId);
            QVERIFY(expandedSearch->seeds[3].coordinate.instance==extraId);
            QVERIFY(expandedSearch->experiment->fresh->conformance().native_numerical_evidence_passed());
            const auto& expandedWinner=*expandedSearch->experiment->selected_candidate;
            QVERIFY(canonical::product_delta_permitted(*expandedBase,expandedWinner,expandedConsent));
            QVERIFY(expandedWinner.chain.instances().size()==expandedBase->chain.instances().size());
            for(std::size_t k=0;k<expandedBase->chain.instances().size();++k)
                QVERIFY(expandedWinner.chain.instances()[k]==expandedBase->chain.instances()[k]);
            const auto expandedPreview=canonical::ApplyPreview::stage(*expandedBase,expandedWinner,
                *expandedSearch->experiment->selected_evidence,*expandedSearch->experiment->fresh,
                expandedOwners,*expandedFixed,expandedGeneration,amount,requested,0.0,*linked.value(),{},expandedConsent,false,true);
            QVERIFY(expandedPreview&&expandedPreview->direct_endpoint()&&expandedPreview->uses_instance_graph()&&expandedPreview->additions().empty());
            QVERIFY(expandedPreview->transaction_preflight_current(expandedOwners,*expandedFixed,expandedGeneration,
                amount,requested,0.0,*linked.value(),{},expandedConsent,false));
            auto revoked=expandedConsent;revoked.allow_payload_change[0]=false;
            QVERIFY(!expandedPreview->transaction_preflight_current(expandedOwners,*expandedFixed,expandedGeneration,
                amount,requested,0.0,*linked.value(),{},revoked,false));
            qInfo("Canonical existing instance native search: seeds=%zu attempts=%zu fresh PASS no additions",
                expandedSearch->seeds.size(),expandedSearch->experiment->total_attempts());
            // The same exact P/G/F and native objective now admit a
            // measured addition and an existing +/- pair in ONE ledger.
            canonical::SearchBudget mixedBudget=expandedBudget;
            mixedBudget.total_attempts=6U;mixedBudget.seed_attempts=3U;
            auto mixedConsent=expandedConsent;mixedConsent.allow_activation[0]=true;
            unsigned mixedSerial=0U;
            const auto mixedAllocate=[&] {
                core::Uuid::Bytes bytes{};bytes[0]=0xf9;bytes[15]=static_cast<std::uint8_t>(++mixedSerial);
                return core::Uuid{bytes};
            };
            const auto mixed=canonical::run_mixed_ordinary_native_search(*expandedBase,expandedOwners,
                *pair.value(),*expandedFixed,spec,expandedGeneration,amount,requested,0.0,true,
                mixedBudget,mixedConsent,mixedAllocate,{});
            QVERIFY(mixed&&mixed->diagnostic_candidate_ready()&&!mixed->authorizes_apply());
            QCOMPARE(mixed->stream.existing,std::size_t{2});
            QCOMPARE(mixed->stream.additive,std::size_t{1});
            const auto& mixedRun=*mixed->experiment;
            QCOMPARE(mixedRun.search.screen.trials.size(),std::size_t{3});
            QCOMPARE(mixedRun.fresh_attempts,std::size_t{1});
            QVERIFY(mixedRun.total_attempts()<=6U);
            // Diagnose a failed measurement at its actual authority boundary.
            // Re-evaluate only failed fixtures here, never in the Product budget.
            for(const auto& trial:mixedRun.search.screen.trials) {
                QVERIFY(trial.stream_index<mixed->stream.entries.size());
                const auto& draft=*mixed->stream.entries[trial.stream_index].candidate;
                const auto additive=draft.chain.instances().size()>expandedBase->chain.instances().size();
                if(!trial.measured) {
                    const auto job=canonical::NativeDraftJob::recreate(*expandedBase,draft,expandedOwners);
                    QVERIFY2(job,additive?"additive job recreation failed":"existing job recreation failed");
                    std::string refused;
                    const auto measured=canonical::qualify_native_draft(*job,expandedOwners,*pair.value(),
                        *expandedFixed,spec,expandedGeneration,amount,requested,0.0,true,nullptr,
                        canonical::QualificationPass::candidate,&refused);
                    const auto message=QStringLiteral("Unmeasured mixed seed %1 (%2): %3")
                        .arg(static_cast<qulonglong>(trial.stream_index))
                        .arg(additive?QStringLiteral("additive"):QStringLiteral("existing"))
                        .arg(measured?QStringLiteral("re-evaluation measured; original ledger unavailable"):
                            QString::fromStdString(refused));
                    // A deliberately bidirectional probe can lose a required
                    // native observation. That is a legitimate rejected trial,
                    // not permission to invent a feature or score it as zero.
                    // Accept ONLY the negative first existing probe with an
                    // independently reproduced, precisely identified dropout.
                    // Both the positive existing probe and additive seed must
                    // still be measured; any other failure remains red.
                    const auto prefix=std::string{"native_target_cost: M08 population failure=5; missing candidate: "};
                    QVERIFY2(!additive&&trial.stream_index==0U&&!measured&&
                        refused.starts_with(prefix)&&refused.size()>prefix.size()&&
                        !trial.admissible&&!trial.balanced_target&&!trial.observation,qPrintable(message));
                    const auto& originalScreen=expandedSearch->experiment->search.screen;
                    QVERIFY(originalScreen.trials.size()==4U);
                    const auto& prior=originalScreen.trials.front();
                    QVERIFY(prior.stream_index==0U&&!prior.measured&&!prior.admissible);
                    QVERIFY(expandedSearch->seeds.front().candidate.candidate_identity==draft.candidate_identity);
                    qInfo("%s; independently reproduced required feature dropout; rejected by both routes",qPrintable(message));
                }
            }
            QVERIFY(mixedRun.search.screen.winner&&mixedRun.selected_candidate&&mixedRun.selected_evidence);
            // The measured 2 dB additive seed should beat the +/-1 dB
            // existing probes for this deliberately known gain fixture.
            const auto& seedWinner=*mixed->stream.entries[*mixedRun.search.screen.winner].candidate;
            QCOMPARE(seedWinner.chain.instances().size(),expandedBase->chain.instances().size()+1U);
            QVERIFY(mixedRun.fresh->conformance().native_numerical_evidence_passed());
            const auto& mixedWinner=*mixedRun.selected_candidate;
            const auto mixedPreview=canonical::ApplyPreview::stage(*expandedBase,mixedWinner,
                *mixedRun.selected_evidence,*mixedRun.fresh,expandedOwners,*expandedFixed,expandedGeneration,
                amount,requested,0.0,*linked.value(),{},mixedConsent,false,true);
            QVERIFY(mixedPreview&&mixedPreview->direct_endpoint()&&mixedPreview->additions().size()==1U&&mixedPreview->changes().empty());
            QVERIFY(mixedPreview->transaction_preflight_current(expandedOwners,*expandedFixed,expandedGeneration,
                amount,requested,0.0,*linked.value(),{},mixedConsent,false));
            auto revokedMixed=mixedConsent;revokedMixed.allow_ordinary_additions=false;
            QVERIFY(!mixedPreview->transaction_preflight_current(expandedOwners,*expandedFixed,expandedGeneration,
                amount,requested,0.0,*linked.value(),{},revokedMixed,false));
            for(std::size_t k=0;k<expandedBase->bindings.size();++k)QVERIFY(mixedWinner.bindings[k]==expandedBase->bindings[k]);
            qInfo("Canonical mixed ordinary search: existing=2 additive=1 attempts=%zu fresh PASS",
                mixedRun.total_attempts());
            const auto corrective=a::m11_frozen::assess_native_fixed_targets(*expandedFixed,amount,requested);
            QVERIFY(corrective.valid_current&&!corrective.all_requested_targets_met);
            const auto permitted=canonical::direct_endpoint_permissions(mixedConsent,corrective.corrective);
            const canonical::EngineSeedRequest seedRequest{*expandedBase,48000,corrective.corrective,
                0.0,mixedBudget,permitted,{},std::nullopt};
            QVERIFY(canonical::valid_host_seed_output(seedRequest,mixed->stream));
            auto malformed=mixed->stream;malformed.anchors.pop_back();
            QVERIFY(!canonical::valid_host_seed_output(seedRequest,malformed));
            QVERIFY(!malformed.anchor_for(*malformed.entries.back().candidate));
            malformed=mixed->stream;malformed.anchors.front().center_identity={};
            QVERIFY(!canonical::valid_host_seed_output(seedRequest,malformed));
            malformed=mixed->stream;malformed.entries.back()=malformed.entries.front();
            malformed.anchors.back()=malformed.anchors.front();
            QVERIFY(!canonical::valid_host_seed_output(seedRequest,malformed));
            const auto seedEngine=canonical::resolve_engine("QualificationSeed",1U,canonical::EngineScope::qualification);
            QVERIFY(seedEngine);
            const auto allocationBefore=mixedSerial;
            const auto alternative=canonical::run_mixed_ordinary_native_search(*expandedBase,expandedOwners,
                *pair.value(),*expandedFixed,spec,expandedGeneration,amount,requested,0.0,true,
                mixedBudget,mixedConsent,mixedAllocate,{},std::nullopt,nullptr,nullptr,nullptr,*seedEngine);
            QVERIFY(alternative&&alternative->experiment);
            QCOMPARE(mixedSerial,allocationBefore); // no V1 bank or new UUIDs
            QCOMPARE(alternative->stream.existing,std::size_t{2});
            QCOMPARE(alternative->stream.additive,std::size_t{0});
            QVERIFY(!alternative->diagnostic_candidate_ready()&&!alternative->authorizes_apply());
            QCOMPARE(alternative->experiment->host_trial_calls,std::size_t{2});
            QVERIFY(alternative->experiment->engine.id==canonical::EngineId::qualification_seed);
            for(const auto& item:alternative->stream.entries) {
                QVERIFY(item.candidate);
                QCOMPARE(item.candidate->chain.instances().size(),expandedBase->chain.instances().size());
            }
            if(alternative->experiment->host_verified_proposal_ready()) {
                QCOMPARE(alternative->experiment->fresh_attempts,std::size_t{1});
                QVERIFY(alternative->experiment->selected_candidate->chain.instances().size()==expandedBase->chain.instances().size());
            }
            qInfo("QualificationSeed mixed generator: no V1 bank allocations; existing=2 additive=0; shared host attempts=%zu",
                alternative->experiment->total_attempts());
            // Explicit V2 qualification arm, same immutable native population.
            // Product registration is distinct from owner-review or Apply authority.
            const auto v2Engine=canonical::resolve_engine("V2",1U,canonical::EngineScope::qualification);
            QVERIFY(v2Engine);
            const auto v2Product=canonical::resolve_engine("V2",1U);
            QVERIFY(v2Product&&v2Product->id==canonical::EngineId::v2&&
                v2Product->scope==canonical::EngineScope::product);
            QVERIFY(v2Engine->scope==canonical::EngineScope::qualification);
            QVERIFY(canonical::EngineSelection{}.id==canonical::EngineId::v1);
            auto v2Budget=canonical::v2_seed_budget();
            v2Budget.refinement=expandedBudget.refinement;
            QVERIFY(canonical::valid_search_budget(v2Budget));
            QCOMPARE(v2Budget.seed_attempts,16U);
            auto v2Consent=mixedConsent;
            v2Consent.allow_existing_activation=true;
            v2Consent.allow_existing_band_addition=true;
            const auto v2=canonical::run_mixed_ordinary_native_search(*expandedBase,expandedOwners,
                *pair.value(),*expandedFixed,spec,expandedGeneration,amount,requested,0.0,true,
                v2Budget,v2Consent,mixedAllocate,{},std::nullopt,nullptr,nullptr,nullptr,*v2Engine);
            QVERIFY(v2&&v2->experiment&&!v2->stream.entries.empty());
            const auto& v2Run=*v2->experiment;
            QVERIFY(!v2->diagnostic_candidate_ready()&&!v2->authorizes_apply());
            QVERIFY(v2Run.engine.id==canonical::EngineId::v2);
            QVERIFY(v2Run.host_summary().reconciled());
            QVERIFY(v2->stream.entries.size()<=16U&&v2Run.total_attempts()<=v2Budget.total_attempts);
            QVERIFY(v2Run.host_trial_calls==v2Run.search.qualification_attempts);
            QVERIFY(v2Run.host_verified_proposal_ready());
            QCOMPARE(v2Run.fresh_attempts,std::size_t{1});
            QVERIFY(v2Run.fresh->conformance().native_numerical_evidence_passed());
            qInfo("V2 shared native qualification: seeds=%zu existing=%zu additive=%zu attempts=%zu fresh PASS, no Product publication",
                v2->stream.entries.size(),v2->stream.existing,v2->stream.additive,v2Run.total_attempts());
        }
        // Same immutable input, seed stream, budget and native scoring.
        // This fixture's admission sample is synthetic, not an OS claim.
        const auto laneEnvelope=rgsml::app::offline::analysis_pair_qualification_envelope(48000U*12U,1U);
        QVERIFY(laneEnvelope);
        canonical::SeedBatchRuntime nativeRuntime(*laneEnvelope);QVERIFY(nativeRuntime.begin());
        canonical::SeedParallelContext parallelSeeds{nativeRuntime,{},[]{
            const auto now=canonical::SeedBatchRuntime::Clock::now();
            return std::optional{canonical::SeedBatchRuntime::Sample{now,
                {4ULL*1024U*1024U*1024U,4ULL*1024U*1024U*1024U},{0U,0U},true}};
        }};
        const auto parallelResult=canonical::run_native_search_experiment(*base,stream,owners,*pair.value(),
            *fixed,spec,generation,amount,requested,0.0,true,integratedBudget,allow,
            [&](const canonical::CandidateDraft& seed) {
                return canonical::seed_strength_coordinates(*base,seed,48000,allow);
            },nullptr,&parallelSeeds);
        QVERIFY(parallelResult&&parallelResult->diagnostic_candidate_ready()&&!parallelResult->authorizes_apply());
        QVERIFY(parallelResult->search.parallel_seeds_requested&&nativeRuntime.clean());
        QCOMPARE(parallelResult->search.companion_seed_completions,std::size_t{1});
        QCOMPARE(parallelResult->search.serial_seed_fallbacks,std::size_t{0});
        QCOMPARE(parallelResult->total_attempts(),integrated->total_attempts());
        QVERIFY(parallelResult->selected_candidate->candidate_identity==integrated->selected_candidate->candidate_identity);
        QVERIFY(parallelResult->selected_evidence->native_population==integrated->selected_evidence->native_population);
        QVERIFY(parallelResult->fresh->evidence().native_population==integrated->fresh->evidence().native_population);
        QVERIFY(parallelResult->choice==integrated->choice);
        QCOMPARE(parallelResult->total->total,integrated->total->total);
        qInfo("Canonical seed parallel parity: P2=%d companions=%zu attempts=%zu fresh=1",
            includeP2?1:0,parallelResult->search.companion_seed_completions,parallelResult->total_attempts());
        // Derive candidates from the actual independent Fixed and native
        // source geometry, not from hard-coded synthetic candidate gains.
        std::uint32_t allocationSerial=0U;
        const auto allocateBand=[&]() {
            core::Uuid::Bytes bytes{};bytes[0]=0xbd;
            const auto serial=++allocationSerial;
            bytes[12]=static_cast<std::uint8_t>(serial>>24U);
            bytes[13]=static_cast<std::uint8_t>(serial>>16U);
            bytes[14]=static_cast<std::uint8_t>(serial>>8U);
            bytes[15]=static_cast<std::uint8_t>(serial);
            return core::Uuid{bytes};
        };
        const auto bank=canonical::derive_canonical_native_bank(*base,owners,*pair.value(),*fixed,spec,
            generation,amount,requested,0.0,allocateBand,{});
        QVERIFY(bank&&bank->gain);
        QVERIFY(allocationSerial>=3U);
        QVERIFY(std::abs(bank->gain->payload.gain_db()-2.0)<0.1);
        QVERIFY(bank->tonal.empty()&&bank->spectral.empty()&&bank->side.empty());
        auto badFixed=*fixed;badFixed.exact_fixed_graph_content.push_back(0U);
        QVERIFY(!canonical::derive_canonical_native_bank(*base,owners,*pair.value(),badFixed,spec,
            generation,amount,requested,0.0,allocateBand,{}));
        canonical::ScheduledSearchPolicy scheduledPolicy;
        scheduledPolicy.budget=integratedBudget;
        const auto scheduled=canonical::run_scheduled_native_search(*base,owners,*pair.value(),*fixed,spec,
            generation,amount,requested,0.0,true,scheduledPolicy,allow,allocateBand,{});
        QVERIFY(scheduled&&!scheduled->authorizes_apply());
        QVERIFY(scheduled->experiment.diagnostic_candidate_ready());
        QCOMPARE(scheduled->stream.size(),std::size_t{1});
        QVERIFY(scheduled->experiment.total_attempts()<=scheduledPolicy.budget.total_attempts);
        QVERIFY(scheduled->experiment.total->raw_target<=integrated->total->raw_target);
        qInfo("Canonical measured seed schedule: P2=%d attempts=%zu target=%.12g",
            includeP2?1:0,scheduled->experiment.total_attempts(),scheduled->experiment.total->raw_target);
        // Verify both actual typed ordinary snapshots and the retired
        // REF_LINKED snapshot; no single-segment publication is accepted.
        const auto typed=canonical_fixture_typed_state(*base,uuid("be000000-0000-4000-8000-000000000707"));
        QVERIFY(typed);
        const auto graphPair=canonical::TransitionGraphs::capture(*legacyStaged);
        QVERIFY(graphPair&&!graphPair->authorizes_apply());
        // Staging must not acquire the live chain mutation gate.
        auto gatedState=*typed;
        std::size_t admissionCalls=0;
        gatedState.set_private_m18_chain_mutation_admission([&](const char*) {
            ++admissionCalls;return core::Status::success();
        });
        const auto gatedStage=canonical::TypedTransition::prepare(*graphPair,gatedState,
            legacyGraph->linked,legacyGraph->bindings);
        QVERIFY(gatedStage&&gatedState.m18_chain_admission_installed());
        QCOMPARE(admissionCalls,std::size_t{0});
        QVERIFY(gatedState.execution_bindings()==base->bindings);
        const auto typedStage=canonical::TypedTransition::prepare(*graphPair,*typed,
            legacyGraph->linked,legacyGraph->bindings);
        QVERIFY(typedStage&&!typedStage->authorizes_apply());
        const auto& stagedState=typedStage->staged_ordinary();
        QVERIFY(typedStage->before_matches(*typed,legacyGraph->linked,legacyGraph->bindings));
        QVERIFY(!typedStage->before_matches(stagedState,legacyGraph->linked,legacyGraph->bindings));
        QVERIFY(!typedStage->after_matches(stagedState,legacyGraph->linked,legacyGraph->bindings));
        QVERIFY(typedStage->after_matches(stagedState,legacyStaged->legacy().proposed,{}));
        QVERIFY(!typedStage->after_matches(*typed,legacyStaged->legacy().proposed,{}));
        QVERIFY(stagedState.chain_id()==typed->chain_id());
        QVERIFY(stagedState.execution_bindings()==refined->incumbent.bindings);
        QVERIFY(typed->execution_bindings()==base->bindings);
        const auto otherChain=canonical_fixture_typed_state(*base,uuid("be000000-0000-4000-8000-000000000715"));
        QVERIFY(otherChain&&!typedStage->before_matches(*otherChain,legacyGraph->linked,legacyGraph->bindings));
        QVERIFY(!canonical::prepare_typed_rollback(*typedStage,*otherChain,legacyStaged->legacy().proposed,{}));
        // Project carrier identity and schema are verified using the
        // actual DSP codec, including optional bypassed P2 when present.
        const auto linkedId=uuid("be000000-0000-4000-8000-000000000708");
        const auto carriers=canonical::encode_transition_carriers(*typedStage,linkedId);
        QVERIFY(carriers&&!carriers->authorizes_project_commit());
        QVERIFY(!canonical::encode_transition_carriers(*typedStage,typed->chain_id()));
        QVERIFY(carriers->ordinary_before.modules.size()==base->bindings.size());
        QVERIFY(carriers->linked_before.modules.size()==1U&&carriers->linked_after.modules.empty());
        QVERIFY(carriers->before_matches(carriers->ordinary_before,carriers->linked_before));
        QVERIFY(!carriers->after_matches(carriers->ordinary_after,carriers->linked_before));
        QVERIFY(carriers->after_matches(carriers->ordinary_after,carriers->linked_after));
        for(std::size_t i=0;i<base->bindings.size();++i) {
            const auto& module=carriers->ordinary_after.modules[i];
            QVERIFY(module.instanceId==base->bindings[i].instance_id.uuid());
            QVERIFY(module.owner=="USER"&&module.provenance=="MANUAL"&&module.linkState=="UNLINKED");
            QVERIFY(!module.semanticNodeId);
            const auto decoded=dsp::decode_module_parameters_json(*module.parameterSchemaId,module.parameters.canonical_utf8());
            QVERIFY(decoded&&*decoded.value()==refined->incumbent.bindings[i].parameters);
        }
        auto corruptCarrier=carriers->ordinary_after;
        corruptCarrier.modules[0].userBypass=!corruptCarrier.modules[0].userBypass;
        QVERIFY(!carriers->after_matches(corruptCarrier,carriers->linked_after));
        corruptCarrier=carriers->ordinary_after;
        ++corruptCarrier.revision;
        QVERIFY(!carriers->after_matches(corruptCarrier,carriers->linked_after));
        if(includeP2) {
            const auto& p2=carriers->ordinary_after.modules.back();
            QVERIFY(p2.userBypass&&p2.typeId=="rgsml.dsp.streaming-true-peak-limiter");
            QVERIFY(p2.parameters==carriers->ordinary_before.modules.back().parameters);
        }
        // Re-render the typed stage independently of the candidate job.
        // Bit identity here is not a live Product M13 receipt.
        const auto typedPcm=canonical::compare_typed_staged_pcm(*typedStage,stagedState,
            legacyStaged->legacy().proposed,{},owners);
        QVERIFY(typedPcm&&typedPcm->bit_identical());
        // Distinct immutable registry instances are a real worker/live
        // boundary, not permission to replace the user's registry.
        const auto copiedRegistry=std::make_shared<const dsp::ModuleRegistry>(*base->registry);
        const auto copiedBaseline=canonical::capture(copiedRegistry,base->chain,base->bindings);
        QVERIFY(copiedBaseline&&copiedBaseline->graph_identity==base->graph_identity);
        const auto copiedState=canonical_fixture_typed_state(*copiedBaseline,typed->chain_id());
        QVERIFY(copiedState&&copiedState->registry_snapshot()!=base->registry);
        QVERIFY(!canonical::TypedTransition::prepare(*graphPair,*copiedState,legacyGraph->linked,legacyGraph->bindings));
        const auto registryPcm=canonical::compare_live_registry_candidate_pcm(*base,refined->incumbent,*copiedState,owners);
        QVERIFY(registryPcm&&registryPcm->bit_identical());
        QVERIFY(copiedState->execution_bindings()==base->bindings);
        QVERIFY(copiedState->registry_snapshot()==copiedRegistry);

        auto staleStamp=owners.current_owner;
        ++staleStamp.reference_selection_revision;
        const m10::P2NativeProductWorkerScope staleRenderOwner{staleStamp,owners.current_prepared,
            owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings,
            owners.maximum_block_frames,owners.current_qt_product_epoch_and_m09_m11_attested};
        QVERIFY(!legacyStaged->render_owner_matches(staleRenderOwner));
        const auto otherBlock=core::FrameCount::create(2048);QVERIFY(otherBlock);
        const m10::P2NativeProductWorkerScope differentGeometry{owners.current_owner,owners.current_prepared,
            owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings,
            *otherBlock.value(),owners.current_qt_product_epoch_and_m09_m11_attested};
        QVERIFY(!legacyStaged->render_owner_matches(differentGeometry));
        const m10::P2NativeProductWorkerScope missingPrepared{owners.current_owner,{},
            owners.frozen_registry,owners.frozen_manual,owners.frozen_manual_bindings,
            owners.maximum_block_frames,owners.current_qt_product_epoch_and_m09_m11_attested};
        QVERIFY(!legacyStaged->render_owner_matches(missingPrepared));
        QVERIFY(!canonical::compare_typed_staged_pcm(*typedStage,stagedState,
            legacyStaged->legacy().proposed,{},staleRenderOwner));
        QVERIFY(!canonical::compare_typed_staged_pcm(*typedStage,*typed,
            legacyStaged->legacy().proposed,{},owners));
        QVERIFY(!canonical::compare_typed_staged_pcm(*typedStage,stagedState,
            legacyGraph->linked,legacyGraph->bindings,owners));
        // Undo is prepared only against the exact evaluated after-state.
        const auto undo=canonical::prepare_typed_rollback(*typedStage,stagedState,
            legacyStaged->legacy().proposed,{});
        QVERIFY(undo&&!undo->authorizes_rollback());
        QVERIFY(undo->ordinary.chain_id()==typed->chain_id());
        QVERIFY(undo->ordinary.execution_bindings()==base->bindings);
        QCOMPARE(undo->ordinary.chain().revision(),stagedState.chain().revision()+1U);
        QCOMPARE(undo->graphs.linked.revision(),legacyStaged->legacy().proposed.revision()+1U);
        QVERIFY(undo->graphs.linked_bindings==legacyGraph->bindings);
        QVERIFY(!typedStage->before_matches(undo->ordinary,undo->graphs.linked,undo->graphs.linked_bindings));
        QVERIFY(!canonical::prepare_typed_rollback(*typedStage,*typed,legacyStaged->legacy().proposed,{}));
        QVERIFY(!canonical::prepare_typed_rollback(*typedStage,stagedState,legacyGraph->linked,legacyGraph->bindings));
        // A linked segment that was already empty has no retired
        // content; undo must not create spurious linked revisions.
        const auto emptyGraphs=canonical::TransitionGraphs::capture(*staged);
        QVERIFY(emptyGraphs);
        const auto emptyTyped=canonical::TypedTransition::prepare(*emptyGraphs,*typed,*linked.value(),{});
        QVERIFY(emptyTyped);
        // A clean first-match project draft uses the existing real
        // pipeline owner, not a new DSP or an assumed M12 receipt.
        const auto cleanCarriers=canonical::encode_transition_carriers(*emptyTyped,linkedId);
        QVERIFY(cleanCarriers);
        project::ProjectDocument cleanDoc;
        cleanDoc.projectId=uuid("be000000-0000-4000-8000-000000000709");
        cleanDoc.displayName="Canonical qualification fixture";
        cleanDoc.sourceResourceId=uuid("be000000-0000-4000-8000-000000000710");
        const auto refResource=uuid("be000000-0000-4000-8000-000000000711");
        const auto refId=uuid("be000000-0000-4000-8000-000000000712");
        cleanDoc.resources.push_back({cleanDoc.sourceResourceId,"AUDIO",{{stamp.source_provider_id,stamp.source_locator,"source"}},std::nullopt});
        cleanDoc.resources.push_back({refResource,"AUDIO",{{stamp.reference_provider_id,stamp.reference_locator,"reference"}},std::nullopt});
        cleanDoc.references.activeReferenceId=refId;
        cleanDoc.references.items.push_back({refId,"GOLD",refResource});
        cleanDoc.pipeline.masteringChainId=typed->chain_id();
        cleanDoc.chains.push_back(cleanCarriers->ordinary_before);
        const std::vector<project::OptionalEntry> extras{{"artifacts/fixture.bin","application/octet-stream",{std::byte{1}}}};
        const auto cleanBefore=project::ProjectSnapshot::create(cleanDoc,extras);
        QVERIFY(cleanBefore);
        const auto cleanDraft=canonical::CleanProjectDraft::prepare(*cleanBefore.value(),*emptyTyped,linkedId);
        QVERIFY(cleanDraft&&!cleanDraft->authorizes_project_commit());
        QVERIFY(cleanDraft->before_matches(*cleanBefore.value()));
        QVERIFY(cleanDraft->proposed().document().chains.size()==1U);
        QVERIFY(a::m12_frozen::exact_project_chain_equal(cleanDraft->proposed().document().chains.front(),
            cleanCarriers->ordinary_after));
        QVERIFY(cleanDraft->proposed().optional_entries().size()==1U);
        QVERIFY(cleanDraft->proposed().optional_entries()[0].bytes==extras[0].bytes);
        QVERIFY(cleanDraft->proposed().document().referenceMatch==cleanDoc.referenceMatch);
        QVERIFY(canonical::project_owner_locators_match(cleanDoc,stamp));
        auto wrongSource=cleanDoc;
        wrongSource.resources.front().locatorHints.front().locator="other-source";
        const auto wrongSourceProject=project::ProjectSnapshot::create(wrongSource,extras);
        std::string transactionFailure;
        QVERIFY(wrongSourceProject&&!canonical::CleanApplyTransaction::prepare(*staged,*wrongSourceProject.value(),
            *typed,*linked.value(),{},linkedId,owners,*fixed,generation,amount,requested,0.0,allow,&transactionFailure));
        QCOMPARE(QString::fromStdString(transactionFailure),QStringLiteral("L3_CANONICAL_TRANSACTION_LOCATOR_MISMATCH"));
        auto wrongReference=cleanDoc;
        wrongReference.resources.back().locatorHints.front().locator="other-reference";
        const auto wrongReferenceProject=project::ProjectSnapshot::create(wrongReference,extras);
        QVERIFY(wrongReferenceProject&&!canonical::CleanApplyTransaction::prepare(*staged,*wrongReferenceProject.value(),
            *typed,*linked.value(),{},linkedId,owners,*fixed,generation,amount,requested,0.0,allow));
        const auto transaction=canonical::CleanApplyTransaction::prepare(*staged,*cleanBefore.value(),
            *typed,*linked.value(),{},linkedId,owners,*fixed,generation,amount,requested,0.0,allow,&transactionFailure);
        QVERIFY(transaction&&!transaction->authorizes_apply());
        QVERIFY(transactionFailure.empty());
        core::PlaybackSnapshot idleTransport;
        idleTransport.state=core::PlaybackState::STOPPED;
        const auto checkpoint=canonical::CleanSessionCheckpoint::capture(*transaction,*cleanBefore.value(),
            *typed,*linked.value(),{},owners,91U,idleTransport);
        QVERIFY(checkpoint&&!checkpoint->authorizes_publication());
        QVERIFY(checkpoint->matches(*cleanBefore.value(),*typed,*linked.value(),{},owners,91U,idleTransport));
        QVERIFY(!checkpoint->matches(*cleanBefore.value(),*typed,*linked.value(),{},owners,92U,idleTransport));
        auto movedTransport=idleTransport;
        ++movedTransport.seekSerial;
        QVERIFY(!checkpoint->matches(*cleanBefore.value(),*typed,*linked.value(),{},owners,91U,movedTransport));
        auto playingTransport=idleTransport;
        playingTransport.state=core::PlaybackState::PLAYING;
        QVERIFY(!canonical::CleanSessionCheckpoint::capture(*transaction,*cleanBefore.value(),
            *typed,*linked.value(),{},owners,91U,playingTransport));
        playingTransport.state=core::PlaybackState::PAUSED;
        QVERIFY(!canonical::CleanSessionCheckpoint::capture(*transaction,*cleanBefore.value(),
            *typed,*linked.value(),{},owners,91U,playingTransport));
        QVERIFY(!checkpoint->matches(transaction->project().proposed(),*typed,*linked.value(),{},
            owners,91U,idleTransport));
        QVERIFY(!checkpoint->matches(*cleanBefore.value(),*typed,*linked.value(),{},staleRenderOwner,91U,idleTransport));

        QVERIFY(transaction->still_current(*cleanBefore.value(),*typed,*linked.value(),{},owners,
            *fixed,generation,amount,requested,0.0,allow));
        QVERIFY(!transaction->still_current(*cleanBefore.value(),*typed,*linked.value(),{},owners,
            *fixed,generation,changedAmount,requested,0.0,allow));
        QVERIFY(!transaction->still_current(*cleanBefore.value(),*typed,*linked.value(),{},owners,
            *fixed,generation,amount,requested,0.0,canonical::SeedPermissions{}));
        QVERIFY(!transaction->still_current(*cleanBefore.value(),*typed,*linked.value(),{},staleRenderOwner,
            *fixed,generation,amount,requested,0.0,allow));
        QVERIFY(transaction->staged_after_matches(transaction->project().proposed(),
            transaction->typed().staged_ordinary(),staged->legacy().proposed,{}));
        QVERIFY(!transaction->staged_after_matches(transaction->project().proposed(),
            *typed,staged->legacy().proposed,{}));
        QVERIFY(!transaction->still_current(transaction->project().proposed(),*typed,*linked.value(),{},
            owners,*fixed,generation,amount,requested,0.0,allow));
        QVERIFY(!canonical::CleanApplyTransaction::prepare(*legacyStaged,*cleanBefore.value(),
            *typed,legacyGraph->linked,legacyGraph->bindings,linkedId,owners,*fixed,generation,amount,requested,0.0,allow));
        auto foreignLinked=cleanDoc;
        auto foreignCarrier=cleanCarriers->linked_before;
        foreignCarrier.stage="REPAIR";
        foreignCarrier.chainId=uuid("be000000-0000-4000-8000-000000000717");
        foreignLinked.chains.push_back(foreignCarrier);
        QVERIFY(!canonical::locate_project_graphs(foreignLinked,typed->chain_id(),linkedId));
        const auto decodedOrdinary=canonical::decode_ordinary_project_chain(cleanCarriers->ordinary_after,base->registry);
        QVERIFY(decodedOrdinary&&decodedOrdinary->graph_identity==refined->incumbent.candidate_identity);
        auto badCodec=cleanCarriers->ordinary_after;
        badCodec.modules.front().algorithmVersion="unexpected-algorithm-version";
        QVERIFY(!canonical::decode_ordinary_project_chain(badCodec,base->registry));
        badCodec=cleanCarriers->ordinary_after;
        badCodec.modules.front().parameterSchemaId="unexpected-schema";
        QVERIFY(!canonical::decode_ordinary_project_chain(badCodec,base->registry));
        badCodec=cleanCarriers->ordinary_after;
        badCodec.modules.front().owner="REFERENCE_MATCH";
        QVERIFY(!canonical::decode_ordinary_project_chain(badCodec,base->registry));
        QVERIFY(!canonical::compare_clean_project_replay_pcm(*transaction,*cleanBefore.value(),owners));
        // Whole project readback detects unrelated modifications, not
        // just the ordinary DSP revision or matching parameter values.
        auto altered=cleanDraft->proposed().document();
        altered.displayName="Unrelated edit";
        const auto changed=project::ProjectSnapshot::create(altered,extras);
        QVERIFY(changed&&!cleanDraft->after_matches(*changed.value()));
        auto changedExtras=extras;
        changedExtras[0].bytes[0]=std::byte{2};
        const auto changedArtifact=project::ProjectSnapshot::create(cleanDraft->proposed().document(),changedExtras);
        QVERIFY(changedArtifact&&!cleanDraft->after_matches(*changedArtifact.value()));
        auto stale=cleanDoc;
        ++stale.chains.front().revision;
        const auto staleProject=project::ProjectSnapshot::create(stale,extras);
        QVERIFY(staleProject&&!canonical::CleanProjectDraft::prepare(*staleProject.value(),*emptyTyped,linkedId));
        auto occupied=cleanDoc;
        const auto historical=project::OpaqueJsonValue::parse(R"({"materialization":{"old":true}})");
        QVERIFY(historical);
        occupied.referenceMatch=*historical.value();
        const auto occupiedProject=project::ProjectSnapshot::create(occupied,extras);
        QVERIFY(occupiedProject&&!canonical::CleanProjectDraft::prepare(*occupiedProject.value(),*emptyTyped,linkedId));
        QVERIFY(!canonical::CleanProjectDraft::prepare(*cleanBefore.value(),*typedStage,linkedId));
        // Exact pre-existing empty linked carrier is retained; a
        // differently identified or ambiguous segment cannot be guessed.
        auto explicitEmpty=cleanDoc;
        explicitEmpty.chains.push_back(cleanCarriers->linked_before);
        const auto explicitProject=project::ProjectSnapshot::create(explicitEmpty,extras);
        QVERIFY(explicitProject);
        const auto explicitDraft=canonical::CleanProjectDraft::prepare(*explicitProject.value(),*emptyTyped,linkedId);
        QVERIFY(explicitDraft&&explicitDraft->proposed().document().chains.size()==2U);
        QVERIFY(a::m12_frozen::exact_project_chain_equal(explicitDraft->proposed().document().chains.back(),
            cleanCarriers->linked_after));
        auto wrongLinked=explicitEmpty;
        wrongLinked.chains.back().chainId=uuid("be000000-0000-4000-8000-000000000713");
        const auto wrongLinkedProject=project::ProjectSnapshot::create(wrongLinked,extras);
        QVERIFY(wrongLinkedProject&&!canonical::CleanProjectDraft::prepare(*wrongLinkedProject.value(),*emptyTyped,linkedId));
        auto ambiguous=explicitEmpty;
        auto secondLinked=cleanCarriers->linked_before;
        secondLinked.chainId=uuid("be000000-0000-4000-8000-000000000714");
        ambiguous.chains.push_back(secondLinked);
        const auto ambiguousProject=project::ProjectSnapshot::create(ambiguous,extras);
        QVERIFY(ambiguousProject&&!canonical::CleanProjectDraft::prepare(*ambiguousProject.value(),*emptyTyped,linkedId));
        // Whole project rollback must keep the actual previous content
        // while increasing the live ordinary revision.
        const auto cleanUndo=canonical::prepare_clean_project_rollback(*cleanDraft,cleanDraft->proposed(),
            *emptyTyped,emptyTyped->staged_ordinary(),staged->legacy().proposed,{},linkedId);
        QVERIFY(cleanUndo&&!cleanUndo->authorizes_rollback());
        QVERIFY(!canonical::prepare_clean_project_rollback(*cleanDraft,cleanDraft->proposed(),
            *emptyTyped,emptyTyped->staged_ordinary(),staged->legacy().proposed,{},
            uuid("be000000-0000-4000-8000-000000000716")));
        QVERIFY(cleanUndo->typed.ordinary.execution_bindings()==base->bindings);
        QCOMPARE(cleanUndo->proposed.document().chains.size(),std::size_t{1});
        QCOMPARE(cleanUndo->proposed.document().chains.front().revision,
            cleanDraft->proposed().document().chains.front().revision+1U);
        QVERIFY(cleanUndo->proposed.optional_entries()[0].bytes==extras[0].bytes);
        auto originalWithNewRevision=cleanDoc;
        originalWithNewRevision.chains.front().revision=cleanUndo->proposed.document().chains.front().revision;
        const auto expectedUndo=project::ProjectSnapshot::create(originalWithNewRevision,extras);
        QVERIFY(expectedUndo&&a::m12_frozen::m12_exact_project_snapshot_equal(
            *expectedUndo.value(),cleanUndo->proposed));
        QVERIFY(!canonical::prepare_clean_project_rollback(*cleanDraft,*changed.value(),
            *emptyTyped,emptyTyped->staged_ordinary(),staged->legacy().proposed,{},linkedId));
        QVERIFY(!canonical::prepare_clean_project_rollback(*cleanDraft,cleanDraft->proposed(),
            *emptyTyped,*typed,staged->legacy().proposed,{},linkedId));
        const auto explicitUndo=canonical::prepare_clean_project_rollback(*explicitDraft,explicitDraft->proposed(),
            *emptyTyped,emptyTyped->staged_ordinary(),staged->legacy().proposed,{},linkedId);
        QVERIFY(explicitUndo&&explicitUndo->proposed.document().chains.size()==2U);
        QVERIFY(a::m12_frozen::exact_project_chain_equal(explicitUndo->proposed.document().chains.back(),
            cleanCarriers->linked_before));
        // Redo reconstructs the exact expected undo, advances revisions
        // and retains ordinary IDs; no live history mutation is authorized.
        const auto redo=canonical::prepare_clean_project_redo(*cleanDraft,cleanUndo->proposed,
            *emptyTyped,cleanUndo->typed.ordinary,cleanUndo->typed.graphs.linked,{},linkedId);
        QVERIFY(redo&&!redo->authorizes_redo());
        QVERIFY(redo->typed.ordinary.execution_bindings()==refined->incumbent.bindings);
        QCOMPARE(redo->typed.ordinary.chain().revision(),cleanUndo->typed.ordinary.chain().revision()+1U);
        QCOMPARE(redo->typed.graphs.linked.revision(),cleanUndo->typed.graphs.linked.revision());
        auto expectedRedoDoc=cleanDraft->proposed().document();
        expectedRedoDoc.chains.front().revision=redo->typed.ordinary.chain().revision();
        const auto expectedRedo=project::ProjectSnapshot::create(expectedRedoDoc,extras);
        QVERIFY(expectedRedo&&a::m12_frozen::m12_exact_project_snapshot_equal(
            *expectedRedo.value(),redo->proposed));
        QVERIFY(!canonical::prepare_clean_project_redo(*cleanDraft,cleanDraft->proposed(),
            *emptyTyped,cleanUndo->typed.ordinary,cleanUndo->typed.graphs.linked,{},linkedId));
        QVERIFY(!canonical::prepare_clean_project_redo(*cleanDraft,cleanUndo->proposed,
            *emptyTyped,*typed,cleanUndo->typed.graphs.linked,{},linkedId));
        auto changedUndoDoc=cleanUndo->proposed.document();
        changedUndoDoc.displayName="Edited after undo";
        const auto changedUndo=project::ProjectSnapshot::create(changedUndoDoc,extras);
        QVERIFY(changedUndo&&!canonical::prepare_clean_project_redo(*cleanDraft,*changedUndo.value(),
            *emptyTyped,cleanUndo->typed.ordinary,cleanUndo->typed.graphs.linked,{},linkedId));
        auto cursor=canonical::CleanHistoryCursor::begin(*transaction);
        QVERIFY(cursor&&cursor->applied()&&!cursor->authorizes_history_mutation());
        QVERIFY(!cursor->step(true,cursor->snapshot(),cursor->ordinary(),staged->legacy().proposed,{}));
        const auto initialRevision=cursor->ordinary().chain().revision();
        for(std::size_t iteration=0;iteration<6U;++iteration) {
            const bool redoStep=(iteration%2U)!=0U;
            const auto priorCursor=*cursor;
            auto next=cursor->step(redoStep,cursor->snapshot(),cursor->ordinary(),staged->legacy().proposed,{});
            QVERIFY(next&&next->applied()==redoStep&&!next->authorizes_history_mutation());
            QCOMPARE(next->ordinary().chain().revision(),initialRevision+iteration+1U);
            QVERIFY(next->ordinary().execution_bindings()==(redoStep?refined->incumbent.bindings:base->bindings));
            QVERIFY(next->snapshot().document().chains.size()==1U);
            QVERIFY(next->snapshot().optional_entries()[0].bytes==extras[0].bytes);
            QVERIFY(!priorCursor.matches(next->snapshot(),next->ordinary(),staged->legacy().proposed,{}));
            QVERIFY(!next->step(!redoStep,priorCursor.snapshot(),next->ordinary(),staged->legacy().proposed,{}));
            cursor=std::move(next);
        }
        QVERIFY(cursor->applied());
        auto tamperedHistory=cursor->snapshot().document();
        tamperedHistory.displayName="User edit after redo";
        const auto tamperedSnapshot=project::ProjectSnapshot::create(tamperedHistory,extras);
        QVERIFY(tamperedSnapshot&&!cursor->step(false,*tamperedSnapshot.value(),cursor->ordinary(),staged->legacy().proposed,{}));
        const auto explicitRedo=canonical::prepare_clean_project_redo(*explicitDraft,explicitUndo->proposed,
            *emptyTyped,explicitUndo->typed.ordinary,explicitUndo->typed.graphs.linked,{},linkedId);
        QVERIFY(explicitRedo&&explicitRedo->proposed.document().chains.size()==2U);
        QVERIFY(a::m12_frozen::exact_project_chain_equal(explicitRedo->proposed.document().chains.back(),
            cleanCarriers->linked_after));
        const auto legacyRedo=canonical::prepare_typed_redo(*typedStage,undo->ordinary,
            undo->graphs.linked,undo->graphs.linked_bindings);
        QVERIFY(legacyRedo&&!legacyRedo->authorizes_redo());
        QVERIFY(legacyRedo->ordinary.execution_bindings()==refined->incumbent.bindings);
        QVERIFY(legacyRedo->graphs.linked.instances().empty());
        QCOMPARE(legacyRedo->graphs.linked.revision(),undo->graphs.linked.revision()+1U);
        QVERIFY(!canonical::prepare_typed_redo(*typedStage,undo->ordinary,legacyStaged->legacy().proposed,{}));
#ifdef _WIN32
        // Actual .rgsml package serialization and independent reopen.
        // These are isolated files, not a live ProjectSession publication.
        QTemporaryDir canonicalArchiveDir;
        QVERIFY(canonicalArchiveDir.isValid());
        const auto appliedPath=canonicalArchiveDir.filePath("applied.rgsml");
        const auto undoPath=canonicalArchiveDir.filePath("undo.rgsml");
        const auto redoPath=canonicalArchiveDir.filePath("redo.rgsml");
        const auto explicitPath=canonicalArchiveDir.filePath("explicit-empty.rgsml");
        QVERIFY(canonical_test::save(appliedPath,cleanDraft->proposed()));
        QVERIFY(canonical_test::save(undoPath,cleanUndo->proposed));
        QVERIFY(canonical_test::save(redoPath,redo->proposed));
        QVERIFY(canonical_test::save(explicitPath,explicitRedo->proposed));
        const auto reopenedApply=canonical_test::reopen(appliedPath);
        const auto reopenedUndo=canonical_test::reopen(undoPath);
        const auto reopenedRedo=canonical_test::reopen(redoPath);
        const auto reopenedExplicit=canonical_test::reopen(explicitPath);
        QVERIFY(reopenedApply&&cleanDraft->after_matches(*reopenedApply.value()));
        const auto reopenedPcm=canonical::compare_clean_project_replay_pcm(*transaction,*reopenedApply.value(),owners);
        QVERIFY(reopenedPcm&&reopenedPcm->bit_identical());
        QVERIFY(!canonical::compare_clean_project_replay_pcm(*transaction,*reopenedApply.value(),staleRenderOwner));
        QVERIFY(reopenedUndo&&a::m12_frozen::m12_exact_project_snapshot_equal(
            *reopenedUndo.value(),cleanUndo->proposed));
        QVERIFY(reopenedRedo&&a::m12_frozen::m12_exact_project_snapshot_equal(
            *reopenedRedo.value(),redo->proposed));
        QVERIFY(reopenedExplicit&&a::m12_frozen::m12_exact_project_snapshot_equal(
            *reopenedExplicit.value(),explicitRedo->proposed));
#endif
        const auto emptyUndo=canonical::prepare_typed_rollback(*emptyTyped,emptyTyped->staged_ordinary(),
            staged->legacy().proposed,{});
        QVERIFY(emptyUndo);
        QCOMPARE(emptyUndo->graphs.linked.revision(),linked.value()->revision());
        QVERIFY(emptyUndo->graphs.linked.instances().empty());
        QVERIFY(emptyUndo->ordinary.execution_bindings()==base->bindings);
        QVERIFY(base->matches(base->chain,base->bindings));
        for(std::size_t i=0;i<base->bindings.size();++i)
            QVERIFY(refined->incumbent.bindings[i].instance_id==base->bindings[i].instance_id);
        qInfo("Canonical real gain fixture: seed winner=%zu Jtarget=%.12g refined Jtarget=%.12g attempts=%zu accepted=%zu",
            *screened->winner,*screened->evidence->target.j_target,*refined->evidence.target.j_target,
            refined->ledger.attempts.size(),refined->ledger.accepted_count());
    }
    void experimentalDynamicsReservationKeepsLegalCap() {
        namespace m09=a::m09_frozen;namespace m10=a::m10_frozen;
        m09::NativeFamilySeedBank bank;
        const auto streams=m09::enumerate_native_domain_families(bank,true);QVERIFY(streams);
        const std::array<bool,4> requested{false,true,false,false};
        const auto resolver=[](std::size_t,const auto& family) {
            m09::NativeDomainEntry e;e.family=family;e.disposition=m09::NativeDomainDisposition::legal;e.exact_reason="fixture";
            const bool standaloneMacro=family.macro!=m09::MacroMode::none&&family.micro==m09::MicroMode::none;
            const bool standaloneMicro=family.macro==m09::MacroMode::none&&family.micro!=m09::MicroMode::none;
            m09::ProxyOperands p;p.exact_m05_m08_and_m10_operands_attested=true;
            p.frozen_covered_target_loss=standaloneMacro||standaloneMicro?100.0:0.0;
            p.m10_seed_normalized_parameter_displacement=0.0;p.m10_topology_complexity=0.0;
            p.canonical_unsigned_topology_key={static_cast<std::uint8_t>(family.macro),static_cast<std::uint8_t>(family.micro)};
            e.legal=m10::ConsumerInput{m09::make_pre_render_proxy(p),true};return e;
        };
        const auto selected=m09::select_native_domain_families(*streams,requested,resolver,nullptr,true,true,true);
        QVERIFY(selected.ready);
        QCOMPARE(selected.retained[1].size(),std::size_t{8});
        QVERIFY(m09::same_abstract_family(selected.retained[1].front(),{}));
        QVERIFY(std::any_of(selected.retained[1].begin(),selected.retained[1].end(),[](const auto& c){
            return c.macro!=m09::MacroMode::none&&c.micro==m09::MicroMode::none;}));
        QVERIFY(std::any_of(selected.retained[1].begin(),selected.retained[1].end(),[](const auto& c){
            return c.macro==m09::MacroMode::none&&c.micro!=m09::MicroMode::none;}));
        a::NativeFamilyQualityAudit audit;
        m09::audit_native_domain_selection(selected,audit);QVERIFY(audit.domains[1].reconciled());
    }
    void canonicalNativeJobBindsOwnerAndScope() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(candidate);
        const auto rate=core::SampleRate::create(48000);
        const auto block=core::FrameCount::create(1024);
        const auto frames=core::FrameCount::create(4096);
        QVERIFY(rate&&block&&frames);
        const auto fmt=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::STEREO_LR);QVERIFY(fmt);
        auto source=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*frames.value());QVERIFY(source);
        for(std::size_t ch=0;ch<2U;++ch) {
            const auto plane=source.value()->mutable_view().channel(ch);QVERIFY(plane);
            for(std::size_t i=0;i<plane.value()->size();++i)(*plane.value())[i]=0.1*std::sin(static_cast<double>(i)*0.1);
        }
        const auto empty=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),1U,{});QVERIFY(empty);
        const auto request=render::RenderRequest::create(source.value()->view(),source.value()->view().absolute_range(),
            *empty.value(),{},*block.value());QVERIFY(request);
        auto actualPrepared=render::render_preview(*request.value(),*base->registry);QVERIFY(actualPrepared);
        const auto prepared=std::make_shared<const render::RenderResult>(std::move(*actualPrepared.value()));
        const a::OfflineProductOwnerStamp stamp{1U,2U,3U,"source","prepared","reference","gold"};
        const a::m10_frozen::P2NativeProductWorkerScope scope{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        const auto job=canonical::NativeDraftJob::create(*base,*candidate,scope);QVERIFY(job);
        QVERIFY(job->still_current(scope)&&!job->authorizes_apply());
        const auto rendered=job->execute();QVERIFY(rendered);
        QVERIFY(job->result_has_expected_scope(*rendered.value()));
        QVERIFY(!job->result_has_expected_scope(*prepared));
        const auto direct=canonical::render_draft(*base,*candidate,source.value()->view(),*block.value());QVERIFY(direct);
        const auto cmp=canonical::compare_pcm(rendered.value()->view(),direct.value()->view());
        QVERIFY(cmp&&cmp->bit_identical());
        const auto ticket=canonical::qualification_ticket(*job,scope,"generation","fixed");QVERIFY(ticket);
        QVERIFY(ticket==canonical::qualification_ticket(*job,scope,"generation","fixed"));
        QVERIFY(ticket!=canonical::qualification_ticket(*job,scope,"other","fixed"));
        auto staleStamp=stamp;++staleStamp.m18_owner_epoch;
        const a::m10_frozen::P2NativeProductWorkerScope stale{staleStamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),true};
        QVERIFY(!job->still_current(stale));
        QVERIFY(!canonical::qualification_ticket(*job,stale,"generation","fixed"));
        const a::m10_frozen::P2NativeProductWorkerScope refused{stamp,prepared,base->registry,
            base->chain,base->bindings,*block.value(),false};
        QVERIFY(!canonical::NativeDraftJob::create(*base,*candidate,refused));
    }
    void canonicalIdirPrioritiesRespectResidualMassAndEligibility() {
        a::BindingResiduals residuals{};
        residuals[5].residual_mass=0.05;residuals[5].weighted_loss=4.0; // T06
        residuals[11].residual_mass=0.05;residuals[11].weighted_loss=3.0; // D06
        residuals[21].residual_mass=0.15;residuals[21].weighted_loss=2.0; // S04
        residuals[24].residual_mass=0.7;residuals[24].weighted_loss=1.0; // L01
        canonical::InteractionMask eligible{true,true,true,true,true,true,true};
        const auto priorities=canonical::idir_priorities(residuals,eligible);QVERIFY(priorities);
        QVERIFY(!priorities->empty()&&priorities->front().slot==canonical::Slot::peq);
        QCOMPARE(priorities->front().evidence_weight,6.0);
        const auto revisit=canonical::idir_revisit_mask(canonical::Slot::compressor);
        QVERIFY(revisit[0]&&revisit[3]&&revisit[6]&&!revisit[5]);
        eligible[1]=false;
        const auto filtered=canonical::idir_priorities(residuals,eligible);QVERIFY(filtered);
        QVERIFY(std::none_of(filtered->begin(),filtered->end(),[](const auto& item){return item.slot==canonical::Slot::peq;}));
        residuals[5].residual_mass=0.0;
        QVERIFY(!canonical::idir_priorities(residuals,eligible));
    }
    void canonicalIdirProbesAreBoundedAndSameCenter() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> requests{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,requests,48000);QVERIFY(inv);
        const auto proposals=canonical::idir_proposals(*inv,canonical::Slot::input_gain,0.125,2U);QVERIFY(proposals);
        QCOMPARE(proposals->size(),std::size_t{2});
        for(const auto& proposal:*proposals) {
            QVERIFY(proposal.center_identity==center->candidate_identity);
            QCOMPARE(proposal.normalized[1],inv->bindings[1].initial_u);
            const auto decoded=canonical::decode_coordinates(*base,*center,*inv,proposal.normalized);QVERIFY(decoded);
            QVERIFY(decoded->candidate_identity!=center->candidate_identity);
            QVERIFY(decoded->bindings[3]==center->bindings[3]);
        }
        const auto limited=canonical::idir_proposals(*inv,canonical::Slot::input_gain,0.125,1U);
        QVERIFY(limited&&limited->size()==1U);
        QVERIFY(!canonical::idir_proposals(*inv,canonical::Slot::input_gain,0.5,2U));
        QVERIFY(!canonical::idir_proposals(*inv,canonical::Slot::input_gain,0.125,0U));
    }
    void canonicalCoordinatesRespectExplicitEligibility() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        canonical::CoordinateRequest req{canonical::Slot::input_gain,edit.instance,F::gain_db,{},
            a::m09_frozen::NativeFrequencyBounds{20.0,1000.0},{}};
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
        req={canonical::Slot::transient,base->bindings[3].instance_id,F::attack_amount_db,{},{},{}};
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
    }
    void canonicalPreflightRejectsRevisionOnlyDraft() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(candidate);
        candidate->bindings=base->bindings;
        const auto identity=a::m10_frozen::exact_native_graph_content(candidate->chain,candidate->bindings,*base->registry);
        QVERIFY(identity);candidate->candidate_identity=*identity;
        QVERIFY(!canonical::exact_draft_current(*base,*candidate,base->chain,base->bindings));
    }
    void canonicalPeqCoordinatesRetainDistinctBandRouting() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto t_id=uuid("be000000-0000-4000-8000-000000000401");
        const auto s_id=uuid("be000000-0000-4000-8000-000000000402");
        const auto tonal=dsp::EqBandParameters::create(t_id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,1.0,0.707});
        const auto side=dsp::EqBandParameters::create(s_id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::SIDE,dsp::BellPayload{2000.0,0.5,0.707});
        QVERIFY(tonal&&side);
        const auto eq=dsp::ParametricEqParameters::create({*tonal.value(),*side.value()});QVERIFY(eq);
        const canonical::SlotEdit edit{canonical::Slot::peq,base->bindings[1].instance_id,*eq.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::peq,edit.instance,F::gain_db,t_id,{},{}},
            {canonical::Slot::peq,edit.instance,F::gain_db,s_id,{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);QVERIFY(inv);
        QCOMPARE(inv->bindings[0].transform.upper(),3.0);
        QCOMPARE(inv->bindings[1].transform.upper(),1.5);
        const std::array<double,2> u{1.0,0.0};
        const auto result=canonical::decode_coordinates(*base,*center,*inv,u);QVERIFY(result);
        const auto& bands=std::get<dsp::ParametricEqParameters>(result->bindings[1].parameters).bands();
        QCOMPARE(bands.size(),std::size_t{2});
        QVERIFY(bands[0].band_id()==t_id&&bands[0].routing()==dsp::EqRouting::STEREO);
        QVERIFY(bands[1].band_id()==s_id&&bands[1].routing()==dsp::EqRouting::SIDE);
        QCOMPARE(std::get<dsp::BellPayload>(bands[0].payload()).gain_db,3.0);
        QCOMPARE(std::get<dsp::BellPayload>(bands[1].payload()).gain_db,-1.5);
    }
    void canonicalLegacyAuditDoesNotAuthorizeMovingGain() {
        const auto base=canonical_fixture();QVERIFY(base);
        namespace m09=a::m09_frozen;
        m09::AbstractFamilyChoice family;
        family.macro=m09::MacroMode::linked_max;family.micro=m09::MicroMode::balanced;
        family.loudness=m09::LoudnessMode::gain;
        const auto compressor=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-1.0);
        const auto gain=dsp::GainParameters::create(2.0);
        QVERIFY(compressor&&transient&&gain);
        const std::vector<m09::NativeRoleSeed> roles{
            {m09::IntentRole::macro_compressor,id("be000000-0000-4000-8000-000000000301"),
                uuid("be000000-0000-4000-8000-000000000302"),*compressor.value()},
            {m09::IntentRole::micro_transient,id("be000000-0000-4000-8000-000000000303"),
                uuid("be000000-0000-4000-8000-000000000304"),*transient.value()},
            {m09::IntentRole::loudness_gain,id("be000000-0000-4000-8000-000000000305"),
                uuid("be000000-0000-4000-8000-000000000306"),*gain.value()}};
        const auto graph=m09::assemble_native_artistic_role_graph(*base->registry,family,roles,1U);
        QVERIFY(graph);
        const auto audit=canonical::audit_legacy(graph->linked,graph->bindings);
        QVERIFY(audit.observed&&audit.order_conflict&&audit.gain_without_adjacent_target);
        QVERIFY(!audit.duplicate_eq);
        QCOMPARE(audit.active_roles[0],std::size_t{1});
        QCOMPARE(audit.active_roles[3],std::size_t{1});
        QCOMPARE(audit.active_roles[4],std::size_t{1});
        QVERIFY(!canonical::audit_legacy(base->chain,base->bindings).observed);
    }
    void canonicalDraftCannotWrapRevision() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto nodes=base->chain.instances();
        const auto chain=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),
            (std::numeric_limits<std::uint64_t>::max)(),{nodes.begin(),nodes.end()});
        QVERIFY(chain);
        const auto exhausted=canonical::capture(base->registry,*chain.value(),base->bindings);
        QVERIFY(exhausted);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        QVERIFY(!canonical::draft(*exhausted,std::span<const canonical::SlotEdit>{&edit,1}));
    }
    void canonicalDraftDoesNotOverrideSuspendedNodes() {
        const auto base=canonical_fixture();QVERIFY(base);
        auto nodes=std::vector<dsp::ModuleInstance>(base->chain.instances().begin(),base->chain.instances().end());
        nodes[0].set_controller_suspended(true);
        const auto chain=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),8U,std::move(nodes));
        QVERIFY(chain);
        const auto suspended=canonical::capture(base->registry,*chain.value(),base->bindings);
        QVERIFY(suspended);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        QVERIFY(!canonical::draft(*suspended,std::span<const canonical::SlotEdit>{&edit,1}));
    }
    void canonicalCoordinatesExcludeP2Ceiling() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,2.0,2);QVERIFY(p2);
        const canonical::SlotEdit edit{canonical::Slot::p2,base->bindings.back().instance_id,*p2.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;using T=a::m10_frozen::Transform;
        const a::m09_frozen::NativeP2CoordinatePolicy policy{
            {T::additive_or_linear,-12.0,0.0,-1.0,1.0},
            {T::additive_or_linear,-6.0,6.0,0.0,1.0}};
        canonical::CoordinateRequest req{canonical::Slot::p2,edit.instance,F::p2_ceiling_db_tp,{},{},policy};
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
        req.field=F::p2_drive_db;req.p2_policy.reset();
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
        req.p2_policy=policy;
        const auto inv=canonical::coordinate_inventory(*base,*center,std::span<const canonical::CoordinateRequest>{&req,1},48000);
        QVERIFY(inv);
        const std::array<double,1> u{1.0};
        const auto result=canonical::decode_coordinates(*base,*center,*inv,u);
        QVERIFY(result);
        const auto& next=std::get<dsp::StreamingTruePeakLimiterParameters>(result->bindings.back().parameters);
        QCOMPARE(next.drive_db(),6.0);QCOMPARE(next.ceiling_db_tp(),-1.0);QCOMPARE(next.margin_percent(),2);
    }
    void canonicalCoordinatesRejectStaleAndDuplicateRequests() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const canonical::CoordinateRequest req{canonical::Slot::input_gain,edit.instance,F::gain_db,{},{},{}};
        const std::array<canonical::CoordinateRequest,2> duplicate{req,req};
        QVERIFY(!canonical::coordinate_inventory(*base,*center,duplicate,48000));
        const auto inv=canonical::coordinate_inventory(*base,*center,std::span<const canonical::CoordinateRequest>{&req,1},48000);
        QVERIFY(inv);
        const std::array<double,1> invalid{1.1};
        QVERIFY(!canonical::decode_coordinates(*base,*center,*inv,invalid));
        auto stale=*inv;stale.center_identity.push_back(1);
        const std::array<double,1> u{0.8};
        QVERIFY(!canonical::decode_coordinates(*base,*center,stale,u));
        stale=*inv;stale.bindings[0].weight+=1.0;
        QVERIFY(!canonical::decode_coordinates(*base,*center,stale,u));
        stale=*inv;stale.bindings[0].initial_physical+=1.0;
        QVERIFY(!canonical::decode_coordinates(*base,*center,stale,u));
    }
    void v3TranslatedGainThresholdProposalPreservesPermissions() {
        namespace v3=a::engine_v3;
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto comp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        QVERIFY(gain&&comp);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::compressor,base->bindings[4].instance_id,*comp.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::compressor,edits[1].instance,F::threshold_dbfs,{},{},{}}}};
        canonical::SeedPermissions allow;allow.allow_payload_change.fill(true);allow.allow_activation.fill(true);
        const auto inv=canonical::search_coordinates(*base,*center,reqs,48000,allow);QVERIFY(inv);
        for(double delta:{-1.0,1.0}){
            const auto draft=v3::translated_gain_threshold_proposal(*base,*center,*inv,0U,1U,delta,allow);
            QVERIFY(draft);
            QVERIFY(std::abs(std::get<dsp::GainParameters>(draft->bindings[0].parameters).gain_db()-(3.0+delta))<1e-12);
            const auto& next=std::get<dsp::CompressorParameters>(draft->bindings[4].parameters);
            QVERIFY(std::abs(next.threshold_dbfs()-(-20.0+delta))<1e-12);
            QCOMPARE(next.ratio(),comp.value()->ratio());
            for(std::size_t i=0;i<draft->bindings.size();++i){
                QVERIFY(draft->chain.instances()[i]==center->chain.instances()[i]);
                if(i!=0U&&i!=4U)QVERIFY(draft->bindings[i]==center->bindings[i]);
            }
        }
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*center,*inv,0U,1U,0.0,allow));
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*center,*inv,0U,1U,100.0,allow));
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*center,*inv,1U,0U,-1.0,allow));
        // Explicit joint authority only; P2 remains unchanged.
        auto jointAllow=allow;jointAllow.allow_existing_activation=true;
        const std::array<bool,4> jointMask{false,true,false,true},loudnessOnly{false,false,false,true};
        const std::array<double,2> directions{-1.0,1.0};
        // Fixed-topology qualification requires P2 permissions off,
        // even when that existing instance is bypassed and unchanged.
        QVERIFY(base->inventory.has_p2());
        QVERIFY(!canonical::product_permissions_admitted(base->inventory,jointAllow));
        const auto overbroad=v3::plan_coordinated_gain_round(*base,*center,*inv,0U,1U,directions,
            jointAllow,jointMask,{},3U);
        QVERIFY(overbroad&&overbroad->pairs.empty()&&overbroad->unavailable==2U);
        jointAllow.allow_payload_change[6]=false;
        jointAllow.allow_activation[6]=false;
        QVERIFY(canonical::product_permissions_admitted(base->inventory,jointAllow));
        QVERIFY(canonical::direct_endpoint_candidate_permitted(*base,*center,jointAllow,jointMask));
        const auto round=v3::plan_coordinated_gain_round(*base,*center,*inv,0U,1U,directions,
            jointAllow,jointMask,{},3U);
        QVERIFY(round&&round->pairs.size()==1U&&round->planned_claims()==2U&&round->deferred==1U);
        QCOMPARE(round->unavailable,std::size_t{0});QVERIFY(!round->authorizes_apply());
        const auto blocked=v3::plan_coordinated_gain_round(*base,*center,*inv,0U,1U,directions,
            jointAllow,loudnessOnly,{},4U);
        QVERIFY(blocked&&blocked->pairs.empty()&&blocked->unavailable==2U);
        const std::array<a::m10_frozen::ExactCacheBytes,1> seen{round->pairs[0].drafts.translated.candidate_identity};
        const auto unique=v3::plan_coordinated_gain_round(*base,*center,*inv,0U,1U,directions,
            jointAllow,jointMask,seen,4U);
        QVERIFY(unique&&unique->pairs.size()==1U&&unique->unavailable==1U);
        QCOMPARE(unique->pairs[0].delta_db,1.0);
        const std::array<double,2> repeated{1.0,1.0};
        QVERIFY(!v3::plan_coordinated_gain_round(*base,*center,*inv,0U,1U,repeated,
            jointAllow,jointMask,{},4U));
        // Native automatic-use decoder deliberately refuses PEAK.
        const auto peakComp=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::PEAK,
            dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
        QVERIFY(peakComp);
        auto peakEdits=edits;peakEdits[1].payload=*peakComp.value();
        const auto peakCenter=canonical::draft(*base,peakEdits);QVERIFY(peakCenter);
        const auto peakInv=canonical::search_coordinates(*base,*peakCenter,reqs,48000,allow);QVERIFY(peakInv);
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*peakCenter,*peakInv,0U,1U,-1.0,allow));
        auto tampered=*inv;tampered.bindings[0].initial_u=0.1;
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*center,tampered,0U,1U,-1.0,allow));
        allow.allow_payload_change[4]=false;
        QVERIFY(!v3::translated_gain_threshold_proposal(*base,*center,*inv,0U,1U,-1.0,allow));
        QVERIFY(base->matches(base->chain,base->bindings));
    }
    void canonicalGainCoupledProbesPreserveCenterAndOrdinaryIds() {
        const auto base=canonical_fixture(false);QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);QVERIFY(inv);
        const auto probes=canonical::gain_coupled_proposals(*base,*center,*inv,1U,0.125,{});
        QVERIFY(probes);QCOMPARE(probes->size(),std::size_t{4});
        for(const auto& d:*probes) {
            const auto db=std::get<dsp::GainParameters>(d.bindings[0].parameters).gain_db();
            QVERIFY(std::abs(db-3.0)<=0.7500000001&&db!=3.0);
            const auto& t=std::get<dsp::TransientShaperParameters>(d.bindings[3].parameters);
            QVERIFY(t.attack_amount_db()!=1.0);QCOMPARE(t.sustain_amount_db(),-0.5);
            for(std::size_t i=0;i<d.bindings.size();++i) {
                QVERIFY(d.chain.instances()[i]==center->chain.instances()[i]);
                if(i!=0U&&i!=3U)QVERIFY(d.bindings[i]==center->bindings[i]);
            }
        }
        const auto unique=canonical::gain_coupled_proposals(*base,*center,*inv,1U,0.125,{probes->front().candidate_identity});
        QVERIFY(unique);QCOMPARE(unique->size(),std::size_t{3});
        QVERIFY(!canonical::gain_coupled_proposals(*base,*center,*inv,0U,0.125,{}));
        QVERIFY(!canonical::gain_coupled_proposals(*base,*center,*inv,1U,0.5,{}));
        auto tampered=*inv;tampered.bindings[0].initial_u=0.1;
        QVERIFY(!canonical::gain_coupled_proposals(*base,*center,tampered,1U,0.125,{}));
    }
    void canonicalCoordinatesDecodeJointCenter() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto transient=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(gain&&transient);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*transient.value(),false}}};
        const auto center=canonical::draft(*base,edits);QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        const std::array<canonical::CoordinateRequest,2> reqs{{
            {canonical::Slot::input_gain,edits[0].instance,F::gain_db,{},{},{}},
            {canonical::Slot::transient,edits[1].instance,F::attack_amount_db,{},{},{}}}};
        const auto inv=canonical::coordinate_inventory(*base,*center,reqs,48000);
        QVERIFY(inv);
        const std::array<double,2> u{1.0,0.0};
        const auto candidate=canonical::decode_coordinates(*base,*center,*inv,u);
        QVERIFY(candidate);
        QCOMPARE(candidate->chain.revision(),center->chain.revision());
        QCOMPARE(std::get<dsp::GainParameters>(candidate->bindings[0].parameters).gain_db(),6.0);
        const auto& t=std::get<dsp::TransientShaperParameters>(candidate->bindings[3].parameters);
        QCOMPARE(t.attack_amount_db(),-3.0);QCOMPARE(t.sustain_amount_db(),-0.5);
        for(std::size_t i=0;i<7U;++i){
            QVERIFY(candidate->chain.instances()[i]==center->chain.instances()[i]);
            if(i!=0U&&i!=3U)QVERIFY(candidate->bindings[i]==center->bindings[i]);
        }
        const std::array<double,2> unchanged{inv->bindings[0].initial_u,inv->bindings[1].initial_u};
        const auto same=canonical::decode_coordinates(*base,*center,*inv,unchanged);
        QVERIFY(same&&same->candidate_identity==center->candidate_identity);
    }
    void canonicalCoordinatesUseOrdinaryIds() {
        const auto base=canonical_fixture();QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto center=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});QVERIFY(center);
        using F=a::m09_frozen::NativeField;
        canonical::CoordinateRequest req{canonical::Slot::input_gain,edit.instance,F::gain_db,{},{},{}};
        const auto bound=canonical::bind_coordinate(*center,req,48000);
        QVERIFY(bound);
        QCOMPARE(bound->initial_physical,3.0);QCOMPARE(bound->initial_u,0.75);QCOMPARE(bound->reference_u,0.5);
        QCOMPARE(bound->transform.lower(),-6.0);QCOMPARE(bound->transform.upper(),6.0);
        QVERIFY(!center->chain.instances()[0].semantic_node_id());
        req.instance=base->bindings[1].instance_id;
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
        req.instance=edit.instance;req.field=F::threshold_dbfs;
        QVERIFY(!canonical::bind_coordinate(*center,req,48000));
        req.field=F::gain_db;QVERIFY(!canonical::bind_coordinate(*center,req,32000));
    }
    void canonicalAdjacentP2FoldNativeEvidence() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto nodes=base->chain.instances();
        auto terminal=nodes.back();terminal.set_user_bypass(false);
        const std::array<dsp::ModuleInstance,2> pair{nodes.front(),terminal};
        const auto chain=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),
            9U,{pair.begin(),pair.end()});
        QVERIFY(chain);
        auto zero=pair[0];zero.set_user_bypass(true);
        const auto foldedChain=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),
            10U,{zero,terminal});
        QVERIFY(foldedChain);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto block=core::FrameCount::create(1024);
        QVERIFY(gain&&block);
        for(const auto rate:std::array<std::int64_t,6>{44100,48000,88200,96000,176400,192000}){
            const auto fs=core::SampleRate::create(rate);
            const auto count=core::FrameCount::create(rate/2);
            QVERIFY(fs&&count);
            const auto fmt=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::STEREO_LR);
            QVERIFY(fmt);
            auto source=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                core::FrameIndex{0},*count.value());
            QVERIFY(source);
            for(std::size_t c=0;c<2;++c){
                auto plane=source.value()->mutable_view().channel(c);QVERIFY(plane);
                for(std::size_t i=0;i<plane.value()->size();++i)
                    (*plane.value())[i]=0.7*std::sin(2.0*std::numbers::pi*(c==0?440.0:731.0)*
                        static_cast<double>(i)/static_cast<double>(rate));
            }
            for(const double drive:{0.0,2.0}){
                const auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,drive,2);
                QVERIFY(p2);
                const std::vector<dsp::ModuleExecutionBinding> original{
                    {pair[0].instance_id(),*gain.value()},{pair[1].instance_id(),*p2.value()}};
                const auto proposal=canonical::adjacent_gain_fold(pair,original,0);
                QVERIFY(proposal);
                auto folded=original;folded[1].parameters=proposal->proposed_target;
                const auto r1=render::RenderRequest::create(source.value()->view(),
                    source.value()->view().absolute_range(),*chain.value(),original,*block.value());
                const auto r2=render::RenderRequest::create(source.value()->view(),
                    source.value()->view().absolute_range(),*foldedChain.value(),folded,*block.value());
                QVERIFY(r1&&r2);
                const auto x=render::render_preview(*r1.value(),*base->registry);
                const auto y=render::render_preview(*r2.value(),*base->registry);
                QVERIFY(x&&y);
                const auto cmp=canonical::compare_pcm(x.value()->view(),y.value()->view());
                const auto peak1=analysis::measure_true_peak_full_resource(x.value()->buffer());
                const auto peak2=analysis::measure_true_peak_full_resource(y.value()->buffer());
                QVERIFY(cmp&&peak1&&peak2);
                qInfo("Canonical gain fold Fs=%lld drive=%.1f samples=%llu different_bits=%llu max_error=%.17g M16_before=%.17g M16_after=%.17g",
                    static_cast<long long>(rate),drive,static_cast<unsigned long long>(cmp->samples),
                    static_cast<unsigned long long>(cmp->different_bits),cmp->maximum_absolute_error,
                    peak1.value()->global_linear_peak(),peak2.value()->global_linear_peak());
                // Observational only: no universal acceptance tolerance or
                // automatic migration inferred from a synthetic fixture.
                QVERIFY(cmp->samples>0U);
                if(drive==0.0)QVERIFY(cmp->bit_identical());
            }
        }
    }
    void canonicalProtectedActiveP2PreservesTerminalAtSixRates() {
        const auto initial=canonical_fixture();QVERIFY(initial);
        const auto originalNodes=initial->chain.instances();
        std::vector<dsp::ModuleInstance> nodes(originalNodes.begin(),originalNodes.end());
        nodes.back().set_user_bypass(false);
        auto bindings=initial->bindings;
        const auto terminal=dsp::StreamingTruePeakLimiterParameters::create(-1.0,2.0,5);
        QVERIFY(terminal);
        bindings.back().parameters=*terminal.value();
        const auto chain=dsp::ProcessingChain::restore(*initial->registry,initial->chain.context(),
            initial->chain.revision()+1U,std::move(nodes));
        QVERIFY(chain);
        const auto base=canonical::capture(initial->registry,*chain.value(),bindings);
        QVERIFY(base&&base->inventory.has_p2());
        canonical::SeedPermissions permission;
        permission.allow_payload_change.fill(true);permission.allow_activation.fill(true);
        permission.allow_payload_change[6]=false;permission.allow_activation[6]=false;
        const auto candidate=canonical_gain_fixture_draft(*base,6.0);
        QVERIFY(candidate&&canonical::delta_permitted(*base,*candidate,permission));
        QVERIFY(canonical::protected_product_p2_permissions(base->inventory,permission));
        QVERIFY(canonical::protected_product_p2_unchanged(*base,*candidate));
        auto attemptedConsent=permission;
        attemptedConsent.allow_payload_change[6]=true;
        QVERIFY(!canonical::protected_product_p2_permissions(base->inventory,attemptedConsent));
        attemptedConsent=permission;attemptedConsent.allow_activation[6]=true;
        QVERIFY(!canonical::protected_product_p2_permissions(base->inventory,attemptedConsent));
        QVERIFY(candidate->chain.instances().back()==base->chain.instances().back());
        QVERIFY(candidate->bindings.back()==base->bindings.back());
        QVERIFY(candidate->chain.instances().back().active());
        const auto altered=dsp::StreamingTruePeakLimiterParameters::create(-1.0,3.0,5);
        QVERIFY(altered);
        const canonical::SlotEdit edit{canonical::Slot::p2,base->bindings.back().instance_id,*altered.value(),false};
        const auto forbidden=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(forbidden&&!canonical::delta_permitted(*base,*forbidden,permission));
        QVERIFY(!canonical::protected_product_p2_unchanged(*base,*forbidden));
        // The new ordinary policy permits a typed drive change under the
        // same family permissions as other DSPs. The historic protected
        // control remains unchanged, and no export module is a slot.
        auto ordinaryConsent=permission;
        ordinaryConsent.allow_ordinary_additions=true;
        ordinaryConsent.allow_payload_change[6]=true;
        ordinaryConsent.allow_activation[6]=true;
        QVERIFY(canonical::product_delta_permitted(*base,*forbidden,ordinaryConsent));
        ordinaryConsent.allow_payload_change[6]=false;
        QVERIFY(!canonical::product_delta_permitted(*base,*forbidden,ordinaryConsent));
        QVERIFY(!canonical::slot_for_type("rgsml.dsp.true-peak-limiter"));
        const auto absent=canonical_fixture(false);QVERIFY(absent);
        const auto absentCandidate=canonical_gain_fixture_draft(*absent,6.0);QVERIFY(absentCandidate);
        QVERIFY(canonical::protected_product_p2_unchanged(*absent,*absentCandidate));
        QVERIFY(!canonical::protected_product_p2_unchanged(*base,*absentCandidate));
        const auto typed=canonical_fixture_typed_state(*base,uuid("be000000-0000-4000-8000-000000000719"));
        QVERIFY(typed);
        const auto staged=typed->prepare_explicit_manual_preset_state(candidate->chain,candidate->bindings);
        QVERIFY(staged&&staged.value()->execution_bindings()==candidate->bindings);
        QVERIFY(staged.value()->streaming_p2_preview_parameters()==std::optional{*terminal.value()});
        QVERIFY(typed->execution_bindings()==base->bindings);
        const auto encoded=canonical::encode_project_chain(typed->chain_id(),staged.value()->chain(),
            staged.value()->execution_bindings(),*base->registry);
        QVERIFY(encoded&&encoded->modules.size()==7U);
        QVERIFY(!encoded->modules.back().userBypass);
        const auto decoded=canonical::decode_ordinary_project_chain(*encoded,base->registry);
        QVERIFY(decoded&&decoded->graph_identity==candidate->candidate_identity);
        const auto block=core::FrameCount::create(1024);
        QVERIFY(block);
        for(const auto rate:std::array<std::int64_t,6>{44100,48000,88200,96000,176400,192000}) {
            const auto fs=core::SampleRate::create(rate);
            const auto frames=core::FrameCount::create(rate);
            QVERIFY(fs&&frames);
            const auto fmt=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::STEREO_LR);
            QVERIFY(fmt);
            auto source=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                core::FrameIndex{0},*frames.value());
            QVERIFY(source);
            for(std::size_t c=0;c<2;++c) {
                auto plane=source.value()->mutable_view().channel(c);QVERIFY(plane);
                for(std::size_t i=0;i<plane.value()->size();++i)
                    (*plane.value())[i]=0.28*std::sin(2.0*std::numbers::pi*(c==0?440.0:731.0)*
                        static_cast<double>(i)/static_cast<double>(rate));
            }
            const auto predicted=canonical::render_draft(*base,*candidate,source.value()->view(),*block.value());
            QVERIFY(predicted);
            const auto stagedBindings=staged.value()->execution_bindings();
            const auto request=render::RenderRequest::create(source.value()->view(),
                source.value()->view().absolute_range(),staged.value()->chain(),stagedBindings,*block.value());
            QVERIFY(request);
            const auto actual=render::render_preview(*request.value(),*staged.value()->registry_snapshot());
            QVERIFY(actual);
            const auto parity=canonical::compare_pcm(predicted.value()->view(),actual.value()->view());
            QVERIFY(parity&&parity->bit_identical());
            const auto measured=analysis::measure_true_peak_full_resource(actual.value()->buffer());
            QVERIFY(measured&&std::isfinite(measured.value()->global_linear_peak()));
            QVERIFY(measured.value()->global_linear_peak()<=std::pow(10.0,-1.0/20.0));
            QVERIFY(actual.value()->signatures().back().disposition==render::ModuleExecutionDisposition::PROCESSED);
            qInfo("Protected active P2 Fs=%lld ordinary graph and PCM parity, independent M16 ceiling passed",
                static_cast<long long>(rate));
        }
    }
    void canonicalDraftUsesActualNativeRendererAtSixRates() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(candidate);
        const auto block=core::FrameCount::create(1024);
        const auto frames=core::FrameCount::create(8192);
        QVERIFY(block&&frames);
        for(const auto rate:std::array<std::int64_t,6>{44100,48000,88200,96000,176400,192000}){
            const auto fs=core::SampleRate::create(rate);
            QVERIFY(fs);
            const auto fmt=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::STEREO_LR);
            QVERIFY(fmt);
            auto source=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                core::FrameIndex{0},*frames.value());
            QVERIFY(source);
            for(std::size_t c=0;c<2;++c){
                auto plane=source.value()->mutable_view().channel(c);
                QVERIFY(plane);
                for(std::size_t i=0;i<plane.value()->size();++i)
                    (*plane.value())[i]=0.125*std::sin(2.0*std::numbers::pi*440.0*static_cast<double>(i)/static_cast<double>(rate));
            }
            const auto first=canonical::render_draft(*base,*candidate,source.value()->view(),*block.value());
            const auto second=canonical::render_draft(*base,*candidate,source.value()->view(),*block.value());
            QVERIFY(first&&second);
            QCOMPARE(first.value()->chain_revision(),candidate->chain.revision());
            const auto compare=canonical::compare_pcm(first.value()->view(),second.value()->view());
            QVERIFY(compare&&compare->bit_identical());
            const auto original=source.value()->view().channel(0),out=first.value()->view().channel(0);
            QVERIFY(original&&out);
            QCOMPARE(out.value()->size(),original.value()->size());
            const double factor=std::pow(10.0,3.0/20.0);
            for(std::size_t i=0;i<out.value()->size();++i)
                QVERIFY(std::abs((*out.value())[i]-(*original.value())[i]*factor)<1e-14);
            QVERIFY(base->matches(base->chain,base->bindings));
        }
    }
    void canonicalPcmComparisonReportsBitsAndAbsoluteError() {
        const auto fs=core::SampleRate::create(48000);
        QVERIFY(fs);
        const auto fmt=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::MONO_C);
        const auto count=core::FrameCount::create(4);
        QVERIFY(fmt&&count);
        auto x=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*count.value());
        auto y=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{0},*count.value());
        auto shifted=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            core::FrameIndex{1},*count.value());
        QVERIFY(x&&y&&shifted);
        auto a=x.value()->mutable_view().channel(0),b=y.value()->mutable_view().channel(0);
        QVERIFY(a&&b);
        (*a.value())[0]=0.0;(*b.value())[0]=-0.0;
        (*a.value())[1]=0.25;(*b.value())[1]=0.5;
        (*a.value())[2]=0.125;(*b.value())[2]=0.125;
        (*a.value())[3]=-1.0;(*b.value())[3]=-1.0;
        const auto compare=canonical::compare_pcm(x.value()->view(),y.value()->view());
        QVERIFY(compare&&!compare->bit_identical());
        QCOMPARE(compare->samples,std::uint64_t{4});
        QCOMPARE(compare->different_bits,std::uint64_t{2});
        QCOMPARE(compare->maximum_absolute_error,0.25);
        QCOMPARE(compare->maximum_reference_magnitude,1.0);
        QVERIFY(!canonical::compare_pcm(x.value()->view(),shifted.value()->view()));
        const auto same=canonical::compare_pcm(x.value()->view(),x.value()->view());
        QVERIFY(same&&same->bit_identical());
    }
    void canonicalAdjacentLinearGainsAreOnlyProposals() {
        auto n1=dsp::ModuleInstance::create_manual(id("be000000-0000-4000-8000-000000000201"),"rgsml.dsp.gain");
        auto n2=dsp::ModuleInstance::create_manual(id("be000000-0000-4000-8000-000000000202"),"rgsml.dsp.gain");
        auto g1=dsp::GainParameters::create(-3.0),g2=dsp::GainParameters::create(6.0);
        QVERIFY(n1&&n2&&g1&&g2);
        const std::array<dsp::ModuleInstance,2> pair{*n1.value(),*n2.value()};
        std::array<dsp::ModuleExecutionBinding,2> bindings{{
            {pair[0].instance_id(),*g1.value()},{pair[1].instance_id(),*g2.value()}}};
        const auto fold=canonical::adjacent_gain_fold(pair,bindings,0);
        QVERIFY(fold&&!fold->proves_equivalence());
        QCOMPARE(std::get<dsp::GainParameters>(fold->proposed_target).gain_db(),3.0);
        std::swap(bindings[0],bindings[1]);
        QVERIFY(!canonical::adjacent_gain_fold(pair,bindings,0));
    }
    void canonicalGainFoldRequiresPhysicalAdjacency() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto& nodes=base->chain.instances();
        QVERIFY(!canonical::adjacent_gain_fold(nodes,base->bindings,0));
        auto gain=dsp::GainParameters::create(6.0);
        auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,2.0,5);
        QVERIFY(gain&&p2);
        auto tail=nodes.back();tail.set_user_bypass(false);
        const std::array<dsp::ModuleInstance,2> pair{nodes.front(),tail};
        std::array<dsp::ModuleExecutionBinding,2> binds{{
            {pair[0].instance_id(),*gain.value()},{pair[1].instance_id(),*p2.value()}}};
        const auto fold=canonical::adjacent_gain_fold(pair,binds,0);
        QVERIFY(fold&&!fold->proves_equivalence());
        QVERIFY(fold->removed_gain==pair[0].instance_id()&&fold->target==pair[1].instance_id());
        const auto& result=std::get<dsp::StreamingTruePeakLimiterParameters>(fold->proposed_target);
        QCOMPARE(result.drive_db(),8.0);QCOMPARE(result.ceiling_db_tp(),-1.0);
        QCOMPARE(result.margin_percent(),5);
        gain=dsp::GainParameters::create(24.0);
        QVERIFY(gain);binds[0].parameters=*gain.value();
        QVERIFY(!canonical::adjacent_gain_fold(pair,binds,0));
        QVERIFY(!canonical::adjacent_gain_fold(pair,binds,1));
        QVERIFY(!canonical::adjacent_gain_fold(pair,binds,(std::numeric_limits<std::size_t>::max)()));
        auto disabled=pair;disabled[1].set_user_bypass(true);
        QVERIFY(!canonical::adjacent_gain_fold(disabled,binds,0));
    }
    void canonicalPreflightRejectsStaleAndTamperedDrafts() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        QVERIFY(gain);
        const canonical::SlotEdit edit{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const auto candidate=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(candidate);
        auto changed=base->bindings;changed[0].parameters=*gain.value();
        QVERIFY(!canonical::exact_draft_current(*base,*candidate,base->chain,changed));
        auto corrupted=*candidate;
        corrupted.candidate_identity.push_back(0);
        QVERIFY(!canonical::exact_draft_current(*base,corrupted,base->chain,base->bindings));
        corrupted=*candidate;corrupted.bindings[0].parameters=base->bindings[0].parameters;
        QVERIFY(!canonical::exact_draft_current(*base,corrupted,base->chain,base->bindings));
        const auto nodes=base->chain.instances();
        const auto newer=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),
            base->chain.revision()+1U,{nodes.begin(),nodes.end()});
        QVERIFY(newer);
        QVERIFY(!canonical::exact_draft_current(*base,*candidate,*newer.value(),base->bindings));
    }
    void canonicalP2DriveKeepsCeilingAndMargin() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        auto p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,4.0,2);
        QVERIFY(p2);
        canonical::SlotEdit edit{canonical::Slot::p2,base->bindings.back().instance_id,*p2.value(),false};
        const auto ok=canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1});
        QVERIFY(ok&&ok->chain.instances().back().active());
        const auto& newP2=std::get<dsp::StreamingTruePeakLimiterParameters>(ok->bindings.back().parameters);
        QCOMPARE(newP2.drive_db(),4.0);
        QCOMPARE(newP2.ceiling_db_tp(),-1.0);
        QCOMPARE(newP2.margin_percent(),2);
        p2=dsp::StreamingTruePeakLimiterParameters::create(-2.0,4.0,2);
        QVERIFY(p2);edit.payload=*p2.value();
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1}));
        p2=dsp::StreamingTruePeakLimiterParameters::create(-1.0,4.0,5);
        QVERIFY(p2);edit.payload=*p2.value();
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&edit,1}));
    }
    void canonicalDraftRejectsAmbiguousEdits() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        QVERIFY(gain);
        const canonical::SlotEdit valid{canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false};
        const std::array<canonical::SlotEdit,2> repeated{valid,valid};
        QVERIFY(!canonical::draft(*base,repeated));
        auto invalid=valid;invalid.instance=base->bindings[1].instance_id;
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&invalid,1}));
        invalid=valid;invalid.slot=canonical::Slot::peq;
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&invalid,1}));
        invalid=valid;invalid.payload=base->bindings[1].parameters;
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&invalid,1}));
        invalid=valid;invalid.payload=base->bindings[0].parameters;
        QVERIFY(!canonical::draft(*base,std::span<const canonical::SlotEdit>{&invalid,1}));
    }
    void canonicalDraftRetainsOriginalSlots() {
        const auto base=canonical_fixture();
        QVERIFY(base);
        const auto gain=dsp::GainParameters::create(3.0);
        const auto trans=dsp::TransientShaperParameters::create(1.0,-0.5);
        QVERIFY(gain&&trans);
        const std::array<canonical::SlotEdit,2> edits{{
            {canonical::Slot::input_gain,base->bindings[0].instance_id,*gain.value(),false},
            {canonical::Slot::transient,base->bindings[3].instance_id,*trans.value(),false}}};
        const auto candidate=canonical::draft(*base,edits);
        QVERIFY(candidate&&!candidate->authorizes_apply());
        QCOMPARE(candidate->chain.revision(),base->chain.revision()+1U);
        QVERIFY(base->matches(base->chain,base->bindings));
        QVERIFY(candidate->candidate_identity!=base->graph_identity);
        const auto nodes=candidate->chain.instances();
        QCOMPARE(nodes.size(),std::size_t{7});
        for(std::size_t i=0;i<nodes.size();++i){
            QVERIFY(nodes[i].instance_id()==base->chain.instances()[i].instance_id());
            QVERIFY(nodes[i].owner()==dsp::ModuleOwner::USER);
            if(i!=0U&&i!=3U)QVERIFY(candidate->bindings[i]==base->bindings[i]);
        }
        QVERIFY(nodes[3].active()&&!base->chain.instances()[3].active());
        QCOMPARE(std::get<dsp::GainParameters>(base->bindings[0].parameters).gain_db(),0.0);
        QVERIFY(canonical::exact_draft_current(*base,*candidate,base->chain,base->bindings));
    }
    void canonicalInventoryRequiresExactOrdinarySlots() {
        const auto base=canonical_fixture();
        QVERIFY(base&&base->inventory.complete());
        for(std::size_t i=0;i<7U;++i)QVERIFY(base->inventory.positions[i]==i);
        const auto nodes=base->chain.instances();
        auto incomplete=dsp::ProcessingChain::restore(*base->registry,base->chain.context(),
            base->chain.revision(),{nodes.begin(),nodes.end()-1});
        QVERIFY(incomplete);
        const auto bindings=std::span<const dsp::ModuleExecutionBinding>{base->bindings}.first(6);
        QVERIFY(canonical::inspect(*incomplete.value(),bindings).status==canonical::InventoryStatus::missing_p2);
        const auto optionalTerminal=canonical::capture(base->registry,*incomplete.value(),bindings);
        QVERIFY(optionalTerminal&&optionalTerminal->inventory.usable()&&!optionalTerminal->inventory.has_p2());
        QVERIFY(!optionalTerminal->inventory.complete());
        auto wrong=base->bindings;
        std::swap(wrong[0],wrong[1]);
        QVERIFY(canonical::inspect(base->chain,wrong).status==canonical::InventoryStatus::binding_mismatch);
        QVERIFY(!canonical::slot_for_type("rgsml.dsp.true-peak-limiter"));
    }
    void nativeBindingResidualReconciliationChecksMass() {
        a::BindingResiduals residuals{};
        a::m10_frozen::TargetCost target;
        target.status=a::m10_frozen::TargetCostStatus::measured;
        target.j_target=3.0;
        target.domain_loss[0]=3.0;
        residuals[0].residual_mass=0.25;residuals[0].weighted_loss=0.5;
        residuals[1].residual_mass=0.25;residuals[1].weighted_loss=1.0;
        QVERIFY(a::reconcile_binding_residuals(residuals,target));
        const auto ranked=a::rank_native_residual_contributions(residuals,target);
        QVERIFY(ranked&&ranked->size()==2U);
        QCOMPARE((*ranked)[0].binding_index,std::size_t{1});
        QCOMPARE((*ranked)[0].domain_loss_contribution,2.0);
        QCOMPARE((*ranked)[1].domain_loss_contribution,1.0);
        auto inconsistent=target;
        inconsistent.domain_loss[0]=4.0;
        QVERIFY(!a::rank_native_residual_contributions(residuals,inconsistent));
        target.domain_loss[0]=3.1;
        QVERIFY(!a::reconcile_binding_residuals(residuals,target));
        target.domain_loss[0]=3.0;
        residuals[1].weighted_loss=-1.0;
        QVERIFY(!a::reconcile_binding_residuals(residuals,target));
        residuals[1].weighted_loss=1.0;
        target.domain_loss[1]=0.0;
        QVERIFY(!a::reconcile_binding_residuals(residuals,target));
    }
    void nativeTrialQualityClassifiesRealGainAndSideEq() {
        namespace m09=a::m09_frozen;
        auto base=dsp::ModuleRegistry::create_dsp_package_v1();
        QVERIFY(base);
        auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
        const auto gain=dsp::GainParameters::create(2.0);
        const auto band=dsp::EqBandParameters::create(uuid("bd000000-0000-4000-8000-000000000091"),
            true,dsp::EqFilterType::BELL,dsp::EqRouting::SIDE,dsp::BellPayload{1000.0,1.0,0.707});
        QVERIFY(gain&&band);
        const auto eq=dsp::ParametricEqParameters::create({*band.value()});
        QVERIFY(eq);
        m09::AbstractFamilyChoice family;
        family.stereo_side_eq_prefix=1;family.loudness=m09::LoudnessMode::gain;
        const std::vector<m09::NativeRoleSeed> roles{
            {m09::IntentRole::stereo_side_eq,id("bd000000-0000-4000-8000-000000000092"),
                uuid("bd000000-0000-4000-8000-000000000093"),*eq.value()},
            {m09::IntentRole::loudness_gain,id("bd000000-0000-4000-8000-000000000094"),
                uuid("bd000000-0000-4000-8000-000000000095"),*gain.value()}};
        const auto graph=m09::assemble_native_artistic_role_graph(*registry,family,roles,1U);
        QVERIFY(graph);
        const auto mask=a::native_trial_role_mask(graph->linked,graph->bindings);
        QVERIFY(mask);
        QVERIFY((*mask)[4]&&(*mask)[6]&&!(*mask)[0]);
        for(const auto i:{1U,2U,3U,5U,7U})QVERIFY(!(*mask)[i]);
        QVERIFY(!a::native_trial_role_mask(graph->linked,{}));
        auto duplicate=graph->bindings;
        duplicate.push_back(duplicate.front());
        QVERIFY(!a::native_trial_role_mask(graph->linked,duplicate));
    }
    void nativeTrialQualityKeepsRoleLossesSeparate() {
        a::NativeTrialQualityAudit audit;
        a::TrialRoleMask mask{};mask[0]=true;mask[2]=true;
        a::m10_frozen::TargetCost cost;
        cost.status=a::m10_frozen::TargetCostStatus::measured;cost.j_target=5.0;
        cost.domain_loss[0]=4.0;cost.domain_loss[1]=6.0;
        audit.observe(mask,0,true,cost);
        cost.domain_loss[0]=7.0;cost.domain_loss[1]=2.0;
        mask[0]=false;
        audit.observe(mask,0,true,cost);
        audit.observe(mask,5,false,cost,3,std::size_t{5});
        audit.observe(std::nullopt,2,false,std::nullopt);
        QCOMPARE(audit.all.observations,4U);
        QCOMPARE(audit.all.measured,2U);
        QCOMPARE(audit.unknown_graph.observations,1U);
        QCOMPARE(audit.with_role[2].observations,3U);
        QCOMPARE(audit.with_role[2].measured,2U);
        QCOMPARE(audit.with_role[2].reasons[5],1U);
        QCOMPARE(audit.with_role[2].refusal_stages[3],1U);
        QCOMPARE(audit.with_role[2].authoritative_reasons[5],1U);
        QCOMPARE(audit.with_role[0].refusal_stages[3],0U);
        QCOMPARE(audit.unknown_graph.refusal_stages[0],1U);
        QVERIFY(audit.with_role[2].best_domain_loss[0]==4.0);
        QVERIFY(audit.with_role[2].best_domain_loss[1]==2.0);
        QVERIFY(audit.with_role[0].best_domain_loss[1]==6.0);
        QVERIFY(audit.without_role[0].best_domain_loss[1]==2.0);
        QVERIFY(!audit.with_role[2].best_domain_loss[3]);
    }
    void nativeFamilyQualityReportsIncompleteBinding() {
        namespace m09=a::m09_frozen;
        m09::NativeDomainSelection selected;
        m09::AbstractFamilyChoice family;family.macro=m09::MacroMode::linked_max;
        selected.ledger[1].push_back({family,m09::NativeDomainDisposition::unresolved,{},"missing-fixture"});
        a::NativeFamilyQualityAudit audit;
        m09::audit_native_domain_selection(selected,audit);
        QVERIFY(audit.domain_observed&&!audit.domain_ready);
        QCOMPARE(audit.domains[1].examined.roles[2],1U);
        QCOMPARE(audit.domains[1].unresolved.roles[2],1U);
        QCOMPARE(audit.domains[1].retained.roles[2],0U);
        QVERIFY(std::string_view(audit.domains[1].first_exclusion[2].data())=="missing-fixture");
        m09::NativeCombinedStream combined;
        combined.ledger.push_back({family,m09::NativeDomainDisposition::not_applicable,{},"not-applicable"});
        m09::audit_native_combined_stream(combined,audit);
        QVERIFY(audit.combined_observed&&!audit.combined_complete);
        QCOMPARE(audit.combined.not_applicable.roles[2],1U);
        QVERIFY(!audit.shortlist_observed);
        QVERIFY(audit.domains[1].reconciled());
        QVERIFY(audit.combined.reconciled());
        auto corrupted=audit.domains[1];
        ++corrupted.available.roles[2];
        QVERIFY(!corrupted.reconciled());
        corrupted=audit.domains[1];
        ++corrupted.retained.roles[2];
        QVERIFY(!corrupted.reconciled());
    }
    void nativeFamilyQualityExclusionsAreBounded() {
        a::FamilyStageAudit stage;
        a::m09_frozen::AbstractFamilyChoice family;
        family.macro=a::m09_frozen::MacroMode::linked_max;
        const std::string longReason(200,'x');
        stage.record_exclusion(family,longReason);
        QCOMPARE(std::string(stage.first_exclusion[2].data()).size(),std::size_t{95});
        stage.record_exclusion(family,"later");
        QVERIFY(stage.first_exclusion[2][0]=='x');
        QVERIFY(stage.first_exclusion[0][0]=='\0');
    }
    void nativeFamilyQualityCountsEightRoles() {
        namespace m09=a::m09_frozen;
        a::FamilyRoleCounts counts;
        counts.observe({});
        QCOMPARE(counts.families,1U);
        for(const auto n:counts.roles)QCOMPARE(n,0U);
        m09::AbstractFamilyChoice family;
        family.tonal_eq_prefix=2;family.spectral_dynamic_eq_prefix=1;
        family.macro=m09::MacroMode::linked_max;family.micro=m09::MicroMode::balanced;
        family.stereo_side_eq_prefix=1;family.stereo_mode_index=3;
        family.loudness=m09::LoudnessMode::gain_with_terminal_limiter;
        counts.observe(family);
        QCOMPARE(counts.families,2U);
        for(const auto n:counts.roles)QCOMPARE(n,1U);
        family={};family.loudness=m09::LoudnessMode::terminal_limiter_only;
        counts.observe(family);
        QCOMPARE(counts.roles[6],1U);
        QCOMPARE(counts.roles[7],2U);
    }
    void nativeSeedQualityCountsOnlyPresentAlternatives() {
        namespace m09=a::m09_frozen;
        m09::NativeFamilySeedBank bank;
        const auto empty=a::inspect_native_seed_bank(bank,false,false,true,false);
        QVERIFY(empty.observed);
        QVERIFY(empty.manual_p2&&!empty.p2_factory);
        for(const auto count:empty.alternatives)QCOMPARE(count,std::size_t{0});
        const auto gain=dsp::GainParameters::create(2.0);
        QVERIFY(gain);
        bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),2.0,-3.0,false,false};
        bank.owned_p2=m09::default_native_owned_p2_seed(-1.0);
        QVERIFY(bank.owned_p2);
        bank.micro_observed=true;
        bank.micro_reason=m09::MicroReason::incoherent_vector_direction;
        const auto observed=a::inspect_native_seed_bank(bank,true,true,false,true);
        QCOMPARE(observed.alternatives[6],std::size_t{1});
        QCOMPARE(observed.alternatives[7],std::size_t{1});
        QCOMPARE(observed.alternatives[3],std::size_t{0});
        QVERIFY(observed.micro_observed);
        QVERIFY(observed.micro_reason==m09::MicroReason::incoherent_vector_direction);
    }
    void offlineAdmittedBatchRetainsLedgerUntilResultsDie() {
        using namespace rgsml::app::offline;
        using L=ResourceLedger;
        using namespace std::chrono_literals;
        const auto t=L::Clock::time_point{}+1s;
        L ledger;LaneGovernor governor;LanePolicy policy;
        QVERIFY(ledger.begin(1));
        LaneInputs in{ProcessingProfile::high_performance,std::nullopt,0,4,true,false};
        LaneDecision decision;
        for(int i=0;i<=40;++i){
            const auto now=t+i*1s;
            QVERIFY(ledger.sample({now,{100,100},{10,10},true},now));
            in.cpu=CpuObservation{now,16,10000};
            decision=observe_resource_decision(governor,policy,ledger,{10,10},in,now);
        }
        QCOMPARE(decision.lanes,4U);
        BatchAdmission grant(ledger);
        QVERIFY(grant.reserve({10,10},decision.lanes,t+40s));
        QVERIFY(grant.materialize(t+40s));
        OfflineBatchExecutor executor;
        PlaybackAdmission playback;playback.publish(false);
        BatchControls controls;controls.require_idle=true;controls.playback=&playback;
        std::vector<std::function<std::vector<int>()>> jobs;
        for(std::uint32_t i=0;i<decision.lanes;++i)
            jobs.emplace_back([i]{return std::vector<int>{static_cast<int>(i)};});
        BatchReceipt receipt;
        {
            const auto results=executor.execute_with_controls(jobs,controls,&receipt);
            QVERIFY(receipt.reconciled());
            QCOMPARE(receipt.companion_completed,0U);
            QCOMPARE(receipt.inline_completed,4U);
            QCOMPARE(results.size(),std::size_t{4});
            QCOMPARE(results[3].front(),3);
            QVERIFY(grant.retire());
            QCOMPARE(ledger.charged().ram,L::Bytes{40});
            QVERIFY(!ledger.begin(2));
        }
        QVERIFY(grant.release_destroyed());
        QCOMPARE(ledger.charged().ram,L::Bytes{0});
        QVERIFY(ledger.begin(2));
    }
    void offlineLaneDiagnosticReasonsAreStable() {
        using namespace rgsml::app::offline;
        QVERIFY(lane_limit_name(LaneLimit::memory)=="RAM/commit headroom");
        QVERIFY(lane_limit_name(LaneLimit::playback)=="playback");
        QVERIFY(lane_limit_name(LaneLimit::recovery)=="recovery hysteresis");
        QVERIFY(lane_limit_name(LaneLimit::missing_cpu)=="CPU observation unavailable");
        QVERIFY(lane_limit_name(static_cast<LaneLimit>(255))=="unknown");
    }
    void offlineLaneGovernorRejectsRepeatedCpuSamples() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        LaneGovernor governor;LanePolicy policy;
        const auto t=CpuClock::time_point{}+1s;
        LaneInputs in{ProcessingProfile::automatic,CpuObservation{t,16,10000},8,8,true,false};
        for(int i=0;i<20;++i){
            const auto at=t+i*100ms;
            QCOMPARE(governor.observe(policy,in,at).lanes,0U);
        }
        in.cpu=CpuObservation{t+2s,16,10000};
        QCOMPARE(governor.observe(policy,in,t+2s).lanes,0U);
        for(int i=3;i<12;++i){
            const auto at=t+i*1s;
            in.cpu=CpuObservation{at,16,10000};
            QCOMPARE(governor.observe(policy,in,at).lanes,0U);
        }
        in.cpu=CpuObservation{t+12s,16,10000};
        QCOMPARE(governor.observe(policy,in,t+12s).lanes,1U);
    }
    void offlineResourceDecisionUsesExistingLedger() {
        using namespace rgsml::app::offline;
        using L=ResourceLedger;
        using namespace std::chrono_literals;
        L ledger;LaneGovernor governor;LanePolicy policy;
        const auto t=L::Clock::time_point{}+1s;
        LaneInputs in{ProcessingProfile::high_performance,std::nullopt,99,8,true,false};
        QVERIFY(ledger.begin(1));
        QVERIFY(ledger.sample({t,{100,100},{10,10},true},t));
        auto retained=ledger.reserve({50,70},t);
        QVERIFY(retained);
        QVERIFY(ledger.materialize(*retained,t));
        const auto sample=[&](int seconds){
            const auto now=t+seconds*1s;
            if(seconds) (void)ledger.sample({now,{100,100},{10,10},true},now);
            in.cpu=CpuObservation{now,16,10000};
            return observe_resource_decision(governor,policy,ledger,{10,10},in,now);
        };
        for(int i=0;i<10;++i)QCOMPARE(sample(i).lanes,0U);
        QCOMPARE(sample(10).lanes,1U);
        for(int i=11;i<20;++i)QCOMPARE(sample(i).lanes,1U);
        QCOMPARE(sample(20).lanes,2U);
        QCOMPARE(sample(21).lanes,2U);
        const auto now=t+22s;
        QVERIFY(ledger.sample({now,{100,80},{10,10},true},now));
        in.cpu=CpuObservation{now,16,10000};
        const auto denied=observe_resource_decision(governor,policy,ledger,{10,10},in,now);
        QCOMPARE(denied.lanes,0U);
        QVERIFY(denied.limit==LaneLimit::memory);
        QVERIFY(ledger.retire(*retained));
        QVERIFY(ledger.release_destroyed(*retained));
    }
    void offlineBatchReceiptReconcilesCompletedWork() {
        using namespace rgsml::app::offline;
        OfflineBatchExecutor executor;
        std::vector<std::function<int()>> jobs;
        for(int i=0;i<4;++i)jobs.emplace_back([i]{return i*2;});
        BatchReceipt receipt;
        const auto result=executor.execute_with_controls(jobs,BatchControls{},&receipt);
        QVERIFY(receipt.reconciled());
        QCOMPARE(receipt.jobs,4U);
        QCOMPARE(receipt.submitted,3U);
        QCOMPARE(receipt.companion_completed,3U);
        QCOMPARE(receipt.inline_completed,1U);
        for(std::size_t i=0;i<result.size();++i)QCOMPARE(result[i],static_cast<int>(i)*2);
        QVERIFY((BatchReceipt{16,15,15,1}).reconciled());
        QVERIFY(!(BatchReceipt{17,16,16,1}).reconciled());
        QVERIFY(!(BatchReceipt{4,4,3,1}).reconciled());
        QVERIFY(!(BatchReceipt{4,3,4,0}).reconciled());
        QVERIFY(!(BatchReceipt{4,3,2,1}).reconciled());
        jobs.clear();
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument,(void)executor.execute_with_controls(jobs,BatchControls{},&receipt));
        QVERIFY(!receipt.reconciled());
    }
    void offlineGuardedBatchCancellationDrainsCompanion() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        OfflineBatchExecutor executor;
        std::atomic<bool> cancelled{false},companion_started{false},companion_done{false};
        std::vector<std::function<int()>> jobs;
        jobs.emplace_back([&]{
            const auto deadline=CpuClock::now()+3s;
            while(!companion_started.load(std::memory_order_acquire)&&CpuClock::now()<deadline)
                std::this_thread::sleep_for(1ms);
            cancelled.store(true,std::memory_order_release);
            return 0;
        });
        jobs.emplace_back([&]{
            companion_started.store(true,std::memory_order_release);
            const auto deadline=CpuClock::now()+3s;
            while(!cancelled.load(std::memory_order_acquire)&&CpuClock::now()<deadline)
                std::this_thread::sleep_for(1ms);
            companion_done.store(true,std::memory_order_release);
            return 1;
        });
        BatchControls controls;controls.cancellation=&cancelled;
        BatchReceipt receipt;
        QVERIFY_THROWS_EXCEPTION(BatchCancelled,(void)executor.execute_with_controls(jobs,controls,&receipt));
        QVERIFY(companion_started.load());
        QVERIFY(companion_done.load());
        QVERIFY(!receipt.reconciled());
        cancelled.store(false);
        std::vector<std::function<int()>> retry{[]{return 9;}};
        const auto clean=executor.execute_with_controls(retry,controls,&receipt);
        QCOMPARE(clean.front(),9);
        QVERIFY(receipt.reconciled());
    }
    void offlineGuardedBatchPlaybackVetoUsesOwner() {
        using namespace rgsml::app::offline;
        OfflineBatchExecutor executor;
        PlaybackAdmission playback;
        const auto owner=std::this_thread::get_id();
        std::vector<std::function<std::thread::id()>> jobs(4,[]{return std::this_thread::get_id();});
        BatchControls controls;controls.require_idle=true;
        BatchReceipt receipt;
        const auto missing=executor.execute_with_controls(jobs,controls,&receipt);
        QVERIFY(receipt.reconciled());
        QCOMPARE(receipt.submitted,0U);
        QCOMPARE(receipt.inline_completed,4U);
        for(const auto& worker:missing)QVERIFY(worker==owner);
        playback.publish(false);
        controls.playback=&playback;
        const auto active=executor.execute_with_controls(jobs,controls,&receipt);
        QVERIFY(receipt.reconciled());
        QCOMPARE(receipt.companion_completed,0U);
        for(const auto& worker:active)QVERIFY(worker==owner);
    }
    void offlineGuardedBatchRejectsPreCancelledWork() {
        using namespace rgsml::app::offline;
        OfflineBatchExecutor executor;
        std::atomic<bool> cancelled{true};
        int calls=0;
        std::vector<std::function<int()>> jobs(4,[&]{++calls;return 7;});
        BatchControls controls;controls.cancellation=&cancelled;
        BatchReceipt receipt;
        QVERIFY_THROWS_EXCEPTION(BatchCancelled,(void)executor.execute_with_controls(jobs,controls,&receipt));
        QCOMPARE(calls,0);
        QVERIFY(!receipt.reconciled());
    }
    void offlineWorkerPriorityIsScoped() {
        using namespace rgsml::app::offline;
#if defined(_WIN32)
        SerialWorker worker;
        const auto receipt=worker.execute([]{
            const auto before=GetThreadPriority(GetCurrentThread());
            int inside=THREAD_PRIORITY_ERROR_RETURN;
            bool changed=false;
            {
                ScopedWorkerPriority scope(ProcessingProfile::background);
                changed=scope.active();
                inside=GetThreadPriority(GetCurrentThread());
            }
            return std::array<int,4>{before,inside,GetThreadPriority(GetCurrentThread()),changed?1:0};
        });
        QVERIFY(receipt[0]!=THREAD_PRIORITY_ERROR_RETURN);
        QCOMPARE(receipt[3],1);
        QCOMPARE(receipt[1],THREAD_PRIORITY_BELOW_NORMAL);
        QCOMPARE(receipt[2],receipt[0]);
#else
        ScopedWorkerPriority scope(ProcessingProfile::background);
        QVERIFY(!scope.active());
#endif
    }
    void offlineEnvelopeArithmeticIsChecked() {
        using namespace rgsml::app::offline;
        using L=ResourceLedger;
        const auto pcm=pcm_envelope(8783999,2,8,2);
        QVERIFY(pcm);
        QCOMPARE(pcm->ram,L::Bytes{281087968});
        QCOMPARE(pcm->ram,pcm->commit);
        const auto total=add_envelopes(*pcm,{10,20});
        QVERIFY(total);
        QCOMPARE(total->commit,pcm->commit+20);
        const auto max=(std::numeric_limits<L::Bytes>::max)();
        QVERIFY(!pcm_envelope(max,2,8,1));
        QVERIFY(!pcm_envelope(1,0,8,1));
        QVERIFY(!add_envelopes({max,1},{1,0}));
        QVERIFY(!add_envelopes({1,max},{0,1}));
    }
    void offlineBatchAdmissionKeepsChargeUntilDestruction() {
        using namespace rgsml::app::offline;
        using L=ResourceLedger;
        using namespace std::chrono_literals;
        L ledger;BatchAdmission grant(ledger);
        const auto t=L::Clock::time_point{}+1s;
        QVERIFY(ledger.begin(1));
        QVERIFY(ledger.sample({t,{100,100},{10,10},true},t));
        QVERIFY(grant.reserve({10,20},4,t));
        QCOMPARE(grant.lanes(),4U);
        QVERIFY(!grant.reserve({1,1},1,t));
        QVERIFY(!grant.release_destroyed());
        QVERIFY(grant.materialize(t));
        QVERIFY(!grant.abandon());
        QVERIFY(grant.retire());
        QCOMPARE(ledger.charged().commit,L::Bytes{80});
        QVERIFY(!ledger.begin(2));
        QVERIFY(grant.release_destroyed());
        QCOMPARE(grant.lanes(),0U);
        QCOMPARE(ledger.charged().commit,L::Bytes{0});
        QVERIFY(grant.reserve({10,20},1,t));
        QVERIFY(!grant.materialize(t+2s));
        QVERIFY(grant.abandon());
        QVERIFY(ledger.begin(2));
    }
    void offlineLaneGovernorNeedsContinuousFreshSamples() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        LaneGovernor governor;
        LanePolicy policy;
        const auto t=CpuClock::time_point{}+1s;
        LaneInputs in{ProcessingProfile::high_performance,std::nullopt,8,8,true,false};
        const auto observe=[&](int seconds){
            const auto at=t+seconds*1s;
            in.cpu=CpuObservation{at,16,10000};
            return governor.observe(policy,in,at);
        };
        for(int i=0;i<10;++i)QCOMPARE(observe(i).lanes,0U);
        QCOMPARE(observe(10).lanes,1U);
        for(int i=11;i<20;++i)QCOMPARE(observe(i).lanes,1U);
        QCOMPARE(observe(20).lanes,2U);
        in.memory_lanes=1;QCOMPARE(observe(21).lanes,1U);
        in.playback_idle=false;QCOMPARE(observe(22).lanes,0U);
        in.playback_idle=true;in.memory_lanes=8;
        QCOMPARE(observe(23).lanes,0U);
        QCOMPARE(observe(25).lanes,0U);
        for(int i=26;i<35;++i)QCOMPARE(observe(i).lanes,0U);
        QCOMPARE(observe(35).lanes,1U);
        in.cancelled=true;QCOMPARE(observe(36).lanes,0U);
        governor.reset();in.cancelled=false;
        QCOMPARE(observe(37).lanes,0U);
    }
    void offlineLanePolicyRespectsHardCaps() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        using P=ProcessingProfile;
        const auto t=CpuClock::time_point{}+1s;
        LanePolicy policy;
        LaneInputs in{P::automatic,CpuObservation{t,16,10000},8,8,true,false};
        auto d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,8U);
        QVERIFY(d.requested==P::automatic&&d.effective==P::balanced);
        in.memory_lanes=3;d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,3U);QVERIFY(d.effective==P::background);
        in.memory_lanes=2;d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,2U);QVERIFY(d.effective==P::background);
        in.request=P::high_performance;d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,2U);QVERIFY(d.requested==P::high_performance&&d.limit==LaneLimit::memory);
        in.memory_lanes=16;in.independent_jobs=16;in.cpu=CpuObservation{t,32,10000};
        in.request=P::background;
        QCOMPARE(decide_lanes(policy,in,t).lanes,4U);
        in.request=P::balanced;
        QCOMPARE(decide_lanes(policy,in,t).lanes,8U);
        in.request=P::high_performance;
        QCOMPARE(decide_lanes(policy,in,t).lanes,16U);
        in.request=P::automatic;
        QCOMPARE(decide_lanes(policy,in,t).lanes,16U);
        in.request=P::high_performance;in.cpu=CpuObservation{t,8,2500};
        QCOMPARE(decide_lanes(policy,in,t).lanes,1U);
        in.playback_idle=false;d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,0U);QVERIFY(d.limit==LaneLimit::playback);
        in.cancelled=true;QVERIFY(decide_lanes(policy,in,t).limit==LaneLimit::cancelled);
        in.cancelled=false;in.playback_idle=true;in.cpu.reset();
        QVERIFY(decide_lanes(policy,in,t).limit==LaneLimit::missing_cpu);
        in.cpu=CpuObservation{t,8,10001};
        QCOMPARE(decide_lanes(policy,in,t).lanes,0U);
        in.request=P::automatic;in.cpu=CpuObservation{t,4,10000};
        d=decide_lanes(policy,in,t);
        QCOMPARE(d.lanes,2U);QVERIFY(d.effective==P::background);
        policy.auto_high_idle_bps=10001;
        QVERIFY(decide_lanes(policy,in,t).limit==LaneLimit::invalid_policy);
    }
    void offlineCpuSamplerRejectsDiscontinuity() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        CpuSampler sampler;
        const auto t=CpuClock::time_point{}+1s;
        QVERIFY(!sampler.observe(CpuCounters{t,100,200,100,8}));
        QVERIFY(!sampler.observe(CpuCounters{t+50ms,110,220,110,8}));
        const auto good=sampler.observe(CpuCounters{t+100ms,150,275,125,8});
        QVERIFY(good);
        QCOMPARE(good->idle_basis_points,5000U);
        QVERIFY(!sampler.observe(std::nullopt));
        QVERIFY(!sampler.observe(CpuCounters{t+200ms,200,350,150,8}));
        QVERIFY(!sampler.observe(CpuCounters{t+300ms,1,2,1,8}));
        QVERIFY(sampler.observe(CpuCounters{t+400ms,51,77,26,8}));
        sampler.reset();
        QVERIFY(!sampler.observe(CpuCounters{t+500ms,101,152,51,8}));
    }
    void offlineCpuIntervalsFailClosed() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        const auto t=CpuClock::time_point{}+1s;
        const CpuCounters a{t,100,200,100,8};
        const CpuCounters b{t+1s,500,700,400,8};
        auto good=cpu_interval(a,b);
        QVERIFY(good);
        QCOMPARE(good->idle_basis_points,5000U);
        QVERIFY(fresh_cpu_observation(*good,t+2s));
        QVERIFY(!fresh_cpu_observation(*good,t+3s));
        auto bad=b;
        bad.logical_processors=4;QVERIFY(!cpu_interval(a,bad));
        bad=b;bad.idle=99;QVERIFY(!cpu_interval(a,bad));
        bad=b;bad.idle=900;QVERIFY(!cpu_interval(a,bad));
        bad=b;bad.at=t+99ms;QVERIFY(!cpu_interval(a,bad));
        bad=b;bad.at=t+1501ms;QVERIFY(!cpu_interval(a,bad));
        bad=b;bad.at=t;QVERIFY(!cpu_interval(a,bad));
        const auto max=(std::numeric_limits<std::uint64_t>::max)();
        QVERIFY(!cpu_interval({t,0,0,0,8},{t+1s,0,max,1,8}));
        const auto almost=cpu_interval({t,0,0,0,8},{t+1s,max-1,max,0,8});
        QVERIFY(almost);
        QCOMPARE(almost->idle_basis_points,9999U);
        const auto full=cpu_interval({t,0,0,0,8},{t+1s,max,max,0,8});
        QVERIFY(full);
        QCOMPARE(full->idle_basis_points,10000U);
        QVERIFY(!cpu_interval(a,{t+1s,100,200,100,8}));
    }
    void offlineProfileRequestTogglesToAuto() {
        using namespace rgsml::app::offline;
        using P=ProcessingProfile;
        auto p=P::automatic;
        for(const auto requested:{P::background,P::balanced,P::high_performance}){
            p=toggle_profile(p,requested);
            QVERIFY(p==requested);
            QVERIFY(toggle_profile(p,requested)==P::automatic);
        }
        QVERIFY(toggle_profile(p,P::background)==P::background);
        QVERIFY(toggle_profile(p,P::automatic)==p);
        QVERIFY(toggle_profile(p,static_cast<P>(255))==p);
        QVERIFY(profile_name(P::automatic)=="AUTO");
        QVERIFY(profile_allows_companion(P::background));
        QCOMPARE(profile_lane_cap(P::background),4U);
        QCOMPARE(profile_lane_cap(P::balanced),8U);
        QCOMPARE(profile_lane_cap(P::high_performance),16U);
        QCOMPARE(profile_lane_cap(P::automatic),16U);
        QVERIFY(profile_allows_companion(P::automatic));
        QVERIFY(profile_allows_companion(P::balanced));
        QVERIFY(profile_allows_companion(P::high_performance));
        QVERIFY(!profile_allows_companion(static_cast<P>(255)));
        ProcessingProfileRequest live;
        for(const auto requested:{P::background,P::balanced,P::high_performance}){
            QVERIFY(live.toggle(requested));
            QVERIFY(live.requested()==requested);
            QVERIFY(profile_from_storage(profile_storage_key(requested))==requested);
            QVERIFY(live.toggle(requested));
            QVERIFY(live.requested()==P::automatic);
        }
        QVERIFY(live.restore(P::balanced));
        QVERIFY(!live.restore(static_cast<P>(255)));
        QVERIFY(!live.toggle(P::automatic));
        QVERIFY(!profile_from_storage("unknown"));
        QVERIFY(live.requested()==P::balanced);
        ProcessingProfileRequest invalid(static_cast<P>(255));
        QVERIFY(invalid.requested()==P::automatic);
        std::atomic<bool> observed{false};
        std::thread worker([&]{
            observed.store(live.requested()==P::balanced,std::memory_order_release);
        });
        worker.join();
        QVERIFY(observed.load(std::memory_order_acquire));
    }
    void offlineBatchExecutorQualifiesOneTwoFourEightLanes() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        const auto saved=FloatingPointContext::capture();
        QVERIFY(saved);
        ScopedFloatingPointContext restore(*saved);
        QVERIFY(restore.active());
        QVERIFY(std::fesetround(FE_DOWNWARD)==0);
        OfflineBatchExecutor executor;
        struct Receipt {
            std::size_t index;
            std::thread::id worker;
            int rounding;
            bool overlapped;
        };
        std::array<std::thread::id,OfflineBatchExecutor::max_lanes> prior{};
        for(const std::size_t count:{1U,2U,4U,8U,16U,8U,4U,2U,1U}){
            std::atomic<std::size_t> arrived{0};
            std::vector<std::function<Receipt()>> jobs;
            for(std::size_t i=0;i<count;++i)jobs.emplace_back([&,i]{
                arrived.fetch_add(1,std::memory_order_acq_rel);
                const auto deadline=std::chrono::steady_clock::now()+5s;
                while(arrived.load(std::memory_order_acquire)<count&&
                      std::chrono::steady_clock::now()<deadline)
                    std::this_thread::sleep_for(1ms);
                return Receipt{i,std::this_thread::get_id(),std::fegetround(),
                    arrived.load(std::memory_order_acquire)==count};
            });
            const auto result=executor.execute(jobs);
            QCOMPARE(result.size(),count);
            QVERIFY(result[0].worker==std::this_thread::get_id());
            for(std::size_t i=0;i<count;++i){
                QCOMPARE(result[i].index,i);
                QCOMPARE(result[i].rounding,FE_DOWNWARD);
                QVERIFY(result[i].overlapped);
                for(std::size_t j=0;j<i;++j)
                    QVERIFY(result[i].worker!=result[j].worker);
                if(prior[i]!=std::thread::id{})QVERIFY(result[i].worker==prior[i]);
                prior[i]=result[i].worker;
            }
        }
        QCOMPARE(std::fegetround(),FE_DOWNWARD);
    }
    void offlineBatchExecutorDrainsWithoutRetry() {
        using namespace rgsml::app::offline;
        OfflineBatchExecutor executor;
        std::array<std::atomic<int>,4> calls{};
        std::vector<std::function<int()>> jobs;
        for(std::size_t i=0;i<calls.size();++i)jobs.emplace_back([&,i]()->int{
            ++calls[i];
            if(i==0)throw std::runtime_error("canonical first");
            if(i==2)throw std::bad_alloc{};
            return static_cast<int>(i);
        });
        bool propagated=false;
        try{(void)executor.execute(jobs);}
        catch(const std::runtime_error& e){propagated=std::string(e.what())=="canonical first";}
        QVERIFY(propagated);
        for(auto& c:calls)QCOMPARE(c.load(),1);
        std::vector<std::function<int()>> nested;
        nested.emplace_back([&]{
            try{(void)executor.execute(jobs);}
            catch(const std::logic_error&){return 11;}
            return 0;
        });
        nested.emplace_back([&]{
            try{(void)executor.execute(jobs);}
            catch(const std::logic_error&){return 22;}
            return 0;
        });
        const auto valid=executor.execute(nested);
        QCOMPARE(valid.size(),std::size_t{2});
        QCOMPARE(valid[0],11);
        QCOMPARE(valid[1],22);
        std::vector<std::function<int()>> oversized(OfflineBatchExecutor::max_lanes+1,[]{return 0;});
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, (void)executor.execute(oversized));
        oversized.clear();
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, (void)executor.execute(oversized));
    }
    void offlineLedgerMultiLaneCapacityUsesLiveCharges() {
        using L=rgsml::app::offline::ResourceLedger;
        using namespace std::chrono_literals;
        L ledger;
        const auto now=L::Clock::time_point{}+1s;
        QVERIFY(ledger.begin(1));
        QCOMPARE(ledger.max_admissible_lanes({10,20},8,now),0U);
        QVERIFY(ledger.sample({now,{100,100},{10,10},true},now));
        QCOMPARE(ledger.max_admissible_lanes({10,20},8,now),4U);
        QCOMPARE(ledger.max_admissible_lanes({10,0},8,now),8U);
        QCOMPARE(ledger.max_admissible_lanes({0,0},8,now),0U);
        QVERIFY(!ledger.reserve_lanes({10,20},5,now));
        auto retained=ledger.reserve({20,30},now);
        QVERIFY(retained);
        QVERIFY(ledger.materialize(*retained,now));
        QCOMPARE(ledger.max_admissible_lanes({10,20},8,now),3U);
        auto batch=ledger.reserve_lanes({10,20},3,now);
        QVERIFY(batch);
        QVERIFY(ledger.materialize(*batch,now));
        QCOMPARE(ledger.charged().ram,L::Bytes{50});
        QCOMPARE(ledger.charged().commit,L::Bytes{90});
        QCOMPARE(ledger.max_admissible_lanes({1,1},8,now),0U);
        QVERIFY(ledger.retire(*batch));
        QCOMPARE(ledger.max_admissible_lanes({1,1},8,now),0U);
        QVERIFY(ledger.release_destroyed(*batch));
        QCOMPARE(ledger.max_admissible_lanes({10,20},8,now),3U);
        QCOMPARE(ledger.max_admissible_lanes({10,20},8,now+2s),0U);
        QVERIFY(!ledger.reserve_lanes({10,20},1,now+2s));
        QVERIFY(ledger.retire(*retained));
        QVERIFY(ledger.release_destroyed(*retained));
        const auto limit=(std::numeric_limits<L::Bytes>::max)();
        QVERIFY(ledger.sample({now+3s,{limit,limit},{0,0},true},now+3s));
        QCOMPARE(ledger.max_admissible_lanes({limit,limit},8,now+3s),1U);
        QVERIFY(!ledger.reserve_lanes({limit,limit},2,now+3s));
        auto full=ledger.reserve_lanes({limit,limit},1,now+3s);
        QVERIFY(full);
        QVERIFY(ledger.abandon(*full));
        QVERIFY(ledger.sample({now+4s,{100,100},{10,10},false},now+4s));
        QCOMPARE(ledger.max_admissible_lanes({1,1},8,now+4s),0U);
    }
    void offlinePlaybackAdmissionFailsClosed() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        using State=rgsml::core::PlaybackState;
        using Snapshot=rgsml::core::PlaybackSnapshot;
        using R=rgsml::core::Result<Snapshot>;
        for(const auto state:{State::NO_SOURCE,State::STOPPED,State::PLAYING,State::PAUSED}){
            Snapshot s{};s.state=state;
            QCOMPARE(transport_idle_for_concurrency(R::success(std::move(s))),
                state==State::NO_SOURCE||state==State::STOPPED);
        }
        QVERIFY(!transport_idle_for_concurrency(R::failure(rgsml::core::Error{
            rgsml::core::ErrorCode::InvalidState,"unavailable transport"})));
        PlaybackAdmission guard;
        const auto t=PlaybackAdmission::Clock::time_point{}+10s;
        QVERIFY(!guard.allows(t));
        guard.publish(true,t);
        QVERIFY(guard.allows(t));
        QVERIFY(guard.allows(t+500ms));
        QVERIFY(!guard.allows(t+501ms));
        QVERIFY(!guard.allows(t-1ms));
        guard.publish(false,t+100ms);
        QVERIFY(!guard.allows(t+100ms));
        QVERIFY(!guard.allows(t+101ms));
        guard.publish(true,t+200ms);
        QVERIFY(guard.allows(t+200ms));
        const auto read=std::async(std::launch::async,[&]{return guard.allows(t+201ms);}).get();
        QVERIFY(read);
        guard.publish(false,t+202ms);
        QVERIFY(!std::async(std::launch::async,[&]{return guard.allows(t+203ms);}).get());
        // A transport transition cannot revoke work already dispatched.
        // Join the real companion, then refuse the next new dispatch.
        guard.publish(true,t+300ms);
        SerialWorker worker;
        std::promise<void> entered,release;
        auto enteredFuture=entered.get_future();
        auto releaseFuture=release.get_future();
        auto veto=std::async(std::launch::async,[&]{
            enteredFuture.wait();
            guard.publish(false,t+301ms);
            release.set_value();
        });
        const auto joined=worker.execute_independent_pair([&]{
            return 17;
        },[&]{
            entered.set_value();
            releaseFuture.wait();
            return 23;
        });
        veto.get();
        QCOMPARE(joined.first,17);
        QCOMPARE(joined.second,23);
        QCOMPARE(worker.worker_calls(),1U);
        QVERIFY(!guard.allows(t+302ms));
    }
    void qualificationAnalyzerRuntimeReusesWorkerAndRejectsPressure() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        QualificationAnalyzerRuntime runtime;
        using L=ResourceLedger;
        const auto t=L::Clock::time_point{}+1s;
        const L::Envelope need{20,20};
        const auto good=[&](auto at){return L::Sample{at,{100,100},{10,10},true};};
        std::thread::id workerId;
        {
            QualificationAnalyzerRuntime::Lease first;
            QVERIFY(first.acquire(runtime,need,good(t),t));
            auto* executor=first.executor();
            QVERIFY(executor);
            workerId=executor->execute([]{return std::this_thread::get_id();});
            QVERIFY(workerId!=std::this_thread::get_id());
            QCOMPARE(executor->worker_calls(),1U);
            QCOMPARE(runtime.record_analyzer_call(),1U);
            QualificationAnalyzerRuntime::Lease duplicate;
            QVERIFY(!duplicate.acquire(runtime,need,good(t+1s),t+1s));
        }
        {
            QualificationAnalyzerRuntime::Lease second;
            QVERIFY(second.acquire(runtime,need,good(t+1s),t+1s));
            QVERIFY(second.executor()->execute([]{return std::this_thread::get_id();})==workerId);
            QCOMPARE(second.executor()->worker_calls(),2U);
            // Second dispatch represents a candidate pair, so the
            // analyzer-specific sequence must not count it.
        }
        {
            QualificationAnalyzerRuntime::Lease third;
            QVERIFY(third.acquire(runtime,need,good(t+1500ms),t+1500ms));
            QVERIFY(third.executor()->execute([]{return std::this_thread::get_id();})==workerId);
            QCOMPARE(third.executor()->worker_calls(),3U);
            QCOMPARE(runtime.record_analyzer_call(),2U);
        }
        const auto foreign=std::async(std::launch::async,[&]{
            QualificationAnalyzerRuntime::Lease lease;
            return lease.acquire(runtime,need,good(t+2s),t+2s);
        }).get();
        QVERIFY(!foreign);
        QualificationAnalyzerRuntime::Lease denied;
        QVERIFY(!denied.acquire(runtime,need,{t+2s,{5,5},{10,10},true},t+2s));
        QVERIFY(!denied.acquire(runtime,need,good(t+3s),t+3s));
    }
    void offlineProcessMemoryObservationHasConsistentPeaks() {
        const auto sample=rgsml::app::offline::observe_process_memory();
#if defined(_WIN32)
        QVERIFY(sample);
        QVERIFY(sample->working_set>0);
        QVERIFY(sample->peak_working_set>=sample->working_set);
        QVERIFY(sample->private_commit>0);
#else
        QVERIFY(!sample);
#endif
    }
    void analyzerPairQualificationEnvelopeIsBounded() {
        using namespace rgsml::app::offline;
        constexpr std::uint64_t frames=44100ULL*200;
        const auto envelope=analysis_pair_qualification_envelope(frames,2);
        QVERIFY(envelope);
        QCOMPARE(envelope->ram,4ULL*frames*2*sizeof(double)+256ULL*1024*1024);
        QCOMPARE(envelope->commit,envelope->ram);
        const auto candidates=candidate_pair_qualification_envelope(frames,2);
        QVERIFY(candidates);
        QCOMPARE(candidates->ram,2*envelope->ram);
        QCOMPARE(candidates->commit,2*envelope->commit);
        QVERIFY(!candidate_pair_qualification_envelope(0,2));
        QVERIFY(!candidate_pair_qualification_envelope(frames,3));
        QVERIFY(!candidate_pair_qualification_envelope(
            std::numeric_limits<std::uint64_t>::max()/64U,2));
        QVERIFY(!analysis_pair_qualification_envelope(0,2));
        QVERIFY(!analysis_pair_qualification_envelope(frames,3));
        QVERIFY(!analysis_pair_qualification_envelope(
            std::numeric_limits<std::uint64_t>::max(),2));
    }
    void offlineIndependentPairActuallyOverlapsAndJoins() {
        using namespace rgsml::app::offline;
        using namespace std::chrono_literals;
        SerialWorker executor;
        std::promise<void> rightStarted;
        auto started=rightStarted.get_future();
        const auto owner=std::this_thread::get_id();
        const auto result=executor.execute_independent_pair([&]{
            return started.wait_for(2s)==std::future_status::ready;
        },[&]{
            rightStarted.set_value();
            return std::this_thread::get_id();
        });
        QVERIFY(result.first);
        QVERIFY(result.second!=owner);
        QCOMPARE(executor.worker_calls(),1U);
        std::atomic<bool> rightDone{false};
        try {
            (void)executor.execute_independent_pair([]()->int{
                throw std::runtime_error("left test");
            },[&]{rightDone.store(true);return 7;});
            QFAIL("left exception lost");
        }catch(const std::runtime_error&){}
        QVERIFY(rightDone.load());
        QCOMPARE(executor.execute([]{return 19;}),19);
        // Allocation failure from an already-started job must propagate,
        // never be mistaken for failure to allocate the queue itself.
        std::atomic<int> rightInvocations{0};
        int leftInvocations=0;
        bool propagated=false;
        try {
            (void)executor.execute_independent_pair([&]{
                ++leftInvocations;return 3;
            },[&]()->int{
                ++rightInvocations;throw std::bad_alloc{};
            });
        }catch(const std::bad_alloc&){propagated=true;}
        QVERIFY(propagated);
        QCOMPARE(leftInvocations,1);
        QCOMPARE(rightInvocations.load(),1);
        int singleInvocations=0;
        propagated=false;
        try {
            (void)executor.execute([&]()->int{
                ++singleInvocations;throw std::bad_alloc{};
            });
        }catch(const std::bad_alloc&){propagated=true;}
        QVERIFY(propagated);
        QCOMPARE(singleInvocations,1);
        QCOMPARE(executor.inline_calls(),0U);
        QCOMPARE(executor.execute([]{return 23;}),23);
    }
    void originalPairQualificationEnvelopeIsBounded() {
        constexpr std::uint64_t frames=44100U*200U;
        const auto envelope=a::original_pair_qualification_envelope(frames,2,frames,2);
        QVERIFY(envelope);
        QCOMPARE(envelope->ram,4U*(frames*2U*sizeof(double)*2U)+256ULL*1024ULL*1024ULL);
        QCOMPARE(envelope->ram,envelope->commit);
        QVERIFY(!a::original_pair_qualification_envelope(0,2,frames,2));
        QVERIFY(!a::original_pair_qualification_envelope(frames,3,frames,2));
        QVERIFY(!a::original_pair_qualification_envelope(
            std::numeric_limits<std::uint64_t>::max(),2,frames,2));
    }
    void offlineSerialWorkerPreservesContextAndOrder() {
        using namespace rgsml::app::offline;
        const auto saved=FloatingPointContext::capture();
        QVERIFY(saved);
        ScopedFloatingPointContext restore(*saved);
        QVERIFY(restore.active());
        SerialWorker executor;
        const auto owner=std::this_thread::get_id();
        QVERIFY(std::fesetround(FE_DOWNWARD)==0);
        const auto downward=executor.execute([]{
            return std::pair{std::this_thread::get_id(),std::fegetround()};
        });
        QCOMPARE(downward.second,FE_DOWNWARD);
        QVERIFY(downward.first!=owner);
        QVERIFY(std::fesetround(FE_UPWARD)==0);
        const auto upward=executor.execute([]{
            return std::pair{std::this_thread::get_id(),std::fegetround()};
        });
        QVERIFY(upward.first==downward.first);
        QCOMPARE(upward.second,FE_UPWARD);
        QCOMPARE(std::fegetround(),FE_UPWARD);
        QCOMPARE(executor.worker_calls(),2U);
        QCOMPARE(executor.inline_calls(),0U);
        int invocations=0;
        try {
            (void)executor.execute([&]()->int{
                ++invocations;throw std::runtime_error("worker test");
            });
            QFAIL("worker exception was lost");
        }catch(const std::runtime_error&){}
        QCOMPARE(invocations,1);
        QCOMPARE(executor.execute([]{return 19;}),19);
        QVERIFY(executor.execute([&]{
            try{(void)executor.execute([]{return 0;});}
            catch(const std::logic_error&){return true;}
            return false;
        }));
        QCOMPARE(std::fegetround(),FE_UPWARD);
    }
    void serialPrefixResourceBoundsAndLifetime() {
        namespace mem=rgsml::app::l3_automatch::m10_p2_memory;
        using L=rgsml::app::offline::ResourceLedger;
        using namespace std::chrono_literals;
        constexpr L::Bytes gib=1024ULL*1024ULL*1024ULL;
        constexpr std::size_t pcm=64U*1024U*1024U;
        const auto now=L::Clock::time_point{}+1s;
        const rgsml::app::offline::MemoryHeadroom healthy{8*gib,4*gib,12*gib,6*gib};
        const auto s=rgsml::app::offline::make_resource_sample(healthy,now,true);
        QVERIFY(s);
        QCOMPARE(s->reserve.ram,8*gib/100*15+(8*gib%100)*15/100);
        QCOMPARE(s->reserve.commit,12*gib/10);
        QVERIFY(!rgsml::app::offline::make_resource_sample({gib,2*gib,gib,gib},now,true));
        mem::SerialPrefixResource owner;
        auto grant=owner.acquire(pcm,healthy,now);
        QVERIFY(grant);
        QCOMPARE(grant->pcm_bytes,pcm);
        QCOMPARE(owner.charged().ram,static_cast<L::Bytes>(3*pcm));
        QCOMPARE(owner.charged().commit,static_cast<L::Bytes>(3*pcm));
        // A live cache consumes part of the future concurrent margin.
        const auto combined=rgsml::app::offline::with_retained_envelope(*s,owner.charged());
        QVERIFY(combined);
        QCOMPARE(combined->reserve.ram,s->reserve.ram+3*pcm);
        QCOMPARE(combined->reserve.commit,s->reserve.commit+3*pcm);
        L transient;
        QVERIFY(transient.begin(1));
        QVERIFY(transient.sample(*combined,now));
        QVERIFY(!transient.reserve({s->available.ram-s->reserve.ram,1},now));
        const auto overflow=rgsml::app::offline::with_retained_envelope(*s,
            {(std::numeric_limits<L::Bytes>::max)(),1});
        QVERIFY(!overflow);
        auto admitted=transient.reserve({pcm,pcm},now);
        QVERIFY(admitted);
        QVERIFY(transient.abandon(*admitted));
        QCOMPARE(mem::prefix_budget(std::nullopt,grant),pcm);
        QCOMPARE(mem::prefix_budget(0U,grant),std::size_t{0});
        QVERIFY(!owner.acquire(pcm,healthy,now+1s));
        owner.release_after_destruction();
        QCOMPARE(owner.charged().ram,L::Bytes{0});
        const rgsml::app::offline::MemoryHeadroom lowCommit{8*gib,4*gib,12*gib,gib};
        QVERIFY(!owner.acquire(pcm,lowCommit,now+1s));
        QCOMPARE(owner.charged().commit,L::Bytes{0});
        // Legacy and owner-admitted extent remain separate, with exact cap.
        QCOMPARE(mem::prefix_budget(std::nullopt,mem::OwnerReservedPrefixBudget{0}),std::size_t{0});
    }
    void offlineResourceLedgerSerialLifecycle() {
        using L=rgsml::app::offline::ResourceLedger;
        using namespace std::chrono_literals;
        L ledger,foreign;
        const auto t=L::Clock::time_point{}+1s;
        QVERIFY(ledger.begin(1));
        QVERIFY(foreign.begin(1));
        QVERIFY(!ledger.reserve({1,1},t));
        QVERIFY(ledger.sample({t,{100,80},{10,10},true},t));
        QVERIFY(foreign.sample({t,{100,80},{10,10},true},t));
        auto first=ledger.reserve({60,40},t);
        auto other=foreign.reserve({60,40},t);
        QVERIFY(first&&other);
        QVERIFY(!ledger.materialize(*other,t));
        QVERIFY(!ledger.reserve({31,1},t));
        QVERIFY(!ledger.reserve({1,31},t));
        QVERIFY(!ledger.reserve({0,0},t));
        QVERIFY(!ledger.materialize(*first,t+2s));
        QVERIFY(ledger.sample({t+2s,{100,80},{10,10},true},t+2s));
        QVERIFY(ledger.materialize(*first,t+2s));
        QVERIFY(!ledger.abandon(*first));
        QVERIFY(!ledger.release_destroyed(*first));
        QVERIFY(ledger.retire(*first));
        QCOMPARE(ledger.charged().ram,L::Bytes{60});
        ledger.drain();
        QVERIFY(!ledger.reserve({1,1},t+2s));
        QVERIFY(!ledger.begin(2));
        QVERIFY(ledger.release_destroyed(*first));
        QCOMPARE(ledger.outstanding(),std::size_t{0});
        QVERIFY(ledger.begin(2));
        QVERIFY(ledger.sample({t+3s,{100,80},{10,10},true},t+3s));
        auto newer=ledger.reserve({1,1},t+3s);
        QVERIFY(newer);
        QVERIFY(!ledger.abandon(*first));
        QVERIFY(ledger.abandon(*newer));
        QCOMPARE(ledger.charged().commit,L::Bytes{0});
    }
    void offlineResourceLedgerPressureCooldown() {
        using L=rgsml::app::offline::ResourceLedger;
        using namespace std::chrono_literals;
        L ledger;
        const auto t=L::Clock::time_point{}+1s;
        QVERIFY(ledger.begin(1));
        QVERIFY(ledger.sample({t,{100,100},{10,10},true},t));
        auto ticket=ledger.reserve({40,40},t);
        QVERIFY(ticket);
        QVERIFY(ledger.sample({t+1s,{40,100},{10,10},true},t+1s));
        QVERIFY(!ledger.materialize(*ticket,t+1s));
        QVERIFY(ledger.abandon(*ticket));
        QVERIFY(!ledger.sample({t,{100,100},{10,10},true},t+1s));
        QVERIFY(ledger.sample({t+2s,{100,100},{10,10},true},t+2s));
        QVERIFY(!ledger.reserve({1,1},t+2s));
        // A discontinuity invalidates the previous healthy interval.
        QVERIFY(ledger.sample({t+5s,{100,100},{10,10},true},t+5s));
        for(int i=6;i<15;++i) {
            QVERIFY(ledger.sample({t+i*1s,{100,100},{10,10},true},t+i*1s));
            QVERIFY(!ledger.reserve({1,1},t+i*1s));
        }
        QVERIFY(ledger.sample({t+15s,{100,100},{10,10},true},t+15s));
        QVERIFY(ledger.reserve({1,1},t+15s));
        QVERIFY(ledger.sample({t+16s,{100,100},{10,10},false},t+16s));
        QVERIFY(!ledger.reserve({1,1},t+16s));
    }
    void nativePerformanceSeparatesAttemptsAndCacheHits();
    void nativeRecoveryContractsOnlyTowardExactAnchors();
    void qualityOrderReservesMultidomainAndSingleDomainSeeds();
    void qualityOrderExploresDifferentDspFamiliesWithinSameDomain();
    void mixedQualityPreservesGainAndOwnedLimiterStrength();
    void domainStrengthPreservesAllOtherMeasuredCoordinates();
    void lateLocalPlateauUsesMeasuredRelativeImprovement();
    void productDiverseSelectionReservesSimpleRoles();
    void nativePerformanceNeedsIndependentM16ForFirstAdmissible();
    void genuineM10CandidateRunsPostLinkedP2AndNativeAnalysis();
    void nativeAutomaticPayloadsRespectFixedTopologyAndBounds();
    void nativeOwnedP2PhysicalCoordinatesKeepMarginAndExportSeparate();
    void nativeOwnedP2CoordinatePolicyMustBeExplicitAndBounded();
    void nativeOwnedP2RoleBuildsTwoCoordinateFinalGraph();
    void nativeOwnedP2BankDerivesCompleteInventory();
    void nativeOwnedP2OwnerAuthoritySeparatesPolicyAndProtectedSlot();
    void nativeOwnedP2PolicyCannotEnterWorkerWithInvalidBounds();
    void nativeOwnedP2DefaultPolicyIsBoundedAndIndependent();
    void nativeTypedSeedBuildsRealRefinementTrial();
    void nativeRoleAssemblyCreatesActualTypedSeed();
    void nativeFamilyBankDoesNotSubstituteUnavailableRoles();
    void nativeOverBudgetFamilyIsDescribedButNeverExecuted();
    void nativeDomainSelectionKeepsUnavailableNumericWinners();
    void nativeDomainCancellationNeverRetainsPartialRanking();
    void nativeCombinedCancellationOnLastFamilyCannotComplete();
    void nativeSelectedFamilyChecksExactSeedIdentity();
    void nativeLoudnessSeedUsesFixedIntegratedAndIndependentTp();
    void nativeMicroSeedUsesFixedEventTargetsAndRealC00Payload();
    void nativeMacroSeedUsesMeasuredRmsMembershipAndCoherentGroups();
    void nativeStereoSeedUsesFixedWidthAndCutoffEvidence();
    void nativeSideSeedUsesSelectedWidthGridWithoutInterpolation();
    void nativeEqAtomUsesRealBoundedFrequencyResponse();
    void nativeEqPrefixesPreserveStoredOrder();
    void nativeDynamicClustersUseRetainedEnergyAndC01Parameters();
    void nativeM20MetadataUsesSixRateGeometry();
    void nativeBroadbandCommonProfileAtSixRates_data();
    void nativeBroadbandCommonProfileAtSixRates();
    void nativeCommonAnalysisSpecUsesAllRatePairs();
    void nativeOfflineRegistryKeepsLiveManualAuthority();
    void nativeAutomaticGainSearchMeasuresRealOwnedPcm_data();
    void nativeAutomaticGainSearchMeasuresRealOwnedPcm();
    void nativeFullPcmZeroSideIsNotAWidthFloor_data();
    void nativeFullPcmZeroSideIsNotAWidthFloor();
    void nativeSeedGeometryRejectsSubstitutedStereoGrid();
    void nativeDefinitionPolicyAndGradesAreExact();
    void nativeProductPairMetadataKeepsIndependentRates();
    void adaptiveRamCacheBudgetPreservesColdRender();
    void canonicalP2TrialTicketsCover48OrderedParameters();
    void streamingP2AndIndependentM16RenderAtAllSixRates_data();
    void streamingP2AndIndependentM16RenderAtAllSixRates();
    void canonicalAll27ScoringRequiresRealM11Protection();
    void allNativeTripleOwnersAgreeBeforeBuildingAnyFeature();
    void m16ActualSafetyRejectsExcessAndInvalidCeilings();
};
void P2RealNativeProductTest::productDiverseSelectionReservesSimpleRoles() {
    namespace m=a::m09_frozen;
    const auto make=[](std::size_t id,m::AbstractFamilyChoice f,double loss,std::uint32_t modules) {
        m::ProxyOperands p;
        p.exact_m05_m08_and_m10_operands_attested=true;
        p.frozen_covered_target_loss=loss;
        p.m10_seed_normalized_parameter_displacement=0.0;
        p.m10_topology_complexity=0.0;
        p.active_owned_modules=modules;
        p.canonical_unsigned_topology_key={static_cast<std::uint8_t>(id)};
        return m::ProductDiverseSeed{id,m::product_role_mask(f),m::make_pre_render_proxy(p)};
    };
    m::AbstractFamilyChoice heavy;heavy.tonal_eq_prefix=3;heavy.spectral_dynamic_eq_prefix=2;
    heavy.stereo_side_eq_prefix=2;heavy.loudness=m::LoudnessMode::gain_with_terminal_limiter;
    std::vector<m::ProductDiverseSeed> seeds;
    for(std::size_t i=0;i<40U;++i)seeds.push_back(make(i,heavy,0.01+0.001*static_cast<double>(i),5));
    m::AbstractFamilyChoice gain;gain.loudness=m::LoudnessMode::gain;
    m::AbstractFamilyChoice eq;eq.tonal_eq_prefix=1;
    m::AbstractFamilyChoice p2;p2.loudness=m::LoudnessMode::terminal_limiter_only;
    seeds.push_back(make(40,gain,1.0,1));
    seeds.push_back(make(41,eq,1.1,1));
    seeds.push_back(make(42,p2,1.2,1));
    seeds.push_back(make(43,{},2.0,0));
    const auto order=m::product_diverse_seed_order(seeds);
    QCOMPARE(order.size(),std::size_t{32});
    QCOMPARE(order[0],std::size_t{40});
    QCOMPARE(order[1],std::size_t{41});
    QCOMPARE(order[2],std::size_t{42});
    QVERIFY(std::find(order.begin(),order.end(),43U)==order.end());
    const std::set<std::size_t> unique(order.begin(),order.end());
    QCOMPARE(unique.size(),order.size());
    QVERIFY(order==m::product_diverse_seed_order(seeds));
}
void P2RealNativeProductTest::qualityOrderReservesMultidomainAndSingleDomainSeeds() {
    namespace m=a::m10_frozen;
    const std::vector<m::ProductQualitySeed> seeds{
        {0,1U},{1,1U},{2,3U},{3,15U},{4,15U},{5,7U},{6,8U},
        {7,2U},{8,4U},{9,0U}};
    const auto selected=m::product_quality_seed_order(seeds,15U,0U,6U);
    const std::vector<std::size_t> expected{3,5,2,6,7,8};
    QVERIFY(selected==expected);
    QVERIFY(selected==m::product_quality_seed_order(seeds,15U,0U,6U));
    QVERIFY(m::product_quality_seed_order(seeds,0U,0U,6U).empty());
    const auto reduced=m::product_quality_seed_order(seeds,3U,0U,2U);
    const std::vector<std::size_t> reducedExpected{2,7};
    QVERIFY(reduced==reducedExpected);
    const std::vector<m::ProductQualitySeed> loudness{{0,1U},{1,8U},{2,8U,true}};
    const std::vector<std::size_t> preferred{2};
    QVERIFY(m::product_quality_seed_order(loudness,9U,0U,1U)==preferred);
}
void P2RealNativeProductTest::qualityOrderExploresDifferentDspFamiliesWithinSameDomain() {
    namespace m=a::m10_frozen;
    // Two same-domain alternatives are genuinely different processors.
    // Gain+P2 remains the loudness anchor; a compressor and a transient
    // shaper are not aliases of spectral dynamics.
    const std::vector<m::ProductQualitySeed> seeds{
        {0,1U,false,1U},{1,15U,true,1U|2U|16U|64U|128U},
        {2,7U,false,1U|2U|16U},{3,3U,false,1U|2U},
        {4,8U,true,64U|128U},{5,2U,false,4U},{6,2U,false,8U},
        {7,4U,false,32U},{8,15U,true,1U|4U|32U|64U|128U}};
    const auto order=m::product_quality_seed_order(seeds,15U,0U,6U);
    const std::vector<std::size_t> expected{1,2,3,4,8,6};
    QVERIFY(order==expected);
    const auto reduced=m::product_quality_seed_order(seeds,3U,0U,5U);
    QVERIFY(std::find(reduced.begin(),reduced.end(),6U)!=reduced.end());
    QVERIFY(std::find(reduced.begin(),reduced.end(),7U)==reduced.end());
}
void P2RealNativeProductTest::mixedQualityPreservesGainAndOwnedLimiterStrength() {
    namespace m=a::m10_frozen;
    const std::array<double,5> initial{0.75,0.25,1.0,0.8,0.4};
    const std::array<m::ActiveReferenceCoordinate,5> anchors{{
        {0.75,0.5,1.0},{0.25,0.5,1.0},{1.0,1.0,1.0},
        {0.8,0.5,1.0},{0.4,0.4,1.0}}};
    const std::array<unsigned,5> roles{1,0,2,0,2};
    const auto u=m::mixed_quality_seed(initial,anchors,roles,0.75,0.25);
    QVERIFY(u);
    QCOMPARE((*u)[0],0.6875);
    QCOMPARE((*u)[1],0.4375);
    QCOMPARE((*u)[2],1.0);
    QVERIFY(std::abs((*u)[3]-0.575)<1e-12);
    QCOMPARE((*u)[4],0.4);
    auto bad=roles;bad[1]=5;
    QVERIFY(!m::mixed_quality_seed(initial,anchors,bad,0.75,0.25));
    QVERIFY(!m::mixed_quality_seed(initial,anchors,roles,1.1,0.25));
    const std::array<unsigned,5> no_gain{0,0,2,0,2};
    QVERIFY(!m::mixed_quality_seed(initial,anchors,no_gain,0.75,0.25));
}
void P2RealNativeProductTest::domainStrengthPreservesAllOtherMeasuredCoordinates() {
    namespace m=a::m10_frozen;
    const std::array<double,6> initial{0.75,0.25,1.0,0.8,0.4,0.6};
    const std::array<m::ActiveReferenceCoordinate,6> anchors{{
        {0.75,0.5,1.0},{0.25,0.5,1.0},{1.0,1.0,1.0},
        {0.8,0.5,1.0},{0.4,0.5,1.0},{0.6,0.6,0.25}}};
    const std::array<unsigned,6> roles{1,0,2,3,4,0};
    const std::array<double,6> center{0.7,0.4375,0.99,0.575,0.475,0.63};
    const auto tonal=m::quality_domain_strength(initial,anchors,roles,center,0,0.5);
    QVERIFY(tonal);
    QCOMPARE((*tonal)[1],0.375);
    for(auto j:{0U,2U,3U,4U,5U})QCOMPARE((*tonal)[j],center[j]);
    const auto dyn=m::quality_domain_strength(initial,anchors,roles,*tonal,3,0.5);
    QVERIFY(dyn);
    QVERIFY(std::abs((*dyn)[3]-0.65)<1e-12);
    QCOMPARE((*dyn)[1],(*tonal)[1]);
    const auto stereo=m::quality_domain_strength(initial,anchors,roles,*dyn,4,0.5);
    QVERIFY(stereo);
    QCOMPARE((*stereo)[0],center[0]);
    QCOMPARE((*stereo)[2],center[2]);
    QVERIFY(std::abs((*stereo)[4]-0.45)<1e-12);
    QVERIFY(!m::quality_domain_strength(initial,anchors,roles,center,1,0.5));
    QVERIFY(!m::quality_domain_strength(initial,anchors,roles,center,4,1.1));
}
void P2RealNativeProductTest::lateLocalPlateauUsesMeasuredRelativeImprovement() {
    namespace m=a::m10_frozen;
    QVERIFY(m::product_local_marginal_plateau(6.0,5.995));
    QVERIFY(!m::product_local_marginal_plateau(6.0,5.98));
    QVERIFY(m::product_local_marginal_plateau(6.0,6.0));
    QVERIFY(!m::product_local_marginal_plateau(6.0,6.01));
    QVERIFY(!m::product_local_marginal_plateau(-1.0,-1.0));
}
void P2RealNativeProductTest::nativeRecoveryContractsOnlyTowardExactAnchors() {
    namespace m=a::m10_frozen;
    const std::array<double,3> initial{0.75,0.25,0.4};
    const std::array<m::ActiveReferenceCoordinate,3> anchors{{
        {0.75,0.5,1.0},{0.25,1.0,1.0},{0.4,0.4,0.25}}};
    const auto half=m::contract_native_seed(initial,anchors,0.5);
    QVERIFY(half);
    QCOMPARE((*half)[0],0.625);
    QCOMPARE((*half)[1],0.625);
    QCOMPARE((*half)[2],0.4);
    const auto quarter=m::contract_native_seed(initial,anchors,0.25);
    QVERIFY(quarter);
    QCOMPARE((*quarter)[0],0.5625);
    QCOMPARE((*quarter)[1],0.8125);
    QVERIFY(!m::contract_native_seed(initial,anchors,0.0));
    QVERIFY(!m::contract_native_seed(initial,anchors,1.0));
    auto stale=anchors;stale[0].current_u=0.5;
    QVERIFY(!m::contract_native_seed(initial,stale,0.5));
    auto neutral=anchors;
    for(auto& anchor:neutral)anchor.immutable_reference_u=anchor.current_u;
    QVERIFY(!m::contract_native_seed(initial,neutral,0.5));
}
void P2RealNativeProductTest::nativePerformanceSeparatesAttemptsAndCacheHits() {
    namespace m=a::m10_frozen;
    using K=m::EvaluationKind;
    using Clock=m::NativeSearchPerformance::Clock;
    const auto start=Clock::time_point{};
    m::NativeSearchPerformance perf;
    perf.start=start;
    const auto at=[&](std::int64_t ms){return start+std::chrono::milliseconds(ms);};
    perf.observe({K::preflight_rejected,{}},at(1));
    perf.observe({K::needs_new_attempt,{}},at(2));
    perf.observe({K::completed_cache_hit,{}},at(3));
    QCOMPARE(perf.attempted,0U);
    QCOMPARE(perf.evaluator_preflight_rejections,1U);
    QCOMPARE(perf.budget_refusals,1U);
    QCOMPARE(perf.cache_hits,1U);
    QVERIFY(!perf.last_attempt_ms);
    QVERIFY(!perf.first_admissible_ms);
    QVERIFY(perf.counts_reconciled());
    perf.observe_native_cost({m::P2NativeCostReason::real_render_or_analysis_failed,{},{},{},"diagnostic fixture"});
    perf.observe({K::attempted_failure,{}},at(9));
    QCOMPARE(perf.native_cost_reasons[2],1U);
    QVERIFY(perf.first_native_failure_details[2]=="diagnostic fixture");
    perf.observe_native_cost({m::P2NativeCostReason::m08_or_m11_safety_rejected,{},{},{},"protected second fixture"});
    QCOMPARE(perf.native_trial_diagnostics.size(),std::size_t{2});
    QVERIFY(perf.native_trial_diagnostics[0].find("diagnostic fixture")!=std::string::npos);
    QVERIFY(perf.native_trial_diagnostics[1].find("protected second fixture")!=std::string::npos);
    QCOMPARE(perf.attempted,1U);
    QCOMPARE(perf.failed,1U);
    QCOMPARE(perf.completed,0U);
    QVERIFY(perf.last_attempt_ms==9);
    QVERIFY(!perf.first_admissible_ms);
    QVERIFY(perf.counts_reconciled());
}
void P2RealNativeProductTest::nativePerformanceNeedsIndependentM16ForFirstAdmissible() {
    namespace m=a::m10_frozen;
    using K=m::EvaluationKind;
    using Clock=m::NativeSearchPerformance::Clock;
    const auto start=Clock::time_point{};
    m::NativeSearchPerformance perf;
    perf.start=start;
    const auto at=[&](std::int64_t ms){return start+std::chrono::milliseconds(ms);};
    m::MeasuredOrderKey score{0.1,0.08,0.05,1,{0x31},{0x41}};
    perf.observe({K::attempted_complete,score},at(3));
    QVERIFY(!perf.first_admissible_ms);
    QCOMPARE(perf.attempted,1U);
    QCOMPARE(perf.completed,1U);
    QVERIFY(perf.last_attempt_ms==3);
    perf.observe({K::completed_cache_hit,score},at(5));
    QCOMPARE(perf.attempted,1U);
    QCOMPARE(perf.cache_hits,1U);
    QVERIFY(perf.last_attempt_ms==3);
    QVERIFY(!perf.first_admissible_ms);
    auto prediction=std::make_shared<m::NativePredictionSnapshot>();
    score.native_prediction=prediction;
    perf.observe({K::attempted_complete,score},at(7));
    QVERIFY(!perf.first_admissible_ms);
    prediction->independent_full_m16_linear_peak=1.01;
    prediction->independent_m11_ceiling_db_tp=0.0;
    perf.observe({K::attempted_complete,score},at(9));
    QVERIFY(!perf.first_admissible_ms);
    prediction->independent_full_m16_linear_peak=0.8;
    perf.observe({K::attempted_complete,score},at(12));
    QVERIFY(perf.first_admissible_ms==12);
    perf.observe({K::attempted_complete,score},at(15));
    perf.observe({K::attempted_failure,{}},at(20));
    perf.observe({K::completed_cache_hit,score},at(25));
    m::NativeSearchPerformance noClock;
    noClock.observe({K::attempted_complete,score},at(12));
    QVERIFY(!noClock.first_admissible_ms);
    QVERIFY(!noClock.last_attempt_ms);
    noClock.start=at(15);
    noClock.observe({K::attempted_complete,score},at(12));
    QVERIFY(!noClock.first_admissible_ms);
    QVERIFY(!noClock.last_attempt_ms);
    QVERIFY(perf.first_admissible_ms==12);
    QVERIFY(perf.last_attempt_ms==20);
    QCOMPARE(perf.attempted,6U);
    QCOMPARE(perf.completed,5U);
    QCOMPARE(perf.failed,1U);
    QCOMPARE(perf.cache_hits,2U);
    QVERIFY(perf.counts_reconciled());
    perf.attempted=m::kMaxRenderAnalyzeAttempts;
    perf.completed=perf.attempted;
    perf.failed=0U;
    QVERIFY(perf.counts_reconciled());
    ++perf.attempted;
    ++perf.completed;
    QVERIFY(!perf.counts_reconciled());
    perf.attempted=1U;
    perf.completed=2U;
    QVERIFY(!perf.counts_reconciled());
}
void P2RealNativeProductTest::nativeOwnedP2PhysicalCoordinatesKeepMarginAndExportSeparate() {
    namespace m09=a::m09_frozen;
    using F=m09::NativeField;
    const auto seed=dsp::StreamingTruePeakLimiterParameters::create(-1.0,0.0,5);
    QVERIFY(seed);
    const dsp::ModuleParameterPayload payload=*seed.value();
    const std::vector<m09::NativePhysicalField> fields{
        {F::p2_ceiling_db_tp,{},-2.0},{F::p2_drive_db,{},6.0}};
    const auto updated=m09::apply_native_physical_fields(payload,fields);
    QVERIFY(updated);
    const auto* typed=std::get_if<dsp::StreamingTruePeakLimiterParameters>(&*updated);
    QVERIFY(typed);
    QCOMPARE(typed->ceiling_db_tp(),-2.0);
    QCOMPARE(typed->drive_db(),6.0);
    QCOMPARE(typed->margin_percent(),5);
    QVERIFY(m09::read_native_physical_field(*updated,F::p2_ceiling_db_tp,{})==std::optional<double>{-2.0});
    QVERIFY(m09::read_native_physical_field(*updated,F::p2_drive_db,{})==std::optional<double>{6.0});
    auto invalid=fields;invalid[0].value=0.1;
    QVERIFY(!m09::apply_native_physical_fields(payload,invalid));
    invalid=fields;invalid[1].value=24.1;
    QVERIFY(!m09::apply_native_physical_fields(payload,invalid));
    invalid=fields;invalid.push_back(fields.front());
    QVERIFY(!m09::apply_native_physical_fields(payload,invalid));
    invalid=fields;invalid[1].field=F::gain_db;
    QVERIFY(!m09::apply_native_physical_fields(payload,invalid));
    const auto export_tp=dsp::TruePeakLimiterParameters::create(-1.0);
    QVERIFY(export_tp);
    const dsp::ModuleParameterPayload export_payload=*export_tp.value();
    QVERIFY(!m09::apply_native_physical_fields(export_payload,fields));
    QVERIFY(!m09::read_native_physical_field(export_payload,F::p2_ceiling_db_tp,{}));
}
void P2RealNativeProductTest::nativeOwnedP2CoordinatePolicyMustBeExplicitAndBounded() {
    namespace m09=a::m09_frozen;
    using F=m09::NativeField;
    using T=a::m10_frozen::Transform;
    const auto seed=dsp::StreamingTruePeakLimiterParameters::create(-2.0,1.0,2);
    QVERIFY(seed);
    const dsp::ModuleParameterPayload payload=*seed.value();
    const m09::NativeP2CoordinatePolicy policy{
        {T::additive_or_linear,-6.0,0.0,{},0.25},
        {T::additive_or_linear,-12.0,12.0,0.0,1.0}};
    QVERIFY(m09::valid_native_p2_coordinate_policy(policy));
    QVERIFY(!m09::native_automatic_coordinate_rule(payload,F::p2_ceiling_db_tp,{}, {},48000));
    const auto ceiling=m09::native_automatic_coordinate_rule(payload,F::p2_ceiling_db_tp,{}, {},48000,&policy);
    const auto drive=m09::native_automatic_coordinate_rule(payload,F::p2_drive_db,{}, {},48000,&policy);
    QVERIFY(ceiling&&drive);
    QCOMPARE(ceiling->lower,-6.0);
    QCOMPARE(drive->upper,12.0);
    auto bad=policy;bad.ceiling.upper=0.1;
    QVERIFY(!m09::valid_native_p2_coordinate_policy(bad));
    bad=policy;bad.drive.reference_weight=0.0;
    QVERIFY(!m09::valid_native_p2_coordinate_policy(bad));
    bad=policy;bad.drive.fixed_reference=24.0;
    QVERIFY(!m09::valid_native_p2_coordinate_policy(bad));
    QVERIFY(!m09::native_automatic_coordinate_rule(payload,F::p2_drive_db,{}, {},48000,&bad));
}
void P2RealNativeProductTest::nativeOwnedP2RoleBuildsTwoCoordinateFinalGraph() {
    namespace m09=a::m09_frozen;
    using F=m09::NativeField;
    using T=a::m10_frozen::Transform;
    const auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    const auto registry=a::freeze_native_automatch_execution_registry(
        std::make_shared<const dsp::ModuleRegistry>(*base.value()));
    QVERIFY(registry&&*registry);
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::terminal_limiter_only;
    const auto payload=dsp::StreamingTruePeakLimiterParameters::create(-3.0,0.0,5);
    QVERIFY(payload);
    const std::vector<m09::NativeRoleSeed> roles{{
        m09::IntentRole::terminal_limiter,id("bd000000-0000-4000-8000-000000000081"),
        uuid("bd000000-0000-4000-8000-000000000082"),*payload.value()}};
    const m09::NativeP2CoordinatePolicy policy{
        {T::additive_or_linear,-6.0,0.0,{},0.25},
        {T::additive_or_linear,-12.0,12.0,0.0,1.0}};
    const std::vector<m09::NativeRoleCoordinateRequest> requests{
        {m09::IntentRole::terminal_limiter,{0x81},{0x01},F::p2_ceiling_db_tp,{},{},policy},
        {m09::IntentRole::terminal_limiter,{0x81},{0x02},F::p2_drive_db,{},{},policy}};
    const auto typed=m09::assemble_native_artistic_typed_seed(*registry,family,roles,requests,1U,48000);
    QVERIFY(typed);
    const auto inventory=m09::native_seed_inventory(*typed);
    QVERIFY(inventory);
    QCOMPARE(inventory->size(),std::size_t{2});
    const std::vector<double> changed{0.25,0.75};
    const auto decoded=m09::decode_native_typed_seed(*typed,*inventory,changed);
    QVERIFY(decoded);
    const auto* result=std::get_if<dsp::StreamingTruePeakLimiterParameters>(
        &decoded->graph.bindings.front().parameters);
    QVERIFY(result);
    QCOMPARE(result->ceiling_db_tp(),-4.5);
    QCOMPARE(result->drive_db(),6.0);
    QCOMPARE(result->margin_percent(),5);
    QVERIFY(!m09::assemble_native_artistic_typed_seed(*registry,family,roles,
        std::span<const m09::NativeRoleCoordinateRequest>{requests}.first(1),1U,48000));
    auto absent=requests;absent[0].p2_policy.reset();
    QVERIFY(!m09::assemble_native_artistic_typed_seed(*registry,family,roles,absent,1U,48000));
    auto changed_policy=requests;
    changed_policy[1].p2_policy->drive.reference_weight=0.5;
    QVERIFY(!m09::assemble_native_artistic_typed_seed(*registry,family,roles,changed_policy,1U,48000));
}
void P2RealNativeProductTest::nativeOwnedP2BankDerivesCompleteInventory() {
    namespace m09=a::m09_frozen;
    using F=m09::NativeField;
    using T=a::m10_frozen::Transform;
    const auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    const auto registry=a::freeze_native_automatch_execution_registry(
        std::make_shared<const dsp::ModuleRegistry>(*base.value()));
    QVERIFY(registry&&*registry);
    m09::NativeFamilySeedBank bank;
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::terminal_limiter_only;
    const auto payload=dsp::StreamingTruePeakLimiterParameters::create(-3.0,0.0,2);
    QVERIFY(payload);
    const m09::NativeP2CoordinatePolicy policy{
        {T::additive_or_linear,-6.0,0.0,{},0.25},
        {T::additive_or_linear,-12.0,12.0,0.0,1.0}};
    const std::vector<m09::NativeRoleCoordinateAuthority> keys{{m09::IntentRole::terminal_limiter,{0x81}}};
    QVERIFY(!m09::derive_native_family_coordinate_requests(bank,family,keys,{},48000));
    bank.owned_p2=m09::NativeOwnedP2Seed{*payload.value(),policy};
    QVERIFY(m09::valid_native_owned_p2_seed(*bank.owned_p2));
    const auto requests=m09::derive_native_family_coordinate_requests(bank,family,keys,{},48000);
    QVERIFY(requests);
    QCOMPARE(requests->size(),std::size_t{2});
    QCOMPARE((*requests)[0].field,F::p2_ceiling_db_tp);
    QCOMPARE((*requests)[1].field,F::p2_drive_db);
    QVERIFY((*requests)[0].p2_policy&&(*requests)[1].p2_policy);
    const std::vector<m09::NativeRoleAllocation> allocations{{m09::IntentRole::terminal_limiter,
        id("bd000000-0000-4000-8000-000000000091"),uuid("bd000000-0000-4000-8000-000000000092")}};
    QVERIFY(m09::build_native_family_seed(*registry,bank,family,allocations,*requests,1U,48000));
    auto altered=*requests;
    for(auto& coordinate:altered)coordinate.p2_policy->drive.reference_weight=0.5;
    QVERIFY(!m09::build_native_family_seed(*registry,bank,family,allocations,altered,1U,48000));
    bank.owned_p2->policy.ceiling.lower=-2.0;
    QVERIFY(!m09::valid_native_owned_p2_seed(*bank.owned_p2));
    QVERIFY(!m09::derive_native_family_coordinate_requests(bank,family,keys,{},48000));
}
void P2RealNativeProductTest::nativeOwnedP2OwnerAuthoritySeparatesPolicyAndProtectedSlot() {
    namespace m09=a::m09_frozen;
    using T=a::m10_frozen::Transform;
    const auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    const auto registry=a::freeze_native_automatch_execution_registry(
        std::make_shared<const dsp::ModuleRegistry>(*base.value()));
    QVERIFY(registry&&*registry);
    unsigned next_id=1U;
    m09::NativeOwnerAllocations ids([&](){
        core::Uuid::Bytes bytes{};bytes[0]=0xcf;bytes[15]=static_cast<std::uint8_t>(next_id++);
        return core::Uuid{bytes};
    });
    m09::NativeFamilySeedBank bank;
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::terminal_limiter_only;
    const auto payload=dsp::StreamingTruePeakLimiterParameters::create(-3.0,0.0,2);
    QVERIFY(payload);
    const m09::NativeP2CoordinatePolicy policy{
        {T::additive_or_linear,-6.0,0.0,{},0.25},
        {T::additive_or_linear,-12.0,12.0,0.0,1.0}};
    bank.owned_p2=m09::NativeOwnedP2Seed{*payload.value(),policy};
    const auto first=m09::resolve_native_owner_family(bank,family,ids,**registry,{0x33},{0x32},false);
    QCOMPARE(first.disposition,m09::NativeDomainDisposition::legal);
    QCOMPARE(first.allocations.size(),std::size_t{1});
    auto changed=bank;changed.owned_p2->policy.drive.reference_weight=0.5;
    const auto second=m09::resolve_native_owner_family(changed,family,ids,**registry,{0x33},{0x32},false);
    QCOMPARE(second.disposition,m09::NativeDomainDisposition::legal);
    QVERIFY(first.identity.semantic_tuple==second.identity.semantic_tuple);
    QVERIFY(first.identity.dependency_tuple!=second.identity.dependency_tuple);
    QCOMPARE(first.allocations.front().instance,second.allocations.front().instance);
    const auto protected_slot=m09::resolve_native_owner_family(bank,family,ids,**registry,{0x33},{0x32},true,true);
    QCOMPARE(protected_slot.disposition,m09::NativeDomainDisposition::not_applicable);
    QVERIFY(protected_slot.allocations.empty());
}
void P2RealNativeProductTest::nativeOwnedP2PolicyCannotEnterWorkerWithInvalidBounds() {
    namespace m09=a::m09_frozen;
    using T=a::m10_frozen::Transform;
    const auto payload=dsp::StreamingTruePeakLimiterParameters::create(-3.0,0.0,5);
    QVERIFY(payload);
    a::NativeQtSearchPolicy policy;
    QVERIFY(!policy.owned_p2);
    policy.owned_p2=m09::NativeOwnedP2Seed{*payload.value(),
        {{T::additive_or_linear,-6.0,0.0,{},0.25},
         {T::additive_or_linear,-12.0,12.0,0.0,1.0}}};
    QVERIFY(m09::valid_native_owned_p2_seed(*policy.owned_p2));
    policy.owned_p2->policy.ceiling.lower=-13.0;
    QVERIFY(!m09::valid_native_owned_p2_seed(*policy.owned_p2));
}
void P2RealNativeProductTest::nativeOwnedP2DefaultPolicyIsBoundedAndIndependent() {
    namespace m09=a::m09_frozen;
    for(double limit:{0.0,-1.0,-6.0,-12.0,-15.0}) {
        const auto seed=m09::default_native_owned_p2_seed(limit);
        QVERIFY(seed);
        QVERIFY(m09::valid_native_owned_p2_seed(*seed));
        QCOMPARE(seed->payload.ceiling_db_tp(),std::clamp(limit,-12.0,0.0));
        QCOMPARE(seed->payload.drive_db(),0.0);
        QCOMPARE(seed->payload.margin_percent(),5);
        QCOMPARE(seed->policy.ceiling.lower,-12.0);
        QCOMPARE(seed->policy.ceiling.upper,0.0);
        QCOMPARE(seed->policy.drive.lower,-24.0);
        QCOMPARE(seed->policy.drive.upper,24.0);
        QVERIFY(seed->policy.ceiling.fixed_reference==std::optional<double>{seed->payload.ceiling_db_tp()});
        QVERIFY(seed->policy.drive.fixed_reference==std::optional<double>{0.0});
    }
    QVERIFY(!m09::default_native_owned_p2_seed(0.1));
    QVERIFY(!m09::default_native_owned_p2_seed(std::numeric_limits<double>::quiet_NaN()));
}
void P2RealNativeProductTest::nativeDefinitionPolicyAndGradesAreExact() {
    namespace native=a::m05m06_real;
    namespace m10=a::m10_frozen;
    m10::NativeDefinitionPolicy policy;
    policy.exact_current_registry_and_phase6_policy_attested=true;
    policy.exact_density_floor=1e-12;
    for(std::size_t i=0;i<policy.records.size();++i) {
        const auto& binding=a::m07_frozen::kBindings[i];
        policy.records[i]={std::string(binding.binding_id),std::string(binding.source_feature_id),
            "fixture-only-"+std::to_string(i)};
    }
    policy.records[9].exact_dependency=policy.records[8].exact_dependency;
    QVERIFY(m10::valid_native_definition_policy(policy));
    auto changed=policy;
    changed.records[0].source_feature_id=std::string(a::m07_frozen::kBindings[0].exclusive_fallback_feature_id);
    QVERIFY(!m10::valid_native_definition_policy(changed));
    changed=policy;changed.records[4].exact_dependency.clear();
    QVERIFY(!m10::valid_native_definition_policy(changed));
    for(const auto rate:std::array<std::int64_t,6>{44100,48000,88200,96000,176400,192000}) {
        native::SourceReadings source;
        source.owner={"duration-fixture",1U,true};
        source.sample_rate_hz=rate;source.scope_frame_count=12*rate;source.channels=2U;
        const auto low=native::native_full_source_duration_grade(source,rate-1U);
        QVERIFY(low&&!low->stereo&&!low->spectrum&&!low->transient&&!low->integrated_and_macro);
        const auto tonal=native::native_full_source_duration_grade(source,2*rate);
        QVERIFY(tonal&&tonal->stereo&&tonal->spectrum&&!tonal->transient&&!tonal->integrated_and_macro);
        const auto all=native::native_full_source_duration_grade(source,10*rate);
        QVERIFY(all&&all->stereo&&all->spectrum&&all->transient&&all->integrated_and_macro);
        source.channels=1U;
        const auto mono=native::native_full_source_duration_grade(source,10*rate);
        QVERIFY(mono&&!mono->stereo&&mono->spectrum);
        QVERIFY(!native::native_full_source_duration_grade(source,13*rate));
    }
}
void P2RealNativeProductTest::nativeSeedGeometryRejectsSubstitutedStereoGrid() {
    namespace m09=a::m09_frozen;
    for(const auto rate:std::array<std::uint32_t,6>{44100,48000,88200,96000,176400,192000}) {
        for(const int denominator:{3,12}) {
            const auto grid=analysis::native_tonal_fractional_grid(rate,denominator);
            std::vector<a::m05m06_real::NativeFrameBand> bands;
            std::vector<int> indices;
            for(const auto& band:grid) {
                if(!band.fully_supported)continue;
                bands.push_back({band.band_index,band.low_hz,band.high_hz});
                indices.push_back(band.band_index);
            }
            const auto matched=m09::match_exact_native_stereo_grid(bands,indices,rate,denominator);
            QVERIFY(matched);
            QCOMPARE(matched->size(),bands.size());
            QVERIFY(!m09::match_exact_native_stereo_grid(bands,indices,rate,denominator==3?12:3));
            auto wrong=bands;wrong.front().high_hz+=0.01;
            QVERIFY(!m09::match_exact_native_stereo_grid(wrong,indices,rate,denominator));
        }
    }
}
void P2RealNativeProductTest::nativeBroadbandCommonProfileAtSixRates_data() {
    QTest::addColumn<int>("sampleRate");
    for(const auto fs:std::array<int,6>{44100,48000,88200,96000,176400,192000}) {
        const auto label=std::to_string(fs);
        QTest::newRow(label.c_str())<<fs;
    }
}
void P2RealNativeProductTest::nativeBroadbandCommonProfileAtSixRates() {
    QFETCH(int,sampleRate);
    const auto rate=core::SampleRate::create(sampleRate);
    QVERIFY(rate);
    const auto fmt=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::MONO_C);
    const auto frames=core::FrameCount::create(static_cast<std::int64_t>(sampleRate)*3);
    QVERIFY(fmt&&frames);
    auto pcm=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(pcm);
    const auto channel=pcm.value()->mutable_view().channel(0);
    QVERIFY(channel);
    std::uint32_t rng=UINT32_C(0x4d595df4);
    for(std::size_t i=0;i<channel.value()->size();++i) {
        rng^=rng<<13U;rng^=rng>>17U;rng^=rng<<5U;
        const double t=static_cast<double>(i)/static_cast<double>(sampleRate);
        const double noise=2.0*static_cast<double>(rng)/4294967295.0-1.0;
        (*channel.value())[i]=0.08*noise+0.10*std::sin(2.0*std::numbers::pi*55.0*t);
    }
    // A 44.1 kHz reference limits all comparisons to the same exact
    // common frequency interval, regardless of source sample rate.
    const auto spec=a::build_current_native_common_analysis_spec(
        static_cast<std::uint32_t>(sampleRate),44100U,true);
    QVERIFY(spec);
    const auto observed=a::measure_real_full_owned_pcm_native_once(*pcm.value(),spec->prepared);
    QVERIFY2(observed,observed?"":observed.error()->message().c_str());
    QVERIFY(observed.value()->exact_full_resource_m16);
    const auto standalone=analysis::measure_true_peak_full_resource(*pcm.value());
    QVERIFY(standalone);
    QCOMPARE(observed.value()->exact_full_resource_m16->global_linear_peak(),
        standalone.value()->global_linear_peak());
    QCOMPARE(observed.value()->tonal.sample_rate_hz,static_cast<std::int64_t>(sampleRate));
    QVERIFY(observed.value()->tonal.selected_spectral_windows>0U);
    std::size_t configured=0,eligible=0;
    for(const auto& band:observed.value()->tonal.primary_bands_1_12) {
        const bool common=band.fully_supported&&band.low_hz>=spec->common.low_hz&&
            band.high_hz<=spec->common.high_hz;
        if(common)++configured;
        if(band.normalized_fraction.value) {
            QVERIFY(common);
            QVERIFY(std::isfinite(*band.normalized_fraction.value));
            QVERIFY(*band.normalized_fraction.value>=1e-12);
            ++eligible;
        }
    }
    QCOMPARE(configured,spec->prepared.spectral_bands.size());
    QVERIFY(configured>0U);
    QVERIFY(5U*eligible>=4U*configured);
}
void P2RealNativeProductTest::nativeFullPcmZeroSideIsNotAWidthFloor_data() {
    nativeBroadbandCommonProfileAtSixRates_data();
}
void P2RealNativeProductTest::nativeFullPcmZeroSideIsNotAWidthFloor() {
    QFETCH(int,sampleRate);
    const auto fs=core::SampleRate::create(sampleRate);
    QVERIFY(fs);
    const auto fmt=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::STEREO_LR);
    const auto frames=core::FrameCount::create(static_cast<std::int64_t>(sampleRate)*2);
    QVERIFY(fmt&&frames);
    auto pcm=audio::AudioBuffer::create(*fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(pcm);
    auto l=pcm.value()->mutable_view().channel(0),r=pcm.value()->mutable_view().channel(1);
    QVERIFY(l&&r);
    for(std::size_t i=0;i<l.value()->size();++i) {
        const double v=0.2*std::sin(2.0*std::numbers::pi*55.0*static_cast<double>(i)/static_cast<double>(sampleRate));
        (*l.value())[i]=v;(*r.value())[i]=v;
    }
    QVERIFY(a::actual_full_pcm_has_exact_zero_side(pcm.value()->view()));
    const auto rate=static_cast<std::uint32_t>(sampleRate);
    auto spec=a::build_current_native_common_analysis_spec(rate,rate,true);
    QVERIFY(spec);
    const auto observed=a::measure_real_full_owned_pcm_native_once(*pcm.value(),spec->prepared);
    QVERIFY(observed);
    QVERIFY(observed.value()->s03_s06.low_end_width[0].actual_zero_side_endpoint);
    QVERIFY(observed.value()->s03_s06.low_end_width[0].raw_ratio_or_rho==0.0);
    (*r.value())[1000]+=1e-12;
    QVERIFY(!a::actual_full_pcm_has_exact_zero_side(pcm.value()->view()));
}
void P2RealNativeProductTest::nativeAutomaticGainSearchMeasuresRealOwnedPcm_data() {
    QTest::addColumn<bool>("productV2");
    QTest::newRow("frozen")<<false;
    QTest::newRow("recovery-v2")<<true;
}
void P2RealNativeProductTest::nativeAutomaticGainSearchMeasuresRealOwnedPcm() {
    QFETCH(bool,productV2);
    namespace m09=a::m09_frozen;
    namespace m10=a::m10_frozen;
    const auto fs=core::SampleRate::create(48000);
    const auto format=audio::AudioFormat::create(*fs.value(),audio::ChannelLayout::MONO_C);
    const auto frames=core::FrameCount::create(48000*12);
    const auto block=core::FrameCount::create(4096);
    QVERIFY(format&&frames&&block);
    auto source=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    auto gold=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(source&&gold);
    auto s=source.value()->mutable_view().channel(0),g=gold.value()->mutable_view().channel(0);
    QVERIFY(s&&g);
    for(std::size_t i=0;i<s.value()->size();++i) {
        const double t=static_cast<double>(i)/48000.0;
        const double envelope=0.7+0.3*std::sin(2.0*std::numbers::pi*0.8*t);
        const double v=envelope*(0.12*std::sin(2.0*std::numbers::pi*55.0*t)
            +0.08*std::sin(2.0*std::numbers::pi*440.0*t)
            +0.04*std::sin(2.0*std::numbers::pi*2200.0*t));
        (*s.value())[i]=v;(*g.value())[i]=v*std::pow(10.0,2.0/20.0);
    }
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    const auto manual=dsp::ProcessingChain::create(*registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    const auto request=render::RenderRequest::create(source.value()->view(),
        source.value()->view().absolute_range(),*manual.value(),{},*block.value());
    QVERIFY(request);
    auto rendered=render::render_preview(*request.value(),*registry);
    QVERIFY(rendered);
    auto prepared=std::make_shared<const render::RenderResult>(std::move(*rendered.value()));
    const a::OfflineProductOwnerStamp stamp{21U,22U,23U,"fixture","gain-source","fixture","gain-reference"};
    const auto spec=a::build_current_native_common_analysis_spec(48000,48000,true);
    QVERIFY(spec);
    const auto pair=a::measure_original_prepared_reference_native_once(prepared->buffer(),
        a::native_product_original_identity(stamp,a::OriginalProductRole::prepared),spec->prepared,
        *gold.value(),a::native_product_original_identity(stamp,a::OriginalProductRole::reference),
        spec->reference,spec->common,1e-12,true,true,true);
    QVERIFY(pair);
    m10::NativeDefinitionPolicy definitions;
    definitions.exact_density_floor=1e-12;
    definitions.exact_current_registry_and_phase6_policy_attested=true;
    for(std::size_t i=0;i<definitions.records.size();++i) {
        const auto& b=a::m07_frozen::kBindings[i];
        definitions.records[i]={std::string(b.binding_id),std::string(b.source_feature_id),
            "gain-test-definition-"+std::to_string(i)};
    }
    definitions.records[9].exact_dependency=definitions.records[8].exact_dependency;
    const m10::P2NativeProductWorkerScope owners{stamp,prepared,registry,*manual.value(),{},*block.value(),true};
    m10::AuthoritativeCostInput constraints;
    // Test owner attests the frozen policy. Actual candidate features,
    // M16, protection and scores must still be produced by the worker.
    constraints.optimization_target_equals_desired_attested=true;
    constraints.exact_m05_m06_source_and_m07_dependency_current=true;
    constraints.m11_fixed_and_protected_snapshot_current=true;
    constraints.fresh_candidate_render_and_analysis_current=true;
    constraints.hard_m11_and_independent_safety_preflight_passed=true;
    constraints.m11_full_k_dependency_and_order_attested=true;
    a::NativeAutoMatchWorkerInputs input{owners,*pair.value(),spec->prepared,"gain-real-generation",
        {0x71,0x72},"gain-real-fixed",1U,{1.0,{1.0,1.0,1.0,1.0},1U},
        {false,false,false,true},0.0,true,true,false,false,{},constraints};
    input.product_recovery_v2=productV2;
    unsigned next=1U;
    const auto allocate=[&](){
        core::Uuid::Bytes bytes{};bytes[0]=0xd2;bytes[15]=static_cast<std::uint8_t>(next++);
        return core::Uuid{bytes};
    };
    const auto result=a::run_native_automatch_with_owner_allocations(input,definitions,allocate,{}, {0x73});
    QVERIFY2(result.fixed.has_value(),"independent Fixed native 27-slot admission failed");
    QCOMPARE(result.fixed->measured_fixed.size(),std::size_t{27});
    QVERIFY2(result.search.status==m09::NativeProductSearchStatus::measured_candidate,
        "real automatic Gain search did not produce a measured winner");
    QVERIFY(result.search.winning_graph&&result.search.refinement);
    const auto& graph=result.search.winning_graph->graph;
    QCOMPARE(graph.bindings.size(),std::size_t{1});
    const auto* gain=std::get_if<dsp::GainParameters>(&graph.bindings.front().parameters);
    QVERIFY(gain);
    QVERIFY(std::abs(gain->gain_db()-2.0)<0.5);
    const auto& winner=result.search.refinement->candidate_refinements[
        *result.search.refinement->winning_refinement_index].numerical.winner;
    QVERIFY(winner.native_prediction);
    QVERIFY(winner.native_prediction->independent_full_m16_linear_peak);
    QVERIFY(winner.native_prediction->independent_m11_ceiling_db_tp);
    QCOMPARE(*winner.native_prediction->independent_m11_ceiling_db_tp,0.0);
    QVERIFY(m10::check_actual_p2_m16_linear_peak(*winner.native_prediction->independent_full_m16_linear_peak,
        *winner.native_prediction->independent_m11_ceiling_db_tp).passes());
    QCOMPARE(winner.native_prediction->exact_candidate_ticket,result.search.winning_graph->exact_ticket);
    QVERIFY(!result.authorizes_product_publication());
    // M12 consumes the actual winning typed graph, not a second
    // caller-selected set of parameters. A stage is not a receipt.
    namespace m12=a::m12_frozen;
    const m12::AcceptedPlanAndOwner accepted{
        uuid("bd000000-0000-4000-8000-000000000101"),
        uuid("bd000000-0000-4000-8000-000000000102"),
        "fixture-plan","fixture-m10","fixture-m11","fixture-scope",
        1U,true,true,true,false};
    const auto stage=m12::stage_current_native_search_winner(
        accepted,result.search,owners,input.exact_generation);
    QVERIFY(stage);
    QCOMPARE(stage.value()->exact_bindings.size(),graph.bindings.size());
    QVERIFY(stage.value()->exact_bindings==graph.bindings);
    QVERIFY(!stage.value()->authorizes_project_mutation());
    auto stale=accepted;
    ++stale.exact_accepted_plan_revision;
    QVERIFY(!m12::stage_current_native_search_winner(
        stale,result.search,owners,input.exact_generation));
    QVERIFY(!m12::stage_current_native_search_winner(
        accepted,result.search,owners,"stale-generation"));
    QCOMPARE(result.owned_p2_counts.attempted,0U);
    QVERIFY(result.performance.first_admissible_ms);
    QVERIFY(result.performance.last_attempt_ms);
    QVERIFY(*result.performance.last_attempt_ms>=*result.performance.first_admissible_ms);
    QVERIFY(result.performance.counts_reconciled());
    QCOMPARE(result.performance.attempted,result.search.refinement->total_attempted);
    std::uint32_t scored=0U;
    for(auto count:result.performance.native_cost_reasons)scored+=count;
    QCOMPARE(scored,result.performance.attempted);
    if(productV2) {
        QVERIFY(result.performance.product_recovery_v2);
        QVERIFY(result.performance.attempted<=60U);
        QVERIFY(result.performance.recovery_admitted>0U);
        return;
    }

    // The ordinary Product execution registry must now admit P2 in
    // the same real 27-slot search (no special direct-render test path).
    const auto native_registry=a::freeze_native_automatch_execution_registry(registry);
    QVERIFY(native_registry&&*native_registry);
    const m10::P2NativeProductWorkerScope native_owners{
        stamp,prepared,*native_registry,*manual.value(),{},*block.value(),true};
    a::NativeAutoMatchWorkerInputs native_input{native_owners,*pair.value(),spec->prepared,
        "p2-real-generation",{0x74,0x75},"p2-real-fixed",1U,{1.0,{1.0,1.0,1.0,1.0},1U},
        {false,false,false,true},0.0,true,true,false,false,{},constraints};
    const auto native_result=a::run_native_automatch_with_owner_allocations(
        native_input,definitions,allocate,{}, {0x76});
    QVERIFY(native_result.fixed);
    QVERIFY(native_result.search.refinement);
    qInfo("native fixture 12s: fixed=%lld ms seeds=%lld ms search=%lld ms; attempts=%u P2=%u exact-prefix=%u pre-P2=%u",
        static_cast<long long>(native_result.timing.fixed_ms),static_cast<long long>(native_result.timing.seed_ms),
        static_cast<long long>(native_result.timing.search_ms),native_result.search.refinement->total_attempted,
        native_result.owned_p2_counts.attempted,native_result.exact_fixed_prefix_uses,
        native_result.exact_owned_pre_p2_prefix_uses);
    QVERIFY2(native_result.owned_p2_counts.attempted>=2U,
        "owned P2 alternatives never reached the genuine M10 evaluator");
    QVERIFY2(native_result.owned_p2_counts.complete>=1U,
        "no owned P2 alternative completed the real 27-slot and M11 scorer");
    QVERIFY(native_result.owned_p2_counts.complete<=native_result.owned_p2_counts.attempted);
    QVERIFY(native_result.owned_p2_counts.attempted<=native_result.search.refinement->total_attempted);
    QVERIFY(native_result.performance.first_admissible_ms);
    QVERIFY(native_result.performance.counts_reconciled());
    QCOMPARE(native_result.performance.attempted,native_result.search.refinement->total_attempted);
    QVERIFY(native_result.owned_p2_counts.attempted<=native_result.performance.attempted);
    QVERIFY(native_result.owned_p2_counts.complete<=native_result.performance.completed);
    QVERIFY(native_result.owned_p2_counts.cache_hits<=native_result.performance.cache_hits);
    QVERIFY(native_result.search.winning_graph);
    QVERIFY(m12::stage_current_native_search_winner(accepted,native_result.search,native_owners,
        native_input.exact_generation));
}
void P2RealNativeProductTest::nativeOfflineRegistryKeepsLiveManualAuthority() {
    const auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    const auto live=std::make_shared<const dsp::ModuleRegistry>(*base.value());
    const auto extended=a::freeze_native_automatch_execution_registry(live);
    QVERIFY(extended&&*extended);
    QVERIFY((*extended)->has_factory("rgsml.dsp.dynamic-eq"));
    QVERIFY((*extended)->has_factory("rgsml.dsp.transient-shaper"));
    QVERIFY(!live->has_factory("rgsml.dsp.dynamic-eq"));
    QVERIFY(!live->has_factory("rgsml.dsp.transient-shaper"));
    QVERIFY((*extended)->has_factory("rgsml.dsp.streaming-true-peak-limiter"));
    QVERIFY(!live->has_factory("rgsml.dsp.streaming-true-peak-limiter"));
    const auto p2_descriptor=(*extended)->find_descriptor("rgsml.dsp.streaming-true-peak-limiter");
    QVERIFY(p2_descriptor);
    QVERIFY(p2_descriptor.value()->get().must_be_last());
    QVERIFY(!p2_descriptor.value()->get().duplicable());
    const auto segments=p2_descriptor.value()->get().allowed_segments();
    QVERIFY(std::find(segments.begin(),segments.end(),dsp::ChainSegment::REF_LINKED)!=segments.end());
    const auto manual_preview=dsp::ModuleRegistry::with_streaming_true_peak_preview(*base.value());
    QVERIFY(manual_preview);
    const auto manual_live=std::make_shared<const dsp::ModuleRegistry>(*manual_preview.value());
    const auto extended_manual=a::freeze_native_automatch_execution_registry(manual_live);
    QVERIFY(extended_manual&&*extended_manual);
    const auto live_descriptor=manual_live->find_descriptor("rgsml.dsp.streaming-true-peak-limiter");
    QVERIFY(live_descriptor);
    QCOMPARE(live_descriptor.value()->get().allowed_segments().size(),std::size_t{1});
    const auto extended_descriptor=(*extended_manual)->find_descriptor("rgsml.dsp.streaming-true-peak-limiter");
    QVERIFY(extended_descriptor);
    QCOMPARE(extended_descriptor.value()->get(),p2_descriptor.value()->get());
    const auto reused=a::freeze_native_automatch_execution_registry(*extended);
    QVERIFY(reused&&*reused==*extended);
    QVERIFY(!a::freeze_native_automatch_execution_registry({}));
    static_assert(std::is_pointer_v<decltype(&a::capture_native_qt_search_on_owner)>);
    static_assert(std::is_pointer_v<decltype(&a::native_qt_search_still_current_on_owner)>);
    static_assert(std::is_pointer_v<decltype(&a::run_native_qt_search_worker)>);
}
void P2RealNativeProductTest::nativeCommonAnalysisSpecUsesAllRatePairs() {
    const std::array<std::uint32_t,6> rates{44100,48000,88200,96000,176400,192000};
    for(const auto p:rates)for(const auto g:rates) {
        const auto spec=a::build_current_native_common_analysis_spec(p,g,true);
        QVERIFY(spec);
        QCOMPARE(spec->prepared.exact_m20_fft_size,analysis::native_tonal_frame_geometry(p)->fft);
        QCOMPARE(spec->reference.exact_m20_fft_size,analysis::native_tonal_frame_geometry(g)->fft);
        QVERIFY(spec->prepared.spectral_bands==spec->reference.spectral_bands);
        QVERIFY(spec->prepared.stereo_bands==spec->reference.stereo_bands);
        QVERIFY(spec->prepared.derive_own_m19_temporal_gate);
        QVERIFY(spec->reference.derive_own_m19_temporal_gate);
        const auto expected=a::m05m06_real::original_native_common_tonal_bandwidth(p,g);
        QVERIFY(expected);
        QCOMPARE(spec->common.low_hz,expected->low_hz);
        QCOMPARE(spec->common.high_hz,expected->high_hz);
        for(const auto& band:spec->prepared.spectral_bands) {
            QVERIFY(band.low_hz>=spec->common.low_hz);
            QVERIFY(band.high_hz<=spec->common.high_hz);
        }
    }
    QVERIFY(!a::build_current_native_common_analysis_spec(48000,48000,false));
    QVERIFY(!a::build_current_native_common_analysis_spec(32000,48000,true));
}
void P2RealNativeProductTest::nativeM20MetadataUsesSixRateGeometry() {
    for(const auto fs:std::array<std::uint32_t,6>{44100,48000,88200,96000,176400,192000}) {
        const auto frame=analysis::native_tonal_frame_geometry(fs);
        const auto bandwidth=analysis::native_tonal_measurement_bandwidth(fs);
        QVERIFY(frame&&bandwidth);
        QVERIFY(frame->window>0U&&frame->fft>=frame->window&&frame->hop>0U);
        QCOMPARE(bandwidth->low_hz,20.0);
        QCOMPARE(bandwidth->high_hz,fs==44100U?19845.0:20000.0);
        for(const int denominator:{3,12}) {
            const auto grid=analysis::native_tonal_fractional_grid(fs,denominator);
            QVERIFY(!grid.empty());
            for(const auto& band:grid) {
                QVERIFY(band.low_hz<band.center_hz&&band.center_hz<band.high_hz);
                QVERIFY(band.high_hz>bandwidth->low_hz&&band.low_hz<bandwidth->high_hz);
                QCOMPARE(band.fully_supported,band.low_hz>=bandwidth->low_hz&&
                         band.high_hz<=bandwidth->high_hz);
                QVERIFY(!band.normalized_fraction.value);
                QCOMPARE(band.normalized_fraction.state,
                    analysis::TonalStereoMetricState::UNAVAILABLE_AUTHORITATIVE_SUPPORT);
            }
        }
        QVERIFY(analysis::native_tonal_fractional_grid(fs,6).empty());
    }
    QVERIFY(!analysis::native_tonal_frame_geometry(32000));
    QVERIFY(!analysis::native_tonal_measurement_bandwidth(32000));
    QVERIFY(analysis::native_tonal_fractional_grid(32000,12).empty());
}
void P2RealNativeProductTest::nativeProductPairMetadataKeepsIndependentRates() {
    namespace real=a::m05m06_real;
    constexpr std::array<std::uint32_t,6> rates{44100,48000,88200,96000,176400,192000};
    for(const auto p:rates)for(const auto g:rates) {
        const auto common=real::original_native_common_tonal_bandwidth(p,g);
        QVERIFY(common);
        QCOMPARE(common->low_hz,20.0);
        QCOMPARE(common->high_hz,(p==44100U||g==44100U)?19845.0:20000.0);
        QVERIFY(real::native_common_contains(*common,{20.0,18000.0}));
        QVERIFY(!real::native_common_contains(*common,{20.0,common->high_hz+1.0}));
        QVERIFY(!real::native_common_contains(*common,{21.0,20.0}));
        QVERIFY(!real::native_common_contains(*common,{20.0,
                 std::numeric_limits<double>::quiet_NaN()}));
        a::ProductNativeOnePassSpec ps,gs;
        QVERIFY(a::bind_product_native_fft_metadata(ps,p));
        QVERIFY(a::bind_product_native_fft_metadata(gs,g));
        QCOMPARE(ps.exact_m20_fft_size,analysis::native_tonal_frame_geometry(p)->fft);
        QCOMPARE(gs.exact_m20_fft_size,analysis::native_tonal_frame_geometry(g)->fft);
        QVERIFY(!ps.current_full_phase6_source_and_grid);
        QVERIFY(ps.spectral_bands.empty());
        ps.exact_m20_fft_size=1U;
        QVERIFY(!a::bind_product_native_fft_metadata(ps,p));
        QCOMPARE(ps.exact_m20_fft_size,std::uint64_t{1});
    }
    QVERIFY(!real::original_native_common_tonal_bandwidth(48000,32000));
    a::ProductNativeOnePassSpec invalid;
    QVERIFY(!a::bind_product_native_fft_metadata(invalid,32000));
}
void P2RealNativeProductTest::nativeAutomaticPayloadsRespectFixedTopologyAndBounds() {
    namespace m09=a::m09_frozen;
    using F=m09::NativeField;
    const auto gain=dsp::GainParameters::create(0.0);
    const auto transient=dsp::TransientShaperParameters::create(0.5,-0.5);
    const auto stereo=dsp::StereoMsParameters::create_default();
    const auto compressor=dsp::CompressorParameters::create_default();
    QVERIFY(gain&&transient&&stereo&&compressor);
    const auto apply=[](const dsp::ModuleParameterPayload& p,
                         std::vector<m09::NativePhysicalField> fields){
        return m09::apply_native_physical_fields(p,fields);
    };
    auto moved=apply(*gain.value(),{{F::gain_db,{},2.0}});
    QVERIFY(moved);
    QCOMPARE(std::get<dsp::GainParameters>(*moved).gain_db(),2.0);
    QVERIFY(!apply(*gain.value(),{{F::gain_db,{},6.1}}));
    QVERIFY(!apply(*gain.value(),{{F::gain_db,{},1.0},{F::gain_db,{},2.0}}));
    moved=apply(*transient.value(),{{F::attack_amount_db,{},2.0},{F::sustain_amount_db,{},-1.0}});
    QVERIFY(moved);
    QCOMPARE(std::get<dsp::TransientShaperParameters>(*moved).attack_amount_db(),2.0);
    QCOMPARE(std::get<dsp::TransientShaperParameters>(*moved).sustain_amount_db(),-1.0);
    QVERIFY(!apply(*transient.value(),{{F::attack_ms,{},3.0}}));
    QVERIFY(!apply(*stereo.value(),{{F::low_width_percent,{},50.0}}));
    moved=apply(*stereo.value(),{{F::side_gain_db,{},1.5}});
    QVERIFY(moved);
    QCOMPARE(std::get<dsp::StereoMsParameters>(*moved).side_gain_db(),1.5);
    QVERIFY(!apply(*stereo.value(),{{F::side_gain_db,{},2.0}}));
    moved=apply(*compressor.value(),{{F::ratio,{},1.5},{F::attack_ms,{},12.0}});
    QVERIFY(moved);
    QCOMPARE(std::get<dsp::CompressorParameters>(*moved).ratio(),1.5);
    QCOMPARE(std::get<dsp::CompressorParameters>(*moved).makeup_gain_db(),0.0);
    QVERIFY(!apply(*compressor.value(),{{F::ratio,{},2.1}}));
    QVERIFY(!apply(*compressor.value(),{{F::makeup_gain_db,{},1.0}}));

    const auto band_id=uuid("bd000000-0000-4000-8000-000000000011");
    const auto eqband=dsp::EqBandParameters::create(band_id,true,dsp::EqFilterType::BELL,
        dsp::EqRouting::SIDE,dsp::BellPayload{1000.0,0.0,0.707});
    QVERIFY(eqband);
    const auto eq=dsp::ParametricEqParameters::create({*eqband.value()});
    QVERIFY(eq);
    moved=apply(*eq.value(),{{F::frequency_hz,band_id,1200.0},{F::gain_db,band_id,-1.5}});
    QVERIFY(moved);
    const auto& actual_band=std::get<dsp::ParametricEqParameters>(*moved).bands().front();
    QCOMPARE(actual_band.band_id(),band_id);
    QCOMPARE(actual_band.routing(),dsp::EqRouting::SIDE);
    QCOMPARE(std::get<dsp::BellPayload>(actual_band.payload()).frequency_hz,1200.0);
    QVERIFY(!apply(*eq.value(),{{F::gain_db,band_id,2.0}}));
    QVERIFY(!apply(*eq.value(),{{F::shelf_slope,band_id,0.5}}));
    dsp::DynamicEqBandSpec spec;
    spec.band_id=band_id;
    spec.control.range_db=-1.0;
    const auto dynamic_band=dsp::DynamicEqBandParameters::create(spec);
    QVERIFY(dynamic_band);
    const auto dynamic=dsp::DynamicEqParameters::create({*dynamic_band.value()});
    QVERIFY(dynamic);
    moved=apply(*dynamic.value(),{{F::range_db,band_id,-2.0},{F::threshold_dbfs,band_id,-30.0}});
    QVERIFY(moved);
    QCOMPARE(std::get<dsp::DynamicEqParameters>(*moved).bands().front().spec().control.range_db,-2.0);
    QVERIFY(!apply(*dynamic.value(),{{F::range_db,band_id,1.0}}));
    QVERIFY(!apply(*dynamic.value(),{{F::base_gain_db,band_id,1.0}}));
    QVERIFY(!m09::native_automatic_coordinate_rule(*dynamic.value(),F::knee_db,band_id,{},48000));
    QVERIFY(!m09::native_automatic_coordinate_rule(*dynamic.value(),F::look_ahead_ms,{}, {},48000));
}
void P2RealNativeProductTest::nativeEqPrefixesPreserveStoredOrder() {
    namespace m09=a::m09_frozen;
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    const std::array<m09::NativeEqFitCell,2> active{{{100.0,3.0,0.5},{8000.0,-3.0,0.5}}};
    const std::array<m09::NativeEqAtom,2> dictionary{{
        {uuid("bd000000-0000-4000-8000-000000000034"),m09::AtomFilter::bell,8000.0,1.0},
        {uuid("bd000000-0000-4000-8000-000000000035"),m09::AtomFilter::bell,100.0,1.0}}};
    const auto prefixes=m09::fit_native_eq_prefixes(active,dictionary,*rate.value(),false,0.01);
    QCOMPARE(prefixes.size(),std::size_t{2});
    QCOMPARE(prefixes.back().payload.bands().size(),std::size_t{2});
    QCOMPARE(std::get<dsp::BellPayload>(prefixes.back().payload.bands().front().payload()).frequency_hz,100.0);
    QCOMPARE(std::get<dsp::BellPayload>(prefixes.back().payload.bands().back().payload()).frequency_hz,8000.0);
    auto duplicate=dictionary;
    duplicate[1].band_id=duplicate[0].band_id;
    QVERIFY(m09::fit_native_eq_prefixes(active,duplicate,*rate.value(),false,0.01).empty());
}
void P2RealNativeProductTest::nativeDynamicClustersUseRetainedEnergyAndC01Parameters() {
    namespace m09=a::m09_frozen;
    std::vector<m09::SpectralSeedCell> cells;
    for(int i=0;i<7;++i) {
        const double lo=100.0+10.0*i;
        cells.push_back({i!=3,true,true,true,lo+5.0,lo,lo+10.0,
            i<3?3.0:-1.0,0.5,1.0,i<3?2.0:-1.0,0.5});
    }
    const auto ranked=m09::rank_native_spectral_clusters(cells);
    QCOMPARE(ranked.size(),std::size_t{2});
    QCOMPARE(ranked.front().first,std::size_t{0});
    QCOMPARE(ranked.back().first,std::size_t{4});
    a::NativeSpectralSeedCarrier carrier;
    for(int i=0;i<7;++i)carrier.grid.push_back({i,100.0+10.0*i,110.0+10.0*i});
    carrier.ordinals={0,1,2,3};
    carrier.energy.assign(4,std::vector<std::optional<double>>(7,0.01));
    carrier.energy.back()[0]=std::nullopt;
    const auto threshold=m09::native_fixed_cluster_threshold(carrier,0,3);
    QVERIFY(threshold.p75_dbfs);
    QCOMPARE(threshold.common_valid_frames,std::size_t{3});
    QVERIFY(std::abs(*threshold.p75_dbfs-10.0*std::log10(0.03))<1e-12);
    for(const auto fs:std::array<std::uint32_t,6>{44100,48000,88200,96000,176400,192000}) {
        const auto band=m09::native_dynamic_seed(ranked.front().seed,threshold,
            uuid("bd000000-0000-4000-8000-000000000036"),true,false,fs,2U);
        QVERIFY(band);
        QVERIFY(band->payload.spec().filter_type==dsp::DynamicEqFilterType::LOW_SHELF);
        QCOMPARE(band->payload.spec().control.range_db,2.0);
        QCOMPARE(band->payload.spec().control.rms_time_constant_ms,50.0);
        QVERIFY(band->parameter_limited);
    }
    carrier.ordinals.back()=1;
    QVERIFY(!m09::native_fixed_cluster_threshold(carrier,0,3).p75_dbfs);
}
void P2RealNativeProductTest::nativeEqAtomUsesRealBoundedFrequencyResponse() {
    namespace m09=a::m09_frozen;
    const m09::NativeEqAtom atom{uuid("bd000000-0000-4000-8000-000000000033"),
        m09::AtomFilter::bell,1000.0,0.707};
    for(const auto fs:std::array<std::uint32_t,6>{44100,48000,88200,96000,176400,192000}) {
        const auto rate=core::SampleRate::create(fs);
        QVERIFY(rate);
        const std::array<m09::NativeEqFitCell,1> cells{{{1000.0,8.0,1.0}}};
        const auto stereo=m09::fit_native_eq_atom(atom,cells,*rate.value(),false);
        const auto side=m09::fit_native_eq_atom(atom,cells,*rate.value(),true);
        QVERIFY(stereo&&side);
        QCOMPARE(std::get<dsp::BellPayload>(stereo->payload.payload()).gain_db,3.0);
        QCOMPARE(std::get<dsp::BellPayload>(side->payload.payload()).gain_db,1.5);
        QVERIFY(m09::usable_greedy_atom(stereo->fit));
        QVERIFY(m09::usable_greedy_atom(side->fit));
        QVERIFY(std::abs(stereo->fit.atom.exact_canonical_response_at_limited_gain.front()-3.0)<1e-8);
        QVERIFY(std::abs(side->fit.atom.exact_canonical_response_at_limited_gain.front()-1.5)<1e-8);
        const std::array<m09::NativeEqFitCell,1> unavailable{{{21000.0,8.0,1.0}}};
        QVERIFY(!m09::fit_native_eq_atom(atom,unavailable,*rate.value(),false));
    }
}
void P2RealNativeProductTest::nativeSideSeedUsesSelectedWidthGridWithoutInterpolation() {
    namespace m09=a::m09_frozen;
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    a::m11_frozen::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    for(const auto& binding:m07::kBindings) {
        const bool side=binding.binding_id=="rgsml.reference-match.binding.stereo.s03";
        m08::AuthenticatedPairSlot slot{std::string(binding.binding_id),
            std::string(binding.source_feature_id),"fixture-only",true,{}};
        const auto n=side?3U:binding.component_share==m07::ComponentShare::thirds?3U:
            binding.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned i=0;i<n;++i) {
            slot.configured.push_back({true,1.0,{0.0,m08::Endpoint::ordinary},
                {side?0.5:0.0,m08::Endpoint::ordinary},0.0,true});
            if(side) {
                slot.configured.back().candidate_native.value=1.0;
                slot.configured.back().candidate_native.selector=std::to_string(i);
            }
        }
        fixed.measured_fixed.push_back(std::move(slot));
    }
    const m08::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{false,false,true,false};
    std::vector<a::m05m06_real::T01ConfiguredBand> grid;
    for(int i=0;i<3;++i)grid.push_back({i,1000.0*std::exp2((i-0.5)/3.0),
        1000.0*std::exp2(i/3.0),1000.0*std::exp2((i+0.5)/3.0)});
    const auto pop=m09::native_side_fit_population(fixed,amount,requested,grid,3);
    QVERIFY(pop);
    unsigned next_band=1U;
    const auto allocate=[&](const m09::NativeEqDictionaryIdentity&)->std::optional<core::Uuid>{
        core::Uuid::Bytes bytes{};
        bytes[0]=0xbdU;bytes[15]=static_cast<std::uint8_t>(next_band++);
        return core::Uuid{bytes};
    };
    const auto full_dictionary=m09::derive_native_eq_dictionary(grid,*pop,20.0,20000.0,
        *core::SampleRate::create(48000).value(),true,allocate);
    QVERIFY(full_dictionary);
    QCOMPARE(full_dictionary->size(),std::size_t{12});
    auto missing=*pop;missing.eligible_grid[1].reset();
    const auto split_dictionary=m09::derive_native_eq_dictionary(grid,missing,20.0,20000.0,
        *core::SampleRate::create(48000).value(),true,allocate);
    QVERIFY(split_dictionary);
    QCOMPARE(split_dictionary->size(),std::size_t{8});
    for(const auto& atom:*split_dictionary)
        QVERIFY(atom.frequency_hz!=grid[1].center_hz);
    const auto automatic_bank=m09::derive_native_automatic_seed_bank(fixed,amount,requested,
        {},grid,3,20.0,20000.0,*core::SampleRate::create(48000).value(),2U,0.0,
        false,false,{},[&](auto role,const auto& key)->std::optional<core::Uuid>{
            if(role!=m09::IntentRole::stereo_side_eq)return {};
            return allocate(key);
        });
    QVERIFY(automatic_bank);
    QVERIFY(!automatic_bank->side.empty());
    QVERIFY(automatic_bank->tonal.empty());
    QVERIFY(automatic_bank->exact_side_grid.size()==grid.size());
    QCOMPARE(pop->active.size(),std::size_t{3});
    QVERIFY(std::abs(pop->active.front().residual_db-10.0*std::log10(2.0))<1e-12);
    QVERIFY(!m09::native_side_fit_population(fixed,amount,requested,grid,12));
    const std::array<m09::NativeEqAtom,1> dictionary{{
        {uuid("bd000000-0000-4000-8000-000000000053"),m09::AtomFilter::bell,grid[1].center_hz,0.707}}};
    const auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    const auto prefixes=m09::derive_native_side_prefixes(fixed,amount,requested,grid,3,dictionary,*rate.value());
    QVERIFY(!prefixes.empty());
    QVERIFY(prefixes.front().payload.bands().front().routing()==dsp::EqRouting::SIDE);
    const auto response=m09::exact_prefix_cell_response(prefixes.front(),grid,1,"1");
    QVERIFY(response&&*response>0.0);
    QVERIFY(!m09::exact_prefix_cell_response(prefixes.front(),grid,1,"0"));
    m09::NativeFamilySeedBank bank;
    bank.side=prefixes;bank.exact_side_grid=grid;
    m09::AbstractFamilyChoice family;family.stereo_side_eq_prefix=1U;
    const std::array<m09::NativeRoleCoordinateAuthority,1> keys{{
        {m09::IntentRole::stereo_side_eq,{0x41}}}};
    const std::array<m09::NativeBandCoordinateAuthority,1> bands{{
        {m09::IntentRole::stereo_side_eq,dictionary.front().band_id,{0x42},
         {grid.front().low_hz,grid.back().high_hz}}}};
    const auto requests=m09::derive_native_family_coordinate_requests(bank,family,keys,bands,48000);
    QVERIFY(requests);
    QCOMPARE(requests->size(),std::size_t{3});
    QVERIFY(!m09::derive_native_family_coordinate_requests(bank,family,keys,{},48000));
    const auto automatic_authorities=m09::derive_native_family_band_authorities(bank,family,
        20.0,20000.0,[&](auto role,const auto& band)->std::optional<m09::ExactBytes>{
            if(role!=m09::IntentRole::stereo_side_eq||band!=dictionary.front().band_id)return {};
            return m09::ExactBytes{0x42};
        });
    QVERIFY(automatic_authorities);
    QCOMPARE(automatic_authorities->size(),std::size_t{1});
    QCOMPARE(automatic_authorities->front().bounds.lower,grid.front().low_hz);
    QCOMPARE(automatic_authorities->front().bounds.upper,grid.back().high_hz);
    auto combined=family;combined.stereo_mode_index=1U;
    QVERIFY(!m09::native_family_role_payload(bank,combined,m09::IntentRole::stereo_ms));
    const auto ms=dsp::StereoMsParameters::create(0.1,-0.1,false,dsp::MonoBassMode::OFF,120.0,100.0);
    QVERIFY(ms);
    bank.post_side_stereo[0]=m09::NativeFamilySeedBank::PostSideStereo{
        {0x55},{},bank.side.front().payload};
    bank.post_side_stereo[0]->modes[0]=m09::NativeStereoSeed{*ms.value(),0.1,-0.1,{},false};
    const auto composed_payload=m09::native_family_role_payload(bank,combined,m09::IntentRole::stereo_ms);
    QVERIFY(composed_payload&&std::holds_alternative<dsp::StereoMsParameters>(*composed_payload));
    auto stale_row=bank;stale_row.post_side_stereo[0]->exact_prefix_graph.clear();
    QVERIFY(!m09::native_family_role_payload(stale_row,combined,m09::IntentRole::stereo_ms));
    auto split_bank=bank;
    split_bank.side.front().exact_eligible_grid.front().reset();
    const auto split_bounds=m09::native_eq_band_run_bounds(split_bank.side.front(),grid,
        dictionary.front().band_id,20.0,20000.0);
    QVERIFY(split_bounds);
    QCOMPARE(split_bounds->lower,grid[1].low_hz);
    split_bank.side.front().exact_eligible_grid[1].reset();
    QVERIFY(!m09::native_eq_band_run_bounds(split_bank.side.front(),grid,
        dictionary.front().band_id,20.0,20000.0));
    for(auto& slot:fixed.measured_fixed)if(slot.binding_id=="rgsml.reference-match.binding.stereo.s03")
        slot.configured[1].candidate_native.endpoint=m08::Endpoint::mono_side_muted;
    QVERIFY(!m09::native_side_fit_population(fixed,amount,requested,grid,3));
}
void P2RealNativeProductTest::nativeStereoSeedUsesFixedWidthAndCutoffEvidence() {
    namespace m09=a::m09_frozen;
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    a::m11_frozen::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    for(const auto& binding:m07::kBindings) {
        const bool broad=binding.binding_id=="rgsml.reference-match.binding.stereo.s01";
        const bool low=binding.binding_id=="rgsml.reference-match.binding.stereo.s05";
        m08::AuthenticatedPairSlot slot{std::string(binding.binding_id),
            std::string(binding.source_feature_id),"fixture-only",true,{}};
        const auto n=binding.component_share==m07::ComponentShare::thirds?3U:
            binding.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned i=0;i<n;++i) {
            slot.configured.push_back({true,1.0,{0.0,m08::Endpoint::ordinary},
                {broad?-0.5:low?-1.5:0.0,m08::Endpoint::ordinary},0.0,true});
            auto& native=slot.configured.back().candidate_native;
            if(broad||low) {
                native.value=1.0;
                native.selector=broad?"broadband-width":std::array<const char*,3>{"80","120","200"}[i];
            }
        }
        fixed.measured_fixed.push_back(std::move(slot));
    }
    const m08::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{false,false,true,false};
    const auto broad=m09::derive_native_stereo_seed(fixed,amount,requested,1U,true,true);
    QVERIFY(broad);
    QVERIFY(broad->payload.mono_bass_mode()==dsp::MonoBassMode::OFF);
    QVERIFY(std::abs(broad->payload.mid_gain_db()-5.0*std::log10(2.0))<1e-12);
    QVERIFY(std::abs(broad->payload.side_gain_db()+5.0*std::log10(2.0))<1e-12);
    const auto low=m09::derive_native_stereo_seed(fixed,amount,requested,3U,true,true);
    QVERIFY(low);
    QVERIFY(low->payload.mono_bass_mode()==dsp::MonoBassMode::LR12);
    QCOMPARE(low->payload.mono_bass_cutoff_hz(),120.0);
    QVERIFY(std::abs(low->payload.low_band_width_percent()-50.0)<1e-12);
    QVERIFY(!m09::derive_native_stereo_seed(fixed,amount,requested,3U,true,false));
    QVERIFY(!m09::derive_native_stereo_seed(fixed,amount,requested,3U,false,true));
    auto insertion=fixed.measured_fixed;
    for(auto& slot:insertion)if(slot.binding_id=="rgsml.reference-match.binding.stereo.s01") {
        auto& p=slot.configured.front();p.current_candidate_z=-0.25;
        p.candidate_native.value=std::pow(2.0,-0.25);
    }
    const auto composed=m09::derive_native_stereo_seed(fixed,amount,requested,1U,true,true,&insertion);
    QVERIFY(composed);
    QVERIFY(std::abs(composed->payload.mid_gain_db()-broad->payload.mid_gain_db()/2.0)<1e-12);
    m09::NativeFamilySeedBank standalone;
    standalone.stereo[0]=*composed;
    m09::AbstractFamilyChoice standalone_family;standalone_family.stereo_mode_index=1U;
    QVERIFY(m09::native_family_role_payload(standalone,standalone_family,m09::IntentRole::stereo_ms));
    standalone.standalone_preterminal_observation_required=true;
    QVERIFY(!m09::native_family_role_payload(standalone,standalone_family,m09::IntentRole::stereo_ms));
    standalone.standalone_preterminal_graph={0x31,0x32};
    QVERIFY(m09::native_family_role_payload(standalone,standalone_family,m09::IntentRole::stereo_ms));
    insertion.front().exact_feature_dependency="wrong-generation";
    QVERIFY(!m09::derive_native_stereo_seed(fixed,amount,requested,1U,true,true,&insertion));
    fixed.measured_fixed[22].configured[1].candidate_native.selector="80";
    QVERIFY(!m09::derive_native_stereo_seed(fixed,amount,requested,3U,true,true));
}
void P2RealNativeProductTest::nativeMacroSeedUsesMeasuredRmsMembershipAndCoherentGroups() {
    namespace m09=a::m09_frozen;
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    namespace native=a::m05m06_real;
    a::m11_frozen::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    native::D03D04NativeSeries series;
    series.problem=native::NativeWindowProblem::none;
    native::NativeMembershipIdentity membership{"D03-RMS-grid400-hop100/1"};
    for(std::int64_t i=0;i<5;++i) {
        const auto start=i*4800;
        series.complete_native_windows.push_back({start,-20.0+4.0*static_cast<double>(i),{}});
        membership.append(static_cast<std::uint64_t>(start));
        membership.append(1U);
    }
    series.valid_rms_windows=5U;
    const auto selectors=native::extract_d03_d04_type7(series);
    QVERIFY(selectors.d03_type7_rms_p95_minus_p10_db);
    fixed.measured_fixed_native_windows=series;
    for(const auto& binding:m07::kBindings) {
        const bool lra=binding.binding_id=="rgsml.reference-match.binding.dynamics.d02";
        const bool rms=binding.binding_id=="rgsml.reference-match.binding.dynamics.d03";
        const double measured=rms?*selectors.d03_type7_rms_p95_minus_p10_db:lra?10.0:0.0;
        m08::AuthenticatedPairSlot slot{std::string(binding.binding_id),
            std::string(binding.source_feature_id),"fixture-only",true,{}};
        const auto n=binding.component_share==m07::ComponentShare::thirds?3U:
            binding.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned i=0;i<n;++i)
            slot.configured.push_back({true,1.0,{measured,m08::Endpoint::ordinary},
                {measured-((lra||rms)?4.0:0.0),m08::Endpoint::ordinary},measured,true});
        if(rms) {
            auto& observation=slot.configured.front().candidate_native;
            observation.value=measured;
            observation.valid_count=5U;
            observation.configured_count=5U;
            observation.selector="P95-P10";
            observation.population_identity=membership.finish();
        }
        fixed.measured_fixed.push_back(std::move(slot));
    }
    const m08::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{false,true,false,false};
    m09::NativeMacroAudit audit;
    const auto seed=m09::derive_native_macro_seed(fixed,amount,requested,m09::MacroMode::linked_max,false,&audit);
    QVERIFY(seed);
    QVERIFY(audit.stage==m09::NativeMacroStage::ready);
    QVERIFY(audit.reduction_reason==m09::MacroSeedReason::ready);
    QCOMPARE(audit.coherent_groups,2U);
    QVERIFY(audit.threshold_reason==m09::ThresholdSeedReason::ready);
    const auto residuals=a::native_binding_residuals(fixed,fixed.measured_fixed,amount,requested);
    const auto loss=a::m10_frozen::diagnostic_native_target_loss(fixed,fixed.measured_fixed,amount,requested);
    QVERIFY(residuals&&loss.valid_measured());
    QVERIFY(a::reconcile_binding_residuals(*residuals,loss));
    auto stale=fixed.measured_fixed;
    stale.front().exact_feature_dependency="stale-fixture";
    QVERIFY(!a::native_binding_residuals(fixed,stale,amount,requested));

    QCOMPARE(seed->payload.threshold_dbfs(),-11.0);
    QCOMPARE(seed->payload.ratio(),2.0);
    QCOMPARE(seed->payload.makeup_gain_db(),0.0);
    QVERIFY(seed->payload.channel_link()==dsp::CompressorChannelLink::LINKED_MAX);
    QVERIFY(!m09::derive_native_macro_seed(fixed,amount,requested,m09::MacroMode::stereo_mean,false,&audit));
    QVERIFY(audit.stage==m09::NativeMacroStage::invalid_mode);
    const auto stereo=m09::derive_native_macro_seed(fixed,amount,requested,m09::MacroMode::stereo_mean,true);
    QVERIFY(stereo&&stereo->payload.channel_link()==dsp::CompressorChannelLink::LINKED_MEAN);
    auto mixedFixed=fixed;
    for(auto& slot:mixedFixed.measured_fixed)if(slot.binding_id=="rgsml.reference-match.binding.dynamics.d06") {
        slot.configured.front().reference.z=4.0;
    }
    QVERIFY(!m09::derive_native_macro_seed(mixedFixed,amount,requested,m09::MacroMode::linked_max,false,&audit));
    QVERIFY(audit.reduction_reason==m09::MacroSeedReason::contradictory_expansion);
    QCOMPARE(audit.coherent_groups,2U);
    const auto mixed=m09::derive_native_macro_seed(mixedFixed,amount,requested,m09::MacroMode::linked_max,false,&audit,true);
    QVERIFY(mixed&&mixed->mixed_direction_proposal&&audit.mixed_direction_proposal);
    QCOMPARE(mixed->payload.ratio(),1.25);
    QCOMPARE(mixed->payload.threshold_dbfs(),-11.0);
    QVERIFY(audit.reduction_reason==m09::MacroSeedReason::contradictory_expansion);
    mixedFixed.measured_fixed_native_windows->complete_native_windows.front().absolute_start_frame=1;
    QVERIFY(!m09::derive_native_macro_seed(mixedFixed,amount,requested,m09::MacroMode::linked_max,false,&audit,true));
    QVERIFY(!audit.mixed_direction_proposal);
    fixed.measured_fixed_native_windows->complete_native_windows.front().absolute_start_frame=1;
    QVERIFY(!m09::derive_native_macro_seed(fixed,amount,requested,m09::MacroMode::linked_max,false,&audit));
    QVERIFY(audit.stage==m09::NativeMacroStage::missing_rms);
    fixed.measured_fixed_native_windows.reset();
    QVERIFY(!m09::derive_native_macro_seed(fixed,amount,requested,m09::MacroMode::linked_max,false));
}
void P2RealNativeProductTest::nativeMicroSeedUsesFixedEventTargetsAndRealC00Payload() {
    namespace m09=a::m09_frozen;
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    a::m11_frozen::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    for(const auto& binding:m07::kBindings) {
        const bool active=binding.binding_id=="rgsml.reference-match.binding.dynamics.d07"||
            binding.binding_id=="rgsml.reference-match.binding.dynamics.d08";
        m08::AuthenticatedPairSlot slot{std::string(binding.binding_id),
            std::string(binding.source_feature_id),"fixture-only",true,{}};
        const auto n=binding.component_share==m07::ComponentShare::thirds?3U:
            binding.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned i=0;i<n;++i)
            slot.configured.push_back({true,1.0,{0.0,m08::Endpoint::ordinary},
                {active?4.0:0.0,m08::Endpoint::ordinary},0.0,true});
        fixed.measured_fixed.push_back(std::move(slot));
    }
    const m08::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{false,true,false,false};
    const auto micro=m09::derive_native_micro_seed(fixed,amount,requested,true);
    QVERIFY(micro.limited_db);
    QCOMPARE(*micro.limited_db,3.0);
    const auto attack=m09::native_micro_variant_payload(micro,m09::MicroMode::attack);
    const auto sustain=m09::native_micro_variant_payload(micro,m09::MicroMode::sustain);
    const auto balanced=m09::native_micro_variant_payload(micro,m09::MicroMode::balanced);
    QVERIFY(attack&&sustain&&balanced);
    QCOMPARE(attack->attack_amount_db(),3.0);
    QCOMPARE(attack->sustain_amount_db(),0.0);
    QCOMPARE(sustain->attack_amount_db(),0.0);
    QCOMPARE(sustain->sustain_amount_db(),-3.0);
    QCOMPARE(balanced->attack_amount_db(),1.5);
    QCOMPARE(balanced->sustain_amount_db(),-1.5);
    const auto noEvent=m09::derive_native_micro_seed(fixed,amount,requested,false);
    QVERIFY(!noEvent.limited_db);
    QVERIFY(noEvent.reason==m09::MicroReason::missing_exact_fixed_or_event_evidence);
    QVERIFY(a::native_micro_reason_name(noEvent.reason)=="missing-fixed-or-event-evidence");
    QVERIFY(!m09::native_micro_variant_payload(micro,m09::MicroMode::none));
    // Missing event evidence may not be relabelled as measured micro.
    QVERIFY(!m09::derive_native_crest_probe(fixed,amount,requested));
    auto crestFixed=fixed;
    for(auto& slot:crestFixed.measured_fixed) {
        const bool crest=slot.binding_id=="rgsml.reference-match.binding.dynamics.d04"||
            slot.binding_id=="rgsml.reference-match.binding.dynamics.d06";
        for(auto& component:slot.configured) {
            component.reference.z=crest?4.0:0.0;
            if(slot.binding_id=="rgsml.reference-match.binding.dynamics.d07"||
               slot.binding_id=="rgsml.reference-match.binding.dynamics.d08"||
               slot.binding_id=="rgsml.reference-match.binding.dynamics.d09") {
                component.current_valid=false;component.paired_native_support=0.0;
            }
        }
    }
    const auto probe=m09::derive_native_crest_probe(crestFixed,amount,requested);
    QVERIFY(probe);
    QCOMPARE(probe->voting_components,std::size_t{4});
    QCOMPARE(probe->voting_groups,2U);
    QCOMPARE(probe->signed_amount_db,1.0);
    const auto probeAttack=m09::native_crest_probe_payload(*probe,m09::MicroMode::attack);
    const auto probeSustain=m09::native_crest_probe_payload(*probe,m09::MicroMode::sustain);
    const auto probeBalanced=m09::native_crest_probe_payload(*probe,m09::MicroMode::balanced);
    QVERIFY(probeAttack&&probeSustain&&probeBalanced);
    QCOMPARE(probeAttack->attack_amount_db(),1.0);
    QCOMPARE(probeSustain->sustain_amount_db(),-1.0);
    QCOMPARE(probeBalanced->attack_amount_db(),0.5);
    QCOMPARE(probeBalanced->sustain_amount_db(),-0.5);
    QVERIFY(!m09::native_crest_probe_payload(*probe,m09::MicroMode::none));
    QVERIFY(!m09::derive_native_micro_seed(crestFixed,amount,requested,false).limited_db);
    QVERIFY(!m09::derive_native_crest_probe(crestFixed,amount,{false,false,false,false}));
    for(auto& slot:crestFixed.measured_fixed)if(slot.binding_id=="rgsml.reference-match.binding.dynamics.d04"||
        slot.binding_id=="rgsml.reference-match.binding.dynamics.d06")
        for(auto& component:slot.configured)component.reference.z=-4.0;
    const auto negative=m09::derive_native_crest_probe(crestFixed,amount,requested);
    QVERIFY(negative);
    QCOMPARE(negative->signed_amount_db,-1.0);
    for(auto& slot:crestFixed.measured_fixed)if(slot.binding_id=="rgsml.reference-match.binding.dynamics.d04"||
        slot.binding_id=="rgsml.reference-match.binding.dynamics.d06")
        for(auto& component:slot.configured)component.current_candidate_z=component.reference.z;
    QVERIFY(!m09::derive_native_crest_probe(crestFixed,amount,requested));
}
void P2RealNativeProductTest::nativeLoudnessSeedUsesFixedIntegratedAndIndependentTp() {
    namespace m09=a::m09_frozen;
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    a::m11_frozen::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    fixed.measured_m16_linear_peak=std::pow(10.0,-7.0/20.0);
    for(const auto& binding:m07::kBindings) {
        const bool integrated=binding.binding_id=="rgsml.reference-match.binding.loudness.l01";
        m08::AuthenticatedPairSlot slot{std::string(binding.binding_id),
            std::string(binding.source_feature_id),"fixture-only",true,{}};
        const auto n=binding.component_share==m07::ComponentShare::thirds?3U:
            binding.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned i=0;i<n;++i)
            slot.configured.push_back({true,1.0,{-20.0,m08::Endpoint::ordinary},
                {integrated?-10.0:-20.0,m08::Endpoint::ordinary},-20.0,true});
        fixed.measured_fixed.push_back(std::move(slot));
    }
    m08::AmountConfig amount{1.0,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{false,false,false,true};
    const auto full=m09::derive_native_loudness_gain_seed(fixed,amount,requested,-0.9);
    QVERIFY(full);
    QCOMPARE(full->raw_gain_db,10.0);
    QCOMPARE(full->payload.gain_db(),6.0);
    QVERIFY(full->seed_parameter_limited);
    QVERIFY(!full->terminal_branch_requested);
    const auto limited=m09::derive_native_loudness_gain_seed(fixed,amount,requested,-2.0);
    QVERIFY(limited&&limited->terminal_branch_requested);
    // Loudness capability must not systematically rank the predicted
    // over-ceiling unprotected Gain ahead of Gain + eligible P2.
    m09::NativeFamilySeedBank peak_risk;
    peak_risk.gain=*limited;
    using Mode=m09::LoudnessMode;
    QVERIFY(m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain,10.0));
    QVERIFY(!m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain_with_terminal_limiter,10.0));
    peak_risk.owned_p2=m09::default_native_owned_p2_seed(-2.0);
    QVERIFY(peak_risk.owned_p2);
    QVERIFY(!m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain,10.0));
    QVERIFY(m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain_with_terminal_limiter,10.0));
    QVERIFY(!m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain_with_terminal_limiter,-10.0));
    QVERIFY(!m09::native_loudness_l01_proxy_capability(peak_risk,Mode::terminal_limiter_only,10.0));
    peak_risk.gain=*full;
    QVERIFY(m09::native_loudness_l01_proxy_capability(peak_risk,Mode::gain,10.0));
    amount.global=0.5;
    const auto half=m09::derive_native_loudness_gain_seed(fixed,amount,requested,0.0);
    QVERIFY(half);
    QCOMPARE(half->payload.gain_db(),5.0);
    QVERIFY(!half->seed_parameter_limited);
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    m09::NativeFamilySeedBank bank;
    bank.gain=*half;
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::gain;
    const std::array<m09::NativeRoleAllocation,1> allocations{{
        {m09::IntentRole::loudness_gain,id("bd000000-0000-4000-8000-000000000061"),
         uuid("bd000000-0000-4000-8000-000000000062")}}};
    const std::array<m09::NativeRoleCoordinateRequest,1> coordinates{{
        {m09::IntentRole::loudness_gain,{0x31},{0x32},m09::NativeField::gain_db,{},{}}}};
    const auto typed=m09::build_native_family_seed(registry,bank,family,allocations,coordinates,1U,48000);
    QVERIFY(typed);
    const auto coverage=m09::native_gain_coverage(fixed,amount,requested,*typed);
    QVERIFY(coverage);
    QVERIFY((*coverage)[24].covered.front());
    auto none=*coverage;
    none[24].covered.front()=false;
    const auto initial=m09::native_covered_target_loss(fixed,amount,requested,none);
    const auto covered=m09::native_covered_target_loss(fixed,amount,requested,*coverage);
    QVERIFY(initial&&covered);
    QVERIFY(*initial>0.0);
    QCOMPARE(*covered,0.0);
    auto invalid=*coverage;
    invalid[25].covered.front()=true;
    QVERIFY(!m09::native_covered_target_loss(fixed,amount,requested,invalid));
    const m09::CandidateCarrier identity{{0x31},{},{0x32},{0x33},{"fixture"}};
    const auto bound=m09::bind_native_family_candidate(registry,bank,family,allocations,coordinates,1U,
        48000,identity,fixed,amount,requested,{});
    QVERIFY(bound&&bound->legal.pre_render_proxy.is_bound());
    const std::array<m09::NativeRoleCoordinateAuthority,1> role_keys{{
        {m09::IntentRole::loudness_gain,{0x31}}}};
    const auto auto_inventory=m09::derive_native_family_coordinate_requests(bank,family,role_keys,{},48000);
    QVERIFY(auto_inventory);
    QCOMPARE(auto_inventory->size(),std::size_t{1});
    QVERIFY(auto_inventory->front().field==m09::NativeField::gain_db);
    const auto generated=m09::bind_native_family_candidate_with_inventory(registry,bank,family,
        allocations,role_keys,{},1U,48000,identity,fixed,amount,requested,{});
    QVERIFY(generated);
    const m09::NativeFamilyBindingEnvironment binding_env{registry,bank,fixed,amount,
        1U,48000,20.0,20000.0,{}};
    m09::NativeFamilyBindingAuthority authority;
    authority.disposition=m09::NativeDomainDisposition::legal;
    authority.identity=identity;
    authority.allocations.assign(allocations.begin(),allocations.end());
    authority.role_keys.assign(role_keys.begin(),role_keys.end());
    authority.exact_reason="fixture-exact";
    authority.available_currently=false;
    const auto resolve_band=[](auto,const auto&)->std::optional<m09::ExactBytes>{return {};};
    unsigned allocation_counter=1U;
    const auto allocate=[&](){
        core::Uuid::Bytes bytes{};
        bytes[0]=0xcc;bytes[15]=static_cast<std::uint8_t>(allocation_counter++);
        return core::Uuid{bytes};
    };
    m09::NativeOwnerAllocations owner_ids(allocate),other_ids(allocate);
    const auto owner_gain=m09::resolve_native_owner_family(bank,family,owner_ids,*registry,{0x33},{0x32},false);
    const auto repeated_gain=m09::resolve_native_owner_family(bank,family,owner_ids,*registry,{0x33},{0x32},false);
    const auto other_gain=m09::resolve_native_owner_family(bank,family,other_ids,*registry,{0x33},{0x32},false);
    QVERIFY(owner_gain.disposition==m09::NativeDomainDisposition::legal);
    QVERIFY(repeated_gain.allocations.front().instance==owner_gain.allocations.front().instance);
    QVERIFY(other_gain.allocations.front().instance!=owner_gain.allocations.front().instance);
    QVERIFY(other_gain.identity.semantic_tuple==owner_gain.identity.semantic_tuple);
    const auto owner_bound=m09::bind_native_family_entry(binding_env,family,owner_gain,requested,resolve_band);
    QVERIFY(owner_bound.candidate);
    m09::AbstractFamilyChoice terminal_family;
    terminal_family.loudness=m09::LoudnessMode::terminal_limiter_only;
    QVERIFY(m09::resolve_native_owner_family(bank,terminal_family,owner_ids,*registry,{0x33},{0x32},false)
        .disposition==m09::NativeDomainDisposition::not_applicable);
    QVERIFY(m09::resolve_native_owner_family(bank,terminal_family,owner_ids,*registry,{0x33},{0x32},true)
        .disposition==m09::NativeDomainDisposition::unresolved);
    for(const auto mode:{m09::LoudnessMode::terminal_limiter_only,
                        m09::LoudnessMode::gain_with_terminal_limiter}) {
        terminal_family.loudness=mode;
        const auto occupied=m09::resolve_native_owner_family(
            bank,terminal_family,owner_ids,*registry,{0x33},{0x32},true,true);
        QVERIFY(occupied.disposition==m09::NativeDomainDisposition::not_applicable);
        QCOMPARE(occupied.exact_reason,std::string("protected-user-terminal-already-occupies-slot"));
    }
    const m09::NativeEqDictionaryIdentity atom{0,m09::AtomFilter::bell,0.707};
    const auto eq_id=owner_ids.band(m09::IntentRole::tonal_eq,atom);
    QVERIFY(eq_id);
    QVERIFY(owner_ids.band(m09::IntentRole::tonal_eq,atom)==eq_id);
    QVERIFY(!owner_ids.band_identity(m09::IntentRole::stereo_side_eq,*eq_id));
    QVERIFY(owner_ids.band_identity(m09::IntentRole::tonal_eq,*eq_id));
    m09::NativeOwnerAllocations collision([&]{return *eq_id;});
    QVERIFY(!collision.role(m09::IntentRole::loudness_gain));
    QVERIFY(collision.failed());
    const auto domain=m09::bind_native_domain_entry(binding_env,3U,family,authority,resolve_band);
    QVERIFY(domain.legal&&domain.legal->proxy.is_bound());
    QVERIFY(!domain.legal->available_currently);
    authority.available_currently=true;
    const auto combined_entry=m09::bind_native_family_entry(binding_env,family,authority,requested,resolve_band);
    QVERIFY(combined_entry.candidate);
    QVERIFY(combined_entry.candidate->legal.availability_currently);
    authority.role_keys.clear();
    const auto unresolved=m09::bind_native_family_entry(binding_env,family,authority,requested,resolve_band);
    QVERIFY(unresolved.disposition==m09::NativeDomainDisposition::unresolved);
    QVERIFY(!unresolved.candidate);
    QCOMPARE(generated->recipe.exact_inventory.front().normalized_u,
        bound->recipe.exact_inventory.front().normalized_u);
    QVERIFY(!m09::derive_native_family_coordinate_requests(bank,family,{},{},48000));
    QVERIFY(!bound->recipe.exact_description.seed_exact_content.empty());
    const m09::AbstractFamilyChoice no_action;
    const m09::CandidateCarrier none_identity{{0x30},{},{0x32},{0x33},{"fixture"}};
    const auto no_seed=m09::bind_native_family_candidate(registry,bank,no_action,{},{},1U,
        48000,none_identity,fixed,amount,requested,{});
    QVERIFY(no_seed);
    std::vector<m09::BoundNativeFamilyCandidate> all{*no_seed,*bound,*bound};
    QVERIFY(!m09::select_bound_native_family_batch({0x33},all,false));
    const auto batch=m09::select_bound_native_family_batch({0x33},all,true);
    QVERIFY(batch);
    QCOMPARE(batch->selected.exact_descriptions.size(),std::size_t{2});
    QCOMPARE(batch->recipes.size(),std::size_t{2});
    QCOMPARE(batch->recipes.front().ordinal,std::size_t{1});
    QVERIFY(batch->recipes.front().family.loudness==m09::LoudnessMode::gain);
    const auto selected_native=m09::bind_selected_native_families(batch->selected,batch->recipes,
        registry,bank,1U,48000,[&](const auto& graph,const auto& inventory){
            return m09::exact_family_seed_content(graph,*registry,inventory);
        });
    QVERIFY(selected_native);
    all.back().recipe.exact_description.dependency_tuple={0xff};
    QVERIFY(!m09::select_bound_native_family_batch({0x33},all,true));
    fixed.measured_fixed[24].configured.front().current_candidate_z=-15.0;
    QVERIFY(!m09::derive_native_loudness_gain_seed(fixed,amount,requested,0.0));
    fixed.measured_fixed[24].configured.front().current_candidate_z=-20.0;
    fixed.measured_m16_linear_peak.reset();
    QVERIFY(!m09::derive_native_loudness_gain_seed(fixed,amount,requested,0.0));
}
void P2RealNativeProductTest::nativeSelectedFamilyChecksExactSeedIdentity() {
    namespace m09=a::m09_frozen;
    namespace m10=a::m10_frozen;
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    const auto gain=dsp::GainParameters::create(0.0);
    QVERIFY(gain);
    m09::NativeFamilySeedBank bank;
    bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),0.0,-3.0,false,false};
    m09::SelectedNativeFamilyRecipe recipe;
    recipe.exact_description={{0x11},{0x12},{0x13},{0x14},{"fixture"}};
    recipe.family.loudness=m09::LoudnessMode::gain;
    recipe.allocations.push_back({m09::IntentRole::loudness_gain,
        id("bd000000-0000-4000-8000-000000000051"),
        uuid("bd000000-0000-4000-8000-000000000052")});
    recipe.coordinates.push_back({m09::IntentRole::loudness_gain,
        {0x21},{0x22},m09::NativeField::gain_db,{},{}});
    recipe.exact_inventory.push_back({{0x21},{0x22},0.5});
    m10::BoundLegalCombinedResult selected;
    selected.status=m10::BoundLegalStatus::selected;
    selected.exact_descriptions.push_back(recipe.exact_description);
    selected.combined_consumer.status=m10::ConsumerStatus::ready;
    selected.combined_consumer.numeric_selected_indices={0U};
    selected.combined_consumer.ledger={{0U,m10::ConsumerReason::selected,false}};
    const std::array<m09::SelectedNativeFamilyRecipe,1> recipes{recipe};
    const auto matching=[](const auto&,const auto&)->std::optional<m09::ExactBytes>{
        return m09::ExactBytes{0x12};};
    const auto mismatching=[](const auto&,const auto&)->std::optional<m09::ExactBytes>{
        return m09::ExactBytes{0x99};};
    const auto bound=m09::bind_selected_native_families(selected,recipes,registry,bank,1U,48000,matching);
    QVERIFY(bound&&bound->front().typed);
    const auto& typed=*bound->front().typed;
    const auto inventory=m09::native_seed_inventory(typed);
    QVERIFY(inventory);
    const auto bytes=m09::exact_family_seed_content(typed.seed,*registry,*inventory);
    QVERIFY(bytes);
    auto exact_description=recipe.exact_description;
    exact_description.seed_exact_content=*bytes;
    const std::array<double,1> u{0.5},v{0.75};
    const auto key=m09::exact_family_trial_key(exact_description,typed.seed,*registry,*inventory,u);
    QVERIFY(key);
    const auto decoded=m09::decode_native_typed_seed(typed,*inventory,v);
    QVERIFY(decoded);
    const auto changed=m09::exact_family_trial_key(exact_description,decoded->graph,*registry,*inventory,v);
    QVERIFY(changed);
    QVERIFY(changed->canonical_current_tuple!=key->canonical_current_tuple);
    // Structural reconstruction fixture only: this is not a measured
    // Product prediction and cannot pass the independent M12 owner gate.
    m10::RefinementBatchResult refinement;
    refinement.reason=m10::RefinementBatchReason::complete;
    refinement.winning_refinement_index=0U;
    m10::RefinedSeed refined;
    refined.exact_combined_ordinal=0U;
    refined.numerical.coordinates=*inventory;
    refined.numerical.coordinates.front().normalized_u=v.front();
    refined.numerical.winner.canonical_current_tuple=changed->canonical_current_tuple;
    refined.numerical.winner.topology_evidence_identity=changed->topology_evidence_identity;
    const auto ticket=m10::m10_exact_native_trial_ticket(0U,*inventory,v);
    QVERIFY(ticket);
    auto prediction=std::make_shared<m10::NativePredictionSnapshot>();
    prediction->exact_candidate_ticket=*ticket;
    const auto graph_bytes=m10::exact_native_graph_content(decoded->graph.linked,decoded->graph.bindings,*registry);
    QVERIFY(graph_bytes);
    prediction->exact_linked_graph_content=*graph_bytes;
    refined.numerical.winner.native_prediction=prediction;
    refinement.candidate_refinements.push_back(refined);
    auto reconstruction_selection=selected;
    reconstruction_selection.exact_descriptions.front()=exact_description;
    const std::array<m09::SelectedNativeSeed,1> reconstruction_seeds{{
        {0U,*inventory,&typed,{}}}};
    const auto serialize=[&](const auto& description,const auto& graph,const auto& coords,const auto& values){
        return m09::exact_family_trial_key(description,graph,*registry,coords,values);
    };
    const auto reconstructed=m09::reconstruct_selected_native_winner(reconstruction_selection,
        reconstruction_seeds,refinement,serialize);
    QVERIFY(reconstructed);
    QCOMPARE(reconstructed->immutable_seed_inventory.front().normalized_u,0.5);
    QCOMPARE(reconstructed->winning_values.front(),0.75);
    QCOMPARE(std::get<dsp::GainParameters>(reconstructed->graph.bindings.front().parameters).gain_db(),3.0);
    refinement.candidate_refinements.front().numerical.coordinates.front().normalized_u=0.625;
    QVERIFY(!m09::reconstruct_selected_native_winner(reconstruction_selection,
        reconstruction_seeds,refinement,serialize));

    QCOMPARE(changed->topology_evidence_identity,key->topology_evidence_identity);
    QCOMPARE(changed->immutable_generation_and_policy,key->immutable_generation_and_policy);
    auto exact_recipes=recipes;
    exact_recipes.front().exact_description=exact_description;
    auto exact_selected=selected;
    exact_selected.exact_descriptions.front()=exact_description;
    const auto codec=[&](const auto& graph,const auto& coords){
        return m09::exact_family_seed_content(graph,*registry,coords);};
    QVERIFY(m09::bind_selected_native_families(exact_selected,exact_recipes,registry,bank,1U,48000,codec));
    QVERIFY(!m09::bind_selected_native_families(selected,recipes,registry,bank,1U,48000,mismatching));
    selected.combined_consumer.ledger.front().selected_but_unavailable=true;
    const auto absent=m09::bind_selected_native_families(selected,recipes,registry,bank,1U,48000,mismatching);
    QVERIFY(absent&&!absent->front().typed);
    auto stale=recipes;
    stale.front().exact_description.dependency_tuple={0xff};
    QVERIFY(!m09::bind_selected_native_families(selected,stale,registry,bank,1U,48000,matching));
}
void P2RealNativeProductTest::nativeDomainSelectionKeepsUnavailableNumericWinners() {
    namespace m09=a::m09_frozen;
    namespace m10=a::m10_frozen;
    m09::NativeFamilySeedBank bank;
    const auto streams=m09::enumerate_native_domain_families(bank,true);
    QVERIFY(streams);
    QCOMPARE((*streams)[0].size(),std::size_t{1});
    QCOMPARE((*streams)[1].size(),std::size_t{12});
    QCOMPARE((*streams)[2].size(),std::size_t{8});
    QCOMPARE((*streams)[3].size(),std::size_t{4});
    const std::array<bool,4> requested{false,true,false,false};
    std::size_t ordinal=0;
    const auto selected=m09::select_native_domain_families(*streams,requested,
        [&](std::size_t d,const auto& family){
            m09::NativeDomainEntry e;e.family=family;
            if(d!=1U)return e;
            const auto i=ordinal++;
            e.disposition=m09::NativeDomainDisposition::legal;
            e.exact_reason="fixture-bound";
            m09::ProxyOperands proxy;
            proxy.exact_m05_m08_and_m10_operands_attested=true;
            proxy.frozen_covered_target_loss=static_cast<double>(i);
            proxy.m10_seed_normalized_parameter_displacement=0.0;
            proxy.m10_topology_complexity=0.0;
            proxy.canonical_unsigned_topology_key={static_cast<std::uint8_t>(i+1U)};
            e.legal=m10::ConsumerInput{m09::make_pre_render_proxy(proxy),i!=0U};
            return e;
        });
    QVERIFY(selected.ready);
    QCOMPARE(selected.numeric[1].numeric_selected_indices.size(),std::size_t{8});
    QVERIFY(selected.numeric[1].ledger.front().selected_but_unavailable);
    a::NativeFamilyQualityAudit quality;
    m09::audit_native_domain_selection(selected,quality);
    QVERIFY(quality.domain_observed&&quality.domain_ready);
    const auto& dynamics=quality.domains[1];
    QVERIFY(dynamics.reconciled());
    QCOMPARE(dynamics.examined.families,12U);
    QCOMPARE(dynamics.legal.families,12U);
    QCOMPARE(dynamics.available.families,11U);
    QCOMPARE(dynamics.retained.families,8U);

    const auto combined=m09::enumerate_retained_domain_cartesian(selected);
    QVERIFY(combined);
    QCOMPARE(combined->size(),std::size_t{8});
    QVERIFY(m09::same_abstract_family(combined->front(),{}));
    auto unresolved=m09::bind_retained_native_cartesian(selected,[](const auto& family){
        return m09::NativeCombinedEntry{family,m09::NativeDomainDisposition::unresolved,{},"missing-fixture"};
    });
    QVERIFY(!unresolved.complete);
    QCOMPARE(unresolved.ledger.size(),std::size_t{8});
    QVERIFY(unresolved.legal.empty());
    const auto incomplete=m09::select_native_domain_families(*streams,requested,[](auto,const auto& family){
        return m09::NativeDomainEntry{family,m09::NativeDomainDisposition::unresolved,{},"missing-fixture"};
    });
    QVERIFY(!incomplete.ready);
    QVERIFY(!m09::enumerate_retained_domain_cartesian(incomplete));
}
void P2RealNativeProductTest::nativeDomainCancellationNeverRetainsPartialRanking() {
    namespace m09=a::m09_frozen;
    m09::NativeFamilySeedBank bank;
    const auto streams=m09::enumerate_native_domain_families(bank,true);
    QVERIFY(streams);
    const std::array<bool,4> corrective{false,true,false,false};
    std::atomic<bool> cancellation{true};
    std::size_t calls=0;
    const auto resolver=[&](std::size_t,const auto& family){
        ++calls;
        cancellation.store(true,std::memory_order_release);
        return m09::NativeDomainEntry{family,m09::NativeDomainDisposition::not_applicable,{},"test-cancelled"};
    };
    const auto before=m09::select_native_domain_families(*streams,corrective,resolver,&cancellation);
    QVERIFY(!before.ready);
    QCOMPARE(calls,std::size_t{0});
    cancellation.store(false,std::memory_order_release);
    const auto during=m09::select_native_domain_families(*streams,corrective,resolver,&cancellation);
    QVERIFY(!during.ready);
    QCOMPARE(calls,std::size_t{1});
    QVERIFY(during.retained[1].empty());
    QVERIFY(!m09::enumerate_retained_domain_cartesian(during));
}
void P2RealNativeProductTest::nativeCombinedCancellationOnLastFamilyCannotComplete() {
    namespace m09=a::m09_frozen;
    m09::NativeDomainSelection selected;
    selected.ready=true;
    for(auto& domain:selected.retained)domain.push_back({});
    std::atomic<bool> cancellation{true};
    std::size_t calls=0;
    const auto resolver=[&](const auto& family){
        ++calls;
        cancellation.store(true,std::memory_order_release);
        return m09::NativeCombinedEntry{family,m09::NativeDomainDisposition::not_applicable,{},"test-cancelled"};
    };
    const auto before=m09::bind_retained_native_cartesian(selected,resolver,&cancellation);
    QVERIFY(!before.complete);
    QCOMPARE(calls,std::size_t{0});
    cancellation.store(false,std::memory_order_release);
    const auto last=m09::bind_retained_native_cartesian(selected,resolver,&cancellation);
    QVERIFY(!last.complete);
    QCOMPARE(calls,std::size_t{1});
    QVERIFY(last.ledger.empty());
    QVERIFY(last.legal.empty());
}
void P2RealNativeProductTest::nativeOverBudgetFamilyIsDescribedButNeverExecuted() {
    namespace m09=a::m09_frozen;
    namespace m10=a::m10_frozen;
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto optin=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));
    QVERIFY(optin);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*optin.value()));
    unsigned next_id=1U;
    m09::NativeOwnerAllocations ids([&](){
        core::Uuid::Bytes bytes{};bytes[0]=0xce;bytes[15]=static_cast<std::uint8_t>(next_id++);
        return core::Uuid{bytes};
    });
    m09::NativeFamilySeedBank bank;
    std::vector<m09::NativeBandCoordinateAuthority> bands;
    std::vector<dsp::EqBandParameters> tonal;
    for(int i=0;i<6;++i) {
        const auto id=ids.band(m09::IntentRole::tonal_eq,{i,m09::AtomFilter::bell,0.707});
        QVERIFY(id);
        const auto band=dsp::EqBandParameters::create(*id,true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0+100.0*i,1.0,0.707});
        QVERIFY(band);
        tonal.push_back(*band.value());
        const auto eq=dsp::ParametricEqParameters::create(tonal);
        QVERIFY(eq);
        bank.tonal.push_back({*eq.value(),{}, {}, {}});
        bands.push_back({m09::IntentRole::tonal_eq,*id,*ids.band_identity(m09::IntentRole::tonal_eq,*id),
            {20.0,18000.0}});
    }
    std::vector<dsp::DynamicEqBandParameters> dynamic;
    for(std::size_t i=0;i<3U;++i) {
        const auto id=ids.dynamic_band(i);
        QVERIFY(id);
        dsp::DynamicEqBandSpec spec;spec.band_id=*id;
        spec.shape=dsp::DynamicEqBellShape{2000.0+100.0*i,0.707};
        spec.control.range_db=-1.0;
        const auto band=dsp::DynamicEqBandParameters::create(spec);
        QVERIFY(band);
        dynamic.push_back(*band.value());
        const auto eq=dsp::DynamicEqParameters::create(dynamic);
        QVERIFY(eq);
        bank.spectral.push_back({*eq.value(),{}, {}});
        bands.push_back({m09::IntentRole::spectral_dynamic_eq,*id,
            *ids.band_identity(m09::IntentRole::spectral_dynamic_eq,*id),{20.0,18000.0}});
    }
    const auto compressor=dsp::CompressorParameters::create(dsp::CompressorDetectorMode::RMS,
        dsp::CompressorChannelLink::LINKED_MAX,-20.0,1.5,6.0,30.0,200.0,50.0,5.0,100.0,0.0);
    QVERIFY(compressor);
    bank.macro[0]=m09::NativeCompressorSeed{*compressor.value(),0.5,-20.0,false};
    m09::AbstractFamilyChoice family;family.tonal_eq_prefix=6U;
    family.spectral_dynamic_eq_prefix=3U;family.macro=m09::MacroMode::linked_max;
    std::vector<m09::NativeRoleAllocation> allocations;
    std::vector<m09::NativeRoleCoordinateAuthority> role_keys;
    for(const auto role:m09::ordered_abstract_roles(family)) {
        const auto allocated=ids.role(role);QVERIFY(allocated);
        allocations.push_back(*allocated);
        role_keys.push_back({role,m09::NativeOwnerAllocations::role_key(role)});
    }
    const auto requests=m09::derive_native_family_coordinate_requests(bank,family,role_keys,bands,48000);
    QVERIFY(requests);
    QCOMPARE(requests->size(),std::size_t{50});
    QVERIFY(!m09::build_native_family_seed(registry,bank,family,allocations,*requests,1U,48000));
    const m09::CandidateCarrier identity{{0x71},{},{0x72},{0x73},{"inventory-fixture"}};
    const auto described=m09::bind_native_family_candidate_with_inventory(registry,bank,family,
        allocations,role_keys,bands,1U,48000,identity,{}, {1.0,{1.0,1.0,1.0,1.0},1U},
        {true,true,true,true},{});
    QVERIFY(described);
    QCOMPARE(described->legal.exact_active_coordinate_count,std::size_t{50});
    QVERIFY(!described->legal.pre_render_proxy.is_bound());
    const std::array<m10::BoundLegalCombinedCandidate,1> entries{described->legal};
    const auto selected=m10::bind_exact_legal_combined_and_select_top32({0x73},entries,true);
    QVERIFY(selected.status==m10::BoundLegalStatus::all_candidates_parameter_budget_excluded);
    QVERIFY(selected.combined_consumer.ledger.front().reason==m10::ConsumerReason::topology_parameter_budget_exceeded);
}
void P2RealNativeProductTest::nativeFamilyBankDoesNotSubstituteUnavailableRoles() {
    namespace m09=a::m09_frozen;
    const auto gain=dsp::GainParameters::create(2.0);
    QVERIFY(gain);
    m09::NativeFamilySeedBank bank;
    bank.gain=m09::NativeLoudnessGainSeed{*gain.value(),2.0,-3.0,false,false};
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::gain;
    const std::array<m09::NativeRoleAllocation,1> allocations{{
        {m09::IntentRole::loudness_gain,id("bd000000-0000-4000-8000-000000000041"),
         uuid("bd000000-0000-4000-8000-000000000042")}}};
    const std::array<m09::NativeRoleCoordinateRequest,1> coordinates{{
        {m09::IntentRole::loudness_gain,{0x11},{0x12},m09::NativeField::gain_db,{},{}}}};
    const auto seed=m09::build_native_family_seed(registry,bank,family,allocations,coordinates,1U,48000);
    QVERIFY(seed);
    QCOMPARE(seed->seed.linked.instances().size(),std::size_t{1});
    bank.gain.reset();
    QVERIFY(!m09::build_native_family_seed(registry,bank,family,allocations,coordinates,1U,48000));
    family.loudness=m09::LoudnessMode::terminal_limiter_only;
    QVERIFY(!m09::native_family_role_payload(bank,family,m09::IntentRole::terminal_limiter));
    family.tonal_eq_prefix=1U;
    QVERIFY(!m09::native_family_role_payload(bank,family,m09::IntentRole::tonal_eq));
}
void P2RealNativeProductTest::nativeRoleAssemblyCreatesActualTypedSeed() {
    namespace m09=a::m09_frozen;
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    m09::AbstractFamilyChoice family;
    family.loudness=m09::LoudnessMode::gain;
    const auto gain=dsp::GainParameters::create(2.0);
    QVERIFY(gain);
    const std::vector<m09::NativeRoleSeed> roles{{
        m09::IntentRole::loudness_gain,id("bd000000-0000-4000-8000-000000000021"),
        uuid("bd000000-0000-4000-8000-000000000022"),*gain.value()}};
    const std::vector<m09::NativeRoleCoordinateRequest> coordinates{{
        m09::IntentRole::loudness_gain,{0x01},{0x02},m09::NativeField::gain_db,{},{}}};
    for(const auto rate:std::array<std::int64_t,6>{44100,48000,88200,96000,176400,192000}) {
        const auto seed=m09::assemble_native_artistic_typed_seed(registry,family,roles,coordinates,1U,rate);
        QVERIFY(seed);
        QCOMPARE(seed->seed.linked.instances().size(),std::size_t{1});
        QVERIFY(seed->seed.linked.instances().front().owner()==dsp::ModuleOwner::REFERENCE_MATCH);
        const auto inventory=m09::native_seed_inventory(*seed);
        QVERIFY(inventory);
        const std::array<double,1> proposal{0.75};
        const auto actual=m09::decode_native_typed_seed(*seed,*inventory,proposal);
        QVERIFY(actual);
        QCOMPARE(std::get<dsp::GainParameters>(actual->graph.bindings.front().parameters).gain_db(),3.0);
    }
    QVERIFY(!m09::assemble_native_artistic_typed_seed(registry,family,roles,coordinates,1U,32000));
    auto wrong=family;
    wrong.loudness=m09::LoudnessMode::gain_with_terminal_limiter;
    QVERIFY(!m09::assemble_native_artistic_typed_seed(registry,wrong,roles,coordinates,1U,48000));
    auto wrong_roles=roles;
    wrong_roles.front().role=m09::IntentRole::macro_compressor;
    QVERIFY(!m09::assemble_native_artistic_typed_seed(registry,family,wrong_roles,coordinates,1U,48000));
    auto wrong_coordinates=coordinates;
    wrong_coordinates.front().role=m09::IntentRole::tonal_eq;
    QVERIFY(!m09::assemble_native_artistic_typed_seed(registry,family,roles,wrong_coordinates,1U,48000));
}
void P2RealNativeProductTest::nativeTypedSeedBuildsRealRefinementTrial() {
    namespace m09=a::m09_frozen;
    namespace m10=a::m10_frozen;
    using F=m09::NativeField;
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    const auto gain_id=id("be000000-0000-4000-8000-000000000001");
    const auto semantic=uuid("be000000-0000-4000-8000-000000000002");
    auto instance=dsp::ModuleInstance::create({
        gain_id,"rgsml.dsp.gain",true,false,false,false,
        dsp::ModuleProvenance::REFERENCE_MATCH,dsp::ModuleOwner::REFERENCE_MATCH,
        dsp::ModuleLinkState::REF_LINKED,semantic,{}});
    QVERIFY(instance);
    auto chain=dsp::ProcessingChain::restore(*registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        11U,{*instance.value()});
    auto gain=dsp::GainParameters::create(1.0);
    QVERIFY(chain&&gain);
    const dsp::ModuleExecutionBinding binding{gain_id,*gain.value()};
    const auto coordinate=m09::make_native_seed_coordinate(*instance.value(),
        binding,{0x10},{0x20},F::gain_db,{}, {},48000);
    QVERIFY(coordinate);
    QCOMPARE(coordinate->immutable_reference_u,0.5);
    QCOMPARE(coordinate->reference_weight,1.0);
    const m09::NativeTypedSeed seed{registry,{*chain.value(),{binding}},{*coordinate}};
    const auto inventory=m09::native_seed_inventory(seed);
    QVERIFY(inventory);
    const std::array<double,1> current{{coordinate->canonical.normalized_u}};
    const auto exact=m09::decode_native_typed_seed(seed,*inventory,current);
    QVERIFY(exact);
    QVERIFY(exact->graph.bindings==seed.seed.bindings);
    const std::array<double,1> proposal{{0.75}};
    auto substituted_inventory=*inventory;
    substituted_inventory.front().normalized_u=0.25;
    QVERIFY(!m09::decode_native_typed_seed(seed,substituted_inventory,proposal));
    const auto trial=m09::build_native_typed_trial(seed,*inventory,proposal,{},
        [&](const m10::PreservedNativeGraph& graph,const auto&,const auto&)
            ->std::optional<m10::ExactExecutionCacheKey>{
            const auto graph_bytes=m10::exact_native_graph_content(
                graph.linked,graph.bindings,*registry);
            if(!graph_bytes)return std::nullopt;
            return m10::ExactExecutionCacheKey{{0x01},*graph_bytes,{0x02},{0x03}};
        });
    QVERIFY(trial);
    QCOMPARE(std::get<dsp::GainParameters>(trial->graph.bindings.front().parameters).gain_db(),3.0);
    QCOMPARE(trial->constraints.active_owned_modules,std::uint32_t{1});
    QCOMPARE(trial->constraints.enabled_artistic_bands,std::uint32_t{0});
    QCOMPARE(trial->constraints.active_coordinates.front().immutable_reference_u,0.5);
    QCOMPARE(trial->constraints.active_coordinates.front().current_u,0.75);
    QVERIFY(seed.seed.bindings.front()==binding);
    auto substituted=seed;
    substituted.coordinates.front().exact_allocated_semantic_node_id=
        uuid("be000000-0000-4000-8000-000000000003");
    QVERIFY(!m09::decode_native_typed_seed(substituted,*inventory,proposal));
    substituted=seed;
    substituted.coordinates.front().canonical.normalized_u=0.25;
    QVERIFY(!m09::native_seed_inventory(substituted));
}
void P2RealNativeProductTest::
genuineM10CandidateRunsPostLinkedP2AndNativeAnalysis() {
    auto registry_value=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry_value);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*registry_value.value()));
    auto manual=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    auto empty=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual&&empty);
    const auto gain_id=id("ba000000-0000-4000-8000-000000000001");
    const auto p2_id=id("ba000000-0000-4000-8000-000000000002");
    // Live registry is factory-less for P2, but frozen Product opt-in
    // in the job attaches the genuine existing P2 implementation.
    // A manual graph requires the opt-in descriptor at creation.
    auto registry_with_p2=dsp::ModuleRegistry::with_streaming_true_peak_preview(
        *registry);
    QVERIFY(registry_with_p2);
    auto product_registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*registry_with_p2.value()));
    auto active_manual=dsp::ProcessingChain::create(*product_registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(active_manual);
    QVERIFY(active_manual.value()->add(gain_id,"rgsml.dsp.gain",0));
    QVERIFY(active_manual.value()->add(p2_id,
        "rgsml.dsp.streaming-true-peak-limiter",1));
    auto gain=dsp::GainParameters::create(0.0);
    auto base_p2=dsp::StreamingTruePeakLimiterParameters::create(
        -1.0,0.0,2);
    QVERIFY(gain&&base_p2);
    const std::vector<dsp::ModuleExecutionBinding> manual_bindings{
        {gain_id,*gain.value()},{p2_id,*base_p2.value()}};
    auto eq=dsp::ParametricEqParameters::create_legacy_default();
    QVERIFY(eq);
    const auto linked_id=id("bb000000-0000-4000-8000-000000000001");
    auto linked_instance=dsp::ModuleInstance::create({
        linked_id,"rgsml.dsp.parametric-eq",true,false,false,false,
        dsp::ModuleProvenance::REFERENCE_MATCH,
        dsp::ModuleOwner::REFERENCE_MATCH,
        dsp::ModuleLinkState::REF_LINKED,
        uuid("bc000000-0000-4000-8000-000000000001"),{}});
    QVERIFY(linked_instance);
    auto linked=dsp::ProcessingChain::restore(
        *product_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        1U,{*linked_instance.value()});
    QVERIFY(linked);
    const std::vector<dsp::ModuleExecutionBinding> artistic{
        {linked_id,*eq.value()}};
    const a::m10_frozen::ExactP2CoordinateNames names{
        {0x50,0x32},{0x01},{0x02}};
    const std::vector<a::m10_frozen::Coordinate> inventory{
        {{0x50,0x32},{0x01},0.5},{{0x50,0x32},{0x02},0.5}};
    const auto inverse=[&](const a::m10_frozen::Coordinate& c,double u)
        ->std::optional<double> {
        // Explicit unit-test M09 inverse, not a production policy.
        return c.stable_parameter_id==names.ceiling_parameter_id
            ?std::optional<double>{-1.0}
            :std::optional<double>{-24.0+48.0*u};
    };
    const auto chosen=a::m10_frozen::bind_m10_p2_joint_coordinates(
        inventory,std::vector<double>{0.5,0.625},
        names,*active_manual.value(),manual_bindings,
        p2_id,"real-p2-product-test",inverse);
    const auto alternative=a::m10_frozen::bind_m10_p2_joint_coordinates(
        inventory,std::vector<double>{0.5,0.5},
        names,*active_manual.value(),manual_bindings,
        p2_id,"real-p2-product-control",inverse);
    QVERIFY(chosen&&alternative);
    const auto fs=core::SampleRate::create(48000);
    const auto fmt=audio::AudioFormat::create(
        *fs.value(),audio::ChannelLayout::STEREO_LR);
    const auto length=core::FrameCount::create(48000*3);
    const auto block=core::FrameCount::create(4096);
    QVERIFY(fs&&fmt&&length&&block);
    auto source=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*length.value());
    QVERIFY(source);
    auto left=source.value()->mutable_view().channel(0);
    auto right=source.value()->mutable_view().channel(1);
    QVERIFY(left&&right);
    for(std::size_t i=0;i<left.value()->size();++i) {
        const double v=0.4*std::sin(
            2.0*std::numbers::pi*440.0*
            static_cast<double>(i)/48000.0);
        (*left.value())[i]=v;(*right.value())[i]=v;
    }
    auto request=render::RenderRequest::create(
        source.value()->view(),source.value()->view().absolute_range(),
        *empty.value(),{},*block.value());
    QVERIFY(request);
    auto prepared=render::render_preview(*request.value(),*registry);
    QVERIFY(prepared);
    auto prepared_owner=std::make_shared<const render::RenderResult>(
        std::move(*prepared.value()));
    const a::OfflineProductOwnerStamp stamp{
        10U,11U,12U,"test-provider","source","test-provider","reference"};
    const auto create=[&](const a::m10_frozen::BoundM10P2Candidate& p2,
                          bool attested=true) {
        return a::M10P2RealNativeProductJob::create(
            stamp,prepared_owner,product_registry,*active_manual.value(),
            manual_bindings,*linked.value(),artistic,p2,*block.value(),
            attested);
    };
    QVERIFY(!create(*chosen,false));
    auto job=create(*chosen);
    auto control=create(*alternative);
    QVERIFY(job&&control);
    QVERIFY(job.value()->identical_upstream_to(*control.value()));
    QVERIFY(job.value()->still_current(
        stamp,prepared_owner,*active_manual.value(),manual_bindings,
        *linked.value(),artistic));
    QVERIFY(!job.value()->authorizes_publication());
    auto actual=job.value()->execute();
    auto baseline=control.value()->execute();
    QVERIFY(actual&&baseline);
    // Product admission keeps the user's P2 settings, never the
    // explicit research optimizer override used by the older path.
    auto preserved=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,product_registry,*active_manual.value(),
        manual_bindings,*linked.value(),artistic,"preserved-user-p2",
        *block.value(),true);
    QVERIFY(preserved);
    auto unchanged=preserved.value()->execute();
    QVERIFY(unchanged);
    QVERIFY(preserved.value()->result_has_expected_scope(*unchanged.value()));
    for(std::size_t c=0;c<2;++c) {
        const auto expected=baseline.value()->view().channel(c);
        const auto observed=unchanged.value()->view().channel(c);
        QVERIFY(expected&&observed);
        QVERIFY(std::equal(expected.value()->begin(),expected.value()->end(),
                           observed.value()->begin(),observed.value()->end()));
    }

    QVERIFY(manual.value()->add(gain_id,"rgsml.dsp.gain",0));
    const auto gain_only=std::span<const dsp::ModuleExecutionBinding>{manual_bindings}.first(1);
    auto without_p2=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,product_registry,*manual.value(),gain_only,
        *linked.value(),artistic,"without-user-p2",*block.value(),true);
    QVERIFY(without_p2);
    auto no_terminal=without_p2.value()->execute();
    QVERIFY(no_terminal);
    QVERIFY(without_p2.value()->result_has_expected_scope(*no_terminal.value()));
    const auto insertion=preserved.value()->execute_stereo_insertion_observation();
    QVERIFY(insertion);
    QVERIFY(preserved.value()->exact_stereo_insertion_content());
    QVERIFY(preserved.value()->stereo_insertion_has_expected_scope(*insertion.value()));
    QVERIFY(!preserved.value()->result_has_expected_scope(*insertion.value()));
    QVERIFY(!preserved.value()->stereo_insertion_has_expected_scope(*unchanged.value()));
    QVERIFY(!job.value()->execute_stereo_insertion_observation());
    QVERIFY(insertion.value()->signatures()==no_terminal.value()->signatures());
    for(std::size_t c=0;c<2;++c) {
        const auto x=insertion.value()->view().channel(c),y=no_terminal.value()->view().channel(c);
        QVERIFY(x&&y);
        QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
    }
    QVERIFY(!without_p2.value()->prepare_exact_pre_p2_prefix());
    QVERIFY(without_p2.value()->preserves_user_terminal());
    QVERIFY(!without_p2.value()->fixed_only());
    auto empty_linked=dsp::ProcessingChain::restore(
        *product_registry,{dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        1U,{});
    QVERIFY(empty_linked);
    auto fixed_job=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,product_registry,*manual.value(),gain_only,
        *empty_linked.value(),{},"real-fixed-baseline",*block.value(),true);
    QVERIFY(fixed_job);
    QVERIFY(fixed_job.value()->fixed_only());
    QVERIFY(fixed_job.value()->same_fixed_baseline_as(*without_p2.value()));
    QVERIFY(!fixed_job.value()->same_fixed_baseline_as(*preserved.value()));
    auto fixed_pcm=fixed_job.value()->execute();
    QVERIFY(fixed_pcm);
    QVERIFY(fixed_job.value()->result_has_expected_scope(*fixed_pcm.value()));
    QVERIFY(fixed_pcm.value()->signatures().empty());
    // Actual native graph identity changes with user P2 state or
    // a distinct linked segment, but Fixed excludes that segment.
    const auto fixed_graph=fixed_job.value()->exact_fixed_graph_content();
    const auto unlinked_graph=without_p2.value()->exact_linked_graph_content();
    QVERIFY(fixed_graph&&unlinked_graph);
    QVERIFY(fixed_graph==without_p2.value()->exact_fixed_graph_content());
    QVERIFY(fixed_graph!=preserved.value()->exact_fixed_graph_content());
    QVERIFY(fixed_job.value()->exact_execution_graph_content()!=
            without_p2.value()->exact_execution_graph_content());
    QVERIFY(unlinked_graph==preserved.value()->exact_linked_graph_content());
    // An owned P2 must be the final REF_LINKED DSP and is part of
    // the exact candidate identity, not the independently fixed graph.
    const auto owned_registry=a::freeze_native_automatch_execution_registry(product_registry);
    QVERIFY(owned_registry&&*owned_registry);
    const auto owned_id=id("bb000000-0000-4000-8000-000000000002");
    const auto owned_node=dsp::ModuleInstance::create({
        owned_id,"rgsml.dsp.streaming-true-peak-limiter",true,false,false,false,
        dsp::ModuleProvenance::REFERENCE_MATCH,dsp::ModuleOwner::REFERENCE_MATCH,
        dsp::ModuleLinkState::REF_LINKED,uuid("bc000000-0000-4000-8000-000000000002"),{}});
    QVERIFY(owned_node);
    const auto owned_chain=dsp::ProcessingChain::restore(**owned_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        1U,{*linked_instance.value(),*owned_node.value()});
    QVERIFY(owned_chain);
    QVERIFY(!dsp::ProcessingChain::restore(**owned_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        1U,{*owned_node.value(),*linked_instance.value()}));
    auto owned_bindings=artistic;
    owned_bindings.push_back({owned_id,*chosen->typed.chosen_p2_parameters()});
    const auto owned_job=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,*owned_registry,*manual.value(),gain_only,
        *owned_chain.value(),owned_bindings,"owned-final-p2",*block.value(),true);
    QVERIFY(owned_job);
    QVERIFY(owned_job.value()->preserves_user_terminal());
    QVERIFY(owned_job.value()->owned_p2_prefix_eligible());
    QVERIFY(owned_job.value()->exact_owned_p2_upstream_content());
    QVERIFY(owned_job.value()->exact_fixed_graph_content()==fixed_graph);
    QVERIFY(owned_job.value()->exact_linked_graph_content()!=unlinked_graph);
    QVERIFY(!a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,*owned_registry,*active_manual.value(),manual_bindings,
        *owned_chain.value(),owned_bindings,"double-p2-rejected",*block.value(),true));
    const auto owned_pcm=owned_job.value()->execute();
    QVERIFY(owned_pcm);
    QVERIFY(owned_job.value()->result_has_expected_scope(*owned_pcm.value()));
    QVERIFY(!without_p2.value()->result_has_expected_scope(*owned_pcm.value()));
    QVERIFY(!owned_job.value()->result_has_expected_scope(*no_terminal.value()));
    QCOMPARE(owned_pcm.value()->signatures().back().instance_id,owned_id);
    QVERIFY(!owned_job.value()->prepare_exact_pre_p2_prefix(0U));
    const auto pre_p2=owned_job.value()->prepare_exact_pre_p2_prefix();
    if(pre_p2) {
        QVERIFY(owned_job.value()->matches_exact_pre_p2_prefix(*pre_p2.value()));
        const auto warm_p2=owned_job.value()->execute_with_exact_pre_p2_prefix(*pre_p2.value());
        QVERIFY(warm_p2);
        QVERIFY(warm_p2.value()->signatures()==owned_pcm.value()->signatures());
        for(std::size_t c=0;c<owned_pcm.value()->view().format().channel_count();++c) {
            const auto x=owned_pcm.value()->view().channel(c),y=warm_p2.value()->view().channel(c);
            QVERIFY(x&&y);
            QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
        }
        auto moved_bindings=owned_bindings;
        const auto moved=dsp::StreamingTruePeakLimiterParameters::create(-3.0,2.0,5);
        QVERIFY(moved);
        moved_bindings.back().parameters=*moved.value();
        const auto moved_job=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
            stamp,prepared_owner,*owned_registry,*manual.value(),gain_only,*owned_chain.value(),
            moved_bindings,"owned-pre-p2-changed",*block.value(),true);
        QVERIFY(moved_job);
        QVERIFY(moved_job.value()->exact_owned_p2_upstream_content()==owned_job.value()->exact_owned_p2_upstream_content());
        QVERIFY(moved_job.value()->matches_exact_pre_p2_prefix(*pre_p2.value()));
        const auto cold_moved=moved_job.value()->execute();
        const auto warm_moved=moved_job.value()->execute_with_exact_pre_p2_prefix(*pre_p2.value());
        QVERIFY(cold_moved&&warm_moved);
        QVERIFY(cold_moved.value()->signatures()==warm_moved.value()->signatures());
        for(std::size_t c=0;c<cold_moved.value()->view().format().channel_count();++c) {
            const auto x=cold_moved.value()->view().channel(c),y=warm_moved.value()->view().channel(c);
            QVERIFY(x&&y);
            QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
        }
    }
    QVERIFY(!owned_job.value()->prepare_exact_fixed_prefix(0U));
    const auto fixed_prefix=owned_job.value()->prepare_exact_fixed_prefix();
    if(fixed_prefix) {
        QVERIFY(owned_job.value()->matches_exact_fixed_prefix(*fixed_prefix.value()));
        QVERIFY(!without_p2.value()->matches_exact_fixed_prefix(*fixed_prefix.value())); // distinct registry owner
        auto changed_owned_bindings=owned_bindings;
        const auto different_p2=dsp::StreamingTruePeakLimiterParameters::create(-2.0,1.0,5);
        QVERIFY(different_p2);
        changed_owned_bindings.back().parameters=*different_p2.value();
        const auto changed_owned=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
            stamp,prepared_owner,*owned_registry,*manual.value(),gain_only,
            *owned_chain.value(),changed_owned_bindings,"owned-final-p2-altered",*block.value(),true);
        QVERIFY(changed_owned);
        QVERIFY(changed_owned.value()->matches_exact_fixed_prefix(*fixed_prefix.value()));
        const auto fresh_changed=changed_owned.value()->execute();
        const auto warm_changed=changed_owned.value()->execute_with_exact_fixed_prefix(*fixed_prefix.value());
        QVERIFY(fresh_changed&&warm_changed);
        QVERIFY(fresh_changed.value()->signatures()==warm_changed.value()->signatures());
        for(std::size_t c=0;c<fresh_changed.value()->view().format().channel_count();++c) {
            const auto x=fresh_changed.value()->view().channel(c),y=warm_changed.value()->view().channel(c);
            QVERIFY(x&&y);
            QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
        }
        std::vector<dsp::ModuleExecutionBinding> changed_fixed(gain_only.begin(),gain_only.end());
        const auto new_gain=dsp::GainParameters::create(1.25);
        QVERIFY(new_gain);
        changed_fixed.front().parameters=*new_gain.value();
        const auto stale_fixed=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
            stamp,prepared_owner,*owned_registry,*manual.value(),changed_fixed,
            *owned_chain.value(),owned_bindings,"changed-fixed-graph",*block.value(),true);
        QVERIFY(stale_fixed);
        QVERIFY(!stale_fixed.value()->matches_exact_fixed_prefix(*fixed_prefix.value()));
        QVERIFY(!stale_fixed.value()->execute_with_exact_fixed_prefix(*fixed_prefix.value()));
        // Strict cache API still refuses the stale prefix. The analysis
        // adapter may instead render the current exact job from scratch.
        const auto stale_cold=stale_fixed.value()->execute();
        const auto fallback=a::M10ExactFixedPrefixJobView{*stale_fixed.value(),*fixed_prefix.value()}.execute();
        QVERIFY(stale_cold&&fallback);
        QVERIFY(stale_cold.value()->signatures()==fallback.value()->signatures());
        for(std::size_t c=0;c<stale_cold.value()->view().format().channel_count();++c) {
            const auto x=stale_cold.value()->view().channel(c),y=fallback.value()->view().channel(c);
            QVERIFY(x&&y);
            QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
        }
        const auto warm=owned_job.value()->execute_with_exact_fixed_prefix(*fixed_prefix.value());
        QVERIFY(warm);
        QVERIFY(warm.value()->signatures()==owned_pcm.value()->signatures());
        for(std::size_t channel=0;channel<owned_pcm.value()->view().format().channel_count();++channel) {
            const auto cold_samples=owned_pcm.value()->view().channel(channel);
            const auto warm_samples=warm.value()->view().channel(channel);
            QVERIFY(cold_samples&&warm_samples);
            QVERIFY(std::equal(cold_samples.value()->begin(),cold_samples.value()->end(),warm_samples.value()->begin()));
        }
    }
    const auto owned_tp=analysis::measure_true_peak_full_resource(owned_pcm.value()->buffer());
    QVERIFY(owned_tp);
    QVERIFY(std::isfinite(owned_tp.value()->global_linear_peak()));
    QVERIFY(owned_tp.value()->global_linear_peak()<=1.0);
    auto bypassed=*active_manual.value();
    QVERIFY(bypassed.set_user_bypass(p2_id,true));
    auto bypass_job=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
        stamp,prepared_owner,product_registry,bypassed,manual_bindings,
        *linked.value(),artistic,"bypassed-user-p2",*block.value(),true);
    QVERIFY(bypass_job);
    auto bypass_pcm=bypass_job.value()->execute();
    QVERIFY(bypass_pcm);
    QVERIFY(bypass_job.value()->result_has_expected_scope(*bypass_pcm.value()));
    for(std::size_t c=0;c<2;++c) {
        const auto expected=no_terminal.value()->view().channel(c);
        const auto observed=bypass_pcm.value()->view().channel(c);
        QVERIFY(expected&&observed);
        QVERIFY(std::equal(expected.value()->begin(),expected.value()->end(),
                           observed.value()->begin(),observed.value()->end()));
    }
    QVERIFY(job.value()->result_has_expected_scope(*actual.value()));
    // Reject a prefix whose REF_LINKED graph revision has changed.
    auto another_linked=dsp::ProcessingChain::restore(
        *product_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},
        2U,{*linked_instance.value()});
    QVERIFY(another_linked);
    const auto stale_job=a::M10P2RealNativeProductJob::create(
        stamp,prepared_owner,product_registry,*active_manual.value(),
        manual_bindings,*another_linked.value(),artistic,*chosen,
        *block.value(),true);
    QVERIFY(stale_job);
    const auto prefix_for_original=job.value()->prepare_exact_pre_p2_prefix();
    QVERIFY(prefix_for_original);
    QVERIFY(!stale_job.value()->execute_with_exact_pre_p2_prefix(
        *prefix_for_original.value()));
    const auto cold_stale=stale_job.value()->execute();
    const auto fallback_stale=a::M10P2ExactPrefixJobView{*stale_job.value(),*prefix_for_original.value()}.execute();
    QVERIFY(cold_stale&&fallback_stale);
    QVERIFY(cold_stale.value()->signatures()==fallback_stale.value()->signatures());
    for(std::size_t c=0;c<cold_stale.value()->view().format().channel_count();++c) {
        const auto x=cold_stale.value()->view().channel(c),y=fallback_stale.value()->view().channel(c);
        QVERIFY(x&&y);
        QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
    }
    // An overly tight RAM budget rejects only caching, never normal
    // P2 Product rendering or the real native analysis path.
    QVERIFY(!job.value()->prepare_exact_pre_p2_prefix(8U));
    const auto prefix=job.value()->prepare_exact_pre_p2_prefix();
    QVERIFY(prefix);
    QVERIFY(!prefix.value()->authorizes_m10_score());
    const auto hot=control.value()->execute_with_exact_pre_p2_prefix(
        *prefix.value());
    QVERIFY(hot);
    const auto cold_view=baseline.value()->view().channel(0);
    const auto hot_view=hot.value()->view().channel(0);
    QVERIFY(cold_view&&hot_view);
    QCOMPARE(cold_view.value()->size(),hot_view.value()->size());
    for(std::size_t i=0;i<cold_view.value()->size();++i)
        QCOMPARE((*cold_view.value())[i],(*hot_view.value())[i]);
    QVERIFY(!actual.value()->signatures().empty());
    QCOMPARE(actual.value()->signatures().back().type_id,
             std::string("rgsml.dsp.streaming-true-peak-limiter"));
    auto v=actual.value()->view().channel(0);
    auto b=baseline.value()->view().channel(0);
    QVERIFY(v&&b);
    bool differs=false;
    for(std::size_t i=0;i<v.value()->size();++i)
        if((*v.value())[i]!=(*b.value())[i]){
            differs=true;break;
        }
    QVERIFY(differs);
    // The M16 analytical True Peak must come from the *actual*
    // output of P2, not M17 or the pre-P2 source.
    const auto m16=analysis::measure_true_peak_full_resource(
        actual.value()->buffer());
    QVERIFY(m16);
    QVERIFY(std::isfinite(m16.value()->global_linear_peak()));
    QVERIFY(m16.value()->global_linear_peak()<=1.0);
    a::ProductNativeOnePassSpec spec;
    spec.current_full_phase6_source_and_grid=true;
    spec.exact_m20_fft_size=4096;
    spec.phase6_active_pcm_frames=48000U*3U;
    spec.exact_stereo_reference_grade=true;
    spec.exact_m19_low_end_gate_same_as_m20_stft=true;
    spec.exact_low_end_zero_side={{true,true,true}};
    spec.spectral_bands={{0,20,80},{1,80,200},{2,200,1000}};
    spec.stereo_bands={{0,20,80},{1,80,200},{2,200,1000}};
    const auto spec_for_authoritative_bridge=spec;
    auto own_gate_spec=spec;
    own_gate_spec.derive_own_m19_temporal_gate=true;
    own_gate_spec.source_support.has_spectral_gate=false;
    own_gate_spec.source_support.spectral_frame_mask={};
    own_gate_spec.source_support.has_width_gate=false;
    own_gate_spec.source_support.retained_width_blocks={};
    const auto own_gate_native=a::measure_real_full_owned_pcm_native_once(*source.value(),own_gate_spec);
    QVERIFY(own_gate_native);
    QVERIFY(!own_gate_native.value()->spectral_seed_carrier);
    auto retain_gate_spec=own_gate_spec;
    retain_gate_spec.retain_native_spectral_energy=true;
    const auto retained_native=a::measure_real_full_owned_pcm_native_once(*source.value(),retain_gate_spec);
    QVERIFY(retained_native);
    QVERIFY(retained_native.value()->spectral_seed_carrier);
    const auto& carrier=*retained_native.value()->spectral_seed_carrier;
    QCOMPARE(carrier.ordinals,retained_native.value()->selected_original_m20_ordinals);
    QCOMPARE(carrier.energy.size(),carrier.ordinals.size());
    QCOMPARE(carrier.grid.size(),retain_gate_spec.spectral_bands.size());
    QCOMPARE(retained_native.value()->tonal.mean_linear_psd,own_gate_native.value()->tonal.mean_linear_psd);
    for(const auto& row:carrier.energy)QCOMPARE(row.size(),carrier.grid.size());
    const auto own_gate=analysis::bind_native_m19_tonal_gate(own_gate_native.value()->levels);
    QVERIFY(own_gate);
    QCOMPARE(own_gate_native.value()->exact_observed_active_frames,own_gate.value()->active_pcm_frames);
    QCOMPARE(own_gate_native.value()->tonal.spectral_all_frames_fallback,!own_gate.value()->available);
    QCOMPARE(own_gate_native.value()->tonal.width_all_scope_fallback,!own_gate.value()->available);
    own_gate_spec.source_support.has_width_gate=true;
    QVERIFY(!a::measure_real_full_owned_pcm_native_once(*source.value(),own_gate_spec));
    // One genuine, preexisting full-resource PCM can now use the
    // SAME native Phase6 M19/M20/P04 analysis without rerendering a
    // candidate. PREPARED and decoded REFERENCE will retain distinct
    // Product owners; no computed observation itself authorizes M07.
    const auto prepared_native=
        a::measure_real_full_owned_pcm_native_once(
            *source.value(),spec_for_authoritative_bridge);
    QVERIFY(prepared_native);
    QCOMPARE(prepared_native.value()->levels.sample_rate_hz,48000);
    QCOMPARE(prepared_native.value()->tonal.sample_rate_hz,48000U);
    QVERIFY(prepared_native.value()->tonal.selected_spectral_windows>0U);
    QVERIFY(!prepared_native.value()->authorizes_m10_or_m12());
    const auto once_per_original_owner=
        a::observe_original_owned_full_source_once(
            *source.value(),
            {"real-prepared-full-track-owner",11U,true},
            spec_for_authoritative_bridge,
            {20.0,18000.0},1e-12,true);
    QVERIFY(once_per_original_owner);
    QCOMPARE(once_per_original_owner.value()->original_m19_m20.
                 scope_frame_count,std::int64_t{48000*3});
    QCOMPARE(once_per_original_owner.value()->full_native.
                 tonal.selected_spectral_windows,
             prepared_native.value()->tonal.selected_spectral_windows);
    QVERIFY(!once_per_original_owner.value()->authorizes_m10_or_m13());
    auto invalid_fft=spec_for_authoritative_bridge;
    invalid_fft.exact_m20_fft_size*=2U;
    QVERIFY(!a::measure_real_full_owned_pcm_native_once(*source.value(),invalid_fft));
    QVERIFY(!a::observe_original_owned_full_source_once(
        *source.value(),{"real-prepared-full-track-owner",11U,true},
        spec_for_authoritative_bridge,{20.0,20001.0},1e-12,true));
    QVERIFY(!a::observe_original_owned_full_source_once(
        *source.value(),{"real-prepared-full-track-owner",11U,true},
        spec_for_authoritative_bridge,{20.0,18000.0},0.0,true));
    QVERIFY(!a::observe_original_owned_full_source_once(
            *source.value(),
            {"missing-or-stale-original",0U,false},
            spec_for_authoritative_bridge,
            {20.0,18000.0},1e-12,true));
    // The REFERENCE is a different genuinely owned PCM buffer, not
    // a second identity label applied to the PREPARED pointer.
    auto independent_gold=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*length.value());
    QVERIFY(independent_gold);
    auto gold_left=independent_gold.value()->mutable_view().channel(0);
    auto gold_right=independent_gold.value()->mutable_view().channel(1);
    QVERIFY(gold_left&&gold_right);
    for(std::size_t i=0;i<gold_left.value()->size();++i) {
        const double reference_sample=0.3*std::sin(
            2.0*std::numbers::pi*660.0*
            static_cast<double>(i)/48000.0);
        (*gold_left.value())[i]=reference_sample;
        (*gold_right.value())[i]=reference_sample;
    }
    const auto source_owner=a::native_product_original_identity(
        stamp,a::OriginalProductRole::prepared);
    const auto gold_owner=a::native_product_original_identity(
        stamp,a::OriginalProductRole::reference);
    QVERIFY(!source_owner.resource_identity.empty());
    QVERIFY(!gold_owner.resource_identity.empty());
    QVERIFY(source_owner.resource_identity!=gold_owner.resource_identity);
    QVERIFY(a::authentic_product_source_identity(
        source_owner,stamp,a::OriginalProductRole::prepared));
    QVERIFY(a::authentic_product_source_identity(
        gold_owner,stamp,a::OriginalProductRole::reference));
    QVERIFY(!a::authentic_product_source_identity(
        gold_owner,stamp,a::OriginalProductRole::prepared));
    auto same_generation_other_file=stamp;
    same_generation_other_file.reference_locator="changed/reference.wav";
    QVERIFY(!a::authentic_product_source_identity(
        gold_owner,same_generation_other_file,
        a::OriginalProductRole::reference));
    auto new_epoch_same_resource=stamp;
    ++new_epoch_same_resource.m18_owner_epoch;
    QVERIFY(!a::authentic_product_source_identity(
        gold_owner,new_epoch_same_resource,
        a::OriginalProductRole::reference));
    // Length delimiting prevents an ambiguous provider/locator split.
    auto ambiguous_a=stamp;
    ambiguous_a.source_provider_id="test-provider.";
    ambiguous_a.source_locator="source";
    auto ambiguous_b=stamp;
    ambiguous_b.source_provider_id="test-provider";
    ambiguous_b.source_locator=".source";
    QVERIFY(a::native_product_original_identity(
        ambiguous_a,a::OriginalProductRole::prepared).resource_identity!=
        a::native_product_original_identity(
        ambiguous_b,a::OriginalProductRole::prepared).resource_identity);
    QVERIFY(!a::measure_original_prepared_reference_native_once(
        *source.value(),source_owner,spec_for_authoritative_bridge,
        *source.value(),gold_owner,spec_for_authoritative_bridge,
        {20.0,18000.0},1e-12,true,true,true));
    auto pair_metadata_spec=spec_for_authoritative_bridge;
    pair_metadata_spec.exact_m20_fft_size=0U; // derive separately from owned PCM
    QVERIFY(!a::measure_original_prepared_reference_native_once(
            *source.value(),source_owner,pair_metadata_spec,
            *independent_gold.value(),gold_owner,pair_metadata_spec,
            {20.0,20001.0},1e-12,true,true,true));
    const auto original_pair=
        a::measure_original_prepared_reference_native_once(
            *source.value(),source_owner,pair_metadata_spec,
            *independent_gold.value(),gold_owner,pair_metadata_spec,
            {20.0,18000.0},1e-12,true,true,true);
    QVERIFY(original_pair);
    auto same_profile=spec_for_authoritative_bridge;
    QVERIFY(a::bind_original_pair_profile_common(same_profile,*original_pair.value()));
    QVERIFY(same_profile.source_support.profile_common_bandwidth);
    QCOMPARE(same_profile.source_support.profile_common_bandwidth->high_hz,18000.0);
    auto wrong_profile=same_profile;
    wrong_profile.source_support.profile_common_bandwidth->high_hz=19000.0;
    QVERIFY(!a::bind_original_pair_profile_common(wrong_profile,*original_pair.value()));
    QCOMPARE(original_pair.value()->prepared.original_m19_m20.
                 owner.resource_identity,source_owner.resource_identity);
    QCOMPARE(original_pair.value()->reference.original_m19_m20.
                 owner.resource_identity,gold_owner.resource_identity);
    QVERIFY(!original_pair.value()->authorizes_m10_or_m12());
    auto definition_spec=pair_metadata_spec;
    definition_spec.derive_own_m19_temporal_gate=true;
    const auto definition_pair=a::measure_original_prepared_reference_native_once(
        *source.value(),source_owner,definition_spec,
        *independent_gold.value(),gold_owner,definition_spec,
        {20.0,18000.0},1e-12,true,true,true);
    QVERIFY(definition_pair);
    QVERIFY(definition_pair.value()->prepared.native_temporal_gate_derived_from_owned_pcm);
    QCOMPARE(definition_pair.value()->reference.exact_density_floor,1e-12);
    QVERIFY(a::bind_product_native_fft_metadata(definition_spec,48000U));
    QVERIFY(a::bind_original_pair_profile_common(definition_spec,*definition_pair.value()));
    const auto definition_measured=a::measure_m10_p2_full_native_once(
        *job.value(),definition_spec,&*prefix.value());
    QVERIFY(definition_measured);
    a::m10_frozen::NativeDefinitionPolicy definition_policy;
    definition_policy.exact_density_floor=1e-12;
    definition_policy.exact_current_registry_and_phase6_policy_attested=true;
    for(std::size_t i=0;i<definition_policy.records.size();++i) {
        const auto& binding=a::m07_frozen::kBindings[i];
        definition_policy.records[i]={std::string(binding.binding_id),
            std::string(binding.source_feature_id),"definition-fixture-"+std::to_string(i)};
    }
    definition_policy.records[9].exact_dependency=definition_policy.records[8].exact_dependency;
    // Two physically distinct Product-owned P2 candidates, same exact
    // Fixed/registry/analysis scope, no nested analyzer workers.
    {
        namespace m=a::m10_frozen;
        auto pair_bindings=owned_bindings;
        const auto different=dsp::StreamingTruePeakLimiterParameters::create(-2.0,1.0,5);
        QVERIFY(different);
        pair_bindings.back().parameters=*different.value();
        const auto second=a::M10P2RealNativeProductJob::create_preserving_user_terminal(
            stamp,prepared_owner,*owned_registry,*manual.value(),gain_only,
            *owned_chain.value(),pair_bindings,"owned-pair-second",*block.value(),true);
        QVERIFY(second);
        const auto serial_a=a::measure_m10_p2_full_native_once(*owned_job.value(),definition_spec);
        const auto serial_b=a::measure_m10_p2_full_native_once(*second.value(),definition_spec);
        QVERIFY(serial_a&&serial_b);
        rgsml::app::offline::SerialWorker executor;
        QVERIFY(!m::measure_distinct_native_trial_pair_for_qualification(executor,
            *owned_job.value(),*owned_job.value(),definition_spec,definition_spec));
        auto wrong_scope=definition_spec;
        wrong_scope.exact_stereo_reference_grade=!wrong_scope.exact_stereo_reference_grade;
        QVERIFY(!m::measure_distinct_native_trial_pair_for_qualification(executor,
            *owned_job.value(),*second.value(),definition_spec,wrong_scope));
        std::atomic<bool> cancel_pair{true};
        QVERIFY(!m::measure_distinct_native_trial_pair_for_qualification(executor,
            *owned_job.value(),*second.value(),definition_spec,definition_spec,&cancel_pair));
        QCOMPARE(executor.worker_calls(),0U);
        auto joined_pair=m::measure_distinct_native_trial_pair_for_qualification(executor,
            *owned_job.value(),*second.value(),definition_spec,definition_spec);
        QVERIFY(joined_pair);
        QVERIFY(joined_pair->dedicated);
        QVERIFY(joined_pair->overlap_us>0);
        QVERIFY(!joined_pair->first->take_for(*second.value(),definition_spec));
        QVERIFY(!joined_pair->first->take_for(*owned_job.value(),wrong_scope));
        auto first_measured=joined_pair->first->take_for(*owned_job.value(),definition_spec);
        auto second_measured=joined_pair->second->take_for(*second.value(),definition_spec);
        QVERIFY(first_measured&&*first_measured&&second_measured&&*second_measured);
        QVERIFY(!joined_pair->first->take_for(*owned_job.value(),definition_spec));
        const auto identical=[](const a::M10P2FullNativeEvidence& x,const a::M10P2FullNativeEvidence& y){
            const auto v=x.native.actual.rendered.view(),w=y.native.actual.rendered.view();
            if(v.format()!=w.format()||v.frame_count()!=w.frame_count()||
               x.native.selected_original_m20_ordinals!=y.native.selected_original_m20_ordinals||
               x.native.exact_observed_active_frames!=y.native.exact_observed_active_frames||
               std::bit_cast<std::uint64_t>(x.m16_actual_p2_output.global_linear_peak())!=
               std::bit_cast<std::uint64_t>(y.m16_actual_p2_output.global_linear_peak()))return false;
            for(std::size_t c=0;c<v.format().channel_count();++c){
                const auto p=v.channel(c),q=w.channel(c);
                if(!p||!q||p.value()->size()!=q.value()->size()||
                   !std::equal(p.value()->begin(),p.value()->end(),q.value()->begin(),
                       [](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);}))
                    return false;
            }
            return true;
        };
        QVERIFY(identical(*serial_a.value(),*first_measured->value()));
        QVERIFY(identical(*serial_b.value(),*second_measured->value()));
        qInfo("Distinct native candidate pair overlap_us=%lld; both PCM and M16 bit-identical",
            static_cast<long long>(joined_pair->overlap_us));
    }
    const auto definitions=a::m10_frozen::build_current_native_definitions(definition_policy,
        *definition_pair.value(),*definition_measured.value(),stamp,
        job.value()->ticket_identity(),definition_spec);
    QVERIFY(definitions);
    QVERIFY(definitions->recheck_candidate_duration_grade);
    QVERIFY(definitions->d03_d04.exact_per_source_grade);
    QVERIFY(!(*definitions->d03_d04.exact_per_source_grade)[0]);
    QVERIFY(!definitions->m19.authority[2].source_reference_grade[1]);
    QVERIFY(!definitions->t01.authoritative_primary_grid.empty());
    auto bad_definition_spec=definition_spec;
    bad_definition_spec.spectral_bands.front().high_hz+=1.0;
    QVERIFY(!a::m10_frozen::build_current_native_definitions(definition_policy,
        *definition_pair.value(),*definition_measured.value(),stamp,
        job.value()->ticket_identity(),bad_definition_spec));
    QVERIFY(!a::m10_frozen::build_current_native_definitions(definition_policy,
        *original_pair.value(),*definition_measured.value(),stamp,
        job.value()->ticket_identity(),definition_spec));
    const auto candidate_native=
        a::measure_real_full_owned_pcm_native_once(
            actual.value()->buffer(),spec_for_authoritative_bridge);
    QVERIFY(candidate_native);
    QVERIFY(!candidate_native.value()->authorizes_m10_or_m12());
    const auto native=a::measure_m10_p2_full_native_once(
        *job.value(),std::move(spec),&*prefix.value());
    QVERIFY(native);
    QVERIFY(native.value()->native.s03_s06.numerical_source_valid);
    QCOMPARE(candidate_native.value()->levels.integrated_lufs.state,
             native.value()->native.actual.levels.integrated_lufs.state);
    QCOMPARE(candidate_native.value()->tonal.selected_spectral_windows,
             native.value()->native.actual.tonal.selected_spectral_windows);
    QCOMPARE(candidate_native.value()->selected_original_m20_ordinals,
             native.value()->native.selected_original_m20_ordinals);
    QVERIFY(native.value()->native.d07_d09.reason==
        a::m05m06_real::P04ProductObservationReason::ready);
    QVERIFY(!native.value()->native.authorizes_m10_or_export());
    QVERIFY(!native.value()->authentic_27_slot_m10_score());
    QVERIFY(!native.value()->authorizes_master_publication());
    QVERIFY(native.value()->native.actual.tonal.selected_spectral_windows>0U);
    QVERIFY(std::isfinite(
        native.value()->m16_actual_p2_output.global_linear_peak()));
    // The complete P2 PCM and M19/M20/M16 must agree on their scope.
    namespace m10=a::m10_frozen;
    QVERIFY(m10::check_m10_p2_native_actual_m16(
        *native.value(),0.0).passes());
    QVERIFY(!m10::check_m10_p2_native_actual_m16(
        *native.value(),-90.0).passes());
    const auto owner=a::native_product_candidate_identity(
        stamp,chosen->typed.base.ticket_identity);
    const auto control_candidate_owner=a::native_product_candidate_identity(
        stamp,"real-p2-cached-canonical-ticket");
    QVERIFY(a::authentic_product_candidate_identity(
        owner,stamp,chosen->typed.base.ticket_identity));
    QVERIFY(!a::authentic_product_candidate_identity(
        owner,stamp,"a-different-candidate"));
    QVERIFY(!a::authentic_product_candidate_identity(
        owner,new_epoch_same_resource,chosen->typed.base.ticket_identity));
    QVERIFY(owner.resource_identity!=
        control_candidate_owner.resource_identity);
    // The authentic full-source pair must REPLACE every P/G numerical
    // family. Even after original real P/G/C PCM, missing canonical
    // M07 Phase6 definitions MUST prevent a score.
    const auto original_three_way=[&]{
        m10::P2OriginalRealNativeTriple triple;
        triple.t02_t06.exact_common={20.0,18000.0};
        const std::array<a::m05m06_real::SourceIdentity,3> owners{{
            source_owner,gold_owner,owner}};
        for(std::size_t k=0;k<3U;++k) {
            triple.t01.actual_sources[k].owner=owners[k];
            triple.t02_t06.sources[k].owner=owners[k];
            triple.d01.source[k].owner=owners[k];
            triple.d07_d09.current_sources[k].owner=owners[k];
            triple.d10_d12.source_owner[k]=owners[k];
            triple.s03_s06.independent_source_owners[k]=owners[k];
        }
        triple.m19.prepared.owner=owners[0];
        triple.m19.reference.owner=owners[1];
        triple.m19.actual_candidate.owner=owners[2];
        triple.s01_s02.prepared.owner=owners[0];
        triple.s01_s02.reference.owner=owners[1];
        triple.s01_s02.actual_candidate.owner=owners[2];
        triple.d02.prepared_owner=owners[0];
        triple.d02.reference_owner=owners[1];
        triple.d02.candidate_owner=owners[2];
        triple.d03_d04.prepared_owner=owners[0];
        triple.d03_d04.reference_owner=owners[1];
        triple.d03_d04.candidate_owner=owners[2];
        return triple;
    };
    auto definition_fixture=original_three_way();
    definition_fixture.t01.authoritative_primary_grid={{4,100.0,110.0,120.0}};
    definition_fixture.t01.exact_native_band_support_prepared_gold[0]={0.75};
    definition_fixture.t01.exact_native_band_support_prepared_gold[1]={0.80};
    definition_fixture.t01.actual_sources[2].integrated_lufs=
        {-12.0,a::m05m06_real::Readiness::measured};
    definition_fixture.t02_t06.exact_common={20.0,18000.0};
    definition_fixture.t02_t06.exact_accepted_density_floor=1e-12;
    const auto retained_definitions=m10::retain_original_native_definitions(definition_fixture);
    QCOMPARE(retained_definitions.t01.authoritative_primary_grid.size(),std::size_t{1});
    QVERIFY(!retained_definitions.t01.actual_sources[2].integrated_lufs.ready());
    const auto definition_content=m10::exact_original_native_definition_content(retained_definitions);
    QVERIFY(!definition_content.empty());
    QVERIFY(definition_content==
        m10::exact_original_native_definition_content(definition_fixture));
    auto changed_definition=retained_definitions;
    changed_definition.t01.exact_native_band_support_prepared_gold[0][0]=0.5;
    QVERIFY(definition_content!=m10::exact_original_native_definition_content(changed_definition));
    changed_definition=retained_definitions;
    changed_definition.d07_d09.per_descriptor_source_grade[0][2]=true;
    QVERIFY(definition_content!=m10::exact_original_native_definition_content(changed_definition));
    // Provenance-only fixture. Its incomplete definitions still cannot
    // become a complete M07 measurement or a numerical winner.
    a::m11_frozen::NativeFixedPopulation fixed_definition_fixture;
    fixed_definition_fixture.exact_independent_fixed_and_endpoint_safety_attested=true;
    fixed_definition_fixture.exact_fixed_ticket=chosen->typed.base.ticket_identity;
    fixed_definition_fixture.exact_fixed_resource_identity=owner.resource_identity;
    fixed_definition_fixture.exact_fixed_source_generation=owner.generation;
    fixed_definition_fixture.exact_m07_generation="current-phase6-test-generation";
    fixed_definition_fixture.original_definition_authority=
        std::make_shared<const m10::P2OriginalRealNativeTriple>(retained_definitions);
    fixed_definition_fixture.exact_definition_authority_content=definition_content;
    const auto resolved=m10::resolve_original_definitions_from_fixed(
        fixed_definition_fixture,*original_pair.value(),stamp,
        "current-phase6-test-generation","new-candidate");
    QVERIFY(resolved);
    const auto resolved_owner=a::native_product_candidate_identity(stamp,"new-candidate");
    QVERIFY(m10::exact_source_owner_equal(resolved->m19.actual_candidate.owner,resolved_owner));
    QVERIFY(m10::exact_source_owner_equal(resolved->s03_s06.independent_source_owners[2],
                                         resolved_owner));
    QVERIFY(!resolved->t01.actual_sources[2].integrated_lufs.ready());
    auto mismatched_profile_definition=*resolved;
    mismatched_profile_definition.t02_t06.exact_common.high_hz=19000.0;
    QVERIFY(!m10::rebind_independent_original_native_pair(
        mismatched_profile_definition,*original_pair.value(),resolved_owner));
    QVERIFY(!m10::resolve_original_definitions_from_fixed(
        fixed_definition_fixture,*original_pair.value(),stamp,"stale-generation","new-candidate"));
    QVERIFY(!m10::resolve_original_definitions_from_fixed(
        fixed_definition_fixture,*original_pair.value(),stamp,
        "current-phase6-test-generation",fixed_definition_fixture.exact_fixed_ticket));
    fixed_definition_fixture.exact_definition_authority_content.back()^=0x01;
    QVERIFY(!m10::resolve_original_definitions_from_fixed(
        fixed_definition_fixture,*original_pair.value(),stamp,
        "current-phase6-test-generation","new-candidate"));
    auto stale_original=original_three_way();
    stale_original.d10_d12.source_owner[1].resource_identity=
        "wrong-independent-reference";
    QCOMPARE(
        m10::bind_p2_original_native_triple_from_independent_full_pair(
            std::move(stale_original),*original_pair.value(),
            *native.value(),owner,48000*3,true).reason,
        m10::P2RealTripleBindingReason::
            missing_owner_or_inconsistent_three_way_scope);
    const auto joined=
        m10::bind_p2_original_native_triple_from_independent_full_pair(
            original_three_way(),*original_pair.value(),
            *native.value(),owner,48000*3,true);
    QCOMPARE(joined.reason,m10::P2RealTripleBindingReason::
        missing_original_source_binding);
    QVERIFY(!joined.fragments);
    QVERIFY(joined.missing_native_family_mask!=0U);
    QVERIFY((joined.missing_native_family_mask&0x03ffU)==joined.missing_native_family_mask);
    // An arbitrary callback-owned triple is NOT allowed to launder the
    // actual P2 measured candidate: all ten source stamps are required.
    auto invalid=m10::bind_p2_original_native_triple_from_real_candidate(
        {},*native.value(),owner,48000*3,true);
    QVERIFY(!invalid.fragments);
    QCOMPARE(invalid.reason,m10::P2RealTripleBindingReason::
        missing_owner_or_inconsistent_three_way_scope);
    // Instantiate the full real Product M10 scorer with an absent
    // upstream P/G triple. Even after genuine rendering, no made-up
    // M21 or partial 27-slot objective may become a cacheable score.
    const auto unbound=m10::measure_and_score_m10_p2_full_native_candidate(
        *job.value(),spec_for_authoritative_bridge,&*prefix.value(),
        "current-phase6-test-generation",true,{},
        0.0,owner,&*original_pair.value(),true,
        [](const a::M10P2FullNativeEvidence&)
            ->std::optional<m10::P2OriginalRealNativeTriple>{
            return std::nullopt;
        });
    QCOMPARE(unbound.reason,
             m10::P2NativeCostReason::missing_triple_native_authority);
    auto joined_receipt=m10::NativeTrialMeasurementReceipt::execute(
        *job.value(),same_profile,&*prefix.value());
    QVERIFY(joined_receipt);
    std::size_t joined_resolutions=0;
    const auto retire_joined=[&]{
        return m10::measure_and_score_m10_p2_full_native_candidate(
            *job.value(),spec_for_authoritative_bridge,&*prefix.value(),
            "current-phase6-test-generation",true,{},0.0,owner,&*original_pair.value(),true,
            [&](const a::M10P2FullNativeEvidence&)->std::optional<m10::P2OriginalRealNativeTriple>{
                ++joined_resolutions;return {};
            },nullptr,nullptr,nullptr,joined_receipt.get());
    };
    QCOMPARE(retire_joined().reason,unbound.reason);
    QCOMPARE(joined_resolutions,std::size_t{1});
    QCOMPARE(retire_joined().reason,m10::P2NativeCostReason::real_render_or_analysis_failed);
    QCOMPARE(joined_resolutions,std::size_t{1});
    // Test the actual bound-coordinate -> Product worker -> genuine
    // P2 native scorer integration, with immutable MANUAL and exact
    // candidate REF_LINKED graph. Absent original P/G native authority
    // fails after the real render, never creates a bogus score.
    // Same full source PCM but a changed REFERENCE selection generation
    // cannot reuse a native P/G pair for a new M10 attempt/cache hit.
    QVERIFY(a::original_pair_matches_product_owner(
        *original_pair.value(),stamp));
    auto newer_reference_stamp=stamp;
    ++newer_reference_stamp.reference_selection_revision;
    QVERIFY(!a::original_pair_matches_product_owner(
        *original_pair.value(),newer_reference_stamp));
    auto newer_source_stamp=stamp;
    ++newer_source_stamp.source_generation;
    QVERIFY(!a::original_pair_matches_product_owner(
        *original_pair.value(),newer_source_stamp));
    const m10::P2NativeProductWorkerScope worker{
        stamp,prepared_owner,product_registry,*active_manual.value(),
        manual_bindings,*block.value(),true};
    const auto missing_original=[](const a::M10P2FullNativeEvidence&)
        ->std::optional<m10::P2OriginalRealNativeTriple>{
        return std::nullopt;
    };
    std::size_t fixed_definition_requests=0U;
    const auto absent_fixed_definitions=[&](const a::M10P2FullNativeEvidence&)
        ->std::optional<m10::P2OriginalRealNativeTriple>{
        ++fixed_definition_requests;return {};
    };
    const auto independent_fixed=m10::measure_current_product_fixed(worker,*original_pair.value(),
        spec_for_authoritative_bridge,"current-phase6-test-generation","fixed-before-m09",
        1U,true,true,absent_fixed_definitions);
    QVERIFY(!independent_fixed); // real render cannot invent absent definitions
    QCOMPARE(fixed_definition_requests,std::size_t{1});
    auto stale_worker=worker;
    stale_worker.current_qt_product_epoch_and_m09_m11_attested=false;
    QVERIFY(!m10::measure_current_product_fixed(stale_worker,*original_pair.value(),
        spec_for_authoritative_bridge,"current-phase6-test-generation","fixed-before-m09",
        1U,true,true,absent_fixed_definitions));
    QCOMPARE(fixed_definition_requests,std::size_t{1});
    const a::NativeAutoMatchWorkerInputs native_worker_input{
        worker,*original_pair.value(),spec_for_authoritative_bridge,
        "current-phase6-test-generation",{0x41},"fixed-worker-entry",1U,
        {1.0,{1.0,1.0,1.0,1.0},1U},{false,false,false,true},0.0,
        true,true,false,false,{},{}};
    bool unexpected_generation=false;
    const auto allocate_band=[&](auto,const auto&)->std::optional<core::Uuid>{
        unexpected_generation=true;return {};
    };
    const auto resolve_authority=[&](const auto&,auto,const auto&){
        unexpected_generation=true;return a::m09_frozen::NativeFamilyBindingAuthority{};
    };
    const auto resolve_band_identity=[&](auto,const auto&)->std::optional<a::m09_frozen::ExactBytes>{
        unexpected_generation=true;return {};
    };
    std::atomic<bool> worker_cancelled_flag{true};
    const auto cancelled_worker=a::run_native_automatch_worker(native_worker_input,
        absent_fixed_definitions,allocate_band,resolve_authority,resolve_band_identity,&worker_cancelled_flag);
    QVERIFY(cancelled_worker.phase==a::NativeAutoMatchWorkerPhase::cancelled);
    QCOMPARE(fixed_definition_requests,std::size_t{1});
    const auto unready_worker=a::run_native_automatch_worker(native_worker_input,
        absent_fixed_definitions,allocate_band,resolve_authority,resolve_band_identity);
    QVERIFY(unready_worker.phase==a::NativeAutoMatchWorkerPhase::unavailable_fixed);
    QCOMPARE(fixed_definition_requests,std::size_t{2});
    QVERIFY(!unexpected_generation);
    // The Product route requires a separately measured Fixed and
    // checks its generation before invoking the native resolver.
    bool unexpected_resolution=false;
    const auto must_not_resolve=[&](const a::M10P2FullNativeEvidence&)
        ->std::optional<m10::P2OriginalRealNativeTriple>{
        unexpected_resolution=true;return std::nullopt;
    };
    const auto preserved_owner=a::native_product_candidate_identity(stamp,"preserved");
    m10::AuthoritativeCostInput protected_input;
    auto rejected=m10::measure_and_score_preserved_terminal_product_worker(
        worker,*linked.value(),artistic,"preserved",spec_for_authoritative_bridge,
        "current-phase6-test-generation",protected_input,0.0,preserved_owner,
        &*original_pair.value(),true,must_not_resolve);
    QCOMPARE(rejected.reason,m10::P2NativeCostReason::stale_or_unattested_product);
    protected_input.independently_measured_fixed.emplace();
    auto& stale_fixed=*protected_input.independently_measured_fixed;
    stale_fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    stale_fixed.exact_fixed_ticket="fixed";
    auto stale_owner=a::native_product_candidate_identity(newer_source_stamp,"fixed");
    stale_fixed.exact_fixed_resource_identity=stale_owner.resource_identity;
    stale_fixed.exact_fixed_source_generation=stale_owner.generation;
    stale_fixed.exact_m07_generation="current-phase6-test-generation";
    rejected=m10::measure_and_score_preserved_terminal_product_worker(
        worker,*linked.value(),artistic,"preserved",spec_for_authoritative_bridge,
        "current-phase6-test-generation",protected_input,0.0,preserved_owner,
        &*original_pair.value(),true,must_not_resolve);
    QCOMPARE(rejected.reason,m10::P2NativeCostReason::stale_or_unattested_product);
    QVERIFY(!unexpected_resolution);
    // Unit-only Fixed provenance fixture; the original feature
    // resolver remains absent, so NO measured candidate is possible.
    auto current_fixed=stale_fixed;
    const auto current_fixed_owner=a::native_product_candidate_identity(stamp,"fixed");
    current_fixed.exact_fixed_resource_identity=current_fixed_owner.resource_identity;
    current_fixed.exact_fixed_source_generation=current_fixed_owner.generation;
    const auto current_fixed_graph=preserved.value()->exact_fixed_graph_content();
    QVERIFY(current_fixed_graph);
    current_fixed.exact_fixed_graph_content=*current_fixed_graph;
    m10::ExactCompletedEvaluationCache preserved_cache{{0x41}};
    const std::string generation="current-phase6-test-generation";
    const m10::PreservedNativeSearchEnvironment env{
        worker,*original_pair.value(),current_fixed,
        spec_for_authoritative_bridge,generation,preserved_cache,0.0,true};
    const m10::PreservedNativeGraph native_graph{*linked.value(),artistic};
    m10::AuthoritativeCostInput native_cost;
    native_cost.canonical_current_tuple={0x43};
    native_cost.exact_topology_evidence_identity={0x44};
    const m10::ExactExecutionCacheKey key{{0x41},{0x42},{0x43},{0x44}};
    const auto bound_key=m10::bind_preserved_native_execution_key(
        key,*preserved.value(),native_cost);
    QVERIFY(bound_key);
    QVERIFY(bound_key->candidate_execution_content!=key.candidate_execution_content);
    QCOMPARE(m10::evaluate_preserved_native_cached(
        env,native_graph,"preserved-test",key,native_cost,true,false,
        must_not_resolve).kind,m10::EvaluationKind::needs_new_attempt);
    QVERIFY(!unexpected_resolution);
    QCOMPARE(m10::evaluate_preserved_native_cached(
        env,native_graph,"preserved-test",key,native_cost,true,true,
        missing_original).kind,m10::EvaluationKind::attempted_failure);
    QCOMPARE(preserved_cache.size(),std::size_t{0});
    auto changed_key=key;
    changed_key.canonical_current_tuple={0x99};
    QCOMPARE(m10::evaluate_preserved_native_cached(
        env,native_graph,"preserved-test",changed_key,native_cost,true,true,
        must_not_resolve).kind,m10::EvaluationKind::preflight_rejected);
    QVERIFY(!unexpected_resolution);
    // Exercise the actual seed-to-refinement entry. A missing original
    // definition resolver cannot turn a physical attempt into a winner.
    const std::array<std::size_t,1> selected_ordinals{{7U}};
    const std::vector<std::vector<m10::Coordinate>> selected_inventory{{inventory[1],inventory[0]}};
    std::size_t typed_builds=0U;
    const auto build_native_trial=[&](std::size_t ordinal,const auto& canonical,
                                     const auto& u)->std::optional<m10::PreservedNativeTrial> {
        ++typed_builds;
        if(ordinal!=7U||canonical.size()!=2U||u.size()!=2U)return std::nullopt;
        return m10::PreservedNativeTrial{native_graph,key,native_cost,true};
    };
    const auto resolve_native_trial=[&](std::size_t,const a::M10P2FullNativeEvidence& m){
        return missing_original(m);
    };
    const auto no_native_winner=m10::run_preserved_native_seed_and_refinement(
        selected_ordinals,selected_inventory,0U,env,build_native_trial,resolve_native_trial);
    QCOMPARE(no_native_winner.reason,m10::RefinementBatchReason::no_complete_seed_or_stale_source);
    QCOMPARE(no_native_winner.total_attempted,std::uint32_t{1});
    QCOMPARE(typed_builds,std::size_t{1});
    QVERIFY(!no_native_winner.winning_refinement_index);
    const std::array<m10::SeedTrial,1> numerical_only{{
        {7U,m10::SeedTrialKind::attempted_complete,
         m10::MeasuredOrderKey{1.0,1.0,0.0,1U,{0x43},{0x44}},true,true}
    }};
    const auto no_native_seed=m10::run_preserved_native_top2(
        numerical_only,selected_inventory,0U,env,build_native_trial,resolve_native_trial);
    QCOMPARE(no_native_seed.reason,m10::RefinementBatchReason::invalid_inventory);
    QCOMPARE(typed_builds,std::size_t{1});
    // The selected M09 ledger is authoritative. An unavailable selected
    // entry consumes no attempt; do not replace it from another ordinal.
    namespace m09=a::m09_frozen;
    m10::BoundLegalCombinedResult selected;
    selected.status=m10::BoundLegalStatus::selected;
    selected.exact_descriptions.resize(1);
    selected.combined_consumer.status=m10::ConsumerStatus::ready;
    selected.combined_consumer.numeric_selected_indices={0U};
    selected.combined_consumer.ledger={{0U,m10::ConsumerReason::selected,true}};
    const std::array<m09::SelectedNativeSeed,1> unavailable{{
        {0U,inventory,nullptr,{}}
    }};
    bool serialized_unavailable=false;
    const auto serializer=[&](const auto&,const auto&,const auto&,const auto&)
        ->std::optional<m10::ExactExecutionCacheKey>{
        serialized_unavailable=true;return std::nullopt;
    };
    const auto unavailable_result=m09::run_selected_native_typed_search(
        selected,unavailable,0U,env,serializer,resolve_native_trial);
    QCOMPARE(unavailable_result.reason,m10::RefinementBatchReason::no_complete_seed_or_stale_source);
    QCOMPARE(unavailable_result.total_attempted,std::uint32_t{0});
    QVERIFY(!serialized_unavailable);
    auto wrong_selection=unavailable;
    wrong_selection[0].exact_combined_ordinal=1U;
    const auto invalid_selection=m09::run_selected_native_typed_search(
        selected,wrong_selection,0U,env,serializer,resolve_native_trial);
    QCOMPARE(invalid_selection.reason,m10::RefinementBatchReason::invalid_inventory);
    QVERIFY(!serialized_unavailable);
    // The production entry may not promote a provenance-only fixture
    // or a selected empty graph to NO_CORRECTION_REQUIRED.
    const a::m08_frozen::AmountConfig requested_amount{0.5,{1.0,1.0,1.0,1.0},11U};
    const std::array<bool,4> requested_domains{{true,true,true,true}};
    const auto production_unready=m09::run_current_native_product_search(
        selected,unavailable,env,requested_amount,requested_domains,true,serializer);
    QCOMPARE(production_unready.status,m09::NativeProductSearchStatus::unavailable);
    QVERIFY(!production_unready.refinement);
    QVERIFY(!serialized_unavailable);
    std::atomic<bool> cancelled{true};
    const auto production_cancelled=m09::run_current_native_product_search(
        selected,unavailable,env,requested_amount,requested_domains,true,serializer,&cancelled);
    QCOMPARE(production_cancelled.status,m09::NativeProductSearchStatus::cancelled);
    QVERIFY(!production_cancelled.refinement);
    QVERIFY(!serialized_unavailable);
    // This synthetic measured score exercises only the M12 graph
    // equality guard. It is NOT a successful native 27-feature run.
    namespace m12=a::m12_frozen;
    auto prediction=std::make_shared<m10::NativePredictionSnapshot>();
    prediction->native_population.resize(27);
    const auto winner_owner=a::native_product_candidate_identity(stamp,
        preserved.value()->ticket_identity());
    prediction->candidate_resource_identity=winner_owner.resource_identity;
    prediction->candidate_generation=winner_owner.generation;
    prediction->exact_candidate_ticket=preserved.value()->ticket_identity();
    prediction->exact_m07_generation=generation;
    auto winner_definitions=original_three_way();
    QVERIFY(m10::rebind_original_candidate_owner(winner_definitions,owner,winner_owner));
    prediction->original_definition_authority=
        std::make_shared<const m10::P2OriginalRealNativeTriple>(
            m10::retain_original_native_definitions(winner_definitions));
    prediction->exact_definition_authority_content=
        m10::exact_original_native_definition_content(*prediction->original_definition_authority);
    const auto winning_linked=preserved.value()->exact_linked_graph_content();
    const auto winning_execution=preserved.value()->exact_execution_graph_content();
    QVERIFY(winning_linked&&winning_execution);
    prediction->exact_linked_graph_content=*winning_linked;
    prediction->exact_execution_graph_content=*winning_execution;
    const m10::MeasuredOrderKey measured_fixture{1.0,1.0,0.0,1U,{0x43},{0x44},
        prediction};
    QVERIFY(m12::matches_preserved_native_winner(
        measured_fixture,*preserved.value(),generation));
    QVERIFY(!m12::matches_preserved_native_winner(
        measured_fixture,*without_p2.value(),generation));
    QVERIFY(!m12::matches_preserved_native_winner(
        measured_fixture,*preserved.value(),"different-generation"));
    const m12::AcceptedPlanAndOwner accepted_fixture{
        uuid("bf200000-0000-4000-8000-000000000001"),
        uuid("bf200000-0000-4000-8000-000000000002"),
        "unit-plan","unit-winner","unit-fixed","unit-scope",
        linked.value()->revision(),true,true,true,false};
    const auto staged=m12::stage_preserved_native_measured_winner(
        accepted_fixture,measured_fixture,worker,native_graph,generation);
    QVERIFY(staged);
    QVERIFY(!staged.value()->authorizes_project_mutation());
    auto forged_prediction=std::make_shared<m10::NativePredictionSnapshot>(*prediction);
    forged_prediction->exact_definition_authority_content.back()^=0x01;
    auto forged_winner=measured_fixture;
    forged_winner.native_prediction=std::move(forged_prediction);
    QVERIFY(!m12::stage_preserved_native_measured_winner(
        accepted_fixture,forged_winner,worker,native_graph,generation));
    auto changed_graph=native_graph;
    QVERIFY(changed_graph.linked.set_user_bypass(linked_id,true));
    QVERIFY(!m12::stage_preserved_native_measured_winner(
        accepted_fixture,measured_fixture,worker,changed_graph,generation));
    auto scope_variant=spec_for_authoritative_bridge;
    const auto native_scope=m10::exact_native_analysis_scope_content(scope_variant);
    QVERIFY(native_scope);
    auto scope_common=scope_variant;
    scope_common.source_support.profile_common_bandwidth=analysis::NativeTonalBandwidth{20.0,18000.0};
    const auto native_common=m10::exact_native_analysis_scope_content(scope_common);
    QVERIFY(native_common&&native_common!=native_scope);
    scope_common.source_support.profile_common_bandwidth->high_hz=19000.0;
    QVERIFY(native_common!=m10::exact_native_analysis_scope_content(scope_common));
    ++scope_variant.phase6_active_pcm_frames;
    QVERIFY(native_scope!=m10::exact_native_analysis_scope_content(scope_variant));
    scope_variant=spec_for_authoritative_bridge;
    scope_variant.source_support.has_width_gate=!scope_variant.source_support.has_width_gate;
    QVERIFY(native_scope!=m10::exact_native_analysis_scope_content(scope_variant));
    scope_variant=spec_for_authoritative_bridge;
    scope_variant.spectral_bands.front().high_hz+=0.125;
    QVERIFY(native_scope!=m10::exact_native_analysis_scope_content(scope_variant));
    scope_variant=spec_for_authoritative_bridge;
    scope_variant.current_full_phase6_source_and_grid=false;
    QVERIFY(!m10::exact_native_analysis_scope_content(scope_variant));
    const auto from_bound=
        m10::measure_and_score_bound_m10_p2_product_worker(
            worker,*linked.value(),artistic,*chosen,
            spec_for_authoritative_bridge,&*prefix.value(),
            "current-phase6-test-generation",{},0.0,owner,&*original_pair.value(),true,
            missing_original);
    QCOMPARE(from_bound.reason,
             m10::P2NativeCostReason::missing_triple_native_authority);
    QVERIFY(!from_bound.complete_measured());
    QVERIFY(!from_bound.as_exact_cache_evidence().
        full_current_render_analysis_hard_gates_attested);
    auto unauthenticated_worker=worker;
    unauthenticated_worker.current_qt_product_epoch_and_m09_m11_attested=
        false;
    const auto no_owner=
        m10::measure_and_score_bound_m10_p2_product_worker(
            unauthenticated_worker,*linked.value(),artistic,*chosen,
            spec_for_authoritative_bridge,&*prefix.value(),
            "current-phase6-test-generation",{},0.0,owner,&*original_pair.value(),true,
            missing_original);
    QCOMPARE(no_owner.reason,
             m10::P2NativeCostReason::stale_or_unattested_product);
    // A stricter M11 TP ceiling rejects the real candidate before
    // any callback may substitute a claimed original triple.
    const auto unsafe_bound=
        m10::measure_and_score_bound_m10_p2_product_worker(
            worker,*linked.value(),artistic,*chosen,
            spec_for_authoritative_bridge,&*prefix.value(),
            "current-phase6-test-generation",{},-90.0,owner,&*original_pair.value(),true,
            missing_original);
    QCOMPARE(unsafe_bound.reason,
             m10::P2NativeCostReason::m08_or_m11_safety_rejected);
    // The frozen refiner can now call the SAME physically measured
    // P2 evaluator through the exact-completed-result cache adapter.
    // No real three-way ORIGINAL native authority -> every attempted
    // render must be a failure, and MUST NOT pollute the cache.
    m10::ExactCompletedEvaluationCache completed_cache{{0xa1,0xb2}};
    const std::vector<double> proposed_u{0.5,0.625};
    const auto real_graph=[&](const m10::BoundM10P2Candidate&)
        ->std::optional<m10::RealP2LinkedCandidateGraph>{
        return m10::RealP2LinkedCandidateGraph{*linked.value(),artistic};
    };
    const auto exact_key=[](const m10::BoundM10P2Candidate&)
        ->std::optional<m10::ExactExecutionCacheKey>{
        return m10::ExactExecutionCacheKey{
            {0xa1,0xb2},{0xc3},{0xd4},{0xe5}};
    };
    const auto run_cached=[&](bool allowed,bool product_current) {
        auto scoped=worker;
        scoped.current_qt_product_epoch_and_m09_m11_attested=
            product_current;
        return m10::evaluate_real_m10_p2_native_cached(
            scoped,inventory,proposed_u,names,p2_id,
            "real-p2-cached-canonical-ticket",
            completed_cache,allowed,
            spec_for_authoritative_bridge,&*prefix.value(),
            "current-phase6-test-generation",{},0.0,
            control_candidate_owner,&*original_pair.value(),true,
            inverse,exact_key,
            [](const m10::BoundM10P2Candidate&){return true;},
            real_graph,missing_original);
    };
    const auto mismatched_scope=m10::P2NativeProductWorkerScope{
        newer_reference_stamp,prepared_owner,product_registry,
        *active_manual.value(),manual_bindings,*block.value(),true};
    const auto stale_cache_attempt=m10::evaluate_real_m10_p2_native_cached(
        mismatched_scope,inventory,proposed_u,names,p2_id,
        "real-p2-cached-canonical-ticket",completed_cache,true,
        spec_for_authoritative_bridge,&*prefix.value(),
        "current-phase6-test-generation",{},0.0,
        control_candidate_owner,
        &*original_pair.value(),true,inverse,exact_key,
        [](const m10::BoundM10P2Candidate&){return true;},
        real_graph,missing_original);
    QCOMPARE(stale_cache_attempt.kind,
             m10::EvaluationKind::preflight_rejected);
    QCOMPARE(completed_cache.size(),std::size_t{0});
    QCOMPARE(run_cached(true,false).kind,
             m10::EvaluationKind::preflight_rejected);
    QCOMPARE(completed_cache.size(),std::size_t{0});
    QCOMPARE(run_cached(false,true).kind,
             m10::EvaluationKind::needs_new_attempt);
    QCOMPARE(completed_cache.size(),std::size_t{0});
    QCOMPARE(run_cached(true,true).kind,
             m10::EvaluationKind::attempted_failure);
    QCOMPARE(completed_cache.size(),std::size_t{0});
    QVERIFY(!completed_cache.poisoned());
    // A real top-two M10 loop must bind the refiner's SORTED coordinate
    // order to M09 inverse + P2 trial ticket, even if M09 furnished an
    // unsorted original topology inventory. No pre-render proxy score
    // can be substituted for an absent full M07-M11 physical score.
    const std::vector<m10::SeedTrial> measured_seed_trials{{
        7U,m10::SeedTrialKind::attempted_complete,
        m10::MeasuredOrderKey{1.0,1.0,0.0,1U,{0x07},{0x70}},
        true,true
    }};
    const std::vector<std::vector<m10::Coordinate>> reverse_m09_inventory{{
        inventory[1],inventory[0]
    }};
    const std::string frozen_m07_definition{
        "current-phase6-test-generation"};
    const m10::RealP2Top2ProductEnvironment refinement_product{
        worker,*original_pair.value(),names,p2_id,completed_cache,
        spec_for_authoritative_bridge,frozen_m07_definition,
        0.0,true,true};
    std::vector<double> first_refinement_u;
    std::size_t actual_preflight_calls=0U;
    const auto full_key_unavailable=[](
        std::size_t,const m10::BoundM10P2Candidate&)
        ->std::optional<m10::ExactExecutionCacheKey>{
        return std::nullopt;
    };
    const auto valid_current=[&](
        std::size_t ordinal,const m10::BoundM10P2Candidate& bound){
        ++actual_preflight_calls;
        return ordinal==7U&&
            !bound.typed.base.ticket_identity.empty()&&
            bound.typed.base.ticket_identity.size()<=128U;
    };
    const auto no_graph=[](
        std::size_t,const m10::BoundM10P2Candidate&)
        ->std::optional<m10::RealP2LinkedCandidateGraph>{
        return std::nullopt;
    };
    const auto sterile_constraints=[&](
        std::size_t ordinal,const std::vector<double>& u)
        ->std::optional<m10::AuthoritativeCostInput> {
        if(ordinal!=7U||u.size()!=2U)return std::nullopt;
        if(first_refinement_u.empty())first_refinement_u=u;
        return m10::AuthoritativeCostInput{};
    };
    const auto no_original=[](
        std::size_t,const a::M10P2FullNativeEvidence&)
        ->std::optional<m10::P2OriginalRealNativeTriple>{
        return std::nullopt;
    };
    const auto first_refinement=
        m10::run_real_m10_p2_frozen_top2_refinements(
            measured_seed_trials,reverse_m09_inventory,0U,
            refinement_product,
            [&](std::size_t ordinal,const m10::Coordinate& coord,
                double u)->std::optional<double>{
                return ordinal==7U?inverse(coord,u):std::nullopt;
            },
            full_key_unavailable,valid_current,no_graph,
            sterile_constraints,no_original);
    QCOMPARE(first_refinement.reason,
             m10::RefinementBatchReason::complete);
    QCOMPARE(first_refinement.total_attempted,std::uint32_t{1});
    QCOMPARE(first_refinement.candidate_refinements.size(),
             std::size_t{1});
    QCOMPARE(actual_preflight_calls,std::size_t{16});
    QCOMPARE(first_refinement_u.size(),std::size_t{2});
    QCOMPARE(first_refinement_u[0],0.25);
    QCOMPARE(first_refinement_u[1],0.5);
    QVERIFY(!first_refinement.authorizes_product_publication());
    const auto before_rejection=actual_preflight_calls;
    auto unauthenticated_refinement=refinement_product;
    unauthenticated_refinement.
        exact_current_m09_m10_m11_inventory_authority_attested=false;
    const auto not_authorized=
        m10::run_real_m10_p2_frozen_top2_refinements(
            measured_seed_trials,reverse_m09_inventory,0U,
            unauthenticated_refinement,
            [&](std::size_t ordinal,const m10::Coordinate& coord,
                double u)->std::optional<double>{
                return ordinal==7U?inverse(coord,u):std::nullopt;
            },
            full_key_unavailable,valid_current,no_graph,
            sterile_constraints,no_original);
    QCOMPARE(not_authorized.reason,
             m10::RefinementBatchReason::invalid_inventory);
    QCOMPARE(actual_preflight_calls,before_rejection);
    auto duplicate_m09_inventory=reverse_m09_inventory;
    duplicate_m09_inventory[0][1]=duplicate_m09_inventory[0][0];
    const auto bad_inventory=
        m10::run_real_m10_p2_frozen_top2_refinements(
            measured_seed_trials,duplicate_m09_inventory,0U,
            refinement_product,
            [&](std::size_t ordinal,const m10::Coordinate& coord,
                double u)->std::optional<double>{
                return ordinal==7U?inverse(coord,u):std::nullopt;
            },
            full_key_unavailable,valid_current,no_graph,
            sterile_constraints,no_original);
    QCOMPARE(bad_inventory.reason,
             m10::RefinementBatchReason::invalid_inventory);
    QCOMPARE(actual_preflight_calls,before_rejection);
    QVERIFY(!from_bound.complete_measured());
    QVERIFY(!unbound.as_exact_cache_evidence().
        full_current_render_analysis_hard_gates_attested);
    const auto* retained=std::get_if<
        dsp::StreamingTruePeakLimiterParameters>(
        &manual_bindings.back().parameters);
    QVERIFY(retained);
    QCOMPARE(retained->drive_db(),0.0);
    QVERIFY(!job.value()->still_current(
        {11U,11U,12U,"test-provider","source","test-provider","reference"},
        prepared_owner,*active_manual.value(),manual_bindings,
        *linked.value(),artistic));
    QVERIFY(active_manual.value()->set_user_bypass(p2_id,true));
    QVERIFY(!job.value()->still_current(
        stamp,prepared_owner,*active_manual.value(),manual_bindings,
        *linked.value(),artistic));
}

void P2RealNativeProductTest::
canonicalP2TrialTicketsCover48OrderedParameters() {
    namespace m10=a::m10_frozen;
    const std::vector<m10::Coordinate> original{
        {{0x50,0x32},{0x02},0.625},
        {{0x50,0x32},{0x01},0.5}};
    QVERIFY(!m10::m10_valid_sorted_coordinate_inventory(original));
    const auto ordered=m10::m10_sort_exact_inventory(original);
    QVERIFY(ordered);
    QCOMPARE(ordered->size(),std::size_t{2});
    QCOMPARE((*ordered)[0].stable_parameter_id,
             std::vector<std::uint8_t>({0x01}));
    const std::vector<double> aligned{0.5,0.625};
    const auto exact=m10::m10_exact_native_trial_ticket(
        7,*ordered,aligned);
    QVERIFY(exact);
    QVERIFY(exact->size()<=128U); // actual P2 typed admission limit
    const auto again=m10::m10_exact_native_trial_ticket(
        7,*ordered,aligned);
    QCOMPARE(exact,again);
    QVERIFY(exact!=m10::m10_exact_native_trial_ticket(
        9,*ordered,aligned));
    QVERIFY(exact!=m10::m10_exact_native_trial_ticket(
        7,*ordered,std::vector<double>{0.5,0.75}));
    QVERIFY(!m10::m10_exact_native_trial_ticket(
        7,original,aligned)); // unsorted gives NO misleading binding
    QVERIFY(!m10::m10_exact_native_trial_ticket(
        7,*ordered,std::vector<double>{0.5}));
    const std::vector<m10::Coordinate> empty;
    QVERIFY(m10::m10_valid_sorted_coordinate_inventory(empty));
    const auto sorted_empty=m10::m10_sort_exact_inventory(empty);
    QVERIFY(sorted_empty&&sorted_empty->empty());
    const auto none=m10::m10_exact_native_trial_ticket(7,empty,{});
    QVERIFY(none);
    QVERIFY(none!=exact);
    QVERIFY(none!=m10::m10_exact_native_trial_ticket(9,empty,{}));
    QVERIFY(!m10::m10_exact_native_trial_ticket(7,empty,std::vector<double>{0.5}));
    auto duplicated=*ordered;
    duplicated[1]=duplicated[0];
    QVERIFY(!m10::m10_sort_exact_inventory(duplicated));
    std::vector<m10::Coordinate> maximum_inventory;
    std::vector<double> maximum_normalized;
    for(std::size_t i=0;i<48U;++i) {
        maximum_inventory.push_back({
            {0x52,0x47,0x53},
            {static_cast<std::uint8_t>(i+1U)},
            0.5});
        maximum_normalized.push_back(0.5);
    }
    const auto maximum=m10::m10_exact_native_trial_ticket(
        31,maximum_inventory,maximum_normalized);
    QVERIFY(maximum);
    QVERIFY(maximum->size()<=128U);
    maximum_normalized[47]=0.625;
    QVERIFY(maximum!=m10::m10_exact_native_trial_ticket(
        31,maximum_inventory,maximum_normalized));
    maximum_normalized[47]=
        std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!m10::m10_exact_native_trial_ticket(
        31,maximum_inventory,maximum_normalized));
}
void P2RealNativeProductTest::adaptiveRamCacheBudgetPreservesColdRender() {
    using namespace a::m10_p2_memory;
    constexpr std::uint64_t mib=1024ULL*1024ULL;
    // The 256 MiB default used in preview is NOT a frozen
    // limitation for AutoMatch. All six Product rates, including
    // 176.4 and 192 kHz, share the same adaptive RAM policy.
    QCOMPARE(budget_from_available_ram(0U),std::size_t{0});
    QCOMPARE(budget_from_available_ram(512ULL*mib),std::size_t{0});
    QCOMPARE(budget_from_available_ram(2048ULL*mib),
             std::size_t{384ULL*mib});
    QCOMPARE(budget_from_available_ram(4096ULL*mib),
             std::size_t{896ULL*mib});
    QCOMPARE(budget_from_available_ram(32768ULL*mib),
             std::size_t{2048ULL*mib});
    QCOMPARE(budget_from_available_ram(4096ULL*mib,8U),
             std::size_t{8U});
    QCOMPARE(budget_from_available_ram(4096ULL*mib,0U),
             std::size_t{0U});
    constexpr std::uint64_t sample_bytes_5m_96k=
        5ULL*60ULL*96000ULL*2ULL*sizeof(double);
    QVERIFY(sample_bytes_5m_96k>
            static_cast<std::uint64_t>(256ULL*mib));
    QVERIFY(sample_bytes_5m_96k<
            static_cast<std::uint64_t>(
                budget_from_available_ram(4096ULL*mib)));
    // 300 s, stereo float64, 192 kHz: ~879 MiB single prefix.
    // No fake downsampling, fixed 256 MiB gate or truncated buffer.
    constexpr std::uint64_t sample_bytes_5m_176k4=
        5ULL*60ULL*176400ULL*2ULL*sizeof(double);
    constexpr std::uint64_t sample_bytes_5m_192k=
        5ULL*60ULL*192000ULL*2ULL*sizeof(double);
    QVERIFY(sample_bytes_5m_176k4>sample_bytes_5m_96k);
    QVERIFY(sample_bytes_5m_192k>sample_bytes_5m_176k4);
    QVERIFY(sample_bytes_5m_176k4>256ULL*mib);
    QVERIFY(sample_bytes_5m_176k4<
        static_cast<std::uint64_t>(
            budget_from_available_ram(8192ULL*mib)));
    QVERIFY(sample_bytes_5m_192k>256ULL*mib);
    QVERIFY(sample_bytes_5m_192k<
        static_cast<std::uint64_t>(
            budget_from_available_ram(8192ULL*mib)));
    // A machine with little available RAM must skip *cache only*.
    QVERIFY(sample_bytes_5m_192k>
        static_cast<std::uint64_t>(
            budget_from_available_ram(2048ULL*mib)));
    QVERIFY(sample_bytes_5m_192k<
        static_cast<std::uint64_t>(
            budget_from_available_ram(32768ULL*mib)));
}

void P2RealNativeProductTest::
streamingP2AndIndependentM16RenderAtAllSixRates_data() {
    QTest::addColumn<int>("sampleRate");
    QTest::newRow("44k1") << 44100;
    QTest::newRow("48k") << 48000;
    QTest::newRow("88k2") << 88200;
    QTest::newRow("96k") << 96000;
    QTest::newRow("176k4") << 176400;
    QTest::newRow("192k") << 192000;
}
void P2RealNativeProductTest::
streamingP2AndIndependentM16RenderAtAllSixRates() {
    QFETCH(int,sampleRate);
    // One second of real DSP+M16 per supported rate; cache
    // admission for five-minute 176.4/192-kHz PCM is checked above.
    // Do not allocate six full five-minute buffers in CI.
    auto basic=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(basic);
    auto opt=dsp::ModuleRegistry::with_streaming_true_peak_preview(
        std::move(*basic.value()));
    QVERIFY(opt);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*opt.value()));
    auto chain=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(chain);
    const auto limiter_id=id("cc000000-0000-4000-8000-000000000001");
    QVERIFY(chain.value()->add(
        limiter_id,"rgsml.dsp.streaming-true-peak-limiter",0));
    const auto params=dsp::StreamingTruePeakLimiterParameters::create(
        -1.0,3.0,2);
    QVERIFY(params);
    const std::vector<dsp::ModuleExecutionBinding> bindings{{
        limiter_id,*params.value()}};
    const auto rate=core::SampleRate::create(sampleRate);
    QVERIFY(rate);
    const auto fmt=audio::AudioFormat::create(
        *rate.value(),audio::ChannelLayout::STEREO_LR);
    const auto frames=core::FrameCount::create(sampleRate);
    const auto block=core::FrameCount::create(4096);
    QVERIFY(fmt&&frames&&block);
    auto source=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());
    QVERIFY(source);
    auto l=source.value()->mutable_view().channel(0);
    auto r=source.value()->mutable_view().channel(1);
    QVERIFY(l&&r);
    for(std::size_t i=0;i<l.value()->size();++i) {
        const double v=0.2*std::sin(2.0*std::numbers::pi*440.0*
            static_cast<double>(i)/static_cast<double>(sampleRate));
        (*l.value())[i]=v;
        (*r.value())[i]=v;
    }
    const auto req=render::RenderRequest::create(
        source.value()->view(),
        source.value()->view().absolute_range(),
        *chain.value(),bindings,*block.value());
    QVERIFY(req);
    const auto rendered=render::render_preview(*req.value(),*registry);
    QVERIFY(rendered);
    QCOMPARE(rendered.value()->view().format().sample_rate().value(),
             sampleRate);
    QCOMPARE(rendered.value()->view().frame_count().value(),
             sampleRate);
    QVERIFY(!rendered.value()->signatures().empty());
    QCOMPARE(rendered.value()->signatures().back().type_id,
             std::string("rgsml.dsp.streaming-true-peak-limiter"));
    // Analyze the real post-P2 samples using independent M16.
    const auto tp=analysis::measure_true_peak_full_resource(
        rendered.value()->buffer());
    QVERIFY(tp);
    QVERIFY(std::isfinite(tp.value()->global_linear_peak()));
    QVERIFY(tp.value()->global_linear_peak()<=1.0);
    // The same P2 algorithm/schema, with a genuine REF_LINKED owner,
    // must emit bit-identical full-resource PCM at every supported Fs.
    const auto owned_registry=a::freeze_native_automatch_execution_registry(registry);
    QVERIFY(owned_registry&&*owned_registry);
    const auto owned_node=dsp::ModuleInstance::create({
        limiter_id,"rgsml.dsp.streaming-true-peak-limiter",true,false,false,false,
        dsp::ModuleProvenance::REFERENCE_MATCH,dsp::ModuleOwner::REFERENCE_MATCH,
        dsp::ModuleLinkState::REF_LINKED,uuid("cc000000-0000-4000-8000-000000000002"),{}});
    QVERIFY(owned_node);
    const auto owned_chain=dsp::ProcessingChain::restore(**owned_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{*owned_node.value()});
    QVERIFY(owned_chain);
    const auto owned_request=render::RenderRequest::create(source.value()->view(),
        source.value()->view().absolute_range(),*owned_chain.value(),bindings,*block.value());
    QVERIFY(owned_request);
    const auto owned=render::render_preview(*owned_request.value(),**owned_registry);
    QVERIFY(owned);
    QCOMPARE(owned.value()->view().absolute_range(),rendered.value()->view().absolute_range());
    for(std::size_t c=0;c<2U;++c) {
        const auto x=owned.value()->view().channel(c),y=rendered.value()->view().channel(c);
        QVERIFY(x&&y);
        QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin(),y.value()->end()));
    }
    const auto linked_tp=analysis::measure_true_peak_full_resource(owned.value()->buffer());
    QVERIFY(linked_tp);
    QCOMPARE(linked_tp.value()->global_linear_peak(),tp.value()->global_linear_peak());
    // Exact cached final P2 render must preserve the cold signatures
    // and samples also for a REF_LINKED terminal-only topology.
    const auto empty_prefix_chain=dsp::ProcessingChain::restore(**owned_registry,
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::REF_LINKED},1U,{});
    QVERIFY(empty_prefix_chain);
    const auto empty_prefix_request=render::RenderRequest::create(source.value()->view(),
        source.value()->view().absolute_range(),*empty_prefix_chain.value(),{},*block.value());
    QVERIFY(empty_prefix_request);
    const auto empty_prefix_pcm=render::render_preview(*empty_prefix_request.value(),**owned_registry);
    QVERIFY(empty_prefix_pcm);
    const auto cached=render::render_preview_p2_cached_prefix(*owned_request.value(),
        *empty_prefix_pcm.value(),**owned_registry);
    QVERIFY(cached);
    QVERIFY(cached.value()->signatures()==owned.value()->signatures());
    for(std::size_t c=0;c<2U;++c) {
        const auto x=cached.value()->view().channel(c),y=owned.value()->view().channel(c);
        QVERIFY(x&&y);
        QVERIFY(std::equal(x.value()->begin(),x.value()->end(),y.value()->begin()));
    }
}

void P2RealNativeProductTest::
canonicalAll27ScoringRequiresRealM11Protection() {
    // Fixtures here are synthetic ONLY to verify gate wiring and mass.
    // Product M10 calls the ten actual source-specific native binders.
    namespace m07=a::m07_frozen;
    namespace m08=a::m08_frozen;
    namespace m10=a::m10_frozen;
    namespace native=a::m05m06_real;
    auto slot=[&](std::size_t index) {
        const auto& b=m07::kBindings[index];
        m08::AuthenticatedPairSlot out{
            std::string{b.binding_id},std::string{b.source_feature_id},
            "unit-test-m07-digest",true,{}};
        const auto n=b.component_share==m07::ComponentShare::thirds
            ?std::size_t{3}:b.component_share==
                m07::ComponentShare::configured_n
                ?std::size_t{2}:std::size_t{1};
        for(std::size_t i=0;i<n;++i)
            out.configured.push_back({
                true,1.0,{12.0,m08::Endpoint::ordinary},
                {9.0,m08::Endpoint::ordinary},10.5,true});
        return out;
    };
    const std::array<m08::DomainAmount,4> domains{{
        {m07::kDomainIds[0],1.0},{m07::kDomainIds[1],1.0},
        {m07::kDomainIds[2],1.0},{m07::kDomainIds[3],1.0}}};
    const auto config=m08::create_amount_config(0.5,domains,11);
    QVERIFY(config.config);
    m10::AuthoritativeCostInput independent;
    independent.amount=*config.config;
    independent.m08_corrective_mask={{true,true,true,true}};
    independent.optimization_target_equals_desired_attested=true;
    independent.exact_m05_m06_source_and_m07_dependency_current=true;
    independent.m11_fixed_and_protected_snapshot_current=true;
    independent.fresh_candidate_render_and_analysis_current=true;
    independent.hard_m11_and_independent_safety_preflight_passed=true;
    independent.m11_full_k_dependency_and_order_attested=true;
    independent.active_owned_modules=2;
    independent.enabled_artistic_bands=3;
    independent.canonical_current_tuple={0x01};
    independent.exact_topology_evidence_identity={0x02};
    for(const auto& b:m07::kBindings) {
        const auto n=b.component_share==m07::ComponentShare::thirds
            ?std::size_t{3}:b.component_share==
                m07::ComponentShare::configured_n
                ?std::size_t{2}:std::size_t{1};
        for(std::size_t i=0;i<n;++i)
            independent.protected_full_k.push_back({
                true,true,true,12.0,9.0,10.5,10.5,0.5});
    }
    native::T01BindingProjection t1{
        slot(0),native::T01BindingFailure::none};
    m07::ExistingNativeSourceFragments fragments;
    fragments.tonal_primary=std::move(t1);
    // Intentionally absent 26 slots: no M10 numeric score.
    const auto incomplete=m10::score_complete_p2_native_fragment_set(
        fragments,independent,"exact-test-phase6",true);
    QCOMPARE(incomplete.reason,
             m10::P2NativeCostReason::incomplete_or_conflicting_m07);
    QCOMPARE(incomplete.m07.populated_count,std::size_t{1});
    QVERIFY(!incomplete.measured);
    QVERIFY(!incomplete.as_exact_cache_evidence().measured);
    QVERIFY(!m10::score_complete_p2_native_fragment_set(
        fragments,independent,"exact-test-phase6",false).measured);
    // Populate all original canonical feature families (no M21 values).
    std::array<m08::AuthenticatedPairSlot,5> tonal{
        slot(1),slot(2),slot(3),slot(4),slot(5)};
    fragments.tonal_scalar=native::TonalBindingProjection{
        tonal,native::TonalBindingProblem::none};
    fragments.macro_d01=native::D01BindingProjection{
        slot(6),native::D01BindingFailure::none};
    fragments.macro_lra=native::LraBindingProjection{
        slot(7),native::LraBindingReason::ready};
    fragments.macro_windowed=native::D03D04SlotProjection{
        std::array<m08::AuthenticatedPairSlot,2>{slot(8),slot(9)},
        native::D03D04SlotFailure::none};
    fragments.micro_events=native::TransientBindingProjection{
        std::array<m08::AuthenticatedPairSlot,3>{
            slot(12),slot(13),slot(14)},
        native::TransientBindingFailure::none};
    fragments.spectral_frame_energy=native::SpectralSlotProjection{
        std::array<m08::AuthenticatedPairSlot,3>{
            slot(15),slot(16),slot(17)},
        native::SpectralSlotFailure::none};
    fragments.macro_loudness=native::M19NativeSlotProjection{
        std::array<m08::AuthenticatedPairSlot,5>{
            slot(10),slot(11),slot(24),slot(25),slot(26)},
        native::M19SlotFailure::none};
    fragments.stereo_broadband=native::M20StereoProjection{
        std::array<m08::AuthenticatedPairSlot,2>{slot(18),slot(19)},
        native::M20StereoFailure::none};
    fragments.stereo_coherent_bands_and_lowend=
        native::CoherentStereoBindingProjection{
            std::array<m08::AuthenticatedPairSlot,4>{
                slot(20),slot(21),slot(22),slot(23)},
            native::CoherentStereoBindingFailure::none};
    const auto full=m10::score_complete_p2_native_fragment_set(
        fragments,independent,"exact-test-phase6",true);
    QCOMPARE(full.m07.populated_count,std::size_t{27});
    QCOMPARE(full.reason,m10::P2NativeCostReason::measured);
    QVERIFY(full.complete_measured());
    QVERIFY(full.as_exact_cache_evidence().
        full_current_render_analysis_hard_gates_attested);
    QVERIFY(!full.authorizes_m12_or_m13());
    // Independent M11/owner denial must veto, despite 27 plausible
    // features and a valid exact numerical objective.
    independent.hard_m11_and_independent_safety_preflight_passed=false;
    const auto denied=m10::score_complete_p2_native_fragment_set(
        fragments,independent,"exact-test-phase6",true);
    QCOMPARE(denied.reason,
             m10::P2NativeCostReason::m08_or_m11_safety_rejected);
    QVERIFY(!denied.measured);
    QVERIFY(!denied.as_exact_cache_evidence().
        full_current_render_analysis_hard_gates_attested);
    // A duplicated slot is rejected, never overwritten by a
    // first-wins or count-based pseudo-complete result.
    auto wrong=fragments;
    wrong.macro_loudness->feature_slots->at(0)=slot(0);
    const auto duplicate=m10::score_complete_p2_native_fragment_set(
        wrong,independent,"exact-test-phase6",true);
    QCOMPARE(duplicate.reason,
             m10::P2NativeCostReason::incomplete_or_conflicting_m07);
}

void P2RealNativeProductTest::
allNativeTripleOwnersAgreeBeforeBuildingAnyFeature() {
    namespace m10=a::m10_frozen;
    namespace native=a::m05m06_real;
    m10::P2OriginalRealNativeTriple all;
    QCOMPARE(m10::bind_all_original_real_native_p2_triple(all).reason,
             m10::P2RealTripleBindingReason::
                missing_owner_or_inconsistent_three_way_scope);
    const std::array<native::SourceIdentity,3> owners{{
        {"prepared-resource",3U,true},
        {"reference-resource",4U,true},
        {"candidate-p2-resource",5U,true}}};
    for(std::size_t i=0;i<3U;++i) {
        all.t01.actual_sources[i].owner=owners[i];
        all.t02_t06.sources[i].owner=owners[i];
        all.d01.source[i].owner=owners[i];
        all.d07_d09.current_sources[i].owner=owners[i];
        all.d10_d12.source_owner[i]=owners[i];
        all.s03_s06.independent_source_owners[i]=owners[i];
    }
    all.m19.prepared.owner=owners[0];
    all.m19.reference.owner=owners[1];
    all.m19.actual_candidate.owner=owners[2];
    all.d02.prepared_owner=owners[0];
    all.d02.reference_owner=owners[1];
    all.d02.candidate_owner=owners[2];
    all.d03_d04.prepared_owner=owners[0];
    all.d03_d04.reference_owner=owners[1];
    all.d03_d04.candidate_owner=owners[2];
    all.s01_s02.prepared.owner=owners[0];
    all.s01_s02.reference.owner=owners[1];
    all.s01_s02.actual_candidate.owner=owners[2];
    auto fresh=all;
    const native::SourceIdentity freshOwner{"new-independent-master",6U,true};
    QVERIFY(m10::rebind_original_candidate_owner(fresh,owners[2],freshOwner));
    QVERIFY(m10::exact_source_owner_equal(fresh.m19.actual_candidate.owner,freshOwner));
    QVERIFY(m10::exact_source_owner_equal(fresh.d10_d12.source_owner[2],freshOwner));
    QVERIFY(m10::exact_source_owner_equal(fresh.t01.actual_sources[0].owner,owners[0]));
    QVERIFY(!m10::rebind_original_candidate_owner(fresh,owners[2],freshOwner));
    auto wrong=all;
    ++wrong.d07_d09.current_sources[2].owner.generation;
    QVERIFY(!m10::rebind_original_candidate_owner(wrong,owners[2],freshOwner));
    QVERIFY(m10::exact_source_owner_equal(wrong.m19.actual_candidate.owner,owners[2]));
    const auto only_missing_definitions=
        m10::bind_all_original_real_native_p2_triple(all);
    QCOMPARE(only_missing_definitions.reason,
             m10::P2RealTripleBindingReason::
                missing_original_source_binding);
    QVERIFY(!only_missing_definitions.fragments);
    QVERIFY(!only_missing_definitions.authorizes_solver());
    // An independent tonal frame for a different candidate generation
    // must not be paired with the correctly stamped M19/M20 Product
    // measurement, even before any possible numeric assembly.
    ++all.t02_t06.sources[2].owner.generation;
    QCOMPARE(m10::bind_all_original_real_native_p2_triple(all).reason,
             m10::P2RealTripleBindingReason::
                missing_owner_or_inconsistent_three_way_scope);
    all.t02_t06.sources[2].owner=owners[2];
    all.d10_d12.source_owner[1].resource_identity="another-reference";
    QCOMPARE(m10::bind_all_original_real_native_p2_triple(all).reason,
             m10::P2RealTripleBindingReason::
                missing_owner_or_inconsistent_three_way_scope);
    all.d10_d12.source_owner[1]=owners[1];
    all.m19.actual_candidate.owner.resource_identity="prepared-resource";
    QCOMPARE(m10::bind_all_original_real_native_p2_triple(all).reason,
             m10::P2RealTripleBindingReason::
                missing_owner_or_inconsistent_three_way_scope);
}

void P2RealNativeProductTest::
m16ActualSafetyRejectsExcessAndInvalidCeilings() {
    namespace m10=a::m10_frozen;
    using Why=m10::P2ActualM16SafetyReason;
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(0.5,0.0).reason,
             Why::within_exact_m11_ceiling);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(1.0,0.0).reason,
             Why::within_exact_m11_ceiling);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(1.00001,0.0).reason,
             Why::exceeded);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(0.9,-1.0).reason,
             Why::exceeded);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(0.8,-1.0).reason,
             Why::within_exact_m11_ceiling);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(0.9,0.1).reason,
             Why::invalid_independent_ceiling);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(
        std::numeric_limits<double>::infinity(),0.0).reason,
        Why::unbound_or_invalid_source);
    QCOMPARE(m10::check_actual_p2_m16_linear_peak(
        0.0,std::numeric_limits<double>::quiet_NaN()).reason,
        Why::invalid_independent_ceiling);
    QVERIFY(!m10::check_actual_p2_m16_linear_peak(0.9,-6.0)
        .authorizes_m12_or_m13());
    m10::NativePredictionSnapshot prediction;
    QVERIFY(!m10::native_prediction_passes_current_m16(prediction,0.0));
    prediction.independent_full_m16_linear_peak=0.8;
    QVERIFY(!m10::native_prediction_passes_current_m16(prediction,0.0));
    prediction.independent_m11_ceiling_db_tp=0.0;
    QVERIFY(m10::native_prediction_passes_current_m16(prediction,0.0));
    // Numerically safe at both ceilings is not the same accepted policy.
    QVERIFY(!m10::native_prediction_passes_current_m16(prediction,-1.0));
    prediction.independent_m11_ceiling_db_tp=-1.0;
    QVERIFY(m10::native_prediction_passes_current_m16(prediction,-1.0));
    prediction.independent_full_m16_linear_peak=0.9;
    QVERIFY(!m10::native_prediction_passes_current_m16(prediction,-1.0));
    prediction.independent_full_m16_linear_peak=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!m10::native_prediction_passes_current_m16(prediction,-1.0));
}
} // namespace
} // namespace rgsml::tests
QTEST_GUILESS_MAIN(rgsml::tests::P2RealNativeProductTest)
#include "test_l3_m10_p2_real_native_product_job.moc"
