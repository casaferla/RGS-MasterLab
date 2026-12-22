#include "internal/l3_m12_ref_linked_native_stage.hpp"
#include "internal/l3_canonical_ordinary_additions.hpp"
#include "internal/l3_m12_reference_insertion_anchor.hpp"
#include <rgsml/core/uuid.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/stereo_ms_parameters.hpp>
#include <QtTest/QTest>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
namespace rgsml::tests {
namespace {
namespace a=rgsml::app::l3_automatch;
namespace m=a::m12_frozen;
[[nodiscard]] core::Uuid uuid(const char* text) {
    auto x=core::Uuid::parse(text);Q_ASSERT(x);return *x.value();
}
[[nodiscard]] dsp::ModuleInstanceId id(const char* text) {
    auto x=dsp::ModuleInstanceId::from_uuid(uuid(text));
    Q_ASSERT(x);return *x.value();
}
[[nodiscard]] m::AcceptedPlanAndOwner approved() {
    return {
        uuid("a1000000-0000-4000-8000-000000000011"),
        uuid("a1000000-0000-4000-8000-000000000012"),
        "actual-plan-canonical-sha256",
        "actual-original-winner-topology-sha256",
        "actual-manual-fixed-and-protected-sha256",
        "actual-source-ref-amount-scope-revision",
        7,true,true,true,false};
}
class M12NativeStageTest final:public QObject {
    Q_OBJECT
private slots:
    void realRegistryStagesTypedEqAndProtectsManualInputGain();
    void protectedInputGainCollisionsStalenessAndUnavailableAreAtomic();
    void noCorrectionEmptyArtisticSectionMustBeExplicit();
    void linkedSuspensionAndUserBypassAreIndependent();
    void frozenInsertionAnchorPrecedesNativeProtectedP2();
    void realOrdinaryAdditionsPreserveBaseInstances();
};
void M12NativeStageTest::
realRegistryStagesTypedEqAndProtectsManualInputGain() {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*base.value()));
    auto manual=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    const auto gainId=id("a2000000-0000-4000-8000-000000000011");
    QVERIFY(manual.value()->add(gainId,"rgsml.dsp.gain",0));
    auto gain=dsp::GainParameters::create(0.0);QVERIFY(gain);
    const std::vector<dsp::ModuleExecutionBinding> protectedParams{
        {gainId,*gain.value()}};
    auto eq=dsp::ParametricEqParameters::create_legacy_default();
    QVERIFY(eq);
    const auto linkId=id("a3000000-0000-4000-8000-000000000011");
    const auto sem=uuid("a4000000-0000-4000-8000-000000000011");
    const std::vector<m::ExactLinkedNode> nodes{
        {linkId,sem,"rgsml.dsp.parametric-eq",*eq.value(),
         true,false,false,false}};
    auto staged=m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),protectedParams,registry,nodes);
    QVERIFY(staged);
    QCOMPARE(staged.value()->chain.context().segment,
             dsp::ChainSegment::REF_LINKED);
    QCOMPARE(staged.value()->chain.revision(),std::uint64_t{7});
    QCOMPARE(staged.value()->chain.instances().size(),std::size_t{1});
    QCOMPARE(staged.value()->chain.instances()[0].instance_id(),linkId);
    const auto semantic=staged.value()->chain.instances()[0].semantic_node_id();
    QVERIFY(semantic);
    QCOMPARE(*semantic,sem);
    QCOMPARE(staged.value()->chain.instances()[0].provenance(),
             dsp::ModuleProvenance::REFERENCE_MATCH);
    QCOMPARE(staged.value()->exact_bindings.size(),std::size_t{1});
    QVERIFY(std::get_if<dsp::ParametricEqParameters>(
        &staged.value()->exact_bindings[0].parameters));
    QCOMPARE(manual.value()->revision(),std::uint64_t{1});
    QCOMPARE(manual.value()->instances()[0].instance_id(),gainId);
    QVERIFY(!staged.value()->authorizes_project_mutation());
    QVERIFY(!staged.value()->authorizes_m13_verified());
}
void M12NativeStageTest::
protectedInputGainCollisionsStalenessAndUnavailableAreAtomic() {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*base.value()));
    auto manual=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    auto gain=dsp::GainParameters::create(0.0);
    auto eq=dsp::ParametricEqParameters::create_legacy_default();
    QVERIFY(gain&&eq);
    const auto manualId=id("a5000000-0000-4000-8000-000000000011");
    QVERIFY(manual.value()->add(manualId,"rgsml.dsp.gain",0));
    const std::vector<dsp::ModuleExecutionBinding> protectedParams{
        {manualId,*gain.value()}};
    m::ExactLinkedNode node{
        manualId,uuid("a6000000-0000-4000-8000-000000000011"),
        "rgsml.dsp.parametric-eq",*eq.value()};
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),protectedParams,registry,{node}));
    node.allocated_instance_id=
        id("a5000000-0000-4000-8000-000000000022");
    node.exact_registered_type_id="rgsml.dsp.gain";
    node.exact_m10_winning_parameters=*gain.value();
    // Distinct REFERENCE_MATCH loudness gain is legal. The MANUAL
    // Input Gain identity remains protected, even for the same type.
    const auto ownedGain=m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),protectedParams,registry,{node});
    QVERIFY(ownedGain);
    QCOMPARE(ownedGain.value()->chain.instances().front().instance_id(),
             node.allocated_instance_id);
    QCOMPARE(ownedGain.value()->chain.instances().front().owner(),
             dsp::ModuleOwner::REFERENCE_MATCH);
    node.allocated_instance_id=manualId;
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),protectedParams,registry,{node}));
    node.allocated_instance_id=id("a5000000-0000-4000-8000-000000000022");
    // No AutoMatch mutation of independently user-owned P2/M17.
    node.exact_registered_type_id="rgsml.dsp.streaming-true-peak-limiter";
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),protectedParams,registry,{node}));
    node.exact_registered_type_id="rgsml.dsp.parametric-eq";
    node.exact_m10_winning_parameters=*eq.value();
    auto stale=approved();
    stale.current_source_reference_owner_and_plan_attested=false;
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        stale,*manual.value(),protectedParams,registry,{node}));
    stale=approved();
    stale.independent_m16_measurement_and_m11_safety_attested=false;
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        stale,*manual.value(),protectedParams,registry,{node}));
    QCOMPARE(manual.value()->revision(),std::uint64_t{1});
    QCOMPARE(manual.value()->instances().size(),std::size_t{1});
}
void M12NativeStageTest::
noCorrectionEmptyArtisticSectionMustBeExplicit() {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*base.value()));
    auto manual=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    auto yes=approved();yes.no_correction_required=true;
    const std::vector<dsp::ModuleExecutionBinding> none;
    auto empty=m::stage_exact_m12_native_ref_linked(
        yes,*manual.value(),none,registry,{});
    QVERIFY(empty);
    QVERIFY(empty.value()->chain.instances().empty());
    auto no=approved();
    QVERIFY(!m::stage_exact_m12_native_ref_linked(
        no,*manual.value(),none,registry,{}));
}
void M12NativeStageTest::
linkedSuspensionAndUserBypassAreIndependent() {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*base.value()));
    auto manual=dsp::ProcessingChain::create(*registry,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    auto eq=dsp::ParametricEqParameters::create_legacy_default();
    QVERIFY(eq);
    m::ExactLinkedNode node{
        id("a7000000-0000-4000-8000-000000000011"),
        uuid("a8000000-0000-4000-8000-000000000011"),
        "rgsml.dsp.parametric-eq",*eq.value(),
        true,false,true,false};
    const std::vector<dsp::ModuleExecutionBinding> none;
    auto staged=m::stage_exact_m12_native_ref_linked(
        approved(),*manual.value(),none,registry,{node});
    QVERIFY(staged);
    auto& linked=staged.value()->chain;
    QVERIFY(!linked.instances()[0].active());
    QVERIFY(!linked.instances()[0].user_bypass());
    QVERIFY(linked.instances()[0].controller_suspended());
    QVERIFY(linked.set_user_bypass(node.allocated_instance_id,true));
    QVERIFY(linked.instances()[0].user_bypass());
    QVERIFY(linked.instances()[0].controller_suspended());
    QVERIFY(!linked.instances()[0].active());
}
void M12NativeStageTest::realOrdinaryAdditionsPreserveBaseInstances() {
    namespace can=a::canonical;
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*base.value()));
    auto chain=dsp::ProcessingChain::create(*registry,{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(chain);
    const auto gainId=id("da000000-0000-4000-8000-000000000001");
    const auto eqId=id("da000000-0000-4000-8000-000000000002");
    const auto extraEq=id("da000000-0000-4000-8000-000000000003");
    const auto lateGain=id("da000000-0000-4000-8000-000000000004");
    QVERIFY(chain.value()->add(gainId,"rgsml.dsp.gain",0));
    QVERIFY(chain.value()->add(eqId,"rgsml.dsp.parametric-eq",1));
    const auto makeEq=[](const char* band,double gain) {
        const auto b=dsp::EqBandParameters::create(uuid(band),true,dsp::EqFilterType::BELL,
            dsp::EqRouting::STEREO,dsp::BellPayload{1000.0,gain,0.707});
        Q_ASSERT(b);
        return dsp::ParametricEqParameters::create({*b.value()});
    };
    const auto eq1=makeEq("da000000-0000-4000-8000-000000000005",0.0);
    const auto eq2=makeEq("da000000-0000-4000-8000-000000000006",2.0);
    const auto zero=dsp::GainParameters::create(0.0);
    const auto positive=dsp::GainParameters::create(4.0);
    QVERIFY(eq1&&eq2&&zero&&positive);
    const std::vector<dsp::ModuleExecutionBinding> bindings{{gainId,*zero.value()},{eqId,*eq1.value()}};
    std::vector<can::OrdinaryAddition> additions{
        {2U,extraEq,"rgsml.dsp.parametric-eq",*eq2.value()},
        {2U,lateGain,"rgsml.dsp.gain",*positive.value()}};
    const auto revision=chain.value()->revision();
    const auto staged=can::stage_ordinary_additions(registry,*chain.value(),bindings,additions);
    QVERIFY(staged);
    QCOMPARE(staged->chain.revision(),revision+1U);
    QCOMPARE(staged->chain.instances().size(),std::size_t{4});
    QVERIFY(staged->chain.instances()[0]==chain.value()->instances()[0]);
    QVERIFY(staged->chain.instances()[1]==chain.value()->instances()[1]);
    QCOMPARE(staged->chain.instances()[2].instance_id(),extraEq);
    QCOMPARE(staged->chain.instances()[3].instance_id(),lateGain);
    QCOMPARE(staged->chain.instances()[2].owner(),dsp::ModuleOwner::USER);
    QCOMPARE(staged->chain.instances()[2].link_state(),dsp::ModuleLinkState::UNLINKED);
    QVERIFY(staged->bindings[0]==bindings[0]&&staged->bindings[1]==bindings[1]);
    QVERIFY(staged->bindings[2].parameters==dsp::ModuleParameterPayload{*eq2.value()});
    QVERIFY(staged->bindings[3].parameters==dsp::ModuleParameterPayload{*positive.value()});
    QVERIFY(staged->before_identity!=staged->after_identity&&!staged->authorizes_apply());
    additions[0].parameters=*eq1.value(); // band ID collision
    QVERIFY(!can::stage_ordinary_additions(registry,*chain.value(),bindings,additions));
    additions[0].parameters=*eq2.value();
    additions[1].instance=gainId; // existing module ID collision
    QVERIFY(!can::stage_ordinary_additions(registry,*chain.value(),bindings,additions));
    additions[1].instance=lateGain;
    additions[1].original_gap=1U; // unsorted original anchors
    QVERIFY(!can::stage_ordinary_additions(registry,*chain.value(),bindings,additions));
    QCOMPARE(chain.value()->revision(),revision);
    QCOMPARE(chain.value()->instances().size(),std::size_t{2});
}
void M12NativeStageTest::
frozenInsertionAnchorPrecedesNativeProtectedP2() {
    auto base=dsp::ModuleRegistry::create_dsp_package_v1();
    QVERIFY(base);
    auto opted=dsp::ModuleRegistry::with_streaming_true_peak_preview(
        *base.value());
    QVERIFY(opted);
    auto reg=std::make_shared<const dsp::ModuleRegistry>(
        std::move(*opted.value()));
    auto manual=dsp::ProcessingChain::create(*reg,{
        dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    QVERIFY(manual);
    const auto gain=id("c9000000-0000-4000-8000-000000000001");
    const auto p2=id("c9000000-0000-4000-8000-000000000002");
    QVERIFY(manual.value()->add(gain,"rgsml.dsp.gain",0));
    auto noP2=m::plan_canonical_m12_insertion_anchor(
        *manual.value(),*reg,true);
    QVERIFY(noP2.exact_current());
    QVERIFY(noP2.current_gap->left_neighbor_instance_id);
    QCOMPARE(*noP2.current_gap->left_neighbor_instance_id,gain);
    QVERIFY(!noP2.current_gap->right_neighbor_instance_id);
    QVERIFY(manual.value()->add(
        p2,"rgsml.dsp.streaming-true-peak-limiter",1));
    auto hasP2=m::plan_canonical_m12_insertion_anchor(
        *manual.value(),*reg,true);
    QVERIFY(hasP2.exact_current());
    QVERIFY(hasP2.current_gap->left_neighbor_instance_id);
    QVERIFY(hasP2.current_gap->right_neighbor_instance_id);
    QCOMPARE(*hasP2.current_gap->left_neighbor_instance_id,gain);
    QCOMPARE(*hasP2.current_gap->right_neighbor_instance_id,p2);
    QCOMPARE(hasP2.current_gap->anchor_revision,std::uint64_t{1});
    QCOMPARE(hasP2.current_gap->protected_manual_revision,
             manual.value()->revision());
    QVERIFY(!hasP2.current_gap->authorizes_project_mutation());
    const auto recheck=m::revalidate_exact_m12_insertion_anchor(
        *hasP2.current_gap,*manual.value(),*reg,true);
    QVERIFY(recheck.exact_current());
    QCOMPARE(recheck.current_gap->right_neighbor_instance_id,
             hasP2.current_gap->right_neighbor_instance_id);
    QVERIFY(!m::revalidate_exact_m12_insertion_anchor(
        *hasP2.current_gap,*manual.value(),*reg,false).exact_current());
    QVERIFY(!m::plan_canonical_m12_insertion_anchor(
        *manual.value(),*reg,false).exact_current());
    // An already accepted gap cannot be reused after any frozen
    // fixed DSP revision change, even if its neighbor IDs survive.
    auto stale=*hasP2.current_gap;
    ++stale.protected_manual_revision;
    QCOMPARE(m::revalidate_exact_m12_insertion_anchor(
        stale,*manual.value(),*reg,true).reason,
        m::InsertionAnchorReason::stale_or_invalid_owner);
    stale=*hasP2.current_gap;
    stale.right_neighbor_instance_id=gain;
    QCOMPARE(m::revalidate_exact_m12_insertion_anchor(
        stale,*manual.value(),*reg,true).reason,
        m::InsertionAnchorReason::
            changed_neighbor_pair_requires_review);
}
} // namespace
} // namespace rgsml::tests
QTEST_GUILESS_MAIN(rgsml::tests::M12NativeStageTest)
#include "test_l3_m12_ref_linked_native_stage.moc"
