#include "internal/l3_m10_authoritative_candidate_cost.hpp"
#include <limits>
#include <algorithm>
#include "internal/l3_m11_native_fixed_assessment.hpp"
#include "internal/l3_m08_native_gold_proximity.hpp"
#include <QtTest/QTest>
#include <array>
#include <cmath>
#include <optional>
#include <sstream>
#include <locale>
#include <string>
#include <vector>
namespace rgsml::tests {
namespace {
namespace m07=rgsml::app::l3_automatch::m07_frozen;
namespace m08=rgsml::app::l3_automatch::m08_frozen;
namespace m10=rgsml::app::l3_automatch::m10_frozen;
namespace m11=rgsml::app::l3_automatch::m11_frozen;
[[nodiscard]] m10::AuthoritativeCostInput source() {
    const std::array<m08::DomainAmount,4> ordered{{
        {m07::kDomainIds[0],1.0},{m07::kDomainIds[1],1.0},
        {m07::kDomainIds[2],1.0},{m07::kDomainIds[3],1.0}}};
    const auto a=m08::create_amount_config(0.5,ordered,11);
    m10::AuthoritativeCostInput input;
    input.amount=*a.config;
    input.m08_corrective_mask={true,true,true,true};
    input.optimization_target_equals_desired_attested=true;
    input.exact_m05_m06_source_and_m07_dependency_current=true;
    input.m11_fixed_and_protected_snapshot_current=true;
    input.fresh_candidate_render_and_analysis_current=true;
    input.hard_m11_and_independent_safety_preflight_passed=true;
    input.m11_full_k_dependency_and_order_attested=true;
    input.active_owned_modules=2;
    input.enabled_artistic_bands=3;
    input.canonical_current_tuple={0x01};
    input.exact_topology_evidence_identity={0x02};
    for(const auto& binding:m07::kBindings) {
        m08::AuthenticatedPairSlot slot;
        slot.binding_id=std::string{binding.binding_id};
        slot.source_feature_id=std::string{binding.source_feature_id};
        slot.exact_feature_dependency="real-phase6-artifact-checksum";
        slot.feature_authority_attested=true;
        const auto n=binding.component_share==m07::ComponentShare::thirds
            ?std::size_t{3}:
            binding.component_share==m07::ComponentShare::configured_n
            ?std::size_t{2}:std::size_t{1};
        for(std::size_t i=0;i<n;++i) {
            slot.configured.push_back({
                true,1.0,{12.0,m08::Endpoint::ordinary},
                {9.0,m08::Endpoint::ordinary},10.5,true});
            input.protected_full_k.push_back({
                true,true,true,12.0,9.0,10.5,10.5,0.5});
        }
        input.exact_pair_slots.push_back(std::move(slot));
    }
    return input;
}
class M10AuthoritativeCostTest final:public QObject {
    Q_OBJECT
private slots:
    void full27SlotExactTargetAndNonzeroComplexity();
    void robustTailRewardsProgressInEveryDomain();
    void balancedRankingEqualizesRelativeDomainProgress();
    void boundedArtisticRegressionAddsRankingPenalty();
    void missingSourceOrFixedCannotBeReplacedWithM21();
    void candidateRequiredDropoutRejectsInsteadOfRenormalizing();
    void noCorrectionNeedsIndependentFixedProofNotNoneTop8();
    void m11HardGuardAppliesBeforeAnyNumericScore();
    void protectedFailureIdentifiesEveryRejectedComponent();
    void independentGuardAndCandidateCannotDisagree();
    void currentNativeStereoSafetyVetoesBeforeMeasuredM10Cost();
    void independentFixedRemovesOnlyProtectedResidualMass();
    void fixedWholeVectorNeedsOrthogonalAndAlreadyCloseGuards();
    void fixedDomainAssessmentKeepsConfiguredCoverageAndRequestedMask();
    void closeLoudnessWithUnavailableFeatureIsNotMeasuredCorrection();
};
void M10AuthoritativeCostTest::
currentNativeStereoSafetyVetoesBeforeMeasuredM10Cost() {
    auto input=source();
    input.native_stereo_raw_safety_required_by_current_owner=true;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                 missing_actual_candidate_or_protection);
    rgsml::app::l3_automatch::m11_frozen::NativeStereoRawSafety native;
    native.exact_current_source_candidate_and_canonical_safety_revision=true;
    native.source_and_candidate_stereo=true;
    native.no_forbidden_decorrelation_or_haas=true;
    native.prepared_correlation_p10_raw=0.1;
    native.candidate_correlation_p10_raw=0.2;
    native.prepared_negative_correlation_occupancy=0.05;
    native.candidate_negative_correlation_occupancy=0.04;
    native.prepared_low_end_width={0.5,0.5,0.5};
    native.candidate_low_end_width={0.4,0.4,0.4};
    native.prepared_low_end_rho={0.6,0.6,0.6};
    native.candidate_low_end_rho={0.6,0.6,0.6};
    input.native_stereo_raw_safety=native;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::measured);
    input.native_stereo_raw_safety->candidate_low_end_width[1]=0.6;
    const auto rejected=m10::score_exact_candidate_population(input);
    QCOMPARE(rejected.reason,m10::AuthoritativeCostReason::missing_actual_candidate_or_protection);
    QVERIFY(rejected.failure_detail.find("stereo safety=6; cutoff=1")!=std::string::npos);
    // Diagnostic values are round-trip precise, not six-decimal literals.
    const auto widthStart=rejected.failure_detail.find("width P=");
    QVERIFY(widthStart!=std::string::npos);
    const auto cStart=rejected.failure_detail.find(" C=",widthStart);
    const auto dStart=rejected.failure_detail.find(" delta=",cStart);
    const auto rhoStart=rejected.failure_detail.find("; rho P=",dStart);
    QVERIFY(cStart!=std::string::npos&&dStart!=std::string::npos&&rhoStart!=std::string::npos);
    const auto parse=[](const std::string& value) {
        std::istringstream in(value);
        in.imbue(std::locale::classic());
        double result{};
        in>>result;
        return result;
    };
    QCOMPARE(parse(rejected.failure_detail.substr(widthStart+8,cStart-widthStart-8)),0.5);
    QCOMPARE(parse(rejected.failure_detail.substr(cStart+3,dStart-cStart-3)),0.6);
    QCOMPARE(parse(rejected.failure_detail.substr(dStart+7,rhoStart-dStart-7)),0.6-0.5);
    // A one-ULP increment is numerical noise, not bass widening.
    input.native_stereo_raw_safety->candidate_low_end_width[1]=std::nextafter(0.5,1.0);
    const auto near=m10::score_exact_candidate_population(input);
    QCOMPARE(near.reason,m10::AuthoritativeCostReason::measured);
    QVERIFY(near.measured);
    // Incidental drift inside the 0.003 absolute cap passes; outside
    // still vetoes, independently of the artistic objective.
    input.native_stereo_raw_safety->candidate_low_end_width[1]=0.502;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::measured);
    input.native_stereo_raw_safety->candidate_low_end_width[1]=0.504;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::missing_actual_candidate_or_protection);
}
void M10AuthoritativeCostTest::protectedFailureIdentifiesEveryRejectedComponent() {
    auto input=source();
    for(std::size_t i=0;i<2;++i) {
        auto& part=input.exact_pair_slots[0].configured[i];
        part.current_candidate_z=12.0;
        part.candidate_native.selector="fixture-"+std::to_string(i);
        input.protected_full_k[i].candidate_z=12.0;
    }
    const auto r=m10::score_exact_candidate_population(input);
    QVERIFY(!r.measured);
    QCOMPARE(r.reason,m10::AuthoritativeCostReason::missing_actual_candidate_or_protection);
    QVERIFY(r.failure_detail.find("protected K=4")!=std::string::npos);
    QVERIFY(r.failure_detail.find("tonal.t01[0] selector=fixture-0")!=std::string::npos);
    QVERIFY(r.failure_detail.find("tonal.t01[1] selector=fixture-1")!=std::string::npos);
    QVERIFY(r.failure_detail.find("protected violations=2")!=std::string::npos);
}
void M10AuthoritativeCostTest::robustTailRewardsProgressInEveryDomain() {
    using rgsml::app::l3_automatch::robust_residual_loss;
    QCOMPARE(robust_residual_loss(0.0),0.0);
    QCOMPARE(robust_residual_loss(2.0),4.0);
    QCOMPARE(robust_residual_loss(4.0),16.0);
    QCOMPARE(robust_residual_loss(5.0),24.0);
    QCOMPARE(robust_residual_loss(-8.0),48.0);
    QVERIFY(robust_residual_loss(4.001)>robust_residual_loss(4.0));
    QVERIFY(!std::isfinite(robust_residual_loss(std::numeric_limits<double>::max())));
    std::array<m10::DomainPopulation,4> populations;
    for(std::size_t d=0;d<4;++d) {
        populations[d].domain=static_cast<m10::Domain>(d);
        populations[d].requested_corrective=true;
        populations[d].configured.push_back({1.0,true,1.0,1.0,8.0,0.0,true,false});
    }
    const auto baseline=m10::compute_frozen_target_cost(populations);
    QVERIFY(baseline.valid_measured());
    QCOMPARE(*baseline.j_target,48.0);
    for(std::size_t d=0;d<4;++d) {
        auto improved=populations;
        improved[d].configured.front().candidate_z=5.0;
        const auto measured=m10::compute_frozen_target_cost(improved);
        QVERIFY(measured.valid_measured());
        QCOMPARE(*measured.domain_loss[d],24.0);
        QCOMPARE(*measured.j_target,42.0);
    }
    populations[3].configured.front().candidate_z=std::numeric_limits<double>::max();
    QCOMPARE(m10::compute_frozen_target_cost(populations).status,
             m10::TargetCostStatus::nonfinite_component);
}
void M10AuthoritativeCostTest::balancedRankingEqualizesRelativeDomainProgress() {
    m10::TargetCost fixed;
    fixed.status=m10::TargetCostStatus::measured;
    fixed.j_target=13.0;
    fixed.domain_loss={4.0,8.0,16.0,24.0};
    auto a=fixed,b=fixed;
    a.domain_loss[0]=2.0;a.j_target=12.5;
    b.domain_loss[3]=12.0;b.j_target=10.0;
    const auto x=m10::balanced_native_target_loss(fixed,a);
    const auto y=m10::balanced_native_target_loss(fixed,b);
    QVERIFY(x&&y);
    QCOMPARE(*x,*y);
    QVERIFY(*x<*m10::balanced_native_target_loss(fixed,fixed));
    auto tiny=fixed;tiny.domain_loss[0]=0.0;
    auto over=tiny;over.domain_loss[0]=0.1;
    QVERIFY(*m10::balanced_native_target_loss(tiny,over)>
            *m10::balanced_native_target_loss(tiny,tiny));
    b.domain_loss[0].reset();
    QVERIFY(!m10::balanced_native_target_loss(fixed,b));
    b=a;b.domain_loss[0]=std::numeric_limits<double>::infinity();
    QVERIFY(!m10::balanced_native_target_loss(fixed,b));
}
void M10AuthoritativeCostTest::boundedArtisticRegressionAddsRankingPenalty() {
    auto x=source();
    auto& g=x.protected_full_k.front();
    g.artistic_soft_margin=0.5;
    g.candidate_z=11.25;
    x.exact_pair_slots.front().configured.front().current_candidate_z=g.candidate_z;
    const auto soft=m10::score_exact_candidate_population(x);
    QVERIFY(soft.measured&&soft.target_evidence&&soft.target_evidence->j_target);
    // V1 directional floor excess=.25, half of margin. Ranking penalty
    // 0.25 * 0.5^2; original target and complexity remain separate.
    QVERIFY(std::abs(soft.measured->total_j-*soft.target_evidence->j_target-0.0025-0.0625)<1e-12);
    g.candidate_z=11.51;
    x.exact_pair_slots.front().configured.front().current_candidate_z=g.candidate_z;
    QCOMPARE(m10::score_exact_candidate_population(x).reason,
             m10::AuthoritativeCostReason::missing_actual_candidate_or_protection);
}
void M10AuthoritativeCostTest::full27SlotExactTargetAndNonzeroComplexity() {
    const auto r=m10::score_exact_candidate_population(source());
    QCOMPARE(r.reason,m10::AuthoritativeCostReason::measured);
    QVERIFY(r.measured&&r.target_evidence);
    QVERIFY(r.target_evidence->valid_measured());
    QVERIFY(std::abs(*r.target_evidence->j_target)<1e-12);
    QVERIFY(std::abs(r.measured->total_j-0.0025)<1e-12);
    QVERIFY(!r.authorizes_product_publication());
}
void M10AuthoritativeCostTest::
missingSourceOrFixedCannotBeReplacedWithM21() {
    auto input=source();
    input.exact_m05_m06_source_and_m07_dependency_current=false;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::stale_or_missing_owner);
    input=source();
    input.optimization_target_equals_desired_attested=false;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::stale_or_missing_owner);
    input=source();
    input.m11_fixed_and_protected_snapshot_current=false;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::stale_or_missing_owner);
    input=source();
    input.fresh_candidate_render_and_analysis_current=false;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                missing_actual_candidate_or_protection);
}
void M10AuthoritativeCostTest::
candidateRequiredDropoutRejectsInsteadOfRenormalizing() {
    auto input=source();
    input.exact_pair_slots[0].configured[0].current_candidate_z.reset();
    const auto missing=m10::score_exact_candidate_population(input);
    QVERIFY(!missing.measured);
    QVERIFY(missing.reason!=m10::AuthoritativeCostReason::measured);
    input=source();
    input.exact_pair_slots.pop_back(); // can't use 26 instead of 27
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::invalid_27_slot_population);
}
void M10AuthoritativeCostTest::
m11HardGuardAppliesBeforeAnyNumericScore() {
    auto input=source();
    input.protected_full_k[0].candidate_z=20.0;
    const auto rejected=m10::score_exact_candidate_population(input);
    QCOMPARE(rejected.reason,
             m10::AuthoritativeCostReason::
                missing_actual_candidate_or_protection);
    QVERIFY(!rejected.measured);
    input=source();
    input.protected_full_k.pop_back();
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                missing_actual_candidate_or_protection);
}
void M10AuthoritativeCostTest::
independentGuardAndCandidateCannotDisagree() {
    auto input=source();
    // Both individually look safe against Fixed, but do not describe
    // the same candidate measurement: rejection must be unconditional.
    input.exact_pair_slots[0].configured[0].current_candidate_z=10.0;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                 missing_actual_candidate_or_protection);
    input=source();
    input.protected_full_k[0].prepared_z=11.9;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                 missing_actual_candidate_or_protection);
    input=source();
    input.protected_full_k[0].gold_z=9.1;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                 missing_actual_candidate_or_protection);
    input=source();
    input.protected_full_k[0].exact_current=false;
    QCOMPARE(m10::score_exact_candidate_population(input).reason,
             m10::AuthoritativeCostReason::
                 missing_actual_candidate_or_protection);
}
void M10AuthoritativeCostTest::independentFixedRemovesOnlyProtectedResidualMass() {
    auto input=source();
    input.independently_measured_fixed.emplace();
    auto& fixed=*input.independently_measured_fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    fixed.measured_fixed=input.exact_pair_slots;
    for(auto& slot:fixed.measured_fixed)
        for(auto& c:slot.configured)c.current_candidate_z=c.prepared.z;
    // One already satisfied component remains in coverage, but its
    // residual target error cannot attract subsequent corrections.
    fixed.measured_fixed[0].configured[0].current_candidate_z=9.0;
    input.exact_pair_slots[0].configured[0].current_candidate_z=9.0;
    input.protected_full_k.clear(); // no precomputed candidate guard
    const auto measured=m10::score_exact_candidate_population(input);
    QVERIFY(measured.measured&&measured.target_evidence);
    QVERIFY(measured.target_evidence->valid_measured());
    QVERIFY(std::abs(*measured.target_evidence->j_target)<1e-12);
    QVERIFY(measured.target_evidence->effective_coverage[0].has_value());
    QVERIFY(std::abs(*measured.target_evidence->effective_coverage[0]-1.0)<1e-12);
    QVERIFY(measured.measured->native_prediction->protected_k.front().protected_by_m11_mask);
    const auto fixedLoss=m10::diagnostic_native_target_loss(fixed,fixed.measured_fixed,
        input.amount,input.m08_corrective_mask);
    const auto winnerLoss=m10::diagnostic_native_target_loss(fixed,input.exact_pair_slots,
        input.amount,input.m08_corrective_mask);
    QVERIFY(fixedLoss.valid_measured()&&winnerLoss.valid_measured());
    QCOMPARE(*winnerLoss.j_target,*measured.target_evidence->j_target);
    input.product_balanced_target_ranking=true;
    const auto balanced=m10::score_exact_candidate_population(input);
    QVERIFY(balanced.measured&&balanced.target_evidence);
    QCOMPARE(balanced.measured->target_j,measured.measured->target_j);
    QCOMPARE(*balanced.target_evidence->j_target,*winnerLoss.j_target);
    input.product_balanced_target_ranking=false;
    QVERIFY(*fixedLoss.j_target>*winnerLoss.j_target);
    auto foreign=input.exact_pair_slots;
    foreign[0].exact_feature_dependency="wrong-diagnostic-generation";
    QVERIFY(!m10::diagnostic_native_target_loss(fixed,foreign,input.amount,
        input.m08_corrective_mask).valid_measured());
    // Actual candidate drops a protected coordinate: never improve J.
    input.exact_pair_slots[0].configured[0].current_candidate_z.reset();
    QVERIFY(!m10::score_exact_candidate_population(input).measured);
    input.exact_pair_slots[0].configured[0].current_candidate_z=12.0;
    QVERIFY(!m10::score_exact_candidate_population(input).measured);
    input.exact_pair_slots[0].configured[0].current_candidate_z=9.0;
    fixed.measured_fixed[0].exact_feature_dependency="different-fixed-generation";
    QVERIFY(!m10::score_exact_candidate_population(input).measured);
}
void M10AuthoritativeCostTest::fixedWholeVectorNeedsOrthogonalAndAlreadyCloseGuards() {
    auto in=source();
    auto slot=in.exact_pair_slots[0];
    const auto& binding=m07::kBindings[0];
    auto result=m11::assess_fixed_feature(slot,binding,0.5);
    QCOMPARE(result.status,m11::FixedTargetStatus::met);
    // Individually both directional components exceed 0.5, yet
    // the full vector has an excessive orthogonal error.
    slot.configured[0].current_candidate_z=9.0;
    result=m11::assess_fixed_feature(slot,binding,0.5);
    QCOMPARE(result.status,m11::FixedTargetStatus::residual);
    QVERIFY(result.directional_progress&&*result.directional_progress>=0.5);
    QVERIFY(result.orthogonal_error&&result.orthogonal_tolerance);
    QVERIFY(*result.orthogonal_error>*result.orthogonal_tolerance);
    // A close P/G coordinate must not leave its own deadband.
    slot=in.exact_pair_slots[0];
    slot.configured[0].reference.z=slot.configured[0].prepared.z;
    slot.configured[0].current_candidate_z=10.5;
    result=m11::assess_fixed_feature(slot,binding,0.5);
    QCOMPARE(result.status,m11::FixedTargetStatus::residual);
    slot.configured[0].current_candidate_z=12.0;
    result=m11::assess_fixed_feature(slot,binding,0.5);
    QCOMPARE(result.status,m11::FixedTargetStatus::met);
    slot.configured[1].current_candidate_z.reset();
    QCOMPARE(m11::assess_fixed_feature(slot,binding,0.5).status,
             m11::FixedTargetStatus::unavailable);
}
void M10AuthoritativeCostTest::fixedDomainAssessmentKeepsConfiguredCoverageAndRequestedMask() {
    auto in=source();
    m11::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    fixed.measured_fixed=in.exact_pair_slots;
    const std::array<bool,4> requested{{true,true,true,true}};
    auto assessment=m11::assess_native_fixed_targets(fixed,in.amount,requested);
    QVERIFY(assessment.valid_current&&assessment.all_requested_targets_met);
    for(bool corrective:assessment.corrective)QVERIFY(!corrective);
    for(const auto& coverage:assessment.coverage) {
        QVERIFY(coverage);
        QVERIFY(std::abs(*coverage-1.0)<1e-12);
    }
    fixed.measured_fixed[0].configured[0].current_candidate_z=12.0;
    assessment=m11::assess_native_fixed_targets(fixed,in.amount,requested);
    QVERIFY(assessment.valid_current&&!assessment.all_requested_targets_met);
    QVERIFY(assessment.corrective[0]);
    QVERIFY(!assessment.corrective[1]);
    auto non_tonal=requested;non_tonal[0]=false;
    assessment=m11::assess_native_fixed_targets(fixed,in.amount,non_tonal);
    QVERIFY(assessment.valid_current&&assessment.all_requested_targets_met);
    QVERIFY(!assessment.coverage[0]);
    auto& missing=fixed.measured_fixed[0].configured[0];
    missing.current_valid=false;
    missing.paired_native_support=0.0;
    missing.current_candidate_z.reset();
    missing.prepared.z.reset();
    missing.reference.z.reset();
    assessment=m11::assess_native_fixed_targets(fixed,in.amount,requested);
    QVERIFY(assessment.valid_current);
    QVERIFY(assessment.coverage[0]);
    QVERIFY(std::abs(*assessment.coverage[0]-0.60)<1e-12);
    // Both configured T01 components missing: structural mass remains.
    fixed.measured_fixed[0].configured[1]=missing;
    assessment=m11::assess_native_fixed_targets(fixed,in.amount,requested);
    QVERIFY(assessment.valid_current&&!assessment.all_requested_targets_met);
    QVERIFY(*assessment.coverage[0]<0.60);
    QVERIFY(assessment.corrective[0]);
    fixed.exact_independent_fixed_and_endpoint_safety_attested=false;
    QVERIFY(!m11::assess_native_fixed_targets(fixed,in.amount,requested).valid_current);
}
void M10AuthoritativeCostTest::closeLoudnessWithUnavailableFeatureIsNotMeasuredCorrection() {
    // Characterize the diagnostic gap observed on CI239/240. Missing
    // support is not proof of no correction and not a zero-valued loss.
    const auto in=source();
    const std::array<bool,4> requested{false,false,false,true};
    m11::NativeFixedPopulation complete;
    complete.exact_independent_fixed_and_endpoint_safety_attested=true;
    complete.measured_fixed=in.exact_pair_slots;
    for(std::size_t i=0;i<complete.measured_fixed.size();++i){
        if(m07::kBindings[i].domain!=m07::Domain::loudness)continue;
        for(auto& c:complete.measured_fixed[i].configured){
            c.reference=c.prepared;
            c.current_candidate_z=c.prepared.z;
        }
    }
    const auto all=m11::assess_native_fixed_targets(complete,in.amount,requested);
    QVERIFY(all.valid_current&&all.all_requested_targets_met);
    for(const auto missing_id:{"rgsml.reference-match.binding.loudness.l02",
                               "rgsml.reference-match.binding.loudness.l03"}){
        auto fixed=complete;
        auto& paired_population=fixed.measured_fixed;
        const auto missing=std::find_if(paired_population.begin(),paired_population.end(),[&](const auto& slot){
            return slot.binding_id==missing_id;
        });
        QVERIFY(missing!=paired_population.end());
        for(auto& c:missing->configured){
            c.current_valid=false;c.paired_native_support=0.0;
            c.prepared.z.reset();c.reference.z.reset();c.current_candidate_z.reset();
        }
        const auto proximity=m08::measure_native_gold_proximity(paired_population,requested,true);
        QVERIFY(proximity.canonical_population_current);
        QVERIFY(proximity.domains[3].effective_coverage);
        QVERIFY(std::abs(*proximity.domains[3].effective_coverage-0.85)<1e-12);
        const auto assessment=m11::assess_native_fixed_targets(fixed,in.amount,requested);
        QVERIFY(assessment.valid_current&&!assessment.all_requested_targets_met);
        QVERIFY(assessment.corrective[3]);
        const auto cost=m10::diagnostic_native_target_loss(fixed,paired_population,in.amount,assessment.corrective);
        QCOMPARE(cost.status,m10::TargetCostStatus::no_correction_required);
        QVERIFY(!cost.valid_measured()&&!cost.j_target);
        const auto evidence=m10::classify_native_unavailable_objective(assessment,cost);
        QVERIFY(evidence);
        QCOMPARE((*evidence)[3].missing,std::size_t{1});
        QCOMPARE((*evidence)[3].met,std::size_t{2});
        QCOMPARE((*evidence)[3].residual,std::size_t{0});
        QVERIFY(std::abs((*evidence)[3].coverage-0.85)<1e-12);
        auto insufficient=cost;
        insufficient.effective_coverage[3]=0.59;
        QVERIFY(!m10::classify_native_unavailable_objective(assessment,insufficient));
        auto invalid=assessment;
        invalid.valid_current=false;
        QVERIFY(!m10::classify_native_unavailable_objective(invalid,cost));
        auto falsely_met=assessment;
        falsely_met.all_requested_targets_met=true;
        QVERIFY(!m10::classify_native_unavailable_objective(falsely_met,cost));
        auto residual=assessment;
        const auto index=static_cast<std::size_t>(std::distance(paired_population.begin(),missing));
        residual.features[index].status=m11::FixedTargetStatus::residual;
        QVERIFY(!m10::classify_native_unavailable_objective(residual,cost));
        auto invented=cost;
        invented.j_target=0.0;
        QVERIFY(!m10::classify_native_unavailable_objective(assessment,invented));
    }
}
void M10AuthoritativeCostTest::
noCorrectionNeedsIndependentFixedProofNotNoneTop8() {
    auto input=source();
    input.m08_corrective_mask={false,false,false,false};
    input.fresh_candidate_render_and_analysis_current=false;
    auto no_proof=m10::score_exact_candidate_population(input);
    QVERIFY(!no_proof.measured);
    QCOMPARE(no_proof.reason,
             m10::AuthoritativeCostReason::stale_or_missing_owner);
    input.m11_no_correction_full_evidence_attested=true;
    const auto result=m10::score_exact_candidate_population(input);
    QCOMPARE(result.reason,
             m10::AuthoritativeCostReason::proven_no_correction_required);
    QVERIFY(!result.measured);
    QVERIFY(!result.target_evidence); // never fabricate zero objective
}
} // namespace
} // namespace rgsml::tests
QTEST_GUILESS_MAIN(rgsml::tests::M10AuthoritativeCostTest)
#include "test_l3_m10_authoritative_candidate_cost.moc"
