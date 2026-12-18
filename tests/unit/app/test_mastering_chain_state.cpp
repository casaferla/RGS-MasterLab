#include "mastering_chain_state.hpp"
#include <rgsml/dsp/multiband_eq_defaults.hpp>
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "internal/l3_manual_match_dsp_conflict.hpp"
#include "internal/dsp_manual_preset_bundle.hpp"
#include "internal/m18_product_controller_binding.hpp"
#include "internal/m18_product_terminal_candidate_binding.hpp"
#include "internal/m18_product_private_session_binding.hpp"
#include "terminal_limiter_state.hpp"
#include "terminal_candidate_gate.hpp"
#include "terminal_playback_frame_map.hpp"
#include "terminal_source_control_bridge.hpp"
#include "terminal_audio_session_gate.hpp"
#include "terminal_private_publication_coordinator.hpp"
#include "terminal_private_render_controller.hpp"
#include "terminal_private_product_session.hpp"
#include "terminal_consumed_output_binding.hpp"
#include "playback_transport_view_model.hpp"
#include "../platform/fake_playback_service.hpp"
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/render_request.hpp>
#include "terminal_limiter_view_model.hpp"
#include <rgsml/dsp/true_peak_limiter_parameters.hpp>
#include <rgsml/render/true_peak_limiter_terminal_candidate.hpp>
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/audio_format.hpp>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <thread>
#include <stdexcept>

#include <rgsml/core/error.hpp>
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/compressor_parameters.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>

#include <QtTest/QTest>
#include <QCoreApplication>
#include <QSignalSpy>

#include <variant>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace rgsml::app;
using namespace rgsml::dsp;
using rgsml::core::Uuid;

[[nodiscard]] Uuid test_uuid(const char* text)
{
    return *Uuid::parse(text).value();
}

[[nodiscard]] ModuleInstanceId test_instance_id(const char* text)
{
    return *ModuleInstanceId::from_uuid(test_uuid(text)).value();
}

class MasteringChainStateTest final : public QObject {
    Q_OBJECT

private slots:
    void defaultTopologyAndCanonicalOrder();
    void ordinaryAdditionalInstancesHaveIndependentPayloadsAndEdits();
    void multibandEqOrdinaryOwnerAndExactIdentity();
    void ordinaryAdditionStateRejectsChangedBaseAndProtectedIdentity();
    void productP2SlotAcquisitionAndReleaseAreAtomic();
    void manualMatchDspsRequireRealFactoriesAndRetainTypedBindings();
    void manualMatchDspsNativeSixRates_data();
    void manualMatchDspsNativeSixRates();
    void productStartupHasFourModulesWithStereoMsInitiallyBypassed();
    void stableInstanceIdsDuringEdits();
    void m18OptInChainEpochBlocksAllFiveEdits();
    void m18ChainRejectsForeignThreadAndProtectsGateRemoval();
    void m18ChainRejectsReentrantAdmissionWithoutLosingProductOwner();
    void m18ActualChainAndTerminalShareOneProductWorkerBarrier();
    void m18TerminalCandidateGateSharesActualProductExportCommitEpoch();
    void m18RendererLegacyVoidInvalidateCannotBypassWorkerEpoch();
    void m18CandidateAdmissionCannotEraseOrReenterItsOwnAuthority();
void m18TerminalStateAuthorityCannotSelfUninstallOrCrossThread();
    void m18PrivateSessionCannotReenterOrEraseItsOwnProductGate();
    void rejectionOfNilOrDuplicateIdentities();
    void gainAndEqParameterUpdates();
    void bypassAndActiveState();
    void executionBindingsGeneration();
    void explicitUserPresetIsOneAtomicM18GatedDspTransaction();
    void optInStereoMsStateAndBindings();
    void restoredFourNodeStereoMsPreservesTypedIdentityAndBypass();
    void terminalLimiterProductStateAndActualPcm();
    void limiterCeilingViewModelDraftAndValidation();
    void terminalOutputAdmissionRejectsObsoleteOwnersAndCeiling();
    void terminalOutputFrameMapPreservesSourceLoopAndSeekCoordinates();
    void terminalPrivateWorkerStagesOnlyCurrentOwnedOutput();
    void terminalPrivateEndToEndRenderInstallAndRollback();
};

void MasteringChainStateTest::multibandEqOrdinaryOwnerAndExactIdentity()
{
    namespace can=app::l3_automatch::canonical;
    namespace m10=app::l3_automatch::m10_frozen;
    auto baseline=ModuleRegistry::create_dsp_package_v1();QVERIFY(baseline);
    auto registry=ModuleRegistry::with_multiband_eq(*baseline.value());QVERIFY(registry);
    const auto gain=test_instance_id("ad420000-0000-4000-8000-000000000001");
    const auto peq=test_instance_id("ad420000-0000-4000-8000-000000000002");
    const auto comp=test_instance_id("ad420000-0000-4000-8000-000000000003");
    const auto stereo=test_instance_id("ad420000-0000-4000-8000-000000000004");
    const auto mb=test_instance_id("ad420000-0000-4000-8000-000000000005");
    const auto chainId=test_uuid("ad420000-0000-4000-8000-000000000010");
    auto state=MasteringChainState::create_product_default(*registry.value(),chainId,gain,peq,comp,stereo);
    QVERIFY(state);
    QCOMPARE(state.value()->module_count(),std::size_t{4}); // no default insertion
    QVERIFY(!can::slot_for_type(can::multiband_eq_type)); // legacy seven-slot ABI untouched
    std::vector<EqBandParameters> bands;
    for(std::size_t i=0;i<32U;++i){
        Uuid::Bytes bytes{};bytes[0]=0xad;bytes[1]=0x42;bytes[6]=0x40;bytes[8]=0x80;
        bytes[14]=0x01;bytes[15]=static_cast<std::uint8_t>(i+1U);
        auto band=EqBandParameters::create(Uuid{bytes},i%3U!=0U,EqFilterType::BELL,
            EqRouting::STEREO,BellPayload{100.0+100.0*static_cast<double>(i),-1.0,1.0});
        QVERIFY(band);bands.push_back(*band.value());
    }
    const auto params=MultiBandEqParameters::create(bands);QVERIFY(params);
    const auto prior=state.value()->execution_bindings();
    const auto reg=state.value()->registry_snapshot();
    const std::vector<can::OrdinaryAddition> additions{{2U,mb,std::string(can::multiband_eq_type),*params.value()}};
    const auto staged=can::stage_ordinary_additions(reg,state.value()->chain(),prior,additions);
    QVERIFY(staged);QVERIFY(!staged->authorizes_apply());
    QVERIFY(staged->before_identity!=staged->after_identity);
    auto owner=state.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings);
    QVERIFY(owner);
    QCOMPARE(owner.value()->module_count(),std::size_t{5});
    QVERIFY(owner.value()->execution_binding(mb)->parameters==ModuleParameterPayload{*params.value()});
    QVERIFY(owner.value()->execution_binding(peq)==state.value()->execution_binding(peq));
    QVERIFY(state.value()->execution_bindings()==prior);
    const auto before=m10::exact_native_graph_content(owner.value()->chain(),owner.value()->execution_bindings(),*reg);
    QVERIFY(before);
    auto editedBand=EqBandParameters::create(bands.front().band_id(),true,EqFilterType::BELL,
        EqRouting::STEREO,BellPayload{100.0,-2.0,1.0});
    QVERIFY(editedBand);bands.front()=*editedBand.value();
    const auto edited=MultiBandEqParameters::create(bands);QVERIFY(edited);
    QVERIFY(owner.value()->set_instance_parameters(mb,*edited.value()));
    const auto after=m10::exact_native_graph_content(owner.value()->chain(),owner.value()->execution_bindings(),*reg);
    QVERIFY(after&&*after!=*before);
    QVERIFY(!owner.value()->set_instance_parameters(mb,state.value()->parametric_eq_parameters()));
    const auto collision=MultiBandEqParameters::create(state.value()->parametric_eq_parameters().bands());
    QVERIFY(collision);QVERIFY(!owner.value()->set_instance_parameters(mb,*collision.value()));
    const std::vector<can::OrdinaryAddition> bad{{2U,mb,std::string(can::multiband_eq_type),*collision.value()}};
    QVERIFY(!can::stage_ordinary_additions(reg,state.value()->chain(),prior,bad));
    const std::vector<core::Uuid> protectedIds{bands.back().band_id()};
    QVERIFY(!can::stage_ordinary_additions(reg,state.value()->chain(),prior,additions,protectedIds));
    QVERIFY(owner.value()->set_user_bypass(mb,true));
    QVERIFY(*owner.value()->is_bypassed(mb).value());
    const MasteringChainState::OrdinaryPrimaryIds primary{gain,peq,comp,std::nullopt,std::nullopt,stereo,std::nullopt};
    auto restored=MasteringChainState::restore_ordinary_instance_graph(
        reg,chainId,owner.value()->chain(),owner.value()->execution_bindings(),primary,{});
    QVERIFY(restored);
    QVERIFY(restored.value()->execution_bindings()==owner.value()->execution_bindings());
    QVERIFY(*restored.value()->is_bypassed(mb).value());
    QVERIFY(!MasteringChainState::restore_ordinary_instance_graph(
        reg,chainId,owner.value()->chain(),owner.value()->execution_bindings(),primary,protectedIds));
    std::vector<Uuid> ids;
    for(const auto& band:bands)ids.push_back(band.band_id());
    const auto neutral=native_mbeq_neutral(ids);QVERIFY(neutral);
    auto native=MasteringChainState::with_native_mbeq(*state.value(),mb,*neutral.value());
    QVERIFY(native&&native.value()->native_mbeq_instance_id()==mb);
    QVERIFY(native.value()->chain().instances().back().instance_id()==mb);
    QVERIFY(*native.value()->is_bypassed(mb).value());
    QVERIFY(!native.value()->is_removable_ordinary_addition(mb));
    QVERIFY(!native.value()->prepare_ordinary_removal_state(mb));
    auto nativePrimary=primary;nativePrimary.native_mbeq=mb;
    auto reopened=MasteringChainState::restore_ordinary_instance_graph(
        reg,chainId,native.value()->chain(),native.value()->execution_bindings(),nativePrimary,{});
    QVERIFY(reopened&&reopened.value()->native_mbeq_instance_id()==mb);
    QVERIFY(reopened.value()->execution_bindings()==native.value()->execution_bindings());
    QVERIFY(!reopened.value()->is_removable_ordinary_addition(mb));
    // Native reset preserves the 32-band identity and produces one revision.
    QVERIFY(native.value()->set_instance_parameters(mb,*edited.value()));
    QVERIFY(native.value()->set_user_bypass(mb,false));
    const auto resetBefore=native.value()->execution_bindings();
    const auto resetRevision=native.value()->chain().revision();
    auto reset=native.value()->prepare_ordinary_reset_state();
    QVERIFY(reset);
    QCOMPARE(reset.value()->chain().revision(),resetRevision+1U);
    QCOMPARE(native.value()->chain().revision(),resetRevision);
    QVERIFY(native.value()->execution_bindings()==resetBefore);
    QCOMPARE(reset.value()->module_count(),native.value()->module_count());
    QVERIFY(reset.value()->native_mbeq_instance_id()==mb);
    QVERIFY(reset.value()->execution_binding(mb)->parameters==ModuleParameterPayload{*neutral.value()});
    QVERIFY(*reset.value()->is_bypassed(mb).value());
    const auto resetAgain=reset.value()->prepare_ordinary_reset_state();
    QVERIFY(resetAgain);
    QCOMPARE(resetAgain.value()->chain().revision(),reset.value()->chain().revision());
    QVERIFY(resetAgain.value()->execution_bindings()==reset.value()->execution_bindings());
    nativePrimary.native_mbeq=peq;
    QVERIFY(!MasteringChainState::restore_ordinary_instance_graph(
        reg,chainId,native.value()->chain(),native.value()->execution_bindings(),nativePrimary,{}));
}

void MasteringChainStateTest::ordinaryAdditionalInstancesHaveIndependentPayloadsAndEdits()
{
    namespace can=app::l3_automatch::canonical;
    auto registry=ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto id=[](int n){
        return test_instance_id(n==1?"ad410000-0000-4000-8000-000000000001":
            n==2?"ad410000-0000-4000-8000-000000000002":
            n==3?"ad410000-0000-4000-8000-000000000003":
            n==4?"ad410000-0000-4000-8000-000000000004":
            n==5?"ad410000-0000-4000-8000-000000000005":
                 "ad410000-0000-4000-8000-000000000006");
    };
    auto state=MasteringChainState::create_product_default(*registry.value(),
        test_uuid("ad410000-0000-4000-8000-000000000010"),id(1),id(2),id(3),id(4));
    QVERIFY(state);
    const auto before=state.value()->execution_bindings();
    const auto bandId=test_uuid("ad410000-0000-4000-8000-000000000011");
    const auto makeEq=[&](double gain){
        auto band=EqBandParameters::create(bandId,true,EqFilterType::BELL,
            EqRouting::STEREO,BellPayload{1200.0,gain,0.707});
        Q_ASSERT(band);return ParametricEqParameters::create({*band.value()});
    };
    const auto eq=makeEq(2.0),editedEq=makeEq(-3.0);
    const auto lateGain=GainParameters::create(4.0),editedGain=GainParameters::create(-1.0);
    QVERIFY(eq&&editedEq&&lateGain&&editedGain);
    const std::vector<can::OrdinaryAddition> additions{
        {2U,id(5),"rgsml.dsp.parametric-eq",*eq.value()},
        {4U,id(6),"rgsml.dsp.gain",*lateGain.value()}};
    const auto staged=can::stage_ordinary_additions(state.value()->registry_snapshot(),
        state.value()->chain(),before,additions);
    QVERIFY(staged);
    auto extra=state.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings);
    QVERIFY(extra);
    QCOMPARE(extra.value()->module_count(),std::size_t{6});
    QVERIFY(extra.value()->execution_bindings()==staged->bindings);
    QVERIFY(state.value()->execution_bindings()==before);
    QVERIFY(extra.value()->eq_instance_id()==id(2));
    QVERIFY(extra.value()->gain_instance_id()==id(1));
    QCOMPARE(extra.value()->chain().instances()[2].instance_id(),id(5));
    QCOMPARE(extra.value()->chain().instances()[5].instance_id(),id(6));

    int admissions=0;bool allow=false;
    extra.value()->set_private_m18_chain_mutation_admission([&](const char*){
        ++admissions;
        return allow?core::Status::success():core::Status::failure(
            core::Error{core::ErrorCode::InvalidState,"test gate"});
    });
    QVERIFY(!extra.value()->set_instance_parameters(id(5),*editedEq.value()));
    QCOMPARE(admissions,1);
    QVERIFY(extra.value()->execution_bindings()==staged->bindings);
    allow=true;
    QVERIFY(extra.value()->set_instance_parameters(id(5),*editedEq.value()));
    QCOMPARE(admissions,2);
    QVERIFY(extra.value()->execution_binding(id(5))->parameters==ModuleParameterPayload{*editedEq.value()});
    QVERIFY(extra.value()->execution_binding(id(2))==state.value()->execution_binding(id(2)));
    QVERIFY(extra.value()->execution_binding(id(6))->parameters==ModuleParameterPayload{*lateGain.value()});
    QVERIFY(!extra.value()->set_instance_parameters(id(5),*editedGain.value())); // wrong DSP type
    QVERIFY(!extra.value()->set_instance_parameters(id(5),state.value()->parametric_eq_parameters())); // band identity collision
    QCOMPARE(admissions,2);
    QVERIFY(extra.value()->set_user_bypass(id(5),true));
    QVERIFY(*extra.value()->is_bypassed(id(5)).value());
    QVERIFY(!*extra.value()->is_bypassed(id(2)).value());

    auto nextChain=extra.value()->chain();
    QVERIFY(nextChain.set_user_bypass(id(5),false));
    auto nextBindings=extra.value()->execution_bindings();
    nextBindings.back().parameters=*editedGain.value();
    QVERIFY(extra.value()->apply_explicit_manual_preset_draft(nextChain,nextBindings));
    QCOMPARE(admissions,4);
    QVERIFY(extra.value()->execution_bindings()==nextBindings);
    QVERIFY(extra.value()->execution_binding(id(1))==state.value()->execution_binding(id(1)));
    QVERIFY(extra.value()->execution_binding(id(6))->parameters==ModuleParameterPayload{*editedGain.value()});
    QVERIFY(!*extra.value()->is_bypassed(id(5)).value());
    const auto* typed=extra.value()->parameters_for_instance<ParametricEqParameters>(id(5));
    QVERIFY(typed&&*typed==*editedEq.value());
    QVERIFY(!extra.value()->parameters_for_instance<GainParameters>(id(5)));
    QVERIFY(!state.value()->parameters_for_instance<ParametricEqParameters>(id(5)));
    const auto priorBindings=extra.value()->execution_bindings();
    const auto priorRevision=extra.value()->chain().revision();
    allow=false;
    QVERIFY(!extra.value()->set_instance_state(id(5),*eq.value(),true));
    QCOMPARE(admissions,5);
    QVERIFY(extra.value()->execution_bindings()==priorBindings);
    QCOMPARE(extra.value()->chain().revision(),priorRevision);
    QVERIFY(!*extra.value()->is_bypassed(id(5)).value());
    allow=true;
    QVERIFY(extra.value()->set_instance_state(id(5),*eq.value(),true));
    QCOMPARE(admissions,6);
    QCOMPARE(extra.value()->chain().revision(),priorRevision+1U);
    QVERIFY(*extra.value()->is_bypassed(id(5)).value());
    QVERIFY(!*extra.value()->is_bypassed(id(2)).value());
    QVERIFY(extra.value()->execution_binding(id(2))==state.value()->execution_binding(id(2)));
    QVERIFY(extra.value()->execution_binding(id(5))->parameters==ModuleParameterPayload{*eq.value()});

    // Restore from the actual expanded graph, not from stale primary payloads
    // or a previously retained copy of the additional bindings.
    const MasteringChainState::OrdinaryPrimaryIds primary{id(1),id(2),id(3),std::nullopt,std::nullopt,id(4),std::nullopt};
    const auto graph=extra.value()->chain();
    const auto saved=extra.value()->execution_bindings();
    const auto restore=[&](const auto& candidate,const auto& bindings,const auto& ids,
                           std::span<const core::Uuid> protectedIds={}){
        return MasteringChainState::restore_ordinary_instance_graph(
            extra.value()->registry_snapshot(),extra.value()->chain_id(),candidate,bindings,ids,protectedIds);
    };
    auto reopened=restore(graph,saved,primary);
    QVERIFY(reopened);
    QVERIFY(!reopened.value()->m18_chain_admission_installed());
    QVERIFY(reopened.value()->execution_bindings()==saved);
    QCOMPARE(reopened.value()->chain().revision(),graph.revision());
    QCOMPARE(reopened.value()->gain_instance_id(),id(1));
    QCOMPARE(reopened.value()->eq_instance_id(),id(2));
    QVERIFY(*reopened.value()->is_bypassed(id(5)).value());
    QVERIFY(!*reopened.value()->is_bypassed(id(2)).value());
    QVERIFY(reopened.value()->set_instance_parameters(id(5),*editedEq.value()));
    QVERIFY(reopened.value()->execution_binding(id(2))==state.value()->execution_binding(id(2)));
    QVERIFY(reopened.value()->execution_binding(id(5))->parameters==ModuleParameterPayload{*editedEq.value()});
    auto badIds=primary;badIds.eq=id(6);QVERIFY(!restore(graph,saved,badIds));
    badIds=primary;badIds.compressor=id(2);QVERIFY(!restore(graph,saved,badIds));
    auto badBindings=saved;std::swap(badBindings[0],badBindings[1]);
    QVERIFY(!restore(graph,badBindings,primary));
    badBindings=saved;badBindings[2].parameters=state.value()->parametric_eq_parameters();
    QVERIFY(!restore(graph,badBindings,primary));
    const std::vector<core::Uuid> protectedIds{id(5).uuid()};
    QVERIFY(!restore(graph,saved,primary,protectedIds));
    // Nothing above publishes to the current project or owner.
    QVERIFY(extra.value()->execution_bindings()==saved);
    QCOMPARE(admissions,6);
}

void MasteringChainStateTest::ordinaryAdditionStateRejectsChangedBaseAndProtectedIdentity()
{
    namespace can=app::l3_automatch::canonical;
    auto registry=ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    auto state=MasteringChainState::create_default(*registry.value(),
        test_uuid("ad420000-0000-4000-8000-000000000001"),
        test_instance_id("ad420000-0000-4000-8000-000000000002"),
        test_instance_id("ad420000-0000-4000-8000-000000000003"),
        test_instance_id("ad420000-0000-4000-8000-000000000004"));
    QVERIFY(state);
    const auto before=state.value()->execution_bindings();
    const auto newId=test_instance_id("ad420000-0000-4000-8000-000000000005");
    const auto gain=GainParameters::create(3.0);QVERIFY(gain);
    const std::vector<can::OrdinaryAddition> additions{
        {3U,newId,"rgsml.dsp.gain",*gain.value()}};
    const auto staged=can::stage_ordinary_additions(state.value()->registry_snapshot(),
        state.value()->chain(),before,additions);
    QVERIFY(staged);
    QVERIFY(state.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings));
    auto changed=staged->bindings;
    changed[0].parameters=*gain.value();
    QVERIFY(!state.value()->prepare_ordinary_additions_state(staged->chain,changed));
    auto reordered=staged->bindings;
    std::swap(reordered[0],reordered[1]);
    QVERIFY(!state.value()->prepare_ordinary_additions_state(staged->chain,reordered));
    const std::vector<core::Uuid> protectedIds{newId.uuid()};
    QVERIFY(!state.value()->prepare_ordinary_additions_state(staged->chain,staged->bindings,protectedIds));
    auto stale=staged->chain;
    QVERIFY(stale.set_user_bypass(newId,true));
    QVERIFY(!state.value()->prepare_ordinary_additions_state(stale,staged->bindings));
    QCOMPARE(state.value()->module_count(),std::size_t{3});
    QVERIFY(state.value()->execution_bindings()==before);
    QVERIFY(!state.value()->execution_binding(newId));
}

void MasteringChainStateTest::productP2SlotAcquisitionAndReleaseAreAtomic()
{
    auto base=ModuleRegistry::create_dsp_package_v1();QVERIFY(base);
    auto registry=ModuleRegistry::with_streaming_true_peak_automatch(std::move(*base.value()));
    QVERIFY(registry);
    auto state=MasteringChainState::create_product_default(*registry.value(),
        test_uuid("ad400000-0000-4000-8000-000000000001"),
        test_instance_id("ad400000-0000-4000-8000-000000000002"),
        test_instance_id("ad400000-0000-4000-8000-000000000003"),
        test_instance_id("ad400000-0000-4000-8000-000000000004"),
        test_instance_id("ad400000-0000-4000-8000-000000000005"));
    QVERIFY(state);
    const auto p2=test_instance_id("ad400000-0000-4000-8000-000000000006");
    auto params=StreamingTruePeakLimiterParameters::create(-1.5,2.0,5);QVERIFY(params);
    const auto before=state.value()->execution_bindings();
    const auto revision=state.value()->chain().revision();
    int admissions=0;
    bool allow=false;
    state.value()->set_private_m18_chain_mutation_admission([&](const char*){
        ++admissions;
        return allow?rgsml::core::Status::success():rgsml::core::Status::failure(
            rgsml::core::Error{rgsml::core::ErrorCode::InvalidState,"test gate"});
    });
    QVERIFY(!state.value()->acquire_manual_p2(p2,*params.value()));
    QVERIFY(!state.value()->streaming_p2_preview_instance_id());
    QCOMPARE(state.value()->chain().revision(),revision);
    allow=true;
    QVERIFY(state.value()->acquire_manual_p2(p2,*params.value()));
    QCOMPARE(state.value()->module_count(),std::size_t{5});
    QVERIFY(state.value()->chain().instances().back().instance_id()==p2);
    QVERIFY(state.value()->chain().instances().back().active());
    QVERIFY(!state.value()->acquire_manual_p2(p2,*params.value()));
    QCOMPARE(admissions,2);
    // Reset staging never requests a lease or changes the real P2 terminal.
    const auto p2Before=state.value()->execution_binding(p2);
    const auto p2Node=state.value()->chain().instances().back();
    const auto reset=state.value()->prepare_ordinary_reset_state();
    QVERIFY(reset);
    QVERIFY(reset.value()->execution_binding(p2)==p2Before);
    QVERIFY(reset.value()->chain().instances().back()==p2Node);
    QVERIFY(reset.value()->streaming_p2_preview_instance_id()==p2);
    QCOMPARE(admissions,2);
    allow=false;
    QVERIFY(!state.value()->release_manual_p2());
    QVERIFY(state.value()->streaming_p2_preview_instance_id());
    allow=true;
    QVERIFY(state.value()->release_manual_p2());
    QVERIFY(!state.value()->streaming_p2_preview_instance_id());
    QVERIFY(!state.value()->streaming_p2_preview_parameters());
    QVERIFY(state.value()->execution_bindings()==before);
    QCOMPARE(state.value()->chain().revision(),revision+2U);
    QCOMPARE(admissions,4);
    QVERIFY(state.value()->release_manual_p2());
    QCOMPARE(admissions,4);
}

void MasteringChainStateTest::manualMatchDspsNativeSixRates_data()
{
    QTest::addColumn<int>("rateHz");
    for(const int rate:{44100,48000,88200,96000,176400,192000})
        QTest::newRow(QByteArray::number(rate).constData())<<rate;
}
void MasteringChainStateTest::manualMatchDspsNativeSixRates()
{
    QFETCH(int,rateHz);
    auto base=ModuleRegistry::create_dsp_package_v1();QVERIFY(base);
    auto c01=ModuleRegistry::with_dynamic_eq_offline(std::move(*base.value()));QVERIFY(c01);
    auto c00=ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));QVERIFY(c00);
    const auto gain=test_instance_id("be100000-0000-4000-8000-000000000011");
    const auto eq=test_instance_id("be100000-0000-4000-8000-000000000012");
    const auto comp=test_instance_id("be100000-0000-4000-8000-000000000013");
    const auto dynamic=test_instance_id("be100000-0000-4000-8000-000000000014");
    const auto transient=test_instance_id("be100000-0000-4000-8000-000000000015");
    auto baseline=MasteringChainState::create_default(*c00.value(),
        test_uuid("be100000-0000-4000-8000-000000000001"),gain,eq,comp);
    QVERIFY(baseline);
    DynamicEqBandSpec spec;
    spec.band_id=test_uuid("be100000-0000-4000-8000-000000000021");
    spec.shape=DynamicEqBellShape{1000.0,0.707};
    spec.control.base_gain_db=3.0;
    spec.control.range_db=-2.0;
    spec.control.threshold_dbfs=-40.0;
    auto band=DynamicEqBandParameters::create(spec);QVERIFY(band);
    auto de=DynamicEqParameters::create({*band.value()});QVERIFY(de);
    auto ts=TransientShaperParameters::create(4.0,-2.0);QVERIFY(ts);
    auto extended=MasteringChainState::with_manual_match_dsps(*baseline.value(),
        dynamic,*de.value(),transient,*ts.value());QVERIFY(extended);
    auto& state=*extended.value();
    const auto rate=core::SampleRate::create(rateHz);QVERIFY(rate);
    const auto format=audio::AudioFormat::create(*rate.value(),audio::ChannelLayout::STEREO_LR);
    const auto frames=core::FrameCount::create(8192);
    const auto block=core::FrameCount::create(256);
    QVERIFY(format&&frames&&block);
    auto pcm=audio::AudioBuffer::create(*format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},*frames.value());QVERIFY(pcm);
    for(std::size_t c=0;c<2;++c) {
        auto channel=pcm.value()->mutable_view().channel(c);QVERIFY(channel);
        for(std::size_t i=0;i<channel.value()->size();++i)
            (*channel.value())[i]=(i%1024<256?0.2:0.04)*std::sin(
                6.283185307179586*1000.0*static_cast<double>(i)/rateHz+0.3*c);
    }
    const auto execute=[&](const MasteringChainState& chain) {
        auto request=render::RenderRequest::create(pcm.value()->view(),
            pcm.value()->view().absolute_range(),chain.chain(),chain.execution_bindings(),*block.value());
        if(!request)return core::Result<render::RenderResult>::failure(*request.error());
        return render::render_preview(*request.value(),*chain.registry_snapshot());
    };
    const auto original=execute(*baseline.value());QVERIFY(original);
    const auto bypassed=execute(state);QVERIFY(bypassed);
    QCOMPARE(original.value()->view().format(),bypassed.value()->view().format());
    QCOMPARE(bypassed.value()->view().absolute_range(),pcm.value()->view().absolute_range());
    for(std::size_t c=0;c<2;++c) {
        const auto a=original.value()->view().channel(c),b=bypassed.value()->view().channel(c);
        QVERIFY(a&&b);QCOMPARE(a.value()->size(),b.value()->size());
        for(std::size_t i=0;i<a.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
    QVERIFY(state.set_user_bypass(dynamic,false));
    const auto eqOnly=execute(state);QVERIFY(eqOnly);
    QVERIFY(state.set_user_bypass(transient,false));
    const auto both=execute(state);QVERIFY(both);
    QCOMPARE(both.value()->view().format(),*format.value());
    QCOMPARE(both.value()->view().absolute_range(),pcm.value()->view().absolute_range());
    QCOMPARE(both.value()->signatures().size(),std::size_t{5});
    QVERIFY(both.value()->signatures()[2].disposition==render::ModuleExecutionDisposition::PROCESSED);
    QVERIFY(both.value()->signatures()[3].disposition==render::ModuleExecutionDisposition::PROCESSED);
    bool changedEq=false,changedTransient=false;
    for(std::size_t c=0;c<2;++c) {
        auto a=original.value()->view().channel(c),b=eqOnly.value()->view().channel(c),
            d=both.value()->view().channel(c);
        QVERIFY(a&&b&&d);
        for(std::size_t i=0;i<d.value()->size();++i) {
            QVERIFY(std::isfinite((*d.value())[i]));
            changedEq|=std::abs((*a.value())[i]-(*b.value())[i])>1e-10;
            changedTransient|=std::abs((*b.value())[i]-(*d.value())[i])>1e-10;
        }
    }
    QVERIFY(changedEq&&changedTransient);
    QVERIFY(state.set_user_bypass(dynamic,true));
    QVERIFY(state.set_user_bypass(transient,true));
    const auto returned=execute(state);QVERIFY(returned);
    for(std::size_t c=0;c<2;++c) {
        auto a=original.value()->view().channel(c),b=returned.value()->view().channel(c);
        QVERIFY(a&&b);
        for(std::size_t i=0;i<a.value()->size();++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
}

void MasteringChainStateTest::manualMatchDspsRequireRealFactoriesAndRetainTypedBindings()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chain=test_uuid("be000000-0000-4000-8000-000000000001");
    const auto gain=test_instance_id("be000000-0000-4000-8000-000000000011");
    const auto eq=test_instance_id("be000000-0000-4000-8000-000000000012");
    const auto comp=test_instance_id("be000000-0000-4000-8000-000000000013");
    const auto dynamic=test_instance_id("be000000-0000-4000-8000-000000000014");
    const auto transient=test_instance_id("be000000-0000-4000-8000-000000000015");
    auto de=DynamicEqParameters::create_default(test_uuid("be000000-0000-4000-8000-000000000016"));
    auto ts=TransientShaperParameters::create_default();
    QVERIFY(de && ts);
    auto baseline=MasteringChainState::create_default(*registry.value(),chain,gain,eq,comp);
    QVERIFY(baseline);
    QVERIFY(!MasteringChainState::with_manual_match_dsps(*baseline.value(),dynamic,*de.value(),transient,*ts.value()));
    auto c01=ModuleRegistry::with_dynamic_eq_offline(std::move(*registry.value()));
    QVERIFY(c01);
    auto c00=ModuleRegistry::with_transient_shaper_offline(std::move(*c01.value()));
    QVERIFY(c00);
    baseline=MasteringChainState::create_default(*c00.value(),chain,gain,eq,comp);
    QVERIFY(baseline);
    QVERIFY(!MasteringChainState::with_manual_match_dsps(*baseline.value(),eq,*de.value(),transient,*ts.value()));
    auto extended=MasteringChainState::with_manual_match_dsps(*baseline.value(),dynamic,*de.value(),transient,*ts.value());
    QVERIFY(extended);
    QCOMPARE(baseline.value()->module_count(),std::size_t{3});
    auto& state=*extended.value();
    QCOMPARE(state.module_count(),std::size_t{5});
    const auto nodes=state.instances();
    const auto bindings=state.execution_bindings();
    QCOMPARE(bindings.size(),nodes.size());
    for(std::size_t i=0;i<nodes.size();++i) {
        QVERIFY(bindings[i].instance_id==nodes[i].instance_id());
        QVERIFY(nodes[i].owner()==ModuleOwner::USER);
        QVERIFY(nodes[i].provenance()==ModuleProvenance::MANUAL);
        QVERIFY(nodes[i].link_state()==ModuleLinkState::UNLINKED);
    }
    QVERIFY(nodes[2].instance_id()==dynamic && nodes[2].user_bypass());
    QVERIFY(nodes[3].instance_id()==transient && nodes[3].user_bypass());
    QVERIFY(nodes[4].instance_id()==comp);
    QVERIFY(std::holds_alternative<DynamicEqParameters>(bindings[2].parameters));
    QVERIFY(std::holds_alternative<TransientShaperParameters>(bindings[3].parameters));
    // An empty/bypassed permanent manual slot is not an ownership conflict.
    using namespace rgsml::app::l3_automatch;
    auto linkedDynamic=ModuleInstance::create({
        test_instance_id("be000000-0000-4000-8000-000000000031"),
        "rgsml.dsp.dynamic-eq",true,false,false,false,
        ModuleProvenance::REFERENCE_MATCH,ModuleOwner::REFERENCE_MATCH,
        ModuleLinkState::REF_LINKED,test_uuid("be000000-0000-4000-8000-000000000032"),{}});
    QVERIFY(linkedDynamic);
    std::vector<ModuleInstance> linked{*linkedDynamic.value()};
    QVERIFY(!conflicting_active_match_dsps(state.instances(),linked));
    QVERIFY(state.set_user_bypass(dynamic,false));
    QVERIFY(protected_manual_match_type(state.instances(),"rgsml.dsp.dynamic-eq"));
    QVERIFY(!protected_manual_match_type(state.instances(),"rgsml.dsp.transient-shaper"));
    QVERIFY(conflicting_active_match_dsps(state.instances(),linked));
    QVERIFY(state.set_user_bypass(dynamic,true));
    QVERIFY(!conflicting_active_match_dsps(state.instances(),linked));
    auto edit=TransientShaperParameters::create(2.0,-1.0);
    QVERIFY(edit);
    QVERIFY(state.set_transient_shaper_parameters(*edit.value()));
    QVERIFY(*state.transient_shaper_parameters()==*edit.value());
    QVERIFY(std::get<TransientShaperParameters>(state.execution_bindings()[3].parameters)==*edit.value());
    // Verify the shared preset codec and one admitted restore preserve
    // the actual new DSP payloads instead of dropping or reinterpreting them.
    namespace presets=rgsml::app::dsp_presets;
    const auto reg=state.registry_snapshot();
    auto preset=presets::capture(state.chain(),state.execution_bindings(),*reg);
    QVERIFY(preset);
    auto encoded=presets::encode_json(*preset.value());
    QVERIFY(encoded);
    auto decoded=presets::decode_json(*encoded.value(),*reg);
    QVERIFY(decoded);
    QVERIFY(state.set_transient_shaper_parameters(*ts.value()));
    auto proposed=presets::prepare_explicit_manual_preset_restore(
        *decoded.value(),state.chain(),state.execution_bindings(),*reg);
    QVERIFY(proposed);
    QVERIFY(state.apply_explicit_manual_preset_draft(
        proposed.value()->proposed_manual_chain,proposed.value()->proposed_bindings));
    QVERIFY(*state.transient_shaper_parameters()==*edit.value());
    // Restore uses the exact persisted order, identities, flags and payloads.
    auto snapshotRegistry=state.registry_snapshot();
    std::vector<ModuleInstance> savedNodes(state.instances().begin(),state.instances().end());
    auto savedChain=ProcessingChain::restore(*snapshotRegistry,state.chain().context(),
        state.chain().revision(),savedNodes);
    QVERIFY(savedChain);
    auto restored=MasteringChainState::restore(snapshotRegistry,chain,*savedChain.value(),
        gain,state.gain_parameters(),eq,state.parametric_eq_parameters(),comp,state.compressor_parameters(),
        std::nullopt,std::nullopt,std::nullopt,std::nullopt,
        dynamic,*state.dynamic_eq_parameters(),transient,*state.transient_shaper_parameters());
    QVERIFY(restored);
    QVERIFY(restored.value()->execution_bindings()==state.execution_bindings());
    QCOMPARE(restored.value()->chain().revision(),state.chain().revision());
    QVERIFY(restored.value()->is_bypassed(dynamic) && *restored.value()->is_bypassed(dynamic).value());
    QVERIFY(!MasteringChainState::restore(snapshotRegistry,chain,*savedChain.value(),
        gain,state.gain_parameters(),eq,state.parametric_eq_parameters(),comp,state.compressor_parameters(),
        std::nullopt,std::nullopt,std::nullopt,std::nullopt,
        dynamic,*state.dynamic_eq_parameters(),std::nullopt,std::nullopt));
    state.set_private_m18_chain_mutation_admission([](const char*) {
        return core::Status::failure(core::Error{core::ErrorCode::InvalidState,"TEST_EPOCH_BLOCKED"});
    });
    QVERIFY(!state.set_transient_shaper_parameters(*ts.value()));
    QVERIFY(*state.transient_shaper_parameters()==*edit.value());
    QVERIFY(!state.set_user_bypass(transient,false));
    QVERIFY(state.is_bypassed(transient) && *state.is_bypassed(transient).value());
    QVERIFY(!MasteringChainState::with_manual_match_dsps(state,dynamic,*de.value(),transient,*ts.value()));
}

void MasteringChainStateTest::
explicitUserPresetIsOneAtomicM18GatedDspTransaction() {
    namespace p=rgsml::app::dsp_presets;
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=test_uuid("da000000-0000-4000-8000-000000000001");
    const auto gain=test_instance_id(
        "da000000-0000-4000-8000-000000000002");
    const auto eq=test_instance_id(
        "da000000-0000-4000-8000-000000000003");
    const auto comp=test_instance_id(
        "da000000-0000-4000-8000-000000000004");
    auto state=MasteringChainState::create_default(
        *registry.value(),chainId,gain,eq,comp);
    QVERIFY(state);
    const auto originalGain=state.value()->gain_parameters();
    const auto originalRevision=state.value()->chain().revision();
    const auto bindings=state.value()->execution_bindings();
    auto preset=p::capture(
        state.value()->chain(),bindings,*registry.value());
    QVERIFY(preset);
    auto changed=GainParameters::create(-6.0);
    QVERIFY(changed);
    preset.value()->modules[0].parameters=*changed.value();
    preset.value()->modules[0].user_bypass=true;
    const auto draft=p::prepare_explicit_manual_preset_restore(
        *preset.value(),state.value()->chain(),bindings,*registry.value());
    QVERIFY(draft);
    std::size_t admissionCalls=0;
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char*)->core::Status {
            ++admissionCalls;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "TEST_BUSY_EPOCH"});
        });
    const auto staged=state.value()->prepare_explicit_manual_preset_state(
        draft.value()->proposed_manual_chain,draft.value()->proposed_bindings);
    QVERIFY(staged);
    QCOMPARE(admissionCalls,std::size_t{0});
    QCOMPARE(staged.value()->gain_parameters(),*changed.value());
    QCOMPARE(staged.value()->chain().revision(),originalRevision+1U);
    QVERIFY(*staged.value()->is_bypassed(gain).value());
    QCOMPARE(state.value()->gain_parameters(),originalGain);
    QCOMPARE(state.value()->chain().revision(),originalRevision);
    QVERIFY(!*state.value()->is_bypassed(gain).value());
    QVERIFY(!state.value()->apply_explicit_manual_preset_draft(
        draft.value()->proposed_manual_chain,
        draft.value()->proposed_bindings));
    QCOMPARE(admissionCalls,std::size_t{1});
    QCOMPARE(state.value()->gain_parameters(),originalGain);
    QCOMPARE(state.value()->chain().revision(),originalRevision);
    QVERIFY(!*state.value()->is_bypassed(gain).value());
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char*)->core::Status {
            ++admissionCalls;
            return core::Status::success();
        });
    QVERIFY(state.value()->apply_explicit_manual_preset_draft(
        draft.value()->proposed_manual_chain,
        draft.value()->proposed_bindings));
    QCOMPARE(admissionCalls,std::size_t{2});
    QCOMPARE(state.value()->gain_parameters(),*changed.value());
    QCOMPARE(state.value()->chain().revision(),originalRevision+1U);
    QVERIFY(*state.value()->is_bypassed(gain).value());
    QCOMPARE(state.value()->chain_id(),chainId);
    QCOMPARE(state.value()->eq_instance_id(),eq);
    QCOMPARE(state.value()->compressor_instance_id(),comp);
    // Reapplying the same stale draft must NOT cross M18 again.
    QVERIFY(!state.value()->apply_explicit_manual_preset_draft(
        draft.value()->proposed_manual_chain,
        draft.value()->proposed_bindings));
    QCOMPARE(admissionCalls,std::size_t{2});
    QCOMPARE(state.value()->execution_bindings()[1].parameters,
             bindings[1].parameters);
}
void MasteringChainStateTest::defaultTopologyAndCanonicalOrder()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chain_id = test_uuid("10000000-0000-4000-8000-000000000001");
    const auto gain_id = test_instance_id("10000000-0000-4000-8000-000000000010");
    const auto eq_id = test_instance_id("10000000-0000-4000-8000-000000000020");
    const auto comp_id = test_instance_id("10000000-0000-4000-8000-000000000030");

    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id, comp_id);
    QVERIFY(state);

    QCOMPARE(state.value()->chain_id(), chain_id);
    QCOMPARE(state.value()->module_count(), std::size_t{3});
    const auto instances = state.value()->instances();
    QCOMPARE(instances.size(), std::size_t{3});

    // Index 0: Input Gain
    QCOMPARE(instances[0].module_type_id(), std::string_view("rgsml.dsp.gain"));
    QCOMPARE(instances[0].instance_id(), gain_id);

    // Index 1: Parametric EQ
    QCOMPARE(instances[1].module_type_id(), std::string_view("rgsml.dsp.parametric-eq"));
    QCOMPARE(instances[1].instance_id(), eq_id);

    // Index 2: Compressor
    QCOMPARE(instances[2].module_type_id(), std::string_view("rgsml.dsp.compressor"));
    QCOMPARE(instances[2].instance_id(), comp_id);

    // Verify newly materialized Compressor is initially user-bypassed
    auto comp_bypass = state.value()->is_bypassed(comp_id);
    QVERIFY(comp_bypass);
    QVERIFY(*comp_bypass.value());
}

void MasteringChainStateTest::productStartupHasFourModulesWithStereoMsInitiallyBypassed()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId = test_uuid("70000000-0000-4000-8000-000000000001");
    const auto gainId = test_instance_id("70000000-0000-4000-8000-000000000011");
    const auto eqId = test_instance_id("70000000-0000-4000-8000-000000000012");
    const auto compId = test_instance_id("70000000-0000-4000-8000-000000000014");
    const auto stereoId = test_instance_id("70000000-0000-4000-8000-000000000015");
    auto state = MasteringChainState::create_product_default(
        *registry.value(), chainId, gainId, eqId, compId, stereoId);
    QVERIFY(state);
    QCOMPARE(state.value()->module_count(), std::size_t{4});
    const auto instances = state.value()->instances();
    QCOMPARE(instances[0].module_type_id(), std::string_view("rgsml.dsp.gain"));
    QCOMPARE(instances[1].module_type_id(), std::string_view("rgsml.dsp.parametric-eq"));
    QCOMPARE(instances[2].module_type_id(), std::string_view("rgsml.dsp.compressor"));
    QCOMPARE(instances[3].module_type_id(), std::string_view("rgsml.dsp.stereo-ms"));
    QCOMPARE(instances[0].instance_id(), gainId);
    QCOMPARE(instances[1].instance_id(), eqId);
    QCOMPARE(instances[2].instance_id(), compId);
    QCOMPARE(instances[3].instance_id(), stereoId);
    QCOMPARE(state.value()->stereo_ms_instance_id(), std::optional{stereoId});
    const auto defaults = StereoMsParameters::create_default();
    QVERIFY(defaults);
    QCOMPARE(state.value()->stereo_ms_parameters(), std::optional{*defaults.value()});
    auto stereoBypass = state.value()->is_bypassed(stereoId);
    QVERIFY(stereoBypass);
    QVERIFY(*stereoBypass.value());
    QCOMPARE(state.value()->execution_bindings().size(), std::size_t{4});
    QCOMPARE(state.value()->execution_bindings()[3].instance_id, stereoId);
    QVERIFY(std::holds_alternative<StereoMsParameters>(
        state.value()->execution_bindings()[3].parameters));

    // Guard against accidentally converting old 3-node project factories
    // to four nodes or mutating historically saved chain identities.
    auto historical = MasteringChainState::create_default(
        *registry.value(), chainId, gainId, eqId, compId);
    QVERIFY(historical);
    QCOMPARE(historical.value()->module_count(), std::size_t{3});
    QVERIFY(!historical.value()->stereo_ms_instance_id());
    QVERIFY(!historical.value()->stereo_ms_parameters());

    // User may enable this real module later; startup bypass is not a
    // permanently disabled or decorative editor-only entry.
    QVERIFY(state.value()->set_user_bypass(stereoId, false));
    stereoBypass = state.value()->is_bypassed(stereoId);
    QVERIFY(stereoBypass);
    QVERIFY(!*stereoBypass.value());
}

void MasteringChainStateTest::m18OptInChainEpochBlocksAllFiveEdits()
{
    // No Product GUI integration: exercise every CENTRAL typed chain edit,
    // including all four modules and generic bypass, with one BUSY gate.
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=test_uuid("e0000000-0000-4000-8000-000000000001");
    const auto gainId=test_instance_id("e0000000-0000-4000-8000-000000000010");
    const auto eqId=test_instance_id("e0000000-0000-4000-8000-000000000020");
    const auto compId=test_instance_id("e0000000-0000-4000-8000-000000000030");
    const auto stereoId=test_instance_id("e0000000-0000-4000-8000-000000000040");
    auto state=MasteringChainState::create_product_default(
        *registry.value(),chainId,gainId,eqId,compId,stereoId);
    QVERIFY(state);
    const auto originalGain=state.value()->gain_parameters();
    const auto originalEq=state.value()->parametric_eq_parameters();
    const auto originalComp=state.value()->compressor_parameters();
    const auto originalStereo=state.value()->stereo_ms_parameters();
    const auto originalRevision=state.value()->chain().revision();
    auto originalBypass=state.value()->is_bypassed(stereoId);
    QVERIFY(originalBypass);
    // Snapshot the public authoritative DSP state: ProcessingChain has
    // no operator==, so MasteringChainState's defaulted comparison is
    // intentionally unavailable. The Product guard must never alter
    // topology, identity, revisions or any accepted DSP parameters.
    const auto originalChainId=state.value()->chain_id();
    const auto originalModuleCount=state.value()->module_count();
    std::size_t denied=0;
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char*)->core::Status {
            ++denied;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_MASTER_CHAIN_MUTATION_DURING_COMMIT"});
        });
    QCOMPARE(state.value()->chain_id(),originalChainId);
    QCOMPARE(state.value()->module_count(),originalModuleCount);
    QCOMPARE(state.value()->chain().revision(),originalRevision);
    QCOMPARE(state.value()->gain_instance_id(),gainId);
    QCOMPARE(state.value()->eq_instance_id(),eqId);
    QCOMPARE(state.value()->compressor_instance_id(),compId);
    QCOMPARE(state.value()->stereo_ms_instance_id(),
             std::optional{stereoId});
    QCOMPARE(state.value()->gain_parameters(),originalGain);
    QCOMPARE(state.value()->parametric_eq_parameters(),originalEq);
    QCOMPARE(state.value()->compressor_parameters(),originalComp);
    QCOMPARE(state.value()->stereo_ms_parameters(),originalStereo);
    auto gain=GainParameters::create(2.5);
    auto eq=ParametricEqParameters::create_legacy_default();
    auto comp=CompressorParameters::create(
        CompressorDetectorMode::PEAK,CompressorChannelLink::DUAL_MONO,
        -18.0,3.0);
    auto stereo=StereoMsParameters::create(2.0);
    QVERIFY(gain&&eq&&comp&&stereo);
    QVERIFY(!state.value()->set_gain_parameters(*gain.value()));
    QVERIFY(!state.value()->set_parametric_eq_parameters(*eq.value()));
    QVERIFY(!state.value()->set_compressor_parameters(*comp.value()));
    QVERIFY(!state.value()->set_stereo_ms_parameters(*stereo.value()));
    QVERIFY(!state.value()->set_user_bypass(stereoId,
                                         !*originalBypass.value()));
    QCOMPARE(denied,std::size_t{5});
    QCOMPARE(state.value()->gain_parameters(),originalGain);
    QCOMPARE(state.value()->parametric_eq_parameters(),originalEq);
    QCOMPARE(state.value()->compressor_parameters(),originalComp);
    QCOMPARE(state.value()->stereo_ms_parameters(),originalStereo);
    QCOMPARE(state.value()->chain().revision(),originalRevision);
    auto finalBypass=state.value()->is_bypassed(stereoId);
    QVERIFY(finalBypass);
    QCOMPARE(*finalBypass.value(),*originalBypass.value());

    // When the lease has ended, the Product can explicitly remove the
    // optional protection. All ordinary M11-15 behavior is untouched.
    state.value()->set_private_m18_chain_mutation_admission({});
    QVERIFY(state.value()->set_gain_parameters(*gain.value()));
    QCOMPARE(state.value()->gain_parameters(),*gain.value());

    // A previously admitted Project open may legitimately replace the
    // full DSP chain. It must NOT erase the Product runtime epoch guard.
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char*)->core::Status {
            ++denied;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_CHAIN_EPOCH_STILL_BUSY"});
        });
    auto projectReplacement=MasteringChainState::create_product_default(
        *registry.value(),chainId,gainId,eqId,compId,stereoId);
    QVERIFY(projectReplacement);
    state.value()->adopt_chain_after_authorized_project_open(
        std::move(*projectReplacement.value()));
    QCOMPARE(state.value()->gain_parameters().gain_db(),0.0);
    QVERIFY(!state.value()->set_gain_parameters(*gain.value()));
    QCOMPARE(denied,std::size_t{6});
    QCOMPARE(state.value()->gain_parameters().gain_db(),0.0);
    // Project-restored DSP state did not silently reset the Product
    // thread affinity: a non-owner still cannot edit the new chain or
    // erase its preserved runtime authority.
    bool offThreadDenied=false;
    std::thread foreign([&] {
        const auto result=state.value()->set_gain_parameters(*gain.value());
        offThreadDenied=!result&&result.error()->code()
            ==core::ErrorCode::InvalidState;
        state.value()->set_private_m18_chain_mutation_admission({});
    });
    foreign.join();
    QVERIFY(offThreadDenied);
    QCOMPARE(denied,std::size_t{6});
    QVERIFY(!state.value()->set_gain_parameters(*gain.value()));
    QCOMPARE(denied,std::size_t{7});
    QCOMPARE(state.value()->gain_parameters().gain_db(),0.0);
    state.value()->set_private_m18_chain_mutation_admission({});
}

void MasteringChainStateTest::
m18ChainRejectsForeignThreadAndProtectsGateRemoval()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=test_uuid("e1000000-0000-4000-8000-000000000001");
    const auto gainId=test_instance_id("e1000000-0000-4000-8000-000000000010");
    const auto eqId=test_instance_id("e1000000-0000-4000-8000-000000000020");
    const auto compId=test_instance_id("e1000000-0000-4000-8000-000000000030");
    auto state=MasteringChainState::create_default(
        *registry.value(),chainId,gainId,eqId,compId);
    QVERIFY(state);
    const auto originalGain=state.value()->gain_parameters();
    const auto originalRevision=state.value()->chain().revision();
    const auto newGain=GainParameters::create(2.5);
    QVERIFY(newGain);
    std::size_t admits=0;
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char* operation)->core::Status {
            if(!operation)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_NO_OPERATION"});
            ++admits;
            return core::Status::success();
        });
    bool foreignDenied=false;
    std::thread illegal([&]{
        const auto denied=state.value()->set_gain_parameters(*newGain.value());
        foreignDenied=!denied &&denied.error()->code()
            ==core::ErrorCode::InvalidState;
        // Unauthorized worker cannot silently erase the Product gate.
        state.value()->set_private_m18_chain_mutation_admission({});
    });
    illegal.join();
    QVERIFY(foreignDenied);
    QCOMPARE(admits,std::size_t{0});
    QCOMPARE(state.value()->gain_parameters(),originalGain);
    QCOMPARE(state.value()->chain().revision(),originalRevision);
    // The retained Product callback must still be the only authority.
    QVERIFY(state.value()->set_gain_parameters(*newGain.value()));
    QCOMPARE(admits,std::size_t{1});
    QCOMPARE(state.value()->gain_parameters(),*newGain.value());

    state.value()->set_private_m18_chain_mutation_admission(
        [](const char*)->core::Status {
            throw std::runtime_error("M18_CHAIN_EPOCH_THROW");
        });
    const auto reset=GainParameters::create(-1.0);
    QVERIFY(reset);
    const auto denied=state.value()->set_gain_parameters(*reset.value());
    QVERIFY(!denied);
    QCOMPARE(denied.error()->code(),core::ErrorCode::InvalidState);
    QCOMPARE(state.value()->gain_parameters(),*newGain.value());
    // Owner can retire the optional preproduction guard explicitly.
    state.value()->set_private_m18_chain_mutation_admission({});
    QVERIFY(state.value()->set_gain_parameters(*reset.value()));
    QCOMPARE(state.value()->gain_parameters(),*reset.value());
}

void MasteringChainStateTest::
m18ChainRejectsReentrantAdmissionWithoutLosingProductOwner()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=test_uuid("e2000000-0000-4000-8000-000000000001");
    const auto gainId=test_instance_id("e2000000-0000-4000-8000-000000000010");
    const auto eqId=test_instance_id("e2000000-0000-4000-8000-000000000020");
    const auto compId=test_instance_id("e2000000-0000-4000-8000-000000000030");
    auto state=MasteringChainState::create_default(
        *registry.value(),chainId,gainId,eqId,compId);
    QVERIFY(state);
    const auto originalBypass=state.value()->is_bypassed(compId);
    QVERIFY(originalBypass);
    const auto newGain=GainParameters::create(3.0);
    const auto alternativeGain=GainParameters::create(-6.0);
    QVERIFY(newGain&&alternativeGain);
    std::size_t admits=0;
    bool recursiveDenied=false;
    state.value()->set_private_m18_chain_mutation_admission(
        [&](const char*)->core::Status {
            ++admits;
            if(admits==1) {
                // The callback may itself be a synchronous Qt listener.
                // It cannot edit a second DSP parameter while the
                // original Product epoch admission has not completed.
                const auto nested=state.value()->set_gain_parameters(
                    *alternativeGain.value());
                recursiveDenied=!nested &&nested.error()->code()
                    ==core::ErrorCode::InvalidState;
                // Likewise it cannot uninstall or replace its own
                // Product-wide guard during the admission stack.
                state.value()->set_private_m18_chain_mutation_admission({});
            }
            return core::Status::success();
        });
    const auto revised=CompressorParameters::create(
        CompressorDetectorMode::PEAK,CompressorChannelLink::DUAL_MONO,
        -15.0,2.0);
    QVERIFY(revised);
    QVERIFY(state.value()->set_compressor_parameters(*revised.value()));
    QVERIFY(recursiveDenied);
    QCOMPARE(admits,std::size_t{1});
    QCOMPARE(state.value()->compressor_parameters(),*revised.value());
    QCOMPARE(state.value()->gain_parameters().gain_db(),0.0);
    // Successful outer mutation did not remove its Product guard.
    QVERIFY(state.value()->set_gain_parameters(*newGain.value()));
    QCOMPARE(admits,std::size_t{2});
    QCOMPARE(state.value()->gain_parameters(),*newGain.value());
    const auto bypass=state.value()->is_bypassed(compId);
    QVERIFY(bypass);
    QCOMPARE(*bypass.value(),*originalBypass.value());
    state.value()->set_private_m18_chain_mutation_admission({});
    QVERIFY(state.value()->set_gain_parameters(*alternativeGain.value()));
}

void MasteringChainStateTest::
m18ActualChainAndTerminalShareOneProductWorkerBarrier()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chainId=test_uuid("e3000000-0000-4000-8000-000000000001");
    const auto gainId=test_instance_id("e3000000-0000-4000-8000-000000000010");
    const auto eqId=test_instance_id("e3000000-0000-4000-8000-000000000020");
    const auto compId=test_instance_id("e3000000-0000-4000-8000-000000000030");
    const auto terminalId=test_instance_id(
        "e3000000-0000-4000-8000-000000000040");
    auto chain=MasteringChainState::create_default(
        *registry.value(),chainId,gainId,eqId,compId);
    auto terminal=TerminalLimiterState::create_default(
        *registry.value(),terminalId);
    QVERIFY(chain&&terminal);
    const auto updatedGain=GainParameters::create(2.5);
    QVERIFY(updatedGain);
    const M18ProductExportIdentity id{31U,32U,33U,0U,48000U,4U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        250U,id);
    QVERIFY(owner->try_transition(250U,251U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout gate{owner,251U,id};
    app::internal::M18ProductControllerBinding::bind_chain_and_terminal(
        *chain.value(),*terminal.value(),gate);
    auto held=ticket.value()->commit_lease_factory()();
    QVERIFY(held);
    const auto deniedChain=chain.value()->set_gain_parameters(
        *updatedGain.value());
    QVERIFY(!deniedChain);
    const auto deniedLimiter=terminal.value()->set_ceiling_db_tp(-4.0);
    QVERIFY(!deniedLimiter);
    QCOMPARE(chain.value()->gain_parameters().gain_db(),0.0);
    QCOMPARE(terminal.value()->parameters().ceiling_db_tp(),0.0);
    QVERIFY((*held.value())->revalidate_current());
    held.value()->reset();
    QVERIFY(chain.value()->set_gain_parameters(*updatedGain.value()));
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(terminal.value()->set_ceiling_db_tp(-4.0));
    QCOMPARE(chain.value()->gain_parameters().gain_db(),2.5);
    QCOMPARE(terminal.value()->parameters().ceiling_db_tp(),-4.0);
    QVERIFY(!owner->capture(id));
}

void MasteringChainStateTest::
m18TerminalCandidateGateSharesActualProductExportCommitEpoch()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    const M18ProductExportIdentity id{91U,92U,93U,0U,48000U,8U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        330U,id);
    QVERIFY(owner->try_transition(330U,331U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,331U,id};
    TerminalCandidateGate candidates;
    app::internal::M18ProductTerminalCandidateBinding::bind(
        candidates,fanout);
    auto committing=ticket.value()->commit_lease_factory()();
    QVERIFY(committing);
    // An actual M17 terminal state invalidation MUST NOT silently
    // withdraw the exact checked stage during Windows file publication.
    const auto blocked=candidates.try_invalidate_for_m18();
    QVERIFY(!blocked);
    QCOMPARE(blocked.error()->code(),core::ErrorCode::InvalidState);
    QVERIFY((*committing.value())->revalidate_current());
    committing.value()->reset();
    QVERIFY(candidates.try_invalidate_for_m18());
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(!owner->capture(id));
}

void MasteringChainStateTest::
m18RendererLegacyVoidInvalidateCannotBypassWorkerEpoch()
{
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto chain=MasteringChainState::create_default(
        *registry.value(),
        test_uuid("ab000000-0000-4000-8000-000000000001"),
        test_instance_id("ab000000-0000-4000-8000-000000000010"),
        test_instance_id("ab000000-0000-4000-8000-000000000020"),
        test_instance_id("ab000000-0000-4000-8000-000000000030"));
    QVERIFY(chain);
    auto limiter=TerminalLimiterState::create_default(
        *registry.value(),
        test_instance_id("ab000000-0000-4000-8000-000000000040"));
    QVERIFY(limiter);
    TerminalCandidateGate candidates;
    TerminalPrivateRenderController renderer{
        candidates,*limiter.value(),
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        [&]{return chain.value()->chain();}};
    QSignalSpy changed{&renderer,&TerminalPrivateRenderController::changed};
    const M18ProductExportIdentity id{101U,102U,103U,0U,48000U,5U};
    auto owner=std::make_shared<M18ProductEpochTicketAuthority>(
        100U,id);
    QVERIFY(owner->try_transition(100U,101U,id,true));
    auto ticket=owner->capture(id);QVERIFY(ticket);
    M18OwnerMutationFanout fanout{owner,101U,id};
    app::internal::M18ProductTerminalCandidateBinding::bind(
        candidates,fanout);
    auto worker=ticket.value()->commit_lease_factory()();
    QVERIFY(worker);

    // Both the legacy void renderer entrypoint and the new explicit
    // status path must reject a commit-in-progress BEFORE mutating the
    // local serial/status, pending jobs or Qt changed() notifications.
    renderer.invalidate();
    QCOMPARE(changed.count(),0);
    QCOMPARE(renderer.status(),QStringLiteral("IDLE"));
    const auto busy=renderer.try_invalidate_for_m18();
    QVERIFY(!busy);
    QCOMPARE(busy.error()->code(),core::ErrorCode::InvalidState);
    QCOMPARE(changed.count(),0);
    QVERIFY((*worker.value())->revalidate_current());
    // Even with a physically freed worker commit, a foreign-thread
    // legacy void call must not touch QObject serial or signals.
    auto requestedFs=core::SampleRate::create(48000);
    QVERIFY(requestedFs);
    bool foreignPrepareDenied=false;
    std::thread foreign([&] {
        renderer.invalidate();
        const auto denied=renderer.request_private(*requestedFs.value());
        foreignPrepareDenied=!denied
            &&denied.error()->code()==core::ErrorCode::InvalidState;
    });
    foreign.join();
    QVERIFY(foreignPrepareDenied);
    QCOMPARE(changed.count(),0);
    QVERIFY((*worker.value())->revalidate_current());

    worker.value()->reset();
    renderer.invalidate();
    QCOMPARE(changed.count(),1);
    QCOMPARE(renderer.status(),QStringLiteral("IDLE"));
    QVERIFY(!ticket.value()->commit_lease_factory()());
    QVERIFY(!owner->capture(id));

    // An independently requested explicit invalidation uses the same
    // Product authority and cannot resurrect obsolete M17 PCM.
    QVERIFY(renderer.try_invalidate_for_m18());
    QCOMPARE(changed.count(),2);
}

void MasteringChainStateTest::
m18TerminalStateAuthorityCannotSelfUninstallOrCrossThread()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto id=test_instance_id("7e000000-0000-4000-8000-000000000017");
    auto state=TerminalLimiterState::create_default(*registry.value(),id);
    QVERIFY(state);
    const auto oldRevision=state.value()->parameter_revision();
    const auto oldBypass=state.value()->bypassed();
    std::size_t calls=0,nestedRejected=0;
    state.value()->set_private_m18_mutation_admission(
        [&](const char*)->core::Status {
            ++calls;
            state.value()->set_private_m18_mutation_admission({});
            const auto nested=state.value()->set_user_bypass(!oldBypass);
            if(!nested)++nestedRejected;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_TERMINAL_WORKER_BUSY"});
        });
    std::thread foreign([&] {
        state.value()->set_private_m18_mutation_admission({});
    });
    foreign.join();
    QVERIFY(state.value()->m18_mutation_admission_installed());
    QVERIFY(!state.value()->set_ceiling_db_tp(-2.0));
    QVERIFY(!state.value()->set_ceiling_db_tp(-2.0));
    QCOMPARE(calls,std::size_t{2});
    QCOMPARE(nestedRejected,std::size_t{2});
    QCOMPARE(state.value()->parameter_revision(),oldRevision);
    QCOMPARE(state.value()->bypassed(),oldBypass);
    state.value()->set_private_m18_mutation_admission({});
    QVERIFY(state.value()->set_ceiling_db_tp(-2.0));
    QCOMPARE(state.value()->parameter_revision(),oldRevision+1U);
}

void MasteringChainStateTest::
m18CandidateAdmissionCannotEraseOrReenterItsOwnAuthority()
{
    TerminalCandidateGate gate;
    std::size_t calls=0;
    bool nestedDenied=false;
    gate.set_private_m18_mutation_admission(
        [&](const char* operation)->core::Status {
            ++calls;
            if(!operation)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_CANDIDATE_OPERATION_MISSING"});
            // A malicious or inadvertent Qt/editor callback must not
            // unregister the current owner and gain an unguarded reset.
            gate.set_private_m18_mutation_admission({});
            const auto nested=gate.try_invalidate_for_m18();
            nestedDenied=!nested&&nested.error()->code()
                ==core::ErrorCode::InvalidState;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_CANDIDATE_WRITER_BUSY"});
        });
    bool foreignDenied=false;
    std::thread foreign([&] {
        // The worker cannot race the owner's std::function, erase the
        // shared commit authority, or mutate the M17 stage.
        gate.set_private_m18_mutation_admission({});
        const auto rejected=gate.try_invalidate_for_m18();
        foreignDenied=!rejected&&rejected.error()->code()
            ==core::ErrorCode::InvalidState;
        gate.invalidate();
    });
    foreign.join();
    QVERIFY(foreignDenied);
    QVERIFY(gate.m18_mutation_admission_installed());
    QCOMPARE(calls,std::size_t{0});
    auto denied=gate.try_invalidate_for_m18();
    QVERIFY(!denied);
    QVERIFY(nestedDenied);
    QCOMPARE(calls,std::size_t{1});
    QVERIFY(gate.m18_mutation_admission_installed());
    // Legacy M17 void API may not bypass the still-installed owner.
    gate.invalidate();
    QCOMPARE(calls,std::size_t{1});
    denied=gate.try_invalidate_for_m18();
    QVERIFY(!denied);
    QCOMPARE(calls,std::size_t{2});
    gate.set_private_m18_mutation_admission(
        [](const char*)->core::Status {
            throw std::runtime_error("M18_CANDIDATE_ADMISSION_THROWN");
        });
    QVERIFY(!gate.try_invalidate_for_m18());
    // Exception-safe unwind releases the non-reentrant flag and keeps
    // admission reconfigurable for a subsequent explicit owner write.
    gate.set_private_m18_mutation_admission(
        [](const char*)->core::Status {
            return core::Status::success();
        });
    QVERIFY(gate.try_invalidate_for_m18());
    gate.set_private_m18_mutation_admission({});
    QVERIFY(!gate.m18_mutation_admission_installed());
}

void MasteringChainStateTest::
m18PrivateSessionCannotReenterOrEraseItsOwnProductGate()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto chain=MasteringChainState::create_default(
        *registry.value(),
        test_uuid("ac000000-0000-4000-8000-000000000001"),
        test_instance_id("ac000000-0000-4000-8000-000000000010"),
        test_instance_id("ac000000-0000-4000-8000-000000000020"),
        test_instance_id("ac000000-0000-4000-8000-000000000030"));
    QVERIFY(chain);
    auto limiter=TerminalLimiterState::create_default(
        *registry.value(),
        test_instance_id("ac000000-0000-4000-8000-000000000040"));
    QVERIFY(limiter);
    TerminalCandidateGate candidates;
    TerminalPrivateRenderController renderer{
        candidates,*limiter.value(),
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        [&]{return chain.value()->chain();}};
    auto service=std::make_unique<FakePlaybackService>();
    auto& fake=*service;
    PlaybackTransportViewModel transport{std::move(service)};
    TerminalAudioSessionGate device{
        candidates,fake,
        [](audio::AudioBufferView,std::shared_ptr<const void>,
           core::RealizationId)->core::Status {
            return core::Status::success();
        }};
    TerminalPrivatePublicationCoordinator publisher{
        candidates,device,transport,
        [](auto,auto,auto)->core::Result<core::RealizationId> {
            return core::Result<core::RealizationId>::failure(
                core::Error{core::ErrorCode::InvalidState,
                            "M18_TEST_NO_TERMINAL_ID_ISSUED"});
        }};
    TerminalPrivateProductSession session{
        renderer,publisher,candidates,transport,
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::shared_ptr<const render::RenderResult>{return {};},
        []()->std::optional<core::RealizationId>{return {};},
        []()->std::optional<core::FrameRange>{return {};},
        []{return false;}};
    QSignalSpy changed{&session,&TerminalPrivateProductSession::changed};
    std::size_t calls=0;
    bool nestedDenied=false;
    session.set_private_m18_mutation_admission(
        [&](const char* operation)->core::Status {
            ++calls;
            if(!operation)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRIVATE_SESSION_OPERATION_REQUIRED"});
            session.set_private_m18_mutation_admission({});
            const auto nested=session.cancel();
            nestedDenied=!nested&&nested.error()->code()
                ==core::ErrorCode::InvalidState;
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRIVATE_SESSION_WORKER_COMMIT_BUSY"});
        });
    // A real renderer notification while the M17 Product has NO
    // pending render must never revoke a Product export generation:
    // no operation was committed and no source owner changed.
    renderer.invalidate();
    QCOMPARE(calls,std::size_t{0});
    QCOMPARE(changed.count(),0);
    QCOMPARE(session.status(),QStringLiteral("IDLE"));
    // An invalid M17 Prepare from a SOURCE-less Product is a rejected
    // read-only preflight, never an export-epoch transition or BUSY write.
    auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    const auto invalidPrepare=session.request_private(*rate.value(),false);
    QVERIFY(!invalidPrepare);
    QCOMPARE(calls,std::size_t{0});
    QCOMPARE(changed.count(),0);
    QVERIFY(!session.cancel());
    QVERIFY(nestedDenied);
    QCOMPARE(calls,std::size_t{1});
    QCOMPARE(changed.count(),0);
    QCOMPARE(session.status(),QStringLiteral("IDLE"));
    // If the attempted self-uninstall had succeeded, the next Cancel
    // would bypass Product and publish a changed() signal.
    QVERIFY(!session.cancel());
    QCOMPARE(calls,std::size_t{2});
    QCOMPARE(changed.count(),0);
    session.set_private_m18_mutation_admission(
        [](const char*)->core::Status {
            throw std::runtime_error("M18_PRIVATE_SESSION_ADMISSION_FAULT");
        });
    QVERIFY(!session.cancel());
    QCOMPARE(changed.count(),0);
    // Admission-unwind makes a subsequent external owner replacement legal.
    session.set_private_m18_mutation_admission({});

    // The real typed M18 Product binding must protect session AND
    // renderer/candidate stage with one and the SAME revocable epoch.
    // This remains isolated; no GUI export action is activated.
    using platform::windows::internal::M18ProductEpochTicketAuthority;
    using platform::windows::internal::M18ProductExportIdentity;
    using platform::windows::internal::M18OwnerMutationFanout;
    const M18ProductExportIdentity verifiedId{
        71U,72U,73U,0U,48000U,5U};
    auto authority=std::make_shared<M18ProductEpochTicketAuthority>(
        100U,verifiedId);
    QVERIFY(authority->try_transition(100U,101U,verifiedId,true));
    auto ticket=authority->capture(verifiedId);
    QVERIFY(ticket);
    M18OwnerMutationFanout fanout{authority,101U,verifiedId};
    QVERIFY(app::internal::M18ProductPrivateSessionBinding::can_bind(
        session,candidates));
    bool foreignBindingDenied=false;
    bool foreignPreflightDenied=false;
    std::thread foreignBinder([&] {
        foreignPreflightDenied=
            !app::internal::M18ProductPrivateSessionBinding::can_bind(
                session,candidates);
        const auto result=app::internal::M18ProductPrivateSessionBinding::bind(
            session,candidates,fanout);
        foreignBindingDenied=!result;
    });
    foreignBinder.join();
    QVERIFY(foreignPreflightDenied);
    QVERIFY(foreignBindingDenied);
    QVERIFY(!session.m18_private_mutation_admission_installed());
    QVERIFY(!candidates.m18_mutation_admission_installed());
    // A candidate gate constructed on another thread must not lead to
    // a half-installed Product authority on the Qt session. Roll back
    // the first setter if the second refuses to bind its owner.
    std::unique_ptr<TerminalCandidateGate> alienCandidate;
    std::thread foreignCandidateOwner([&] {
        alienCandidate=std::make_unique<TerminalCandidateGate>();
    });
    foreignCandidateOwner.join();
    QVERIFY(alienCandidate);
    QVERIFY(!app::internal::M18ProductPrivateSessionBinding::can_bind(
        session,*alienCandidate));
    const auto mismatchedOwner=app::internal::
        M18ProductPrivateSessionBinding::bind(
            session,*alienCandidate,fanout);
    QVERIFY(!mismatchedOwner);
    QVERIFY(!session.m18_private_mutation_admission_installed());
    QVERIFY(!alienCandidate->m18_mutation_admission_installed());
    QVERIFY(app::internal::M18ProductPrivateSessionBinding::bind(
        session,candidates,fanout));
    QVERIFY(session.m18_private_mutation_admission_installed());
    QVERIFY(candidates.m18_mutation_admission_installed());
    QVERIFY(!app::internal::M18ProductPrivateSessionBinding::can_bind(
        session,candidates)); // cannot double-install shared epoch
    QVERIFY(!app::internal::M18ProductPrivateSessionBinding::bind(
        session,candidates,fanout)); // no silent independent rebind
    auto held=ticket.value()->commit_lease_factory()();
    QVERIFY(held);
    const auto blockedProductCancel=session.cancel();
    QVERIFY(!blockedProductCancel);
    QVERIFY(!candidates.try_invalidate_for_m18());
    QVERIFY(!renderer.try_invalidate_for_m18());
    QCOMPARE(session.status(),QStringLiteral("IDLE"));
    QCOMPARE(changed.count(),0);
    QVERIFY((*held.value())->revalidate_current());
    held.value()->reset();
    QVERIFY(candidates.try_invalidate_for_m18());
    QVERIFY(!authority->capture(verifiedId)); // consent irrevocably retired
    session.set_private_m18_mutation_admission({});
    candidates.set_private_m18_mutation_admission({});

    // An ephemeral Product owner cannot leave callbacks that silently
    // grant access after its fanout has been destroyed. Both independent
    // M17 mutators must remain FAIL-CLOSED until an explicit rebind.
    const M18ProductExportIdentity retiredId{
        81U,82U,83U,0U,48000U,5U};
    auto futureAuthority=std::make_shared<M18ProductEpochTicketAuthority>(
        500U,retiredId);
    {
        M18OwnerMutationFanout retiredFanout{
            futureAuthority,500U,retiredId};
        QVERIFY(app::internal::M18ProductPrivateSessionBinding::bind(
            session,candidates,retiredFanout));
    }
    QVERIFY(session.m18_private_mutation_admission_installed());
    QVERIFY(candidates.m18_mutation_admission_installed());
    QVERIFY(!session.cancel());
    QVERIFY(!candidates.try_invalidate_for_m18());
    QCOMPARE(changed.count(),0);
    session.set_private_m18_mutation_admission({});
    candidates.set_private_m18_mutation_admission({});
}

void MasteringChainStateTest::stableInstanceIdsDuringEdits()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chain_id = test_uuid("a0000000-0000-4000-8000-000000000001");
    const auto custom_gain_id = test_instance_id("a1111111-1111-4111-8111-111111111111");
    const auto custom_eq_id = test_instance_id("a2222222-2222-4222-8222-222222222222");
    const auto custom_comp_id = test_instance_id("a3333333-3333-4333-8333-333333333333");

    auto state = MasteringChainState::create_default(
        *registry.value(), chain_id, custom_gain_id, custom_eq_id, custom_comp_id);
    QVERIFY(state);

    QCOMPARE(state.value()->gain_instance_id(), custom_gain_id);
    QCOMPARE(state.value()->eq_instance_id(), custom_eq_id);
    QCOMPARE(state.value()->compressor_instance_id(), custom_comp_id);

    // Edit Gain parameters
    auto new_gain = GainParameters::create(-6.0);
    QVERIFY(new_gain);
    QVERIFY(state.value()->set_gain_parameters(*new_gain.value()));

    // Edit EQ parameters
    auto new_eq = ParametricEqParameters::create_legacy_default();
    QVERIFY(new_eq);
    QVERIFY(state.value()->set_parametric_eq_parameters(*new_eq.value()));

    // Edit Compressor parameters
    auto new_comp = CompressorParameters::create(CompressorDetectorMode::PEAK, CompressorChannelLink::LINKED_MAX, -18.0, 3.0);
    QVERIFY(new_comp);
    QVERIFY(state.value()->set_compressor_parameters(*new_comp.value()));

    // Verify IDs remain stable and non-nil
    QCOMPARE(state.value()->gain_instance_id(), custom_gain_id);
    QCOMPARE(state.value()->eq_instance_id(), custom_eq_id);
    QCOMPARE(state.value()->compressor_instance_id(), custom_comp_id);
}

void MasteringChainStateTest::rejectionOfNilOrDuplicateIdentities()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto valid_chain = test_uuid("b0000000-0000-4000-8000-000000000001");
    const auto valid_gain = test_instance_id("b1111111-1111-4111-8111-111111111111");
    const auto valid_eq = test_instance_id("b2222222-2222-4222-8222-222222222222");
    const auto valid_comp = test_instance_id("b3333333-3333-4333-8333-333333333333");

    // Nil chain ID rejected
    QVERIFY(!MasteringChainState::create_default(*registry.value(), Uuid{}, valid_gain, valid_eq, valid_comp));

    // Constructing StrongId with nil UUID is rejected
    auto nil_strong_id = ModuleInstanceId::from_uuid(Uuid{});
    QVERIFY(!nil_strong_id);
    QCOMPARE(nil_strong_id.error()->code(), rgsml::core::ErrorCode::InvalidUuid);

    // Duplicate instance IDs rejected
    auto rejected_dup = MasteringChainState::create_default(*registry.value(), valid_chain, valid_gain, valid_gain, valid_comp);
    QVERIFY(!rejected_dup);
    QCOMPARE(rejected_dup.error()->code(), rgsml::core::ErrorCode::InvalidArgument);
}

void MasteringChainStateTest::gainAndEqParameterUpdates()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chain_id = test_uuid("c0000000-0000-4000-8000-000000000001");
    const auto gain_id = test_instance_id("c1111111-1111-4111-8111-111111111111");
    const auto eq_id = test_instance_id("c2222222-2222-4222-8222-222222222222");
    const auto comp_id = test_instance_id("c3333333-3333-4333-8333-333333333333");

    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id, comp_id);
    QVERIFY(state);

    QCOMPARE(state.value()->gain_parameters().gain_db(), 0.0);

    auto updated_gain = GainParameters::create(4.5);
    QVERIFY(updated_gain);
    QVERIFY(state.value()->set_gain_parameters(*updated_gain.value()));
    QCOMPARE(state.value()->gain_parameters().gain_db(), 4.5);

    const auto id1 = test_uuid("00000000-0000-4000-8000-000000000001");
    auto band = EqBandParameters::create(
        id1, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{2000.0, -3.0, 1.0});
    QVERIFY(band);

    auto custom_eq = ParametricEqParameters::create({*band.value()});
    QVERIFY(custom_eq);

    QVERIFY(state.value()->set_parametric_eq_parameters(*custom_eq.value()));
    QCOMPARE(state.value()->parametric_eq_parameters(), *custom_eq.value());

    auto updated_comp = CompressorParameters::create(CompressorDetectorMode::PEAK, CompressorChannelLink::DUAL_MONO, -12.0, 4.0);
    QVERIFY(updated_comp);
    QVERIFY(state.value()->set_compressor_parameters(*updated_comp.value()));
    QCOMPARE(state.value()->compressor_parameters(), *updated_comp.value());
}

void MasteringChainStateTest::bypassAndActiveState()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chain_id = test_uuid("d0000000-0000-4000-8000-000000000001");
    const auto gain_id = test_instance_id("d1111111-1111-4111-8111-111111111111");
    const auto eq_id = test_instance_id("d2222222-2222-4222-8222-222222222222");
    const auto comp_id = test_instance_id("d3333333-3333-4333-8333-333333333333");

    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id, comp_id);
    QVERIFY(state);

    // Initial state: Gain & EQ not bypassed, Compressor user-bypassed
    auto bypass_res = state.value()->is_bypassed(gain_id);
    QVERIFY(bypass_res);
    QVERIFY(!*bypass_res.value());

    bypass_res = state.value()->is_bypassed(comp_id);
    QVERIFY(bypass_res);
    QVERIFY(*bypass_res.value());

    auto gain_inst = state.value()->gain_instance();
    QVERIFY(gain_inst);
    QVERIFY((*gain_inst.value()).get().active());

    // Toggle Compressor bypass off
    QVERIFY(state.value()->set_user_bypass(comp_id, false));

    bypass_res = state.value()->is_bypassed(comp_id);
    QVERIFY(bypass_res);
    QVERIFY(!*bypass_res.value());

    auto comp_inst = state.value()->compressor_instance();
    QVERIFY(comp_inst);
    QVERIFY((*comp_inst.value()).get().active());
}

void MasteringChainStateTest::executionBindingsGeneration()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);

    const auto chain_id = test_uuid("e0000000-0000-4000-8000-000000000001");
    const auto gain_id = test_instance_id("e1111111-1111-4111-8111-111111111111");
    const auto eq_id = test_instance_id("e2222222-2222-4222-8222-222222222222");
    const auto comp_id = test_instance_id("e3333333-3333-4333-8333-333333333333");

    auto state = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id, comp_id);
    QVERIFY(state);

    auto gain_params = GainParameters::create(-3.0);
    QVERIFY(gain_params);
    QVERIFY(state.value()->set_gain_parameters(*gain_params.value()));

    const auto bindings = state.value()->execution_bindings();
    QCOMPARE(bindings.size(), std::size_t{3});

    // Binding 0: Gain
    QCOMPARE(bindings[0].instance_id, gain_id);
    QVERIFY(std::holds_alternative<GainParameters>(bindings[0].parameters));
    QCOMPARE(std::get<GainParameters>(bindings[0].parameters).gain_db(), -3.0);

    // Binding 1: Parametric EQ
    QCOMPARE(bindings[1].instance_id, eq_id);
    QVERIFY(std::holds_alternative<ParametricEqParameters>(bindings[1].parameters));
    QCOMPARE(std::get<ParametricEqParameters>(bindings[1].parameters), state.value()->parametric_eq_parameters());

    // Binding 2: Compressor
    QCOMPARE(bindings[2].instance_id, comp_id);
    QVERIFY(std::holds_alternative<CompressorParameters>(bindings[2].parameters));
    QCOMPARE(std::get<CompressorParameters>(bindings[2].parameters), state.value()->compressor_parameters());
}

void MasteringChainStateTest::optInStereoMsStateAndBindings()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto chain_id = test_uuid("f0000000-0000-4000-8000-000000000001");
    const auto gain_id = test_instance_id("f1111111-1111-4111-8111-111111111111");
    const auto eq_id = test_instance_id("f2222222-2222-4222-8222-222222222222");
    const auto comp_id = test_instance_id("f3333333-3333-4333-8333-333333333333");
    const auto ms_id = test_instance_id("f4444444-4444-4444-8444-444444444444");
    auto ms = StereoMsParameters::create(
        -3.0, 8.0, false, MonoBassMode::LR24, 250.0, 25.0);
    QVERIFY(ms);
    auto legacy = MasteringChainState::create_default(
        *registry.value(), chain_id, gain_id, eq_id, comp_id);
    QVERIFY(legacy);
    QCOMPARE(legacy.value()->module_count(), std::size_t{3});
    QVERIFY(!legacy.value()->stereo_ms_instance_id());
    QVERIFY(!legacy.value()->stereo_ms_parameters());
    QVERIFY(!legacy.value()->set_stereo_ms_parameters(*ms.value()));
    QCOMPARE(legacy.value()->execution_bindings().size(), std::size_t{3});
    for (const auto duplicate : {gain_id, eq_id, comp_id}) {
        auto bad = MasteringChainState::create_with_stereo_ms(
            *registry.value(), chain_id, gain_id, eq_id, comp_id,
            duplicate, *ms.value(), false);
        QVERIFY(!bad);
        QCOMPARE(bad.error()->code(), rgsml::core::ErrorCode::InvalidArgument);
    }
    auto state = MasteringChainState::create_with_stereo_ms(
        *registry.value(), chain_id, gain_id, eq_id, comp_id,
        ms_id, *ms.value(), true);
    QVERIFY(state);
    QCOMPARE(state.value()->module_count(), std::size_t{4});
    QCOMPARE(state.value()->instances()[3].instance_id(), ms_id);
    QCOMPARE(state.value()->instances()[3].module_type_id(),
             std::string_view("rgsml.dsp.stereo-ms"));
    QVERIFY(state.value()->stereo_ms_instance());
    QCOMPARE(state.value()->stereo_ms_instance_id(), std::optional{ms_id});
    QCOMPARE(state.value()->stereo_ms_parameters(), std::optional{*ms.value()});
    auto bypass = state.value()->is_bypassed(ms_id);
    QVERIFY(bypass);
    QVERIFY(*bypass.value());
    const auto bindings = state.value()->execution_bindings();
    QCOMPARE(bindings.size(), std::size_t{4});
    QCOMPARE(bindings[3].instance_id, ms_id);
    QCOMPARE(std::get<StereoMsParameters>(bindings[3].parameters), *ms.value());
    auto changed = StereoMsParameters::create(
        6.0, -3.0, true, MonoBassMode::OFF, 120.0, 100.0);
    QVERIFY(changed);
    QVERIFY(state.value()->set_stereo_ms_parameters(*changed.value()));
    QCOMPARE(std::get<StereoMsParameters>(bindings[3].parameters), *ms.value());
    QCOMPARE(std::get<StereoMsParameters>(
        state.value()->execution_bindings()[3].parameters), *changed.value());
    QVERIFY(state.value()->set_user_bypass(ms_id, false));
    bypass = state.value()->is_bypassed(ms_id);
    QVERIFY(bypass);
    QVERIFY(!*bypass.value());
}

void MasteringChainStateTest::restoredFourNodeStereoMsPreservesTypedIdentityAndBypass()
{
    auto registryResult = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registryResult);
    auto registry = std::make_shared<const ModuleRegistry>(
        *registryResult.value());
    const auto chainId = test_uuid("a2000000-0000-4000-8000-000000000001");
    const auto gainId = test_instance_id("a2000000-0000-4000-8000-000000000010");
    const auto eqId = test_instance_id("a2000000-0000-4000-8000-000000000020");
    const auto compId = test_instance_id("a2000000-0000-4000-8000-000000000030");
    const auto msId = test_instance_id("a2000000-0000-4000-8000-000000000040");
    const auto wrongId = test_instance_id("a2000000-0000-4000-8000-000000000050");
    auto ms = StereoMsParameters::create(
        -2.5, 4.0, false, MonoBassMode::LR12, 160.0, 50.0);
    QVERIFY(ms);
    auto candidate = MasteringChainState::create_with_stereo_ms(
        *registry, chainId, gainId, eqId, compId, msId, *ms.value(), true);
    QVERIFY(candidate);
    auto preservedGain = GainParameters::create(-4.0);
    QVERIFY(preservedGain);
    QVERIFY(candidate.value()->set_gain_parameters(*preservedGain.value()));

    const auto restoreChain = [&]() {
        const auto items = candidate.value()->instances();
        return ProcessingChain::restore(
            *registry, {ProcessingStage::MASTER, ChainSegment::MANUAL},
            candidate.value()->chain().revision(),
            std::vector<ModuleInstance>(items.begin(), items.end()));
    };
    {
        auto chain = restoreChain();
        QVERIFY(chain);
        auto restored = MasteringChainState::restore(
            registry, chainId, std::move(*chain.value()),
            gainId, candidate.value()->gain_parameters(),
            eqId, candidate.value()->parametric_eq_parameters(),
            compId, candidate.value()->compressor_parameters(),
            msId, *ms.value());
        QVERIFY(restored);
        QCOMPARE(restored.value()->module_count(), std::size_t{4});
        QCOMPARE(restored.value()->chain().revision(),
                 candidate.value()->chain().revision());
        QCOMPARE(restored.value()->stereo_ms_instance_id(), std::optional{msId});
        QCOMPARE(restored.value()->stereo_ms_parameters(), std::optional{*ms.value()});
        QCOMPARE(restored.value()->gain_parameters(), *preservedGain.value());
        QCOMPARE(restored.value()->instances()[3].instance_id(), msId);
        QCOMPARE(restored.value()->instances()[3].module_type_id(),
                 std::string_view("rgsml.dsp.stereo-ms"));
        const auto msBypass = restored.value()->is_bypassed(msId);
        QVERIFY(msBypass);
        QVERIFY(*msBypass.value());
        const auto bindings = restored.value()->execution_bindings();
        QCOMPARE(bindings.size(), std::size_t{4});
        QCOMPARE(bindings[3].instance_id, msId);
        QCOMPARE(std::get<StereoMsParameters>(bindings[3].parameters), *ms.value());
    }
    // Fail closed on dropped carrier, mismatched ID, or a fourth node
    // accidentally supplied to the legacy three-module overload.
    {
        auto chain = restoreChain();
        QVERIFY(chain);
        QVERIFY(!MasteringChainState::restore(
            registry, chainId, std::move(*chain.value()),
            gainId, candidate.value()->gain_parameters(),
            eqId, candidate.value()->parametric_eq_parameters(),
            compId, candidate.value()->compressor_parameters()));
    }
    {
        auto chain = restoreChain();
        QVERIFY(chain);
        QVERIFY(!MasteringChainState::restore(
            registry, chainId, std::move(*chain.value()),
            gainId, candidate.value()->gain_parameters(),
            eqId, candidate.value()->parametric_eq_parameters(),
            compId, candidate.value()->compressor_parameters(),
            wrongId, *ms.value()));
    }
    {
        auto chain = restoreChain();
        QVERIFY(chain);
        QVERIFY(!MasteringChainState::restore(
            registry, chainId, std::move(*chain.value()),
            gainId, candidate.value()->gain_parameters(),
            eqId, candidate.value()->parametric_eq_parameters(),
            compId, candidate.value()->compressor_parameters(),
            msId, std::nullopt));
    }
}

void MasteringChainStateTest::terminalLimiterProductStateAndActualPcm()
{
    auto reg=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(reg);
    const auto id=test_instance_id("7e000000-0000-4000-8000-000000000017");
    auto state=TerminalLimiterState::create_default(*reg.value(),id);
    QVERIFY(state);
    QCOMPARE(state.value()->chain().context().stage,ProcessingStage::MASTER);
    QCOMPARE(state.value()->chain().context().segment,ChainSegment::TERMINAL);
    QCOMPARE(state.value()->chain().instances().size(),std::size_t{1});
    QCOMPARE(state.value()->chain().instances()[0].module_type_id(),
        std::string_view{"rgsml.dsp.true-peak-limiter"});
    QCOMPARE(state.value()->instance_id(),id);
    QVERIFY(state.value()->bypassed());
    auto original=state.value()->parameters();
    for(double bad:{-12.01,0.01,std::numeric_limits<double>::infinity(),
                    std::numeric_limits<double>::quiet_NaN()}) {
        QVERIFY(!state.value()->set_ceiling_db_tp(bad));
        QCOMPARE(state.value()->parameters(),original);
    }
    QVERIFY(state.value()->set_ceiling_db_tp(-12.0));
    auto bindings=state.value()->execution_bindings();
    QCOMPARE(bindings.size(),std::size_t{1});
    QCOMPARE(bindings[0].instance_id,id);
    QCOMPARE(std::get<TruePeakLimiterParameters>(bindings[0].parameters)
        .ceiling_db_tp(),-12.0);

    auto rate=core::SampleRate::create(48000);
    QVERIFY(rate);
    auto fmt=rgsml::audio::AudioFormat::create(*rate.value(),
        rgsml::audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto count=core::FrameCount::create(301);
    auto block=core::FrameCount::create(17);
    QVERIFY(count && block);
    auto pcm=rgsml::audio::AudioBuffer::create(*fmt.value(),
        rgsml::audio::FrameDomainId::OUTPUT_RATE,
        core::FrameIndex{1000},*count.value());
    QVERIFY(pcm);
    for(std::size_t ch=0;ch<2;++ch) {
        auto plane=pcm.value()->mutable_view().channel(ch);
        QVERIFY(plane);
        for(std::size_t i=0;i<301;++i) {
            const double x=i==0?4.0:(i==300?-3.0:(i%37==0?2.0:0.0625));
            (*plane.value())[i]=ch==0?x:-0.75*x;
        }
    }
    auto byp=rgsml::render::render_true_peak_limiter_bound_terminal_candidate(
        pcm.value()->view(),state.value()->chain(),bindings,
        *reg.value(),*block.value());
    QVERIFY(byp);
    QVERIFY(byp.value()->checked.terminal.bypassed);
    QVERIFY(!byp.value()->checked.final_check.has_value());
    for(std::size_t ch=0;ch<2;++ch) {
        auto a=pcm.value()->view().channel(ch);
        auto b=byp.value()->checked.terminal.compensated_pcm.view().channel(ch);
        QVERIFY(a && b);
        for(std::size_t i=0;i<301;++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*a.value())[i]),
                     std::bit_cast<std::uint64_t>((*b.value())[i]));
    }
    QVERIFY(state.value()->set_user_bypass(false));
    auto active=rgsml::render::render_true_peak_limiter_bound_terminal_candidate(
        pcm.value()->view(),state.value()->chain(),
        state.value()->execution_bindings(),*reg.value(),*block.value());
    QVERIFY2(active,active?"":active.error()->message().c_str());
    QVERIFY(!active.value()->checked.terminal.bypassed);
    QVERIFY(active.value()->checked.final_check.has_value());
    QCOMPARE(active.value()->limiter_instance_id,id);
    QCOMPARE(active.value()->terminal_chain_revision,state.value()->chain().revision());
    QVERIFY(active.value()->checked.final_check->after_linear_peak
        <=std::pow(10.0,-12.0/20.0));
    QCOMPARE(active.value()->checked.terminal.applied_gain_frames.size(),std::size_t{301});
    QVERIFY(state.value()->set_ceiling_db_tp(-6.0));
    QCOMPARE(std::get<TruePeakLimiterParameters>(bindings[0].parameters)
        .ceiling_db_tp(),-12.0);
    auto updated=state.value()->execution_bindings();
    QCOMPARE(std::get<TruePeakLimiterParameters>(updated[0].parameters)
        .ceiling_db_tp(),-6.0);
    QCOMPARE(state.value()->instance_id(),id);
}



void MasteringChainStateTest::limiterCeilingViewModelDraftAndValidation()
{
    auto reg=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(reg);
    const auto id=test_instance_id("7a000000-0000-4000-8000-000000000017");
    auto product=TerminalLimiterState::create_default(*reg.value(),id);
    QVERIFY(product);
    int acceptedChanges=0;
    TerminalLimiterViewModel vm{product.value(),[&acceptedChanges]{
        ++acceptedChanges;
    }};
    QSignalSpy acceptedSignals{&vm,
        &TerminalLimiterViewModel::acceptedStateChanged};
    QSignalSpy visualSignals{&vm,
        &TerminalLimiterViewModel::changed};
    QVERIFY(acceptedSignals.isValid());
    QVERIFY(visualSignals.isValid());
    QCOMPARE(vm.ceiling_db_tp(),0.0);
    QCOMPARE(product.value()->parameter_revision(),std::uint64_t{0});
    QCOMPARE(vm.ceiling_db_tp_text(),QStringLiteral("0.00"));
    QVERIFY(vm.bypass());
    QCOMPARE(acceptedChanges,0);
    QVERIFY(vm.setDraftFieldValue(QStringLiteral("ceilingDbTp"),-6.0));
    QCOMPARE(vm.draft_ceiling_db_tp(),-6.0);
    QCOMPARE(vm.ceiling_db_tp_text(),QStringLiteral("-6.00"));
    QCOMPARE(vm.ceiling_db_tp(),0.0);
    QCOMPARE(product.value()->execution_bindings()[0].instance_id,id);
    QCOMPARE(std::get<TruePeakLimiterParameters>(
        product.value()->execution_bindings()[0].parameters).ceiling_db_tp(),0.0);
    QCOMPARE(acceptedChanges,0);
    QCOMPARE(acceptedSignals.count(),0);
    QVERIFY(visualSignals.count()>0);

    QVERIFY(!vm.setDraftFieldText(QStringLiteral("ceilingDbTp"),
        QStringLiteral("not a number")));
    QCOMPARE(vm.validation_field(),QStringLiteral("ceilingDbTp"));
    QVERIFY(!vm.validation_message().isEmpty());
    QVERIFY(!vm.commitDraft());
    QCOMPARE(vm.ceiling_db_tp(),0.0);
    QCOMPARE(acceptedChanges,0);
    QCOMPARE(acceptedSignals.count(),0);
    QVERIFY(!vm.setDraftFieldValue(QStringLiteral("ceilingDbTp"),-13.0));
    QVERIFY(!vm.commitDraft());
    QCOMPARE(vm.ceiling_db_tp(),0.0);
    vm.cancelDraft();
    QCOMPARE(vm.draft_ceiling_db_tp(),0.0);
    QVERIFY(vm.validation_field().isEmpty());
    QVERIFY(vm.validation_message().isEmpty());

    QVERIFY(vm.setDraftFieldText(QStringLiteral("ceilingDbTp"),
        QStringLiteral(" -9.50 ")));
    QCOMPARE(vm.draft_ceiling_db_tp(),-9.5);
    QVERIFY(vm.commitDraft());
    QCOMPARE(vm.ceiling_db_tp(),-9.5);
    QCOMPARE(product.value()->parameters().ceiling_db_tp(),-9.5);
    QCOMPARE(product.value()->parameter_revision(),std::uint64_t{1});
    QCOMPARE(acceptedChanges,1);
    QCOMPARE(acceptedSignals.count(),1);
    QVERIFY(vm.commitDraft());
    QCOMPARE(product.value()->parameter_revision(),std::uint64_t{1});
    QCOMPARE(acceptedChanges,1);
    QCOMPARE(acceptedSignals.count(),1);
    vm.setBypass(false);
    QVERIFY(!vm.bypass());
    QCOMPARE(acceptedChanges,2);
    QCOMPARE(acceptedSignals.count(),2);
    vm.setBypass(false);
    QCOMPARE(acceptedChanges,2);
    QCOMPARE(acceptedSignals.count(),2);
    vm.setBypass(true);
    QVERIFY(vm.bypass());
    QCOMPARE(acceptedChanges,3);
    QCOMPARE(acceptedSignals.count(),3);
    QVERIFY(vm.setDraftFieldValue(QStringLiteral("ceilingDbTp"),-2.0));
    vm.cancelDraft();
    QCOMPARE(vm.draft_ceiling_db_tp(),-9.5);
    QCOMPARE(vm.ceiling_db_tp(),-9.5);
    QCOMPARE(acceptedChanges,3);
    QCOMPARE(acceptedSignals.count(),3);
    QVERIFY(!vm.setDraftFieldText(QStringLiteral("unrelated"),QStringLiteral("-6.0")));
    QCOMPARE(vm.ceiling_db_tp(),-9.5);
    QCOMPARE(acceptedChanges,3);
    QCOMPARE(acceptedSignals.count(),3);
    QVERIFY(visualSignals.count()>acceptedSignals.count());
}



void MasteringChainStateTest::terminalOutputAdmissionRejectsObsoleteOwnersAndCeiling()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto manual=dsp::ProcessingChain::create(*registry.value(),
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    const auto id=test_instance_id("7b000000-0000-4000-8000-000000000017");
    auto terminal=TerminalLimiterState::create_default(*registry.value(),id);
    QVERIFY(terminal);
    const auto sampleRate=*core::SampleRate::create(44100).value();
    const auto outputRate=*core::SampleRate::create(48000).value();
    auto fmt=audio::AudioFormat::create(
        sampleRate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto n=*core::FrameCount::create(441).value();
    auto block=*core::FrameCount::create(17).value();
    auto source=audio::AudioBuffer::create(*fmt.value(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{0},n);
    QVERIFY(source);
    for(std::size_t ch=0;ch<2;++ch) {
        auto data=source.value()->mutable_view().channel(ch);
        QVERIFY(data);
        for(std::size_t i=0;i<441;++i)
            (*data.value())[i]=i==0 ? (ch==0?4.0:-3.0)
                                    : (ch==0?0.25:-0.125);
    }
    auto request=render::RenderRequest::create(
        source.value()->view(),source.value()->view().absolute_range(),
        *manual.value(),{},block);
    QVERIFY(request);
    auto manualRender=render::render_preview(
        *request.value(),*registry.value());
    QVERIFY(manualRender);
    auto owner=std::make_shared<const render::RenderResult>(
        std::move(*manualRender.value()));
    const auto identity=core::RealizationId{77};
    TerminalCandidateGate gate;

    auto missing=gate.capture(owner,{},identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(!missing);
    QVERIFY(!gate.staged());

    auto job=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(job);
    QCOMPARE(job.value()->terminal_parameter_revision,std::uint64_t{0});
    auto old=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(old);
    const auto chainRev=terminal.value()->chain().revision();
    QVERIFY(terminal.value()->set_ceiling_db_tp(-6.0));
    QCOMPARE(terminal.value()->chain().revision(),chainRev);
    QCOMPARE(terminal.value()->parameter_revision(),std::uint64_t{1});
    // Even an A -> B -> A Ceiling edit must not resurrect old PCM:
    // exact parameter equality is NOT an adequate staleness certificate.
    QVERIFY(terminal.value()->set_ceiling_db_tp(-1.0));
    QVERIFY(terminal.value()->set_ceiling_db_tp(-6.0));
    QCOMPARE(terminal.value()->parameter_revision(),std::uint64_t{3});
    QVERIFY(!gate.accept(*job.value(),std::move(*old.value()),
        owner,owner,identity,*manual.value(),*terminal.value()));
    QVERIFY(!gate.staged());

    auto job2=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(job2);
    auto swapped=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(swapped);
    QVERIFY(!gate.accept(*job2.value(),std::move(*swapped.value()),
        owner,{},identity,*manual.value(),*terminal.value()));
    QVERIFY(!gate.staged());

    auto job3=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(job3);
    auto produced=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(produced);
    auto newId=core::RealizationId{78};
    QVERIFY(!gate.accept(*job3.value(),std::move(*produced.value()),
        owner,owner,newId,*manual.value(),*terminal.value()));
    QVERIFY(!gate.staged());

    auto job4=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(job4);
    auto accepted=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(accepted);
    QVERIFY(gate.accept(*job4.value(),std::move(*accepted.value()),
        owner,owner,identity,*manual.value(),*terminal.value()));
    auto snap=gate.staged();
    QVERIFY(snap);
    QCOMPARE(snap->original_manual_realization_id.value,std::uint64_t{77});
    QCOMPARE(snap->prepared_owner.get(),owner.get());
    QCOMPARE(snap->rendered.manual_owner.get(),owner.get());
    QVERIFY(snap->rendered.used_candidate_src);
    QCOMPARE(snap->rendered.terminal.checked.terminal
        .compensated_pcm.view().frame_count().value(),std::int64_t{480});
    QVERIFY(snap->rendered.terminal.checked.terminal.bypassed);
    QVERIFY(!snap->rendered.terminal.checked.final_check.has_value());
    QVERIFY(snap->rendered.terminal.checked.terminal.applied_gain_frames.empty());

    gate.invalidate();
    QVERIFY(!gate.staged());
    // A real ACTIVE completed terminal candidate must carry M16 final check
    // and one genuine OUTPUT_RATE gain witness per rendered frame.
    QVERIFY(terminal.value()->set_user_bypass(false));
    auto activeJob=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(activeJob);
    auto activeOutput=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(activeOutput);
    QVERIFY(gate.accept(*activeJob.value(),std::move(*activeOutput.value()),
        owner,owner,identity,*manual.value(),*terminal.value()));
    auto activeStaged=gate.staged();
    QVERIFY(activeStaged);
    QVERIFY(!activeStaged->rendered.terminal.checked.terminal.bypassed);
    QVERIFY(activeStaged->rendered.terminal.checked.final_check.has_value());
    QCOMPARE(activeStaged->rendered.terminal.checked.terminal
        .applied_gain_frames.size(),std::size_t{480});
    // M18 P0: the legacy void invalidate() must NEVER bypass an active
    // worker commit. Only a separately authorized status-returning
    // invalidation may retire exact verified M17 source ownership.
    bool allowRetirement=false;
    std::size_t retirementAttempts=0;
    gate.set_private_m18_mutation_admission(
        [&](const char* op)->core::Status {
            if(!op)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_MISSING_OPERATION"});
            ++retirementAttempts;
            if(!allowRetirement)return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,"M18_WORKER_COMMIT_BUSY"});
            return core::Status::success();
        });
    gate.invalidate(); // legacy void must fail closed with NO callback
    QVERIFY(gate.staged());
    QCOMPARE(gate.staged().get(),activeStaged.get());
    QCOMPARE(retirementAttempts,std::size_t{0});
    const auto prematureCapture=gate.capture(
        owner,owner,identity,*manual.value(),*terminal.value(),outputRate);
    QVERIFY(!prematureCapture);
    QVERIFY(gate.staged());
    QCOMPARE(gate.staged().get(),activeStaged.get());
    QCOMPARE(retirementAttempts,std::size_t{1});
    // Malformed replacement also attempts an explicit Product retirement.
    // BUSY must preserve the old exact M17 PCM, not silently discard it.
    const auto malformedWhileWorkerBusy=gate.capture(
        owner,{},identity,*manual.value(),*terminal.value(),outputRate);
    QVERIFY(!malformedWhileWorkerBusy);
    QCOMPARE(retirementAttempts,std::size_t{2});
    QCOMPARE(gate.staged().get(),activeStaged.get());
    QVERIFY(!gate.try_invalidate_for_m18());
    QCOMPARE(retirementAttempts,std::size_t{3});
    QVERIFY(gate.staged());
    allowRetirement=true;
    QVERIFY(gate.try_invalidate_for_m18());
    QCOMPARE(retirementAttempts,std::size_t{4});
    QVERIFY(!gate.staged());
    gate.set_private_m18_mutation_admission({});
    gate.invalidate();
    QVERIFY(!gate.staged());
    // Even an invalid replacement request must withdraw a previously
    // admitted terminal candidate. No old candidate can remain publishable.
    auto newCapture=gate.capture(owner,owner,identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(newCapture);
    auto candidateAgain=render::render_true_peak_limiter_owned_output_rate_candidate(
        owner,*manual.value(),n,manual.value()->revision(),
        outputRate,terminal.value()->chain(),
        terminal.value()->execution_bindings(),*registry.value(),block);
    QVERIFY(candidateAgain);
    QVERIFY(gate.accept(*newCapture.value(),std::move(*candidateAgain.value()),
        owner,owner,identity,*manual.value(),*terminal.value()));
    QVERIFY(gate.staged());
    auto invalidReplacement=gate.capture(owner,{},identity,*manual.value(),
        *terminal.value(),outputRate);
    QVERIFY(!invalidReplacement);
    QVERIFY(!gate.staged());
    // The snapshot is still immutable and privately owned by its consumer;
    // invalidation does not make it an audible Processed realization.
    QCOMPARE(snap->rendered.manual_owner.get(),owner.get());
}



void MasteringChainStateTest::terminalOutputFrameMapPreservesSourceLoopAndSeekCoordinates()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto manual=dsp::ProcessingChain::create(*registry.value(),
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    const auto limiterId=test_instance_id("7c000000-0000-4000-8000-000000000017");
    auto limiter=TerminalLimiterState::create_default(*registry.value(),limiterId);
    QVERIFY(limiter);
    const auto sourceRate=*core::SampleRate::create(44100).value();
    const auto outputRate=*core::SampleRate::create(48000).value();
    const auto n=*core::FrameCount::create(441).value();
    const auto block=*core::FrameCount::create(17).value();
    auto fmt=audio::AudioFormat::create(
        sourceRate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    auto pcm=audio::AudioBuffer::create(*fmt.value(),
        audio::FrameDomainId::SOURCE_PROCESSING_RATE,core::FrameIndex{0},n);
    QVERIFY(pcm);
    auto job=render::RenderRequest::create(
        pcm.value()->view(),pcm.value()->view().absolute_range(),
        *manual.value(),{},block);
    QVERIFY(job);
    auto manualRendered=render::render_preview(*job.value(),*registry.value());
    QVERIFY(manualRendered);
    auto owner=std::make_shared<const render::RenderResult>(
        std::move(*manualRendered.value()));
    TerminalCandidateGate gate;
    for(const auto rateHz:{48000,44100}) {
        const auto target=rateHz==48000?outputRate:sourceRate;
        auto capture=gate.capture(owner,owner,core::RealizationId{91},
            *manual.value(),*limiter.value(),target);
        QVERIFY(capture);
        auto completed=render::render_true_peak_limiter_owned_output_rate_candidate(
            owner,*manual.value(),n,manual.value()->revision(),target,
            limiter.value()->chain(),limiter.value()->execution_bindings(),
            *registry.value(),block);
        QVERIFY2(completed,completed?"":completed.error()->message().c_str());
        QVERIFY(gate.accept(*capture.value(),std::move(*completed.value()),
            owner,owner,core::RealizationId{91},
            *manual.value(),*limiter.value()));
        auto accepted=gate.staged();
        QVERIFY(accepted);
        auto map=TerminalPlaybackFrameMap::create(*accepted);
        QVERIFY(map);
        const bool src=rateHz==48000;
        QCOMPARE(map.value()->converted(),src);
        QCOMPARE(map.value()->source_frames().value(),std::int64_t{441});
        QCOMPARE(map.value()->output_frames().value(),
                 std::int64_t{src?480:441});
        for(const auto from: {0,5,10,15,20,147,300,441}) {
            auto mapped=map.value()->source_to_output(core::FrameIndex{from});
            QVERIFY(mapped);
            // The exact half-open-ceil map is frozen by the playback SRC
            // implementation. Check BEFORE / INSIDE / AFTER Loop Region.
            const std::int64_t expected=src?(from*160+146)/147:from;
            QCOMPARE(mapped.value()->value(),expected);
        }
        auto range=core::FrameRange::create(core::FrameIndex{10},
                                            core::FrameIndex{20});
        QVERIFY(range);
        auto mappedLoop=map.value()->source_loop_to_output(*range.value());
        QVERIFY(mappedLoop);
        QCOMPARE(mappedLoop.value()->begin().value(),src?11:10);
        QCOMPARE(mappedLoop.value()->end().value(),src?22:20);
        auto endLoop=core::FrameRange::create(core::FrameIndex{300},
                                              core::FrameIndex{441});
        QVERIFY(endLoop);
        auto mappedEnd=map.value()->source_loop_to_output(*endLoop.value());
        QVERIFY(mappedEnd);
        QCOMPARE(mappedEnd.value()->begin().value(),src?327:300);
        QCOMPARE(mappedEnd.value()->end().value(),src?480:441);
        auto sourceBefore=map.value()->output_to_source_display(core::FrameIndex{0});
        QVERIFY(sourceBefore);
        QCOMPARE(sourceBefore.value()->value(),std::int64_t{0});
        // Cursor inverse is display-only and must not be repurposed as
        // M16 live-sink consumption evidence.
        auto displayInside=map.value()->output_to_source_display(
            core::FrameIndex{src?160:147});
        QVERIFY(displayInside);
        QCOMPARE(displayInside.value()->value(),std::int64_t{147});
        auto displayAfterLoop=map.value()->output_to_source_display(
            core::FrameIndex{src?327:300});
        QVERIFY(displayAfterLoop);
        QCOMPARE(displayAfterLoop.value()->value(),std::int64_t{300});
        auto sourceAfter=map.value()->output_to_source_display(
            core::FrameIndex{src?480:441});
        QVERIFY(sourceAfter);
        QCOMPARE(sourceAfter.value()->value(),std::int64_t{441});
        auto badSource=map.value()->source_to_output(core::FrameIndex{-1});
        QVERIFY(!badSource);
        QVERIFY(!map.value()->source_to_output(core::FrameIndex{442}));
        QVERIFY(!map.value()->output_to_source_display(
            core::FrameIndex{src?481:442}));
        auto badLoop=core::FrameRange::create(core::FrameIndex{440},
                                             core::FrameIndex{442});
        QVERIFY(badLoop);
        QVERIFY(!map.value()->source_loop_to_output(*badLoop.value()));

        // Run the pure APP control plane against an exact OUTPUT_RATE fake
        // session. Product PROCESSED remains SOURCE-owned and unchanged.
        FakePlaybackService playback;
        playback.state=core::PlaybackState::STOPPED;
        playback.position=core::FrameIndex{0};
        playback.duration=map.value()->output_frames();
        playback.audibleRealization=core::AudibleRealizationState{
            core::AudibleHandoffPhase::NEW,core::RealizationId{9001}};
        QVERIFY(!TerminalSourceControlBridge::create(
            gate,playback,core::RealizationId{0}));
        QVERIFY(!TerminalSourceControlBridge::create(
            gate,playback,core::RealizationId{91})); // manual ID is not terminal
        QVERIFY(!TerminalSourceControlBridge::create(
            gate,playback,core::RealizationId{9002})); // wrong audible ID
        auto control=TerminalSourceControlBridge::create(
            gate,playback,core::RealizationId{9001});
        QVERIFY(control);
        QVERIFY(control.value()->set_source_loop(*range.value()));
        QCOMPARE(playback.loop,std::optional{*mappedLoop.value()});
        for(const auto sourceFrame:{0,5,11,17,20,30,300,441}) {
            QVERIFY(control.value()->seek_source(core::FrameIndex{sourceFrame}));
            auto mapped=map.value()->source_to_output(core::FrameIndex{sourceFrame});
            QVERIFY(mapped);
            QCOMPARE(playback.position,*mapped.value());
            auto snapshot=control.value()->source_snapshot();
            QVERIFY(snapshot);
            QCOMPARE(snapshot.value()->duration.value(),std::int64_t{441});
            QCOMPARE(snapshot.value()->loop,std::optional{*range.value()});
            // At SRC boundaries an inverse display cursor may be the
            // preceding SOURCE frame; never use it as exact TP-LIVE proof.
            const auto inverse=map.value()->output_to_source_display(playback.position);
            QVERIFY(inverse);
            QCOMPARE(snapshot.value()->position,*inverse.value());
        }
        auto invalidSource=playback.position;
        QVERIFY(!control.value()->seek_source(core::FrameIndex{442}));
        QCOMPARE(playback.position,invalidSource);
        const auto beforeLoop=playback.loop;
        QVERIFY(!control.value()->set_source_loop(*badLoop.value()));
        QCOMPARE(playback.loop,beforeLoop);
        // An output-session owner change must suppress every old command,
        // including a seek while PLAYING, without touching the new owner.
        playback.state=core::PlaybackState::PLAYING;
        playback.audibleRealization=core::AudibleRealizationState{
            core::AudibleHandoffPhase::OLD,core::RealizationId{9001}};
        QVERIFY(!control.value()->seek_source(core::FrameIndex{11}));
        QCOMPARE(playback.position,invalidSource);
        playback.audibleRealization=core::AudibleRealizationState{
            core::AudibleHandoffPhase::NEW,core::RealizationId{9002}};
        QVERIFY(!control.value()->set_source_loop(std::nullopt));
        QCOMPARE(playback.loop,beforeLoop);
        playback.audibleRealization=core::AudibleRealizationState{
            core::AudibleHandoffPhase::NEW,core::RealizationId{9001}};
        playback.state=core::PlaybackState::PAUSED;
        QVERIFY(control.value()->set_source_loop(std::nullopt));
        QVERIFY(!playback.loop);
        auto paused=control.value()->source_snapshot();
        QVERIFY(paused);
        QCOMPARE(paused.value()->state,core::PlaybackState::PAUSED);
        QVERIFY(control.value()->set_source_loop(*range.value()));
        // An unannounced external loop mutation must not be represented
        // as the approved SOURCE loop.
        playback.loop.reset();
        QVERIFY(!control.value()->source_snapshot());
        playback.loop=*mappedLoop.value();
        QVERIFY(control.value()->source_snapshot());
        gate.invalidate();
        QVERIFY(!control.value()->seek_source(core::FrameIndex{11}));
        QVERIFY(!control.value()->set_source_loop(std::nullopt));
        QVERIFY(!control.value()->source_snapshot());
        QCOMPARE(playback.loop,std::optional{*mappedLoop.value()});
        control.value()->detach();
        QVERIFY(!control.value()->seek_source(core::FrameIndex{5}));

        // The prior stale-owner test deliberately invalidated the gate.
        // A new private session MUST use a freshly captured and accepted
        // candidate; retaining the old snapshot must not resurrect it.
        if(src) {
            QVERIFY(!gate.staged());
            auto sessionCapture=gate.capture(owner,owner,
                core::RealizationId{91},*manual.value(),*limiter.value(),target);
            QVERIFY(sessionCapture);
            auto sessionOutput=
                render::render_true_peak_limiter_owned_output_rate_candidate(
                    owner,*manual.value(),n,manual.value()->revision(),target,
                    limiter.value()->chain(),limiter.value()->execution_bindings(),
                    *registry.value(),block);
            QVERIFY(sessionOutput);
            QVERIFY(gate.accept(*sessionCapture.value(),
                std::move(*sessionOutput.value()),owner,owner,
                core::RealizationId{91},*manual.value(),*limiter.value()));
            const auto sessionAccepted=gate.staged();
            QVERIFY(sessionAccepted);
            QVERIFY(sessionAccepted!=accepted);
            auto manualService=std::make_unique<FakePlaybackService>();
            auto& manualAudible=*manualService;
            PlaybackTransportViewModel terminalTransport{std::move(manualService)};
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.duration=n;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{91}};
            int installations=0;
            std::shared_ptr<const void> observedLifetime;
            bool validOutputPcm=true;
            TerminalAudioSessionGate installer(
                gate,manualAudible,
                [&](audio::AudioBufferView pcmView,
                    std::shared_ptr<const void> lifetime,
                    core::RealizationId published) -> core::Status {
                    ++installations;
                    validOutputPcm = validOutputPcm
                        &&pcmView.timebase().frame_domain_id()
                            ==audio::FrameDomainId::OUTPUT_RATE
                        &&pcmView.frame_count().value()==480
                        &&pcmView.format().sample_rate().value()==48000;
                    observedLifetime=lifetime;
                    manualAudible.duration=pcmView.frame_count();
                    manualAudible.position=core::FrameIndex{0};
                    manualAudible.loop.reset();
                    manualAudible.audibleRealization=core::AudibleRealizationState{
                        core::AudibleHandoffPhase::NEW,published};
                    return core::Status::success();
                });
            QVERIFY(!installer.prepare_private_session(
                owner,owner,core::RealizationId{91},core::RealizationId{0}));
            QVERIFY(!installer.prepare_private_session(
                owner,owner,core::RealizationId{91},core::RealizationId{91}));
            QCOMPARE(installations,0);
            int issues=0;
            TerminalPrivatePublicationCoordinator privatePublisher{
                gate,installer,terminalTransport,
                [&](std::shared_ptr<const render::RenderResult> p,
                    std::shared_ptr<const render::RenderResult> m,
                    std::optional<core::RealizationId> id) {
                    ++issues;
                    if(p!=owner || m!=owner || id!=core::RealizationId{91})
                        return core::Result<core::RealizationId>::failure(
                            core::Error{core::ErrorCode::InvalidState,
                                "Wrong central identity issuer owner."});
                    return core::Result<core::RealizationId>::success(
                        core::RealizationId{9100});
                }};
            manualAudible.state=core::PlaybackState::PLAYING;
            QVERIFY(!privatePublisher.install_private(
                owner,owner,core::RealizationId{91},*range.value()));
            QCOMPARE(issues,0); // no ID may be consumed before preflight
            QCOMPARE(installations,0);
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.position=core::FrameIndex{147};
            auto published=privatePublisher.install_private(
                owner,owner,core::RealizationId{91},*range.value());
            QVERIFY(published);
            QCOMPARE(*published.value(),core::RealizationId{9100});
            QCOMPARE(issues,1);
            QCOMPARE(manualAudible.position.value(),std::int64_t{160});
            QCOMPARE(manualAudible.loop,std::optional{*mappedLoop.value()});
            QVERIFY(installer.has_session());
            // Refuse replacing an active terminal owner without retirement.
            QVERIFY(!installer.prepare_private_session(
                owner,owner,core::RealizationId{91},core::RealizationId{9500}));
            QVERIFY(installer.has_session());
            QCOMPARE(manualAudible.audibleRealization.realizationId,
                     std::optional{core::RealizationId{9100}});
            // A live terminal mapping cannot be unbound before retiring
            // the actual audible output; no SOURCE fallback is legal yet.
            QVERIFY(!terminalTransport.detach_private_terminal_source_controls(
                installer));
            QCOMPARE(installations,1);
            QVERIFY(validOutputPcm);
            QVERIFY(observedLifetime.get()
                ==static_cast<const void*>(sessionAccepted.get()));
            QVERIFY(installer.seek_source(core::FrameIndex{300}));
            QCOMPARE(manualAudible.position.value(),std::int64_t{327});
            QVERIFY(installer.set_source_loop(*range.value()));
            QCOMPARE(manualAudible.loop,std::optional{*mappedLoop.value()});
            auto installedSnapshot=installer.source_snapshot();
            QVERIFY(installedSnapshot);
            QCOMPARE(installedSnapshot.value()->position.value(),
                     std::int64_t{300});
            auto displayed=terminalTransport.source_display_snapshot();
            QVERIFY(displayed);
            QCOMPARE(displayed.value()->position.value(),std::int64_t{300});
            QCOMPARE(displayed.value()->duration.value(),std::int64_t{441});
            auto raw=terminalTransport.playback_snapshot();
            QVERIFY(raw);
            QCOMPARE(raw.value()->position.value(),std::int64_t{327});
            QCOMPARE(raw.value()->duration->value(),std::int64_t{480});
            QVERIFY(!terminalTransport.seek_target_frame(core::FrameIndex{20}));
            QVERIFY(terminalTransport.seek_source_frame(core::FrameIndex{20}));
            QCOMPARE(manualAudible.position.value(),std::int64_t{22});
            QVERIFY(terminalTransport.set_loop_source_range(*range.value()));
            QCOMPARE(manualAudible.loop,std::optional{*mappedLoop.value()});
            QVERIFY(installer.set_source_loop(std::nullopt));
            QVERIFY(!manualAudible.loop);
            // A different audible identity can take over: old transport
            // Pause/Stop/clear must never send commands to the new owner.
            manualAudible.state=core::PlaybackState::PLAYING;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{9898}};
            const auto pausedBefore=manualAudible.pauseCalls;
            const auto stoppedBefore=manualAudible.stopCalls;
            const auto clearsBefore=manualAudible.clearCalls;
            terminalTransport.pause();
            terminalTransport.stop();
            QVERIFY(!terminalTransport.stop_and_clear());
            QCOMPARE(manualAudible.pauseCalls,pausedBefore);
            QCOMPARE(manualAudible.stopCalls,stoppedBefore);
            QCOMPARE(manualAudible.clearCalls,clearsBefore);
            QCOMPARE(manualAudible.audibleRealization.realizationId,
                     std::optional{core::RealizationId{9898}});
            // Revocation can abandon its own lease, NOT the alien PCM.
            QVERIFY(!privatePublisher.revoke_private());
            QVERIFY(!installer.has_session());
            QCOMPARE(manualAudible.audibleRealization.realizationId,
                     std::optional{core::RealizationId{9898}});
            QCOMPARE(manualAudible.clearCalls,clearsBefore);
            QVERIFY(!terminalTransport.detach_private_terminal_source_controls(
                installer));
            // Simulate exact owner returning to STOPPED, then a logical
            // invalidation. Unbinding is forbidden while PCM remains live.
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{9100}};
            installer.detach();
            const auto lastOutputPosition=manualAudible.position;
            QVERIFY(!terminalTransport.seek_source_frame(core::FrameIndex{11}));
            QVERIFY(!terminalTransport.set_loop_source_range(*range.value()));
            QVERIFY(!terminalTransport.source_display_snapshot());
            QCOMPARE(manualAudible.position,lastOutputPosition);
            auto unchangedRaw=terminalTransport.playback_snapshot();
            QVERIFY(unchangedRaw);
            QCOMPARE(unchangedRaw.value()->position,lastOutputPosition);
            QVERIFY(!terminalTransport.stop_and_clear());
            QVERIFY(!terminalTransport.detach_private_terminal_source_controls(
                installer));
            QCOMPARE(manualAudible.position,lastOutputPosition);
            // Only after an independent exact terminal output retire
            // (NO_SOURCE + no identity) may normal manual transport resume.
            QVERIFY(manualAudible.clear());
            QVERIFY(terminalTransport.detach_private_terminal_source_controls(
                installer));
            QVERIFY(terminalTransport.detach_private_terminal_source_controls(
                installer));
            QVERIFY(!installer.has_session());
            QVERIFY(!installer.seek_source(core::FrameIndex{20}));

            // Fresh exact-owned terminal installation must be fully retired
            // by the coordinator (device CLEAR and expired SOURCE lease).
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.position=core::FrameIndex{147};
            manualAudible.duration=n;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{91}};
            TerminalAudioSessionGate exactGate{
                gate,manualAudible,
                [&](audio::AudioBufferView output,std::shared_ptr<const void>,
                    core::RealizationId id) -> core::Status {
                    manualAudible.position=core::FrameIndex{0};
                    manualAudible.duration=output.frame_count();
                    manualAudible.state=core::PlaybackState::STOPPED;
                    manualAudible.loop.reset();
                    manualAudible.audibleRealization=core::AudibleRealizationState{
                        core::AudibleHandoffPhase::NEW,id};
                    return core::Status::success();
                }};
            TerminalPrivatePublicationCoordinator exactPublisher{
                gate,exactGate,terminalTransport,
                [&](std::shared_ptr<const render::RenderResult>,
                    std::shared_ptr<const render::RenderResult>,
                    std::optional<core::RealizationId>) {
                    return core::Result<core::RealizationId>::success(
                        core::RealizationId{9200});
                }};
            auto second=exactPublisher.install_private(
                owner,owner,core::RealizationId{91},*range.value());
            QVERIFY(second);
            QCOMPARE(manualAudible.position.value(),std::int64_t{160});
            QCOMPARE(manualAudible.loop,std::optional{*mappedLoop.value()});
            const auto clearsExact=manualAudible.clearCalls;
            QVERIFY(exactPublisher.revoke_private());
            QCOMPARE(manualAudible.clearCalls,clearsExact+1);
            QCOMPARE(manualAudible.state,core::PlaybackState::NO_SOURCE);
            QVERIFY(!manualAudible.audibleRealization.realizationId);
            QVERIFY(!exactGate.has_session());
            QVERIFY(exactPublisher.revoke_private());
            QVERIFY(!terminalTransport.source_display_snapshot());

            // Failure after a callback reports success MUST NOT clear a
            // different audible identity acquired by another publisher.
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.duration=n;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{91}};
            TerminalAudioSessionGate wrongIdentity(
                gate,manualAudible,
                [&](audio::AudioBufferView, std::shared_ptr<const void>,
                    core::RealizationId) -> core::Status {
                    manualAudible.duration=*core::FrameCount::create(480).value();
                    manualAudible.audibleRealization=core::AudibleRealizationState{
                        core::AudibleHandoffPhase::NEW,core::RealizationId{9999}};
                    return core::Status::success();
                });
            const auto clears=manualAudible.clearCalls;
            QVERIFY(!wrongIdentity.prepare_private_session(
                owner,owner,core::RealizationId{91},core::RealizationId{9101}));
            QVERIFY(!wrongIdentity.has_session());
            QCOMPARE(manualAudible.clearCalls,clears);
            QCOMPARE(manualAudible.audibleRealization.realizationId,
                     std::optional{core::RealizationId{9999}});

            // A source/parameter mutation DURING the synchronous device
            // install removes its candidate and retires only our own PCM.
            manualAudible.state=core::PlaybackState::STOPPED;
            manualAudible.duration=n;
            manualAudible.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,core::RealizationId{91}};
            TerminalAudioSessionGate changedMidInstall(
                gate,manualAudible,
                [&](audio::AudioBufferView pcmView, std::shared_ptr<const void>,
                    core::RealizationId newId) -> core::Status {
                    manualAudible.duration=pcmView.frame_count();
                    manualAudible.audibleRealization=core::AudibleRealizationState{
                        core::AudibleHandoffPhase::NEW,newId};
                    gate.invalidate();
                    return core::Status::success();
                });
            QVERIFY(!changedMidInstall.prepare_private_session(
                owner,owner,core::RealizationId{91},core::RealizationId{9102}));
            QVERIFY(!changedMidInstall.has_session());
            QCOMPARE(manualAudible.clearCalls,clears+1);
            QCOMPARE(manualAudible.state,core::PlaybackState::NO_SOURCE);
            QVERIFY(!gate.staged());
        }
        gate.invalidate();
        QVERIFY(!gate.staged());
    }
}


void MasteringChainStateTest::terminalPrivateWorkerStagesOnlyCurrentOwnedOutput()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto manual=dsp::ProcessingChain::create(*registry.value(),
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    auto limiter=TerminalLimiterState::create_default(
        *registry.value(),
        test_instance_id("7c000000-0000-4000-8000-000000000057"));
    QVERIFY(limiter);
    const auto sourceRate=*core::SampleRate::create(44100).value();
    const auto outputRate=*core::SampleRate::create(48000).value();
    auto fmt=audio::AudioFormat::create(
        sourceRate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(fmt);
    const auto frames=*core::FrameCount::create(441).value();
    auto buffer=audio::AudioBuffer::create(
        *fmt.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},frames);
    QVERIFY(buffer);
    auto request=render::RenderRequest::create(
        buffer.value()->view(),buffer.value()->view().absolute_range(),
        *manual.value(),{},*core::FrameCount::create(17).value());
    QVERIFY(request);
    auto rendered=render::render_preview(*request.value(),*registry.value());
    QVERIFY(rendered);
    auto owner=std::make_shared<const render::RenderResult>(
        std::move(*rendered.value()));
    std::shared_ptr<const render::RenderResult> active=owner;
    std::optional<core::RealizationId> activeId=core::RealizationId{57};
    // Qt queued worker completion requires a QCoreApplication event loop.
    // QTEST_APPLESS_MAIN silently strands the completion in RENDERING.
    QVERIFY(QCoreApplication::instance() != nullptr);
    TerminalCandidateGate gate;
    TerminalPrivateRenderController worker{
        gate,*limiter.value(),[&]{return active;},[&]{return active;},
        [&]{return activeId;},[&]{return *manual.value();}};
    QSignalSpy completions(&worker,&TerminalPrivateRenderController::changed);
    QVERIFY(completions.isValid());
    QVERIFY(worker.request_private(outputRate));
    QTRY_COMPARE(worker.status(),QStringLiteral("READY_PRIVATE"));
    auto first=gate.staged();
    QVERIFY(first);
    QCOMPARE(first->original_manual_realization_id,core::RealizationId{57});
    QCOMPARE(first->rendered.output_rate,outputRate);
    // invalidate + RENDERING + accepted READY_PRIVATE must be observable
    // on Qt's owner-thread event dispatcher, not just in worker memory.
    QVERIFY(completions.size() >= 3);
    QCOMPARE(first->rendered.terminal.checked.terminal.compensated_pcm
        .view().frame_count().value(),std::int64_t{480});
    QVERIFY(worker.request_private(sourceRate));
    QVERIFY(!gate.staged());
    QTRY_COMPARE(worker.status(),QStringLiteral("READY_PRIVATE"));
    QVERIFY(gate.staged());
    QCOMPARE(gate.staged()->rendered.output_rate,sourceRate);
    QCOMPARE(gate.staged()->rendered.terminal.checked.terminal
        .compensated_pcm.view().frame_count().value(),std::int64_t{441});
    QVERIFY(worker.request_private(outputRate));
    activeId=core::RealizationId{58};
    worker.invalidate();
    QVERIFY(!gate.staged());
    QTest::qWait(30);
    QVERIFY(!gate.staged());
    QVERIFY(worker.request_private(outputRate));
    QTRY_COMPARE(worker.status(),QStringLiteral("READY_PRIVATE"));
    QCOMPARE(gate.staged()->original_manual_realization_id,
             core::RealizationId{58});

    // Reversible A->B->A Ceiling edits may restore the same numeric target,
    // but must not resurrect a worker job captured at the older revision.
    QVERIFY(worker.request_private(outputRate));
    QVERIFY(limiter.value()->set_ceiling_db_tp(-6.0));
    QVERIFY(limiter.value()->set_ceiling_db_tp(-1.0));
    QTRY_COMPARE(worker.status(),QStringLiteral("STALE"));
    QVERIFY(!gate.staged());
}


void MasteringChainStateTest::terminalPrivateEndToEndRenderInstallAndRollback()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    auto manual=dsp::ProcessingChain::create(*registry.value(),
        {dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    auto limiter=TerminalLimiterState::create_default(
        *registry.value(),
        test_instance_id("7c000000-0000-4000-8000-000000000071"));
    QVERIFY(limiter);
    const auto sourceRate=*core::SampleRate::create(44100).value();
    const auto outputRate=*core::SampleRate::create(48000).value();
    auto format=audio::AudioFormat::create(
        sourceRate,audio::ChannelLayout::STEREO_LR);
    QVERIFY(format);
    auto n=*core::FrameCount::create(441).value();
    auto source=audio::AudioBuffer::create(
        *format.value(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},n);
    QVERIFY(source);
    auto request=render::RenderRequest::create(
        source.value()->view(),source.value()->view().absolute_range(),
        *manual.value(),{},*core::FrameCount::create(17).value());
    QVERIFY(request);
    auto rendered=render::render_preview(*request.value(),*registry.value());
    QVERIFY(rendered);
    auto owner=std::make_shared<const render::RenderResult>(
        std::move(*rendered.value()));
    std::shared_ptr<const render::RenderResult> prepared=owner,processed=owner;
    std::optional<core::RealizationId> manualId=core::RealizationId{71};
    bool processedSelected=true;
    auto sourceLoop=core::FrameRange::create(
        core::FrameIndex{10},core::FrameIndex{20});
    QVERIFY(sourceLoop);
    std::optional<core::FrameRange> loop=*sourceLoop.value();
    auto service=std::make_unique<FakePlaybackService>();
    auto& device=*service;
    PlaybackTransportViewModel transport{std::move(service)};
    device.state=core::PlaybackState::STOPPED;
    device.position=core::FrameIndex{147};
    device.duration=n;
    device.audibleRealization=core::AudibleRealizationState{
        core::AudibleHandoffPhase::NEW,manualId};
    TerminalCandidateGate candidates;
    TerminalPrivateRenderController renderer{
        candidates,*limiter.value(),
        [&]{return prepared;},[&]{return processed;},
        [&]{return manualId;},[&]{return *manual.value();}};
    // Product policy is now identical for every nonidentity rate: the
    // historic 44.1->48 path is not privately exempt from a complete,
    // byte-authenticated Q0 FIR family. Exercise the REAL in-repo assets.
    // Source is tests/unit/app/<fixture>.cpp: four parents reach the
    // repository root, not tests/. Never weaken the source SHA admission.
    const auto repoRoot=std::filesystem::path{__FILE__}
        .parent_path().parent_path().parent_path().parent_path();
    renderer.set_original_q0_fir_root(repoRoot/"resources"/"fir");
    QVERIFY(renderer.full_original_q0_family_ready());
    int installedCount=0,issuedCount=0;
    TerminalAudioSessionGate terminalDevice{
        candidates,device,
        [&](audio::AudioBufferView pcm,std::shared_ptr<const void> ownerLease,
            core::RealizationId id) -> core::Status {
            ++installedCount;
            if(!ownerLease || pcm.timebase().frame_domain_id()
                   !=audio::FrameDomainId::OUTPUT_RATE
               ||pcm.format().sample_rate()!=outputRate
               ||pcm.frame_count().value()!=480)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,"Wrong terminal output PCM."});
            device.state=core::PlaybackState::STOPPED;
            device.position=core::FrameIndex{0};
            device.duration=pcm.frame_count();
            device.loop.reset();
            device.audibleRealization=core::AudibleRealizationState{
                core::AudibleHandoffPhase::NEW,id};
            return core::Status::success();
        }};
    TerminalPrivatePublicationCoordinator publisher{
        candidates,terminalDevice,transport,
        [&](std::shared_ptr<const render::RenderResult> p,
            std::shared_ptr<const render::RenderResult> m,
            std::optional<core::RealizationId> id)
                -> core::Result<core::RealizationId> {
            ++issuedCount;
            if(p!=prepared||m!=processed||id!=manualId)
                return core::Result<core::RealizationId>::failure(
                    core::Error{core::ErrorCode::InvalidState,
                        "Terminal publication owner changed."});
            return core::Result<core::RealizationId>::success(
                core::RealizationId{7200});
        }};
    TerminalPrivateProductSession product{
        renderer,publisher,candidates,transport,
        [&]{return prepared;},[&]{return processed;},[&]{return manualId;},
        [&]{return loop;},[&]{return processedSelected;}};

    int preferredProbeCalls=0;
    bool rejectPreferredRate=false;
    product.set_preferred_output_rate_probe(
        [&](audio::ChannelLayout layout)->core::Result<core::SampleRate> {
            ++preferredProbeCalls;
            if(layout!=audio::ChannelLayout::STEREO_LR || rejectPreferredRate)
                return core::Result<core::SampleRate>::failure(
                    core::Error{core::ErrorCode::UnsupportedOperation,
                        "Preferred device rate is unsupported."});
            return core::Result<core::SampleRate>::success(outputRate);
        });
    processedSelected=false;
    QVERIFY(!product.request_private_for_device());
    QCOMPARE(preferredProbeCalls,0);
    QCOMPARE(issuedCount,0);
    processedSelected=true;
    device.state=core::PlaybackState::PLAYING;
    QVERIFY(!product.request_private(outputRate));
    QCOMPARE(issuedCount,0);
    device.state=core::PlaybackState::STOPPED;
    rejectPreferredRate=true;
    QVERIFY(!product.request_private_for_device());
    QCOMPARE(issuedCount,0);
    QCOMPARE(installedCount,0);
    rejectPreferredRate=false;

    QVERIFY(product.request_private_for_device());
    QCOMPARE(preferredProbeCalls,2);
    QTRY_COMPARE(product.status(),QStringLiteral("PRIVATE_INSTALLED"));
    QCOMPARE(product.private_id(),std::optional{core::RealizationId{7200}});
    QCOMPARE(installedCount,1);
    QCOMPARE(issuedCount,1);
    QCOMPARE(device.position.value(),std::int64_t{160});
    QCOMPARE(device.duration->value(),std::int64_t{480});
    QCOMPARE(device.loop->begin().value(),std::int64_t{11});
    QCOMPARE(device.loop->end().value(),std::int64_t{22});
    auto installed=product.private_installed_output_identity();
    QVERIFY(installed);
    QCOMPARE(installed.value()->realizationId,core::RealizationId{7200});
    QCOMPARE(installed.value()->owner,candidates.staged());
    QCOMPARE(installed.value()->playback.duration->value(),std::int64_t{480});
    QCOMPARE(installed.value()->source.duration.value(),std::int64_t{441});

    // A privately installed terminal alone cannot claim a consumed sample.
    // The observer must bracket a genuine device prefix with TWO fresh owner
    // snapshots. Use a synthetic consumed ledger against the real 44.1->48
    // rendered terminal fixture, without publishing fake meter/GR data.
    platform::windows::WindowsConsumedOutputPrefix consumed{};
    consumed.generation=8;
    consumed.partitionRepresented=true;
    consumed.retainedOutputBegin=0;
    consumed.processedWatermarkExclusive=12;
    consumed.count=1;
    consumed.reason=platform::windows::WindowsConsumedGapReason::MISSING_CHRONOLOGICAL_LEDGER;
    consumed.slices[0].generation=8;
    consumed.slices[0].outputBegin=0;
    consumed.slices[0].outputEnd=12;
    consumed.slices[0].kind=
        platform::windows::WindowsConsumedSliceKind::SOURCE_CANDIDATE_NOT_QUALIFIED;
    consumed.slices[0].sourceBegin=160;
    consumed.slices[0].sourceEnd=172;
    consumed.slices[0].realizationId=core::RealizationId{7200};
    consumed.slices[0].handoffPureNewProven=true;
    QVERIFY(!bind_private_terminal_consumed_output(
        *installed.value(),consumed,*installed.value())); // STOPPED
    QVERIFY(transport.set_loop_source_range(std::nullopt));
    device.state=core::PlaybackState::PLAYING;
    auto liveBefore=product.private_installed_output_identity();
    auto liveAfter=product.private_installed_output_identity();
    QVERIFY(liveBefore);
    QVERIFY(liveAfter);
    auto consumedProof=bind_private_terminal_consumed_output(
        *liveBefore.value(),consumed,*liveAfter.value());
    QVERIFY(consumedProof);
    QCOMPARE(consumedProof.value()->realizationId,core::RealizationId{7200});
    QCOMPARE(consumedProof.value()->firstTerminalFrame,std::int64_t{160});
    QCOMPARE(consumedProof.value()->lastTerminalFrameExclusive,std::int64_t{172});
    QVERIFY(consumedProof.value()->owner==candidates.staged());
    // Exercise the real *private* observer protocol with a fake worker
    // source. Device identity snapshots surround two prefix reads; generation
    // must not change, no observer may present public limiter telemetry.
    using Prefix=platform::windows::WindowsConsumedOutputPrefix;
    int prefixReads=0;
    auto observedPrivate=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t> expected)
            -> core::Result<Prefix> {
            ++prefixReads;
            if ((prefixReads==1 && expected)
                || (prefixReads==2
                    && expected!=std::optional<std::uint64_t>{8}))
                return core::Result<Prefix>::failure(core::Error{
                    core::ErrorCode::InvalidState,"Unexpected prefix generation fence."});
            return core::Result<Prefix>::success(consumed);
        });
    QVERIFY(observedPrivate);
    QCOMPARE(prefixReads,2);
    QCOMPARE(observedPrivate.value()->consumedOutputWatermarkExclusive,
             std::int64_t{12});
    QVERIFY(!observe_private_terminal_consumed_output(
        product,TerminalConsumedPrefixRead{}));

    prefixReads=0;
    auto resetWorker=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t> expected)
            -> core::Result<Prefix> {
            ++prefixReads;
            auto next=consumed;
            if(expected) ++next.generation;
            return core::Result<Prefix>::success(next);
        });
    QVERIFY(!resetWorker);
    QCOMPARE(prefixReads,2);

    prefixReads=0;
    auto advancedNoRewind=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t> expected)
            -> core::Result<Prefix> {
            ++prefixReads;
            auto next=consumed;
            if(expected) next.processedWatermarkExclusive=11;
            return core::Result<Prefix>::success(next);
        });
    QVERIFY(!advancedNoRewind);
    QCOMPARE(prefixReads,2);

    prefixReads=0;
    auto changedDevice=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t> expected)
            -> core::Result<Prefix> {
            ++prefixReads;
            if(expected) ++device.seekSerial;
            return core::Result<Prefix>::success(consumed);
        });
    QVERIFY(!changedDevice);
    QCOMPARE(prefixReads,2);
    --device.seekSerial; // Restore fake owner for later independent cases.

    // A PAUSED terminal retains only the already consumed immutable
    // OUTPUT_RATE prefix. Its sink clock is independently bounded by the
    // worker ledger, and neither a new sample nor LIVE TP is invented.
    device.state=core::PlaybackState::PAUSED;
    prefixReads=0;
    auto pausedPrivate=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t>)
            -> core::Result<Prefix> {
            ++prefixReads;
            return core::Result<Prefix>::success(consumed);
        });
    QVERIFY(pausedPrivate);
    QCOMPARE(prefixReads,2);
    QCOMPARE(pausedPrivate.value()->realizationId,core::RealizationId{7200});
    QCOMPARE(pausedPrivate.value()->consumedOutputWatermarkExclusive,
             std::int64_t{12});
    QCOMPARE(pausedPrivate.value()->firstTerminalFrame,std::int64_t{160});
    QCOMPARE(pausedPrivate.value()->lastTerminalFrameExclusive,std::int64_t{172});

    // A PLAYING/PAUSED transition between the two fenced worker reads
    // invalidates the observation; no stale HOLD/GR context survives it.
    prefixReads=0;
    auto switchedState=observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t> expected)
            -> core::Result<Prefix> {
            ++prefixReads;
            if(expected)device.state=core::PlaybackState::PLAYING;
            return core::Result<Prefix>::success(consumed);
        });
    QVERIFY(!switchedState);
    QCOMPARE(prefixReads,2);
    // STOPPED is still rejected before any worker read.
    device.state=core::PlaybackState::STOPPED;
    prefixReads=0;
    QVERIFY(!observe_private_terminal_consumed_output(product,
        [&](std::optional<std::uint64_t>)
            -> core::Result<Prefix> {
            ++prefixReads;
            return core::Result<Prefix>::success(consumed);
        }));
    QCOMPARE(prefixReads,0);
    device.state=core::PlaybackState::PLAYING;

    auto wrongId=consumed;
    wrongId.slices[0].realizationId=core::RealizationId{7199};
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),wrongId,*liveAfter.value()));
    auto gap=consumed;
    gap.slices[0].kind=platform::windows::WindowsConsumedSliceKind::GAP_UNPROVEN;
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),gap,*liveAfter.value()));
    auto tail=consumed;
    tail.processedWatermarkExclusive=13;
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),tail,*liveAfter.value()));
    auto badFrame=consumed;
    badFrame.slices[0].sourceEnd=481;
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),badFrame,*liveAfter.value()));
    auto inventedSrc=consumed;
    inventedSrc.reason=platform::windows::WindowsConsumedGapReason::UNPROVEN_SRC;
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),inventedSrc,*liveAfter.value()));
    auto interrupted=*liveAfter.value();
    ++interrupted.playback.seekSerial;
    QVERIFY(!bind_private_terminal_consumed_output(
        *liveBefore.value(),consumed,interrupted));
    QVERIFY(transport.set_loop_source_range(loop));
    auto loopIdentity=product.private_installed_output_identity();
    QVERIFY(loopIdentity);
    QVERIFY(!bind_private_terminal_consumed_output(
        *loopIdentity.value(),consumed,*loopIdentity.value()));
    auto loopProven=consumed;
    loopProven.slices[0].sourceBegin=11;
    loopProven.slices[0].sourceEnd=23; // loop ends at OUTPUT frame 22
    loopProven.slices[0].loopTraversalProven=true;
    QVERIFY(!bind_private_terminal_consumed_output(
        *loopIdentity.value(),loopProven,*loopIdentity.value()));
    loopProven.slices[0].sourceEnd=22;
    loopProven.slices[0].outputEnd=11;
    loopProven.processedWatermarkExclusive=11;
    auto loopEvidence=bind_private_terminal_consumed_output(
        *loopIdentity.value(),loopProven,*loopIdentity.value());
    QVERIFY(loopEvidence);
    QCOMPARE(loopEvidence.value()->lastTerminalFrameExclusive,std::int64_t{22});
    device.state=core::PlaybackState::STOPPED;

    auto sourceView=transport.source_display_snapshot();
    QVERIFY(sourceView);
    QCOMPARE(sourceView.value()->position.value(),std::int64_t{147});
    QCOMPARE(sourceView.value()->duration.value(),std::int64_t{441});
    QVERIFY(!product.request_private(outputRate));
    QCOMPARE(installedCount,1);
    QCOMPARE(issuedCount,1);

    // Continuous audibility: test both sides of Loop Region, its interior,
    // both boundaries and EOF while PLAYING at 44.1 SOURCE / 48 OUTPUT.
    transport.playOrResume();
    QCOMPARE(device.state,core::PlaybackState::PLAYING);
    for(const auto sourceFrame:{0,5,10,11,17,20,30,300,441}) {
        QVERIFY(transport.seek_source_frame(core::FrameIndex{sourceFrame}));
        QCOMPARE(device.position.value(),
                 std::int64_t{(sourceFrame*160+146)/147});
        auto observed=product.private_installed_output_identity();
        QVERIFY(observed);
        QCOMPARE(observed.value()->source.duration.value(),std::int64_t{441});
        QCOMPARE(observed.value()->realizationId,core::RealizationId{7200});
    }
    transport.pause();
    QCOMPARE(device.state,core::PlaybackState::PAUSED);
    QVERIFY(product.private_installed_output_identity());
    transport.playOrResume();
    QCOMPARE(device.state,core::PlaybackState::PLAYING);
    QVERIFY(transport.set_loop_source_range(std::nullopt));
    QVERIFY(!device.loop);
    QVERIFY(transport.set_loop_source_range(loop));
    QCOMPARE(device.loop->begin().value(),std::int64_t{11});
    QCOMPARE(device.loop->end().value(),std::int64_t{22});
    transport.stop();
    QCOMPARE(device.state,core::PlaybackState::STOPPED);
    QVERIFY(product.private_installed_output_identity());

    // Real audible handoff defeats ownership observation immediately,
    // without touching or pretending to observe the foreign PCM.
    device.audibleRealization=core::AudibleRealizationState{
        core::AudibleHandoffPhase::NEW,core::RealizationId{7999}};
    QVERIFY(!product.private_installed_output_identity());
    device.audibleRealization=core::AudibleRealizationState{
        core::AudibleHandoffPhase::NEW,core::RealizationId{7200}};
    QVERIFY(product.private_installed_output_identity());

    auto clears=device.clearCalls;
    QVERIFY(product.cancel());
    QVERIFY(!product.private_id());
    QCOMPARE(device.clearCalls,clears+1);
    QCOMPARE(device.state,core::PlaybackState::NO_SOURCE);
    QVERIFY(!candidates.staged());
    QVERIFY(!product.private_installed_output_identity());
    QVERIFY(product.cancel());

    // A Loop Region change between request and worker delivery must cancel
    // the staged transaction before it can borrow a terminal identity.
    device.state=core::PlaybackState::STOPPED;
    device.position=core::FrameIndex{147};
    device.duration=n;
    device.audibleRealization=core::AudibleRealizationState{
        core::AudibleHandoffPhase::NEW,manualId};
    QVERIFY(product.request_private(outputRate));
    loop.reset();
    product.cancel_pending_on_region_change();
    QTest::qWait(30);
    QCOMPARE(product.status(),QStringLiteral("IDLE"));
    QCOMPARE(issuedCount,1);
    QVERIFY(!candidates.staged());

    // A changed manual identity also forbids the old job's installation.
    QVERIFY(product.request_private(outputRate));
    manualId=core::RealizationId{72};
    QVERIFY(product.cancel());
    QTest::qWait(30);
    QCOMPARE(issuedCount,1);
    QVERIFY(!candidates.staged());
}


}  // namespace
}  // namespace rgsml::tests

QTEST_GUILESS_MAIN(rgsml::tests::MasteringChainStateTest)

#include "test_mastering_chain_state.moc"
