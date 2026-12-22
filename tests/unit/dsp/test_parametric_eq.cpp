#include "../render/render_test_support.hpp"
#include "../../oracles/parametric_eq/parametric_eq_oracle.hpp"
#include "../../../dsp/src/internal/parametric_eq_coefficients.hpp"
#include "../../../dsp/src/internal/dehum_reference_kernel.hpp"
#include "../../../dsp/src/internal/noise_reference_gain.hpp"
#include "../../../dsp/src/internal/impulse_reference_geometry.hpp"
#include "../../../dsp/src/internal/impulse_reference_observation.hpp"
#include "../../../dsp/src/internal/impulse_reference_hypotheses.hpp"
#include "../../../dsp/src/internal/impulse_reference_adapter.hpp"
#include "../../../dsp/src/internal/impulse_reference_selector.hpp"
#include "../../../dsp/src/internal/impulse_reference_review.hpp"
#include "../../../dsp/src/internal/dehum_reference_selection.hpp"
#include "../../../dsp/src/internal/dc_reference_exact_sum.hpp"
#include "../../../dsp/src/internal/dc_reference_measure.hpp"
#include "../../../dsp/src/internal/dc_reference_bias_interval.hpp"
#include "../../../dsp/src/internal/dc_reference_ds_selector.hpp"
#include "../../../dsp/src/internal/dc_reference_dr_pair.hpp"
#include "../../../dsp/src/internal/autoheal_ca_closure_reference.hpp"
#include "../../../dsp/src/internal/dehum_reference_search_budget.hpp"
#include "../../../dsp/src/internal/dehum_reference_frequency.hpp"
#include "../../../dsp/src/internal/dehum_reference_plan.hpp"
#include "../../../dsp/src/internal/dehum_reference_spectral_peaks.hpp"
#include "../../../dsp/src/internal/dehum_reference_orchestration.hpp"
#include "../../../dsp/src/internal/dehum_reference_impact_geometry.hpp"
#include "../../../dsp/src/internal/dehum_reference_impact.hpp"
#include "../../../dsp/src/internal/dehum_reference_audition.hpp"
#include "../../../dsp/src/internal/dehum_reference_review.hpp"
#include "../../../dsp/src/internal/dehum_reference_transfer.hpp"
#include "../../../dsp/src/internal/dehum_reference_strict_benefit.hpp"
#include "../../../dsp/src/internal/dehum_reference_qo_search.hpp"
#include "../../../dsp/src/internal/dehum_reference_qo_bound.hpp"
#include "../../../app/src/internal/rp_dehum_gq_reference.hpp"
#include "../../../app/src/internal/rp_dehum_gq_review_receipt.hpp"
#include "../../../app/src/internal/rp_dehum_gq_classified_pair.hpp"
#include "../../../app/src/internal/rp_dehum_gq_impact_monitoring.hpp"
#include "../../../analysis/src/internal/dehum_he1_reference.hpp"
#include "../../../dsp/src/internal/dehum_robust_interval.hpp"
#include "../../../dsp/src/internal/noise_reference_grid.hpp"
#include "../../../dsp/src/internal/noise_reference_kernel.hpp"
#include "../../../dsp/src/internal/noise_reference_bank.hpp"
#include "../../../dsp/src/internal/noise_reference_transfer.hpp"
#include "../../../dsp/src/internal/noise_reference_selector.hpp"
#include "../../../dsp/src/internal/noise_reference_review.hpp"
#include "../../../dsp/src/internal/impulse_reference_ls.hpp"
#include "../../../dsp/src/internal/impulse_reference_kernel.hpp"
#include "../../../dsp/src/internal/declip_checked_rn.hpp"
#include "../../../dsp/src/internal/declip_burg_reference.hpp"
#include "../../../dsp/src/internal/declip_evidence_reference.hpp"
#include "../../../dsp/src/internal/declip_context_reference.hpp"
#include "../../../dsp/src/internal/declip_postfit_reference.hpp"
#include "../../../dsp/src/internal/declip_private_hermite_candidate.hpp"
#include <cfenv>
#include <bit>
#include <numbers>

#include <rgsml/core/error.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/parametric_eq_module.hpp>
#include <rgsml/dsp/parametric_eq_parameters.hpp>
#include <rgsml/dsp/multiband_eq_module.hpp>
#include <rgsml/dsp/parametric_eq_response.hpp>

#include <QtTest/QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace rgsml::tests {
namespace {

using namespace rgsml::dsp;
using namespace render_support;
using namespace oracles;
using namespace oracles::ref_constants;

[[nodiscard]] const ModuleDescriptor& eq_descriptor(const ModuleRegistry& registry)
{
    return registry.find_descriptor("rgsml.dsp.parametric-eq").value()->get();
}

[[nodiscard]] std::unique_ptr<ParametricEqModule> make_eq_module(
    const ModuleRegistry& registry,
    const ParametricEqParameters& params)
{
    auto res = ParametricEqModule::create(eq_descriptor(registry), params);
    Q_ASSERT(res);
    return std::move(*res.value());
}

void verify_rendered_against_o2(
    std::span<const double> actual,
    std::span<const double> expected)
{
    QCOMPARE(actual.size(), expected.size());
    const double max_abs = compute_max_abs_diff(actual, expected);
    const double rms = compute_rms_diff(actual, expected);

    QVERIFY2(max_abs <= 2e-6, std::to_string(max_abs).c_str());
    QVERIFY2(rms <= 5e-7, std::to_string(rms).c_str());

    for (std::size_t i = 0; i < actual.size(); ++i) {
        if (std::abs(expected[i]) >= 1e-4) {
            const double rel = std::abs(actual[i] - expected[i]) / std::abs(expected[i]);
            QVERIFY2(rel <= 2e-5, std::to_string(rel).c_str());
        }
    }
}

class ParametricEqTest final : public QObject {
    Q_OBJECT

private slots:
    void parameterValidationAndRanges();
    void dehumReferenceExplicitBankAndCrop();
    void noiseReferencePooledGainAndMask();
    void impulseReferenceDependencyComponents();
    void impulseObservationOverlappingPreflight();
    void impulseChordHypothesesReference();
    void impulseAlternativeAdapterReference();
    void impulseRobustSelectionReference();
    void impulseUncertaintyReviewReference();
    void impulseCrossReferenceConsolidation();
    void dehumReferenceCertifiedSubsetSelection();
    void dehumReferenceBoundedSearchCounting();
    void dehumReferenceCanonicalBankOrdinals();
    void dehumReferenceExactHarmonicIntersection();
    void dehumReferenceHarmonicAssignmentSearch();
    void dehumReferenceExactFrequencyGrid();
    void dehumReferenceTechnicalFrequencyGrids();
    void dehumReferenceCompleteHarmonicGrids();
    void dehumReferenceExactBinary64Centres();
    void dehumReferencePhysicalPlanGroup();
    void dehumReferenceCompleteHarmonicPlans();
    void dehumReferenceCompleteIndependentPlans();
    void dehumReferenceNominalSpectralPeaks();
    void dehumReferenceConditionalSpectralPeaks();
    void dehumReferenceDisjointSpectralSets();
    void dehumReferenceExactBandProjection();
    void dehumReferenceCumulativeHE2();
    void dehumReferenceCumulativeGH();
    void dehumReferenceCompleteGQReceipts();
    void dehumReferenceGQScanComposition();
    void dehumReferenceGQ2NativeMatrix();
    void dehumReferenceGQNominalEvaluation();
    void dehumReferenceGQConditionalEvaluation();
    void dehumReferenceClassifiedPair();
    void dehumReferenceQORestrictedSearch();
    void dehumReferenceQOTransferBound();
    void dcReferenceExactContributionReducer();
    void dcReferenceExactMeanProjection();
    void dcReferenceExactSupportMeasurement();
    void dcReferenceConditionalBiasInterval();
    void dcReferenceCandidateImpact();
    void dcReferenceProspectiveReview();
    void autohealCommonPlanReference();
    void dehumReferenceImpactNativeGeometry();
    void dehumReferenceExactImpact();
    void dehumReferenceCommonGainAudition();
    void dehumReferenceReviewRoutes();
    void dehumReferenceTransferBound();
    void dehumReferenceStrictBenefit();
    void dehumHE1RecoveredProjection();
    void dehumHE1BoundedMultiSupportScan();
    void dehumRobustIntervalReference();
    void noiseReferenceCanonicalGrid();
    void noiseReferenceFullTapAndProfile();
    void impulseReferenceLeastSquares();
    void impulseReferenceSelectedOnlyReconstruction();
    void declipCheckedRnPreventiveArithmetic();
    void declipBurgCommonWindowReference();
    void declipRawPredictionGuards();
    void declipHermiteFullRegionReference();
    void declipFusionAndAmountReference();
    void declipFullRegionScatterReference();
    void declipHermiteGuardedStageReference();
    void declipConditionalEvidenceReference();
    void declipContextPrerequisitesReference();
    void declipPostfitReference();
    void declipCrossReferenceConsolidation();
    void declipPrivateHermiteCandidate();
    void declipPrivateBurgCandidate();
    void declipPrivateBurgFallbackCandidate();
    void noiseBankUncertaintyReference();
    void noiseTransferCandidateReference();
    void noiseRobustSelectionReference();
    void noiseImpactReviewReference();
    void noiseCrossReferenceConsolidation();
    void multibandEqCapacityAndCascadeEquivalence();
    void routingAndMidSideMath();
    void canonicalChunkSizesInvariance();
    void deterministicRaggedPartitionInvariance();
    void multibandCanonicalOrderAndDisabledBands();
    void zeroGainFiltersStructuralSemantics();
    void settlingAndRuntimeRequirements();
    void rejectsInvalidAndNonFinite();
    void rejectionAtomicityAndPreparedState();
};






void ParametricEqTest::noiseCrossReferenceConsolidation()
{
    using namespace rgsml::dsp::internal;
    using namespace noise_selection_detail;
    using Gate=NoiseSelectionGate;
    using Status=NoiseSelectionStatus;
    using Route=NoiseReviewRoute;
    using State=NoiseReviewState;
    const auto bits=[](double a,double b){
        return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);
    };
    // Two causal twins have precisely the same observed native tap and
    // candidate bank. Only external latent evidence distinguishes them.
    const std::array<double,8> left{.25,-.25,.25,-.25,.25,-.25,.25,-.25};
    const std::array<double,8> right{-.125,.125,-.125,.125,-.125,.125,-.125,.125};
    const std::array<double,8> zeros{};
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<NoiseBankSupport,1> supports{{{0,4}}};
    const std::array<std::size_t,1> runs{1};
    const std::array<std::int64_t,1> starts{0};
    const std::array<double,3> alpha{0.,1.,2.};
    const std::array<double,2> floors{.25,1.};
    const std::array<NoiseReferenceBand,1> hissBands{{{4500.,6500.}}};
    const NoiseSelectionPremises complete{true,true,true,true};
    const NoiseReviewStagePremises accepted{true,true,true,true,true,NoiseReviewDecision::accept};
    std::size_t configurations=0,renderCount=0,certifiedCount=0,cleanHarmCount=0;
    for(double rate:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
        const auto bank=noise_nb1_reference(tap,rate,4,supports,runs,{1,1,3},4,16);
        const auto directProfile=noise_reference_profile(tap,rate,4,0,4,starts,4);
        QVERIFY(bank&&directProfile&&bank->profiles.size()==1U&&bank->profiles[0]==*directProfile);
        // A hypothetical broad spectral transfer envelope is not a
        // time-domain center, and missing evidence never becomes zero.
        const std::array<NoiseNormPremise,3> spectral{{{0.,2.,0.},{0.,2.,0.},{0.,2.,0.}}};
        const std::array<NoiseTransferPremise,3> transfer{{{1.,1.,0.},{1.,1.,0.},{1.,1.,0.}}};
        const std::array<std::uint8_t,3> yes{1,1,1},missing{1,0,1};
        const NoiseTransferGeometry geometry{rate,4,channels,1,1};
        QVERIFY(noise_nt1_profile_reference(geometry,spectral,transfer,yes,yes,3));
        QVERIFY(!noise_nt1_profile_reference(geometry,spectral,transfer,yes,missing,3));
        QVERIFY(!noise_nb2_profile_reference(4,spectral,missing,3));
        std::vector<NoiseTemporalBlock> noiseBlocks,cleanBlocks,wideBlocks;
        for(std::size_t ch=0;ch<channels;++ch)
          for(std::size_t begin:{0U,4U}){
            noiseBlocks.push_back({ch,begin,begin+4,tap[ch].subspan(begin,4),0.,true});
            cleanBlocks.push_back({ch,begin,begin+4,std::span<const double>{zeros}.subspan(begin,4),0.,true});
            wideBlocks.push_back({ch,begin,begin+4,tap[ch].subspan(begin,4),4.,true});
          }
        const auto stereoLimit=channels==2?std::optional<double>{4.}:std::nullopt;
        const auto zeroLimit=channels==2?std::optional<double>{0.}:std::nullopt;
        const std::array<NoiseImpactScale,2> generous{{{2,1,2.,4.,4.,stereoLimit,stereoLimit},
            {8,4,2.,4.,4.,stereoLimit,stereoLimit}}};
        const std::array<NoiseImpactScale,1> strict{{{8,8,0.,0.,0.,zeroLimit,zeroLimit}}};
        for(auto mode:{NoiseCandidateMode::denoise,NoiseCandidateMode::dehiss}){
            const auto bands=mode==NoiseCandidateMode::denoise?std::span<const NoiseReferenceBand>{}:
                std::span<const NoiseReferenceBand>{hissBands};
            const auto result=noise_nt2_reference(tap,rate,4,*bank,mode,alpha,floors,bands,
                {6,18,96},4,16);
            QVERIFY(result&&result->candidates.size()==6U);
            std::vector<NoiseSelectionReceipt> noiseReceipts,cleanReceipts,wideReceipts,blockedReceipts,unknownReceipts;
            for(std::size_t ordinal=0;ordinal<result->candidates.size();++ordinal){
                const auto& candidate=result->candidates[ordinal];
                QVERIFY(candidate.coordinate==result->plan.coordinates[ordinal]);
                std::vector<std::span<const double>> y;
                for(const auto& plane:candidate.pcm)y.emplace_back(plane);
                const auto ns=noise_ns1_reference(tap,y,noiseBlocks,8,true,4,16);
                const auto cs=noise_ns1_reference(tap,y,cleanBlocks,8,true,4,16);
                const auto ws=noise_ns1_reference(tap,y,wideBlocks,8,true,4,16);
                QVERIFY(ns&&cs&&ws);
                QVERIFY(!noise_ns1_reference(tap,y,noiseBlocks,8,false,4,16));
                QVERIFY(ns->no_op==cs->no_op&&ns->bitwise_identity==candidate.bitwise_identity);
                QVERIFY(!cs->global.upper.negative&&!ws->global.upper.negative);
                // The same actual edit has independent harm evidence in
                // the clean twin, not a second render or a gain change.
                if(!cs->no_op){
                    QVERIFY(order(cs->global.lower,NoiseScore{})>0);
                    ++cleanHarmCount;
                }
                const auto nr=noise_nr1_reference(tap,y,generous,2.,10);
                const auto zeroImpact=noise_nr1_reference(tap,y,strict,0.,1);
                QVERIFY(nr&&zeroImpact&&nr->all_pass);
                QCOMPARE(zeroImpact->all_pass,ns->no_op);
                const auto receipt=[&](const NoiseTemporalScore& s,Gate evidence,Gate local){
                    return NoiseSelectionReceipt{ordinal,true,true,s.no_op,Gate::pass,evidence,local,s.global};
                };
                noiseReceipts.push_back(receipt(*ns,Gate::pass,Gate::pass));
                cleanReceipts.push_back(receipt(*cs,Gate::pass,Gate::pass));
                wideReceipts.push_back(receipt(*ws,Gate::pass,Gate::pass));
                blockedReceipts.push_back(receipt(*ns,Gate::pass,zeroImpact->all_pass?Gate::pass:Gate::fail));
                unknownReceipts.push_back(receipt(*ns,Gate::unknown,Gate::pass));
                ++renderCount;
            }
            const auto winner=noise_ns2_reference(6,noiseReceipts,complete,6);
            QVERIFY(winner.status==Status::conditional_winner&&winner.winner);
            const auto ordinal=*winner.winner;
            QVERIFY(noiseReceipts[ordinal].interval->upper.negative);
            QVERIFY(!noise_ns2_reference(6,cleanReceipts,complete,6).winner);
            QVERIFY(!noise_ns2_reference(6,wideReceipts,complete,6).winner);
            QVERIFY(!noise_ns2_reference(6,blockedReceipts,complete,6).winner);
            QVERIFY(!noise_ns2_reference(6,unknownReceipts,complete,6).winner);
            auto reversed=noiseReceipts;std::reverse(reversed.begin(),reversed.end());
            QVERIFY(noise_ns2_reference(6,reversed,complete,6).winner==winner.winner);
            auto stale=noiseReceipts;stale[ordinal].current=false;
            QVERIFY(noise_ns2_reference(6,stale,complete,6).status==Status::withhold);
            // Compose the actual conditional winner and its actual impact.
            // These flags remain symbolic, not authenticated owner receipts.
            const auto& selected=result->candidates[ordinal];
            std::vector<std::span<const double>> y;
            for(const auto& plane:selected.pcm)y.emplace_back(plane);
            const auto nr=noise_nr1_reference(tap,y,generous,2.,10);
            QVERIFY(nr&&nr->all_pass);
            const NoiseReviewPremises offer{true,true,true,true,true,true,true,
                {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,nr->all_pass?Gate::pass:Gate::fail},
                NoiseReviewRisk::bounded,false,noiseReceipts[ordinal].interval,true,ordinal,winner,true};
            QVERIFY(noise_nr2_review(Route::certified,offer)==State::review_required);
            QVERIFY(noise_nr2_stage(Route::certified,offer,accepted));
            auto noConsent=accepted;noConsent.decision=NoiseReviewDecision::defer;
            QVERIFY(!noise_nr2_stage(Route::certified,offer,noConsent));
            auto rejected=offer;rejected.benefit=cleanReceipts[ordinal].interval;
            QVERIFY(noise_nr2_review(Route::certified,rejected)==State::abstain);
            QVERIFY(noise_nr2_review(Route::explicit_intent,rejected)==State::abstain);
            rejected=offer;rejected.benefit.reset();rejected.independently_justified_benefit=false;
            rejected.gates[1]=Gate::unknown;
            QVERIFY(noise_nr2_review(Route::explicit_intent,rejected)==State::abstain);
            rejected=offer;rejected.gates[5]=Gate::fail;
            QVERIFY(noise_nr2_review(Route::certified,rejected)==State::abstain);
            QVERIFY(noise_nr2_review(Route::explicit_intent,rejected)==State::abstain);
            // Canonical NK1 crop must equal the corresponding actual NT2
            // full-tap candidate, before the independent monitoring gain.
            std::vector<double> profile=bank->profiles[selected.coordinate.profile];
            for(auto& bin:profile){
                const auto scaled=declip_checked_mul(bin,alpha[selected.coordinate.alpha]);
                QVERIFY(scaled);bin=*scaled;
            }
            const auto band=mode==NoiseCandidateMode::denoise?std::optional<NoiseReferenceBand>{}:
                std::optional<NoiseReferenceBand>{hissBands[selected.coordinate.band]};
            const auto crop=noise_reference_crop(tap,rate,4,profile,floors[selected.coordinate.floor],band,1,7,4);
            const auto ab=noise_nr2_audition(tap,y,static_cast<std::uint64_t>(rate),1,7,.5,true,true,32);
            QVERIFY(crop&&ab&&ab->begin==1U&&ab->end==7U);
            for(std::size_t ch=0;ch<channels;++ch)
              for(std::size_t j=0;j<6;++j){
                QVERIFY(bits((*crop)[ch][j],y[ch][j+1]));
                QVERIFY(bits(ab->a[ch][j],tap[ch][j+1]*.5));
                QVERIFY(bits(ab->b[ch][j],y[ch][j+1]*.5));
              }
            ++certifiedCount;
            ++configurations;
        }
      }
    QCOMPARE(configurations,std::size_t{24});
    QCOMPARE(renderCount,std::size_t{144});
    QCOMPARE(certifiedCount,configurations);
    QVERIFY(cleanHarmCount>=certifiedCount);
}

void ParametricEqTest::noiseImpactReviewReference()
{
    using namespace rgsml::dsp::internal;
    namespace impact=dehum_impact_exact_detail;
    using Gate=NoiseSelectionGate;
    using State=NoiseReviewState;
    using Route=NoiseReviewRoute;
    using Risk=NoiseReviewRisk;
    const auto energy=[](double v){return *impact::mean_square_bound(v,1);};
    const auto score=[&](double v){return NoiseScore{v<0.,energy(std::abs(v))};};
    const auto interval=[&](double lo,double hi){return NoiseScoreInterval{score(lo),score(hi)};};
    const std::array<double,2> zeros{0.,0.};
    const std::array<std::span<const double>,2> xx{zeros,zeros};
    const std::array<NoiseImpactScale,3> scales{{{1,1,.5,.25,.25,.25,.25},
        {2,1,.5,.25,.25,.25,.25},{3,2,.5,.25,.25,.25,.25}}};
    std::size_t cases=0;
    for(int a=-1;a<=1;++a)for(int b=-1;b<=1;++b)
      for(int c=-1;c<=1;++c)for(int d=-1;d<=1;++d){
        const std::array<double,2> left{a*.5,b*.5},right{c*.5,d*.5};
        const std::array<std::span<const double>,2> yy{left,right};
        const auto result=noise_nr1_reference(xx,yy,scales,.5,5);
        QVERIFY(result&&result->windows.size()==5U&&result->global_pass);
        const auto expectedPeak=impact::delta(0.,std::max({std::abs(left[0]),std::abs(left[1]),std::abs(right[0]),std::abs(right[1])}));
        QVERIFY(expectedPeak&&result->global_peak==*expectedPeak);
        std::size_t index=0;
        bool all=true;
        for(std::size_t k=0;k<scales.size();++k)for(std::size_t begin=0;begin<2;begin+=scales[k].hop){
            const auto end=std::min(std::size_t{2},begin+scales[k].length);
            const auto& row=result->windows[index++];
            QVERIFY(row.scale==k&&row.begin==begin&&row.end==end&&row.channels.size()==2U&&row.stereo);
            std::size_t diffs=0;
            for(std::size_t i=begin;i<end;++i)if(i)++diffs;
            QCOMPARE(row.difference_count,diffs);
            for(std::size_t ch=0;ch<2;++ch){
                double peak=0.,ss=0.,fd=0.;
                for(std::size_t i=begin;i<end;++i){
                    const double v=yy[ch][i];
                    peak=std::max(peak,std::abs(v));ss+=v*v;
                    if(i){const double dv=v-yy[ch][i-1];fd+=dv*dv;}
                }
                const auto& r=row.channels[ch];
                QVERIFY(r.peak==*impact::delta(0.,peak)&&r.square_sum==energy(ss));
                QCOMPARE(r.difference_sum.has_value(),diffs!=0);
                if(diffs)QVERIFY(*r.difference_sum==energy(fd));
                QCOMPARE(r.peak_pass,peak<=.5);
                QCOMPARE(r.mean_pass,ss<=.25*(end-begin));
                QCOMPARE(r.difference_pass,!diffs||fd<=.25*diffs);
                all=all&&r.peak_pass&&r.mean_pass&&r.difference_pass;
            }
            double m=0.,s=0.;
            for(std::size_t i=begin;i<end;++i){
                const double sum=left[i]+right[i],sub=left[i]-right[i];
                m+=sum*sum;s+=sub*sub;
            }
            QVERIFY(row.stereo->mid_sum==energy(m)&&row.stereo->side_sum==energy(s));
            QCOMPARE(row.stereo->mid_pass,m<=end-begin);
            QCOMPARE(row.stereo->side_pass,s<=end-begin);
            all=all&&row.stereo->mid_pass&&row.stereo->side_pass;
        }
        QCOMPARE(result->all_pass,all);
        ++cases;
    }
    QCOMPARE(cases,std::size_t{81});
    const std::array<double,2> edge{0.,1.},opposite{0.,-1.};
    const std::array<std::span<const double>,2> yy{edge,opposite};
    const std::array<NoiseImpactScale,1> monoScale{{{1,1,1.,1.,.5,{},{}}}};
    const auto monoX=std::span<const std::span<const double>>{xx}.first(1);
    const auto monoY=std::span<const std::span<const double>>{yy}.first(1);
    const auto edgeImpact=noise_nr1_reference(monoX,monoY,monoScale,1.,2);
    QVERIFY(edgeImpact&&edgeImpact->global_pass&&!edgeImpact->all_pass);
    QVERIFY(!edgeImpact->windows[0].channels[0].difference_sum);
    QVERIFY(edgeImpact->windows[1].channels[0].difference_sum==energy(1.));
    const std::array<NoiseImpactScale,1> stereoScale{{{2,2,1.,1.,1.,.125,.125}}};
    const auto stereoImpact=noise_nr1_reference(xx,yy,stereoScale,1.,1);
    QVERIFY(stereoImpact&&stereoImpact->windows[0].stereo->mid_pass&&!stereoImpact->windows[0].stereo->side_pass);
    const std::array<NoiseImpactScale,2> localScales{{{1,1,1.,.5,1.,{},{}},{2,2,1.,.5,1.,{},{}}}};
    const auto localImpact=noise_nr1_reference(monoX,monoY,localScales,1.,3);
    QVERIFY(localImpact&&!localImpact->windows[1].channels[0].mean_pass&&localImpact->windows[2].channels[0].mean_pass);
    QVERIFY(!noise_nr1_reference(xx,yy,scales,.5,4));
    QVERIFY(!noise_nr1_reference(xx,yy,monoScale,1.,2));
    QVERIFY(!noise_nr1_reference(monoX,monoY,stereoScale,1.,2));
    auto badScale=scales;badScale[1]=badScale[0];
    QVERIFY(!noise_nr1_reference(xx,yy,badScale,1.,6));
    badScale=scales;badScale[0].hop=0;
    QVERIFY(!noise_nr1_reference(xx,yy,badScale,1.,6));
    badScale=scales;badScale[0].first_difference=-1.;
    QVERIFY(!noise_nr1_reference(xx,yy,badScale,1.,6));
    const std::array<double,2> badPcm{0.,std::numeric_limits<double>::quiet_NaN()};
    const std::array<std::span<const double>,2> badPair{edge,badPcm};
    QVERIFY(!noise_nr1_reference(xx,badPair,scales,1.,5));
    std::atomic<bool> cancel{true};
    QVERIFY(!noise_nr1_reference(xx,yy,scales,1.,5,&cancel));
    const double maxFinite=(std::numeric_limits<double>::max)();
    const std::array<double,2> extremes{maxFinite,-maxFinite},reverseExtremes{-maxFinite,maxFinite};
    const std::array<std::span<const double>,2> ex{extremes,reverseExtremes},ey{reverseExtremes,extremes};
    const auto extreme=noise_nr1_reference(ex,ey,stereoScale,maxFinite,1);
    QVERIFY(extreme&&!extreme->global_pass&&!extreme->all_pass);

    const NoiseReviewPremises base{true,true,true,true,true,true,true,
        {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},Risk::bounded,
        false,interval(-2.,-1.),true,0,{NoiseSelectionStatus::conditional_winner,0,0,false},true};
    std::size_t reviewCases=0;
    for(unsigned mask=0;mask<729;++mask){
        auto p=base;unsigned code=mask;bool pass=true;
        for(auto& gate:p.gates){gate=static_cast<Gate>(code%3);code/=3;pass=pass&&gate==Gate::pass;}
        for(auto route:{Route::certified,Route::explicit_intent})
            for(auto risk:{Risk::unknown,Risk::low,Risk::bounded,Risk::high}){
                p.risk=risk;
                const bool expected=pass&&(risk==Risk::low||risk==Risk::bounded);
                QVERIFY(noise_nr2_review(route,p)==(expected?State::review_required:State::abstain));
                ++reviewCases;
            }
    }
    QCOMPARE(reviewCases,std::size_t{5832});
    auto p=base;p.benefit.reset();p.independently_justified_benefit=false;
    QVERIFY(noise_nr2_review(Route::certified,p)==State::abstain);
    QVERIFY(noise_nr2_review(Route::explicit_intent,p)==State::review_required);
    p.gates[1]=Gate::unknown;
    QVERIFY(noise_nr2_review(Route::explicit_intent,p)==State::abstain);
    p=base;p.benefit=interval(.125,.25);
    QVERIFY(noise_nr2_review(Route::explicit_intent,p)==State::abstain);
    p=base;p.contrary_evidence=true;
    QVERIFY(noise_nr2_review(Route::explicit_intent,p)==State::abstain);
    p=base;p.selection.winner=1;
    QVERIFY(noise_nr2_review(Route::certified,p)==State::abstain);
    p=base;p.benefit=interval(-1.,0.);
    QVERIFY(noise_nr2_review(Route::certified,p)==State::abstain);
    p=base;p.exact_human_intent=false;
    QVERIFY(noise_nr2_review(Route::explicit_intent,p)==State::abstain);
    p=base;p.candidate_present=false;
    QVERIFY(noise_nr2_review(Route::certified,p)==State::no_candidate);
    p.policy=false;
    QVERIFY(noise_nr2_review(Route::certified,p)==State::withhold);
    QVERIFY(noise_nr2_review(Route::certified,base,&cancel)==State::withhold);
    for(unsigned mask=0;mask<32;++mask)for(auto decision:{NoiseReviewDecision::accept,NoiseReviewDecision::reject,NoiseReviewDecision::defer}){
        const NoiseReviewStagePremises stage{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),decision};
        QCOMPARE(noise_nr2_stage(Route::certified,base,stage),mask==31&&decision==NoiseReviewDecision::accept);
        QCOMPARE(noise_nr2_stage(Route::explicit_intent,base,stage),mask==31&&decision==NoiseReviewDecision::accept);
    }
    const std::array<double,3> loud{2.,-0.,.5},candidate{1.,0.,-.5};
    const std::array<std::span<const double>,1> aa{loud},bb{candidate};
    QVERIFY(!noise_nr2_audition(aa,bb,48000,0,3,1.,true,true,6));
    const auto pair=noise_nr2_audition(aa,bb,48000,0,3,.5,true,true,6);
    QVERIFY(pair&&pair->a[0][0]==1.&&pair->b[0][0]==.5&&pair->a[0][2]==.25&&pair->b[0][2]==-.25);
    QVERIFY(std::bit_cast<std::uint64_t>(pair->a[0][1])==std::bit_cast<std::uint64_t>(-0.));
    QVERIFY(!noise_nr2_audition(aa,bb,48000,0,3,.5,false,true,6));
    QVERIFY(!noise_nr2_audition(aa,bb,48000,0,3,.5,true,false,6));
    QVERIFY(!noise_nr2_audition(aa,bb,48000,0,3,.5,true,true,5));

    const std::array<double,8> left{.125,.25,-.125,-.25,.125,.25,-.125,-.25};
    const std::array<double,8> right{-.25,.125,.25,-.125,-.25,.125,.25,-.125};
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<NoiseBankSupport,1> supports{{{0,4}}};
    const std::array<std::size_t,1> runs{1};
    const std::array<double,3> alpha{0.,1.,2.};
    const std::array<double,2> floors{.25,1.};
    const std::array<NoiseReferenceBand,1> hissBands{{{1000.,2000.}}};
    std::size_t renders=0;
    for(double rate:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
        const auto bank=noise_nb1_reference(tap,rate,4,supports,runs,{1,1,3},4,16);
        QVERIFY(bank);
        for(auto mode:{NoiseCandidateMode::denoise,NoiseCandidateMode::dehiss}){
            const auto bands=mode==NoiseCandidateMode::denoise?std::span<const NoiseReferenceBand>{}:std::span<const NoiseReferenceBand>{hissBands};
            const auto bankResult=noise_nt2_reference(tap,rate,4,*bank,mode,alpha,floors,bands,{6,18,96},4,16);
            QVERIFY(bankResult&&bankResult->candidates.size()==6U);
            for(const auto& render:bankResult->candidates){
                std::vector<std::span<const double>> out;
                for(const auto& plane:render.pcm)out.emplace_back(plane);
                const auto policy=[&](double lim){
                    const auto ms=channels==2?std::optional<double>{lim*lim}:std::nullopt;
                    return std::array<NoiseImpactScale,2>{{{2,1,lim,lim*lim,lim*lim,ms,ms},
                        {8,4,lim,lim*lim,lim*lim,ms,ms}}};
                };
                const auto loose=noise_nr1_reference(tap,out,policy(.5),.5,10);
                const auto tight=noise_nr1_reference(tap,out,policy(.0625),.0625,10);
                QVERIFY(loose&&tight&&(!tight->all_pass||loose->all_pass));
                if(render.bitwise_identity)QVERIFY(loose->all_pass&&tight->all_pass);
                auto intent=base;intent.benefit.reset();intent.gates[5]=tight->all_pass?Gate::pass:Gate::fail;
                QCOMPARE(noise_nr2_review(Route::explicit_intent,intent)==State::review_required,tight->all_pass);
                const auto ab=noise_nr2_audition(tap,out,static_cast<std::uint64_t>(rate),1,7,.5,true,true,32);
                QVERIFY(ab&&ab->begin==1U&&ab->end==7U);
                for(std::size_t ch=0;ch<channels;++ch)for(std::size_t j=0;j<6;++j){
                    QCOMPARE(ab->a[ch][j],tap[ch][j+1]*.5);
                    QCOMPARE(ab->b[ch][j],out[ch][j+1]*.5);
                }
                ++renders;
            }
        }
      }
    QCOMPARE(renders,std::size_t{144});
}

void ParametricEqTest::noiseRobustSelectionReference()
{
    using namespace rgsml::dsp::internal;
    using namespace noise_selection_detail;
    using Gate=NoiseSelectionGate;
    using Status=NoiseSelectionStatus;
    const auto exact=[](double v){
        return NoiseScore{v<0.,*impact::mean_square_bound(std::abs(v),1)};
    };
    const auto equal=[](const NoiseScoreInterval& a,const NoiseScoreInterval& b){
        return order(a.lower,b.lower)==0&&order(a.upper,b.upper)==0;
    };
    const auto interval=[&](double l,double u){return NoiseScoreInterval{exact(l),exact(u)};};
    const std::array<double,2> x{0.,0.};
    const std::array<std::span<const double>,1> xx{x};
    std::size_t cases=0;
    // Small exact dyadic oracle: integer enumeration of the first enclosing
    // grid point, rather than the native restoring square-root algorithm.
    for(int a=-2;a<=2;++a)for(int b=-2;b<=2;++b)for(int hc=-2;hc<=2;++hc)
        for(double r:{0.,.5})for(unsigned k:{0U,1U,2U,4U,8U}){
            const std::array<double,2> y{a/2.,b/2.},center{hc/2.,-hc/2.};
            const std::array<std::span<const double>,1> yy{y};
            const std::array<NoiseTemporalBlock,1> blocks{{{0,0,2,center,r,true}}};
            const double ss=y[0]*y[0]+y[1]*y[1];
            const double t=ss+2.*(center[0]*y[0]+center[1]*y[1]);
            const auto scale=std::uint64_t{1}<<k;
            std::uint64_t q=0;
            while(static_cast<double>(q*q)<ss*static_cast<double>(scale*scale))++q;
            const double width=2.*r*static_cast<double>(q)/static_cast<double>(scale);
            const auto result=noise_ns1_reference(xx,yy,blocks,k,true,1,2);
            QVERIFY(result&&result->local.size()==1U);
            QVERIFY(equal(result->global,interval(t-width,t+width)));
            QVERIFY(equal(result->local.front(),result->global));
            QCOMPARE(result->no_op,ss==0.);
            ++cases;
        }
    QCOMPARE(cases,std::size_t{1250});
    const std::array<double,2> y{-1.,1.},center{2.,0.};
    const std::array<std::span<const double>,1> yy{y};
    const auto span=std::span<const double>{center};
    const std::array<NoiseTemporalBlock,2> blocks{{{0,0,1,span.first(1),0.,true},
        {0,1,2,span.last(1),0.,true}}};
    const auto local=noise_ns1_reference(xx,yy,blocks,0,true,2,2);
    QVERIFY(local&&equal(local->global,interval(-2.,-2.)));
    QVERIFY(equal(local->local[0],interval(-3.,-3.))&&equal(local->local[1],interval(1.,1.)));
    auto malformed=blocks;malformed[1].begin=0;
    QVERIFY(!noise_ns1_reference(xx,yy,malformed,0,true,2,2));
    malformed=blocks;malformed[1].independently_justified=false;
    QVERIFY(!noise_ns1_reference(xx,yy,malformed,0,true,2,2));
    malformed=blocks;malformed[1].radius=-1.;
    QVERIFY(!noise_ns1_reference(xx,yy,malformed,0,true,2,2));
    QVERIFY(!noise_ns1_reference(xx,yy,blocks,257,true,2,2));
    QVERIFY(!noise_ns1_reference(xx,yy,blocks,0,false,2,2));
    QVERIFY(!noise_ns1_reference(xx,yy,blocks,0,true,1,2));
    QVERIFY(!noise_ns1_reference(xx,yy,blocks,0,true,2,1));
    QVERIFY(!noise_ns1_reference(xx,yy,std::span<const NoiseTemporalBlock>{blocks}.first(1),0,true,2,2));
    const std::array<double,2> signedZero{-0.,0.},bad{0.,std::numeric_limits<double>::quiet_NaN()};
    const std::array<std::span<const double>,1> zz{signedZero},bb{bad};
    const auto neutral=noise_ns1_reference(xx,zz,blocks,256,true,2,2);
    QVERIFY(neutral&&neutral->no_op&&!neutral->bitwise_identity&&equal(neutral->global,interval(0.,0.)));
    QVERIFY(!noise_ns1_reference(xx,bb,blocks,0,true,2,2));
    const double tiny=std::numeric_limits<double>::denorm_min();
    const std::array<double,1> z{0.},subnormalPcm{tiny},smallH{-tiny};
    const std::array<std::span<const double>,1> z1{z},s1{subnormalPcm};
    const std::array<NoiseTemporalBlock,1> smallBlock{{{0,0,1,smallH,0.,true}}};
    const auto sub=noise_ns1_reference(z1,s1,smallBlock,256,true,1,1);
    NoiseScoreMagnitude one{};one[0]=1;
    QVERIFY(sub&&sub->global.lower.negative&&sub->global.lower.magnitude==one&&
        order(sub->global.lower,sub->global.upper)==0);
    const auto maxFinite=(std::numeric_limits<double>::max)();
    const std::array<double,1> m{maxFinite},negM{-maxFinite};
    const std::array<std::span<const double>,1> mp{m},mn{negM};
    const std::array<NoiseTemporalBlock,1> extremeBlock{{{0,0,1,m,maxFinite,true}}};
    const auto extreme=noise_ns1_reference(mp,mn,extremeBlock,256,true,1,1);
    QVERIFY(extreme&&valid(extreme->global)&&extreme->global.lower.negative&&!extreme->global.upper.negative);
    std::atomic<bool> cancel{true};
    QVERIFY(!noise_ns1_reference(xx,yy,blocks,0,true,2,2,&cancel));

    const NoiseSelectionPremises premises{true,true,true,true};
    const std::array<NoiseSelectionReceipt,4> receipts{{
        {2,true,true,false,Gate::pass,Gate::pass,Gate::pass,interval(-4.,-2.)},
        {0,true,true,false,Gate::pass,Gate::pass,Gate::pass,interval(-5.,-2.)},
        {3,true,true,false,Gate::pass,Gate::unknown,Gate::pass,interval(-10.,-9.)},
        {1,true,true,true,Gate::pass,Gate::pass,Gate::pass,interval(0.,0.)}}};
    const auto selected=noise_ns2_reference(4,receipts,premises,4);
    QVERIFY(selected.status==Status::conditional_winner&&selected.winner==0U&&selected.unresolved&&selected.no_ops==1U);
    auto changed=receipts;std::reverse(changed.begin(),changed.end());
    QVERIFY(noise_ns2_reference(4,changed,premises,4).winner==0U);
    changed=receipts;changed[0].ordinal=0;
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::invalid);
    changed=receipts;changed[0].ordinal=4;
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::invalid);
    changed=receipts;changed[0].interval=interval(1.,-1.);
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::invalid);
    changed=receipts;changed[0].current=false;
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::withhold);
    changed=receipts;changed[0].complete=false;
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::withhold);
    QVERIFY(noise_ns2_reference(4,std::span<const NoiseSelectionReceipt>{receipts}.first(3),premises,4).status==Status::withhold);
    QVERIFY(noise_ns2_reference(0,{},premises,4).status==Status::no_candidate);
    QVERIFY(noise_ns2_reference(0,{}, {true,true,false,true},4).status==Status::withhold);
    QVERIFY(noise_ns2_reference(4,receipts,premises,4,&cancel).status==Status::withhold);
    changed=receipts;changed[0].local_risk=Gate::fail;changed[1].interval=interval(-1.,0.);
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::unresolved);
    changed[2].local_risk=Gate::fail;
    QVERIFY(noise_ns2_reference(4,changed,premises,4).status==Status::no_certified_benefit);
    std::array<NoiseSelectionReceipt,1> noop{{{0,true,true,true,Gate::pass,Gate::pass,Gate::pass,interval(0.,0.)}}};
    QVERIFY(noise_ns2_reference(1,noop,premises,1).status==Status::no_op);
    noop[0].interval=interval(-1.,-1.);
    QVERIFY(noise_ns2_reference(1,noop,premises,1).status==Status::invalid);
    noop[0].interval.reset();noop[0].no_op=false;
    QVERIFY(noise_ns2_reference(1,noop,premises,1).status==Status::unresolved);
    noop[0].technical=Gate::fail;
    QVERIFY(noise_ns2_reference(1,noop,premises,1).status==Status::no_certified_benefit);

    // Noise-only synthetic tap, actual NT2 renders. Latent center is known
    // by construction. Independent score oracle uses y^2 - x^2, not d.
    const std::array<double,8> left{.125,.25,-.125,-.25,.125,.25,-.125,-.25};
    const std::array<double,8> right{-.25,.125,.25,-.125,-.25,.125,.25,-.125};
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<NoiseBankSupport,1> supports{{{0,4}}};
    const std::array<std::size_t,1> runs{1};
    const std::array<double,3> alpha{0.,1.,2.};
    const std::array<double,2> floors{.25,1.};
    const std::array<NoiseReferenceBand,1> hissBands{{{1000.,2000.}}};
    std::size_t renders=0;
    for(double rate:{44100.,48000.,88200.,96000.,176400.,192000.})
        for(std::size_t channels:{1U,2U}){
            const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
            const auto bank=noise_nb1_reference(tap,rate,4,supports,runs,{1,1,3},4,16);
            QVERIFY(bank&&bank->profiles.size()==1U);
            std::vector<NoiseTemporalBlock> common;
            for(std::size_t ch=0;ch<channels;++ch)common.push_back({ch,0,8,tap[ch],0.,true});
            for(auto mode:{NoiseCandidateMode::denoise,NoiseCandidateMode::dehiss}){
                const auto bands=mode==NoiseCandidateMode::denoise?std::span<const NoiseReferenceBand>{}:
                    std::span<const NoiseReferenceBand>{hissBands};
                const auto candidates=noise_nt2_reference(tap,rate,4,*bank,mode,alpha,floors,bands,{6,18,96},4,16);
                QVERIFY(candidates&&candidates->candidates.size()==6U);
                std::vector<NoiseSelectionReceipt> rr;
                std::optional<NoiseScore> best;std::optional<std::size_t> winner;
                for(const auto& candidate:candidates->candidates){
                    std::vector<std::span<const double>> rendered;
                    for(const auto& p:candidate.pcm)rendered.emplace_back(p);
                    const auto score=noise_ns1_reference(tap,rendered,common,4,true,2,16);
                    QVERIFY(score);
                    Mag inputEnergy{},outputEnergy{};
                    for(std::size_t ch=0;ch<channels;++ch)for(std::size_t j=0;j<8;++j){
                        const auto a=impact::delta(0.,tap[ch][j]),b=impact::delta(0.,rendered[ch][j]);
                        QVERIFY(a&&b&&impact::add_product(inputEnergy,*a,*a)&&impact::add_product(outputEnergy,*b,*b));
                    }
                    const auto oracle=signed_difference(outputEnergy,inputEnergy);
                    QVERIFY(order(score->global.lower,oracle)==0&&order(score->global.upper,oracle)==0);
                    QCOMPARE(score->bitwise_identity,candidate.bitwise_identity);
                    const auto ordinal=rr.size();
                    if(oracle.negative&&(!best||order(oracle,*best)<0)){best=oracle;winner=ordinal;}
                    rr.push_back({ordinal,true,true,score->no_op,Gate::pass,Gate::pass,Gate::pass,score->global});
                    ++renders;
                }
                const auto choice=noise_ns2_reference(rr.size(),rr,premises,rr.size());
                QVERIFY(choice.winner==winner);
                for(auto& r:rr)r.evidence=Gate::unknown;
                QVERIFY(!noise_ns2_reference(rr.size(),rr,premises,rr.size()).winner);
            }
        }
    QCOMPARE(renders,std::size_t{144});
}

void ParametricEqTest::noiseTransferCandidateReference()
{
    using namespace rgsml::dsp::internal;
    namespace impact=dehum_impact_exact_detail;
    const auto exactPower=[](double value)->std::optional<NoiseTransferEnergy>{
        const auto units=impact::mean_square_bound(value,1);
        impact::Energy unity{};
        unity[2148/32]=std::uint32_t{1}<<(2148%32);
        NoiseTransferEnergy result{};
        if(!units||!impact::add_product(result,*units,unity))return {};
        return result;
    };
    std::size_t boundCases=0;
    for(int l=0;l<=4;++l)for(int u=l;u<=4;++u)for(int b=0;b<=4;++b)
        for(int gl=0;gl<=2;++gl)for(int gu=gl;gu<=2;++gu)for(int eta=0;eta<=2;++eta){
            const NoiseNormPremise ref{l/4.,u/4.,b/4.};
            const NoiseTransferPremise tr{gl/2.,gu/2.,eta/4.};
            const auto result=noise_nt1_reference(ref,tr,true,true);
            const double lower=std::max(0.,tr.gain_lower*std::max(0.,ref.lower-ref.contamination)-tr.residual);
            const double upper=tr.gain_upper*(ref.upper+ref.contamination)+tr.residual;
            const auto lo=exactPower(lower*lower),hi=exactPower(upper*upper);
            QVERIFY(result&&lo&&hi&&result->lower==*lo&&result->upper==*hi);
            const auto wider=noise_nt1_reference(ref,{tr.gain_lower,tr.gain_upper,tr.residual+.25},true,true);
            QVERIFY(wider&&impact::compare(wider->lower,result->lower)<=0&&impact::compare(wider->upper,result->upper)>=0);
            ++boundCases;
        }
    QCOMPARE(boundCases,std::size_t{1350});
    const double tiny=std::numeric_limits<double>::denorm_min();
    const auto subnormal=noise_nt1_reference({tiny,tiny,0.},{tiny,tiny,0.},true,true);
    NoiseTransferEnergy one{};one[0]=1;
    QVERIFY(subnormal&&subnormal->lower==one&&subnormal->upper==one);
    const auto maxFinite=(std::numeric_limits<double>::max)();
    const auto extreme=noise_nt1_reference({maxFinite,maxFinite,maxFinite},{0.,maxFinite,maxFinite},true,true);
    QVERIFY(extreme&&extreme->lower==NoiseTransferEnergy{}&&impact::compare(extreme->upper,NoiseTransferEnergy{})>0);
    QVERIFY(!noise_nt1_reference({0.,0.,0.},{0.,0.,0.},false,true));
    QVERIFY(!noise_nt1_reference({0.,0.,0.},{0.,0.,0.},true,false));
    QVERIFY(!noise_nt1_reference({.5,1.,0.},{1.,.5,0.},true,true));
    QVERIFY(!noise_nt1_reference({.5,1.,0.},{0.,1.,-.25},true,true));
    // Identity transfer reduces exactly to NB2 in different integer units.
    const NoiseNormPremise known{.25,.75,.125};
    const auto nb2=noise_nb2_energy_reference(known,true);
    const auto nt1=noise_nt1_reference(known,{1.,1.,0.},true,true);
    impact::Energy unity{};
    unity[2148/32]=std::uint32_t{1}<<(2148%32);
    NoiseTransferEnergy loProjection{},hiProjection{};
    QVERIFY(nb2&&nt1&&impact::add_product(loProjection,nb2->lower,unity)&&
        impact::add_product(hiProjection,nb2->upper,unity));
    QVERIFY(loProjection==nt1->lower&&hiProjection==nt1->upper);
    const std::array<NoiseNormPremise,3> norms{{{0.,0.,0.},{.125,.25,.125},{.5,.75,.125}}};
    const std::array<NoiseTransferPremise,3> transfer{{{1.,1.,0.},{.5,2.,.125},{1.,1.,0.}}};
    const std::array<std::uint8_t,3> yes{1,1,1},missing{1,0,1};
    const NoiseTransferGeometry geometry{48000.,4,2,2,3};
    const auto intervals=noise_nt1_profile_reference(geometry,norms,transfer,yes,yes,3);
    QVERIFY(intervals&&intervals->size()==3U);
    for(std::size_t j=0;j<norms.size();++j){
        const auto scalar=noise_nt1_reference(norms[j],transfer[j],true,true);
        QVERIFY(scalar&&(*intervals)[j].lower==scalar->lower&&(*intervals)[j].upper==scalar->upper);
    }
    QVERIFY(!noise_nt1_profile_reference(geometry,norms,transfer,yes,missing,3));
    QVERIFY(!noise_nt1_profile_reference(geometry,norms,transfer,missing,yes,3));
    QVERIFY(!noise_nt1_profile_reference(geometry,norms,transfer,yes,yes,2));
    const std::array<NoiseBankSupport,2> supports{{{0,8},{8,16}}};
    const std::array<std::size_t,2> runs{1,3};
    const NoiseBankBudget bankCaps{100,100,1000};
    const NoiseCandidateCaps caps{96,288,3072};
    const std::array<double,3> alpha{0.,.5,2.};
    const std::array<double,2> floors{.25,1.};
    const std::array<NoiseReferenceBand,1> hissBands{{{1000.,2000.}}};
    const std::array<double,16> left{-0.,.125,.25,.125,0.,-.125,-.25,-.125,
        0.,.125,.25,.125,0.,-.125,-.25,-.125};
    const std::array<double,16> right{.25,0.,-.25,0.,.25,0.,-.25,0.,.25,0.,-.25,0.,.25,0.,-.25,0.};
    const std::array<std::span<const double>,2> planes{left,right};
    std::size_t candidateCount=0,neutralCount=0;
    for(const double rate:{44100.,48000.,88200.,96000.,176400.,192000.}){
        for(const std::size_t channels:{1U,2U}){
            const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
            const auto bank=noise_nb1_reference(tap,rate,4,supports,runs,bankCaps,4,16*channels);
            QVERIFY(bank&&bank->profiles.size()==16U);
            for(const auto mode:{NoiseCandidateMode::denoise,NoiseCandidateMode::dehiss}){
                const auto bands=mode==NoiseCandidateMode::denoise?std::span<const NoiseReferenceBand>{}:
                    std::span<const NoiseReferenceBand>{hissBands};
                const auto result=noise_nt2_reference(tap,rate,4,*bank,mode,alpha,floors,bands,caps,4,16*channels);
                QVERIFY(result&&result->candidates.size()==96U&&result->plan.coordinates.size()==96U);
                QCOMPARE(result->plan.bins,std::size_t{288});
                QCOMPARE(result->plan.output_samples,std::size_t{96}*16*channels);
                std::size_t ordinal=0;
                for(std::size_t p=0;p<16;++p)for(std::size_t a=0;a<3;++a)for(std::size_t f=0;f<2;++f){
                    const NoiseCandidateCoordinate coordinate{p,a,f,0};
                    const auto& candidate=result->candidates[ordinal];
                    QVERIFY(candidate.coordinate==coordinate&&result->plan.coordinates[ordinal]==coordinate);
                    ++ordinal;
                    std::vector<double> profile=bank->profiles[p];
                    for(auto& bin:profile)bin*=alpha[a];
                    const auto band=mode==NoiseCandidateMode::denoise?std::optional<NoiseReferenceBand>{}:
                        std::optional<NoiseReferenceBand>{hissBands[0]};
                    const auto direct=noise_reference_crop(tap,rate,4,profile,floors[f],band,0,16,4);
                    QVERIFY(direct&&direct->size()==channels);
                    bool identity=true;
                    for(std::size_t ch=0;ch<channels;++ch)
                        for(std::size_t j=0;j<16;++j){
                            const auto bits=std::bit_cast<std::uint64_t>(candidate.pcm[ch][j]);
                            QVERIFY(bits==std::bit_cast<std::uint64_t>((*direct)[ch][j]));
                            identity=identity&&bits==std::bit_cast<std::uint64_t>(tap[ch][j]);
                        }
                    QCOMPARE(candidate.bitwise_identity,identity);
                    if(a==0||f==1)QVERIFY(candidate.validated_neutral&&identity);
                    if(candidate.validated_neutral)++neutralCount;
                    ++candidateCount;
                }
                auto below=caps;--below.candidates;
                QVERIFY(!noise_nt2_plan(*bank,mode,alpha,floors,bands,below));
                below=caps;--below.bins;
                QVERIFY(!noise_nt2_plan(*bank,mode,alpha,floors,bands,below));
                below=caps;below.output_samples=96*16*channels-1;
                QVERIFY(!noise_nt2_plan(*bank,mode,alpha,floors,bands,below));
            }
        }
    }
    QCOMPARE(candidateCount,std::size_t{2304});
    QVERIFY(neutralCount>=std::size_t{1536});
    const auto bank=noise_nb1_reference(planes,48000.,4,supports,runs,bankCaps,4,32);
    QVERIFY(bank);
    const std::array<double,2> duplicate{1.,1.};
    QVERIFY(!noise_nt2_plan(*bank,NoiseCandidateMode::denoise,duplicate,floors,{},caps));
    QVERIFY(!noise_nt2_plan(*bank,NoiseCandidateMode::denoise,alpha,floors,hissBands,caps));
    QVERIFY(!noise_nt2_plan(*bank,NoiseCandidateMode::dehiss,alpha,floors,{},caps));
    const std::array<NoiseReferenceBand,2> orderedBands{{{1000.,2000.},{2000.,3000.}}};
    const NoiseCandidateCaps twoBandCaps{192,576,6144};
    const auto multi=noise_nt2_plan(*bank,NoiseCandidateMode::dehiss,alpha,floors,orderedBands,twoBandCaps);
    QVERIFY(multi&&multi->coordinates.size()==192U);
    for(std::size_t j=0;j<multi->coordinates.size();j+=2){
        const auto& first=multi->coordinates[j];
        const auto& second=multi->coordinates[j+1];
        QVERIFY(first.band==0U&&second.band==1U&&first.profile==second.profile&&
            first.alpha==second.alpha&&first.floor==second.floor);
    }
    const std::array<NoiseReferenceBand,2> reversedBands{{orderedBands[1],orderedBands[0]}};
    QVERIFY(!noise_nt2_plan(*bank,NoiseCandidateMode::dehiss,alpha,floors,reversedBands,twoBandCaps));
    auto wrongMetadata=*bank;wrongMetadata.plan.counts.contributions++;
    QVERIFY(!noise_nt2_plan(wrongMetadata,NoiseCandidateMode::denoise,alpha,floors,{},caps));
    QVERIFY(!noise_nt2_reference(planes,44100.,4,*bank,NoiseCandidateMode::denoise,alpha,floors,{},caps,4,32));
    auto invalidBank=*bank;invalidBank.profiles.back().back()=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!noise_nt2_plan(invalidBank,NoiseCandidateMode::denoise,alpha,floors,{},caps));
    invalidBank=*bank;invalidBank.profiles.back().back()=maxFinite;
    const std::array<double,1> two{2.},neutralFloor{1.};
    QVERIFY(!noise_nt2_reference(planes,48000.,4,invalidBank,NoiseCandidateMode::denoise,two,neutralFloor,{},caps,4,32));
    const std::array<NoiseBankSupport,1> tooShort{{{0,2}}};
    const auto empty=noise_nb1_reference(planes,48000.,4,tooShort,runs,bankCaps,4,32);
    QVERIFY(empty);
    const auto emptyGrid=noise_nt2_reference(planes,48000.,4,*empty,NoiseCandidateMode::denoise,alpha,floors,{},caps,4,32);
    QVERIFY(emptyGrid&&emptyGrid->candidates.empty()&&emptyGrid->plan.coordinates.empty());
    auto invalidTap=right;invalidTap.back()=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,2> badPlanes{left,invalidTap};
    QVERIFY(!noise_nt2_reference(badPlanes,48000.,4,*empty,NoiseCandidateMode::denoise,alpha,floors,{},caps,4,32));
    std::atomic<bool> cancel{true};
    QVERIFY(!noise_nt2_reference(planes,48000.,4,*bank,NoiseCandidateMode::denoise,alpha,floors,{},caps,4,32,&cancel));
    QVERIFY(!noise_nt1_profile_reference(geometry,norms,transfer,yes,yes,3,&cancel));
}

void ParametricEqTest::noiseBankUncertaintyReference()
{
    using namespace rgsml::dsp::internal;
    namespace impact=dehum_impact_exact_detail;
    const std::array<std::size_t,3> lengths{1,2,4};
    const NoiseBankBudget generous{10000,10000,100000};
    std::size_t geometryCases=0;
    for(std::int64_t window:{4,8,12,16}){
        for(std::int64_t frames=1;frames<=30;++frames){
            for(std::int64_t split=1;split<frames;++split){
                const std::array<NoiseBankSupport,2> supports{{{0,split},{split,frames}}};
                std::vector<NoiseBankCoordinate> expected;
                std::size_t contributions=0;
                // Enumerate each native frame rather than the count formula.
                for(std::size_t s=0;s<supports.size();++s)
                    for(std::int64_t start=supports[s].begin;start<supports[s].end;++start){
                        if(start%(window/4)!=0)continue;
                        for(const auto length:lengths){
                            bool valid=true;
                            for(std::size_t j=0;j<length;++j)
                                if(start+static_cast<std::int64_t>(j)*(window/4)+window>supports[s].end)valid=false;
                            if(valid){expected.push_back({s,start,length});contributions+=length;}
                        }
                    }
                const auto plan=noise_nb1_plan(frames,window,supports,lengths,generous);
                QVERIFY(plan&&plan->coordinates==expected);
                QCOMPARE(plan->counts.profiles,expected.size());
                QCOMPARE(plan->counts.contributions,contributions);
                const auto bins=expected.size()*static_cast<std::size_t>(window/2+1);
                QCOMPARE(plan->counts.bins,bins);
                if(expected.size()>1){
                    auto caps=generous;caps.profiles=expected.size()-1;
                    QVERIFY(!noise_nb1_plan(frames,window,supports,lengths,caps));
                }
                if(contributions>1){
                    auto caps=generous;caps.contributions=contributions-1;
                    QVERIFY(!noise_nb1_plan(frames,window,supports,lengths,caps));
                }
                if(bins>1){
                    auto caps=generous;caps.bins=bins-1;
                    QVERIFY(!noise_nb1_plan(frames,window,supports,lengths,caps));
                }
                ++geometryCases;
            }
        }
    }
    QCOMPARE(geometryCases,std::size_t{1740});
    const std::array<NoiseBankSupport,2> supports{{{0,8},{8,16}}};
    const std::array<std::size_t,2> runs{1,3};
    const std::array<double,16> left{0.,.125,.25,.125,0.,-.125,-.25,-.125,
        0.,.125,.25,.125,0.,-.125,-.25,-.125};
    const std::array<double,16> right{.25,0.,-.25,0.,.25,0.,-.25,0.,.25,0.,-.25,0.,.25,0.,-.25,0.};
    const std::array<std::span<const double>,2> planes{left,right};
    std::size_t nativeCases=0;
    for(const double rate:{44100.,48000.,88200.,96000.,176400.,192000.}){
        for(const std::size_t channels:{1U,2U}){
            const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
            const auto bank=noise_nb1_reference(tap,rate,4,supports,runs,generous,4,16*channels);
            QVERIFY(bank&&bank->profiles.size()==bank->plan.coordinates.size());
            QCOMPARE(bank->profiles.size(),std::size_t{16});
            for(std::size_t j=0;j<bank->profiles.size();++j){
                const auto& coord=bank->plan.coordinates[j];
                std::vector<std::int64_t> starts;
                for(std::size_t k=0;k<coord.run_length;++k)
                    starts.push_back(coord.start+static_cast<std::int64_t>(k));
                const auto support=supports[coord.support_ordinal];
                const auto reference=noise_reference_profile(tap,rate,4,support.begin,support.end,starts,4);
                QVERIFY(reference&&*reference==bank->profiles[j]);
            }
            // Denoise and Dehiss reuse the same bank; neutral identity
            // remains the existing NK1 path, not a new DSP implementation.
            for(const auto& band:{std::optional<NoiseReferenceBand>{},std::optional<NoiseReferenceBand>{{1000.,2000.}}}){
                const auto neutral=noise_reference_crop(tap,rate,4,bank->profiles.front(),1.,band,0,16,4);
                QVERIFY(neutral&&neutral->size()==channels);
                for(std::size_t ch=0;ch<channels;++ch)
                    for(std::size_t j=0;j<16;++j)
                        QVERIFY(std::bit_cast<std::uint64_t>((*neutral)[ch][j])==std::bit_cast<std::uint64_t>(tap[ch][j]));
            }
            ++nativeCases;
        }
    }
    QCOMPARE(nativeCases,std::size_t{12});
    const std::array<NoiseBankSupport,1> shortSupport{{{0,2}}};
    const auto empty=noise_nb1_reference(planes,48000.,4,shortSupport,runs,generous,4,32);
    QVERIFY(empty&&empty->profiles.empty()&&empty->plan.counts.profiles==0U);
    auto bad=right;bad.back()=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,2> invalid{left,bad};
    QVERIFY(!noise_nb1_reference(invalid,48000.,4,shortSupport,runs,generous,4,32));
    const std::array<NoiseBankSupport,2> overlap{{{0,9},{8,16}}};
    QVERIFY(!noise_nb1_plan(16,4,overlap,runs,generous));
    const std::array<std::size_t,2> duplicate{1,1};
    QVERIFY(!noise_nb1_plan(16,4,supports,duplicate,generous));
    std::atomic<bool> cancel{true};
    QVERIFY(!noise_nb1_reference(planes,48000.,4,supports,runs,generous,4,32,&cancel));
    QVERIFY(!noise_nb1_reference(planes,48000.,4,supports,runs,generous,4,31));
    // Independent small dyadic interval oracle and widened uncertainty.
    std::size_t boundCases=0;
    for(int l=0;l<=8;++l)for(int u=l;u<=8;++u)for(int b=0;b<=8;++b){
        const auto bounds=noise_nb2_energy_reference({l/8.,u/8.,b/8.},true);
        const double lower=std::max(0.,(l-b)/8.),upper=(u+b)/8.;
        const auto exactLow=impact::mean_square_bound(lower*lower,1);
        const auto exactHigh=impact::mean_square_bound(upper*upper,1);
        QVERIFY(bounds&&exactLow&&exactHigh&&bounds->lower==*exactLow&&bounds->upper==*exactHigh);
        const auto widened=noise_nb2_energy_reference({l/8.,u/8.,(b+1)/8.},true);
        QVERIFY(widened&&impact::compare(widened->lower,bounds->lower)<=0&&impact::compare(widened->upper,bounds->upper)>=0);
        ++boundCases;
    }
    QCOMPARE(boundCases,std::size_t{405});
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto tinyBounds=noise_nb2_energy_reference({tiny,tiny,0.},true);
    impact::Energy one{};one[0]=1;
    QVERIFY(tinyBounds&&tinyBounds->lower==one&&tinyBounds->upper==one);
    const auto maxFinite=(std::numeric_limits<double>::max)();
    const auto huge=noise_nb2_energy_reference({maxFinite,maxFinite,maxFinite},true);
    QVERIFY(huge&&huge->lower==impact::Energy{}&&impact::compare(huge->upper,impact::Energy{})>0);
    QVERIFY(!noise_nb2_energy_reference({0.,0.,0.},false));
    QVERIFY(!noise_nb2_energy_reference({1.,0.,0.},true));
    QVERIFY(!noise_nb2_energy_reference({0.,1.,-.125},true));
    const std::array<NoiseNormPremise,3> bins{{{0.,0.,0.},{.125,.25,.125},{.5,.75,.125}}};
    const std::array<std::uint8_t,3> evidence{1,1,1},missing{1,0,1},invalidEvidence{1,2,1};
    const auto full=noise_nb2_profile_reference(4,bins,evidence,3);
    QVERIFY(full&&full->size()==3U);
    for(std::size_t j=0;j<bins.size();++j){
        const auto scalar=noise_nb2_energy_reference(bins[j],true);
        QVERIFY(scalar&&(*full)[j].lower==scalar->lower&&(*full)[j].upper==scalar->upper);
    }
    QVERIFY(!noise_nb2_profile_reference(4,bins,missing,3));
    QVERIFY(!noise_nb2_profile_reference(4,bins,invalidEvidence,3));
    QVERIFY(!noise_nb2_profile_reference(4,bins,evidence,2));
    QVERIFY(!noise_nb2_profile_reference(8,bins,evidence,3));
    QVERIFY(!noise_nb2_profile_reference(4,bins,evidence,3,&cancel));
}

void ParametricEqTest::declipPrivateBurgFallbackCandidate()
{
    using namespace rgsml::dsp::internal;
    using Gate=DeclipEvidenceGate;
    using Polarity=DeclipH10Polarity;
    using Failure=DeclipBurgLocalFailure;
    using Route=DeclipPrivateRoute;
    const auto cos64=+[](double theta) noexcept -> std::optional<double>{
        if(theta==0x1.921fb54442d18p-1)return 0x1.6a09e667f3bcdp-1;
        if(theta==0x1.921fb54442d18p+0)return 0x1.1a62633145c07p-54;
        if(theta==0x1.2d97c7f3321d2p+1)return -0x1.6a09e667f3bccp-1;
        return {};
    };
    const DeclipPrivateBurgSpec burg{.25,0.,1.,cos64};
    const DeclipPrivateFallbackSpec fallback{2.,4.};
    const std::array<double,3> radii{};
    const std::array<DeclipEvidenceInterval,3> latent{{{.5,.5},{.5,.5},{.5,.5}}};
    for(const std::uint64_t fs:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{Polarity::positive,Polarity::negative}){
                const double sign=polarity==Polarity::positive?1.:-1.;
                const std::array<double,11> x{-0.,sign*.25,sign*.375,sign*.5,
                    sign*.125,sign*.125,sign*.125,sign*.5,sign*.375,sign*.25,0.};
                const std::array<double,11> other{0.,-.25,-0.,.125,-.125,.25,-.25,0.,-0.,.125,0.};
                const std::array<std::span<const double>,2> planes{x,other};
                const auto tap=std::span<const std::span<const double>>(planes).first(channels);
                const std::array<DeclipH10Region,1> records{{{0,4,7,polarity}}};
                DeclipPrerequisiteInput pre{};
                pre.preflight.fill(Gate::pass);
                pre.authorization=pre.duration=pre.policy=pre.independent_evidence=pre.policy_assessment=Gate::pass;
                const DeclipPostfitPremises review{true,true,true,false,true,true,true,
                    Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,
                    DeclipPostfitRisk::bounded,Gate::pass,false,true};
                const DeclipPrivateHermiteSpec spec{records,0,3,1,2,3,{5,6},100.,2.,4.,
                    latent,radii,{.125,.125},
                    {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
                    pre,{1.,1.,1.},review,3,2*channels*x.size(),1};
                const auto normal=declip_private_burg_or_hermite_candidate(tap,fs,spec,burg,fallback);
                QVERIFY(normal&&normal->route==Route::burg_bilateral&&normal->local_failure==Failure::none);
                auto unstable=burg;unstable.energy_floor=1.;
                const auto fit=declip_private_burg_or_hermite_candidate(tap,fs,spec,unstable,fallback);
                QVERIFY(fit&&fit->route==Route::hermite_local_fit&&fit->local_failure==Failure::energy_floor);
                auto guarded=spec;guarded.peak_ratio=0.;
                const auto guard=declip_private_burg_or_hermite_candidate(tap,fs,guarded,burg,fallback);
                QVERIFY(guard&&guard->route==Route::hermite_lpc_guard&&guard->local_failure==Failure::none);
                auto support=spec;support.order=4;
                const auto shortSide=declip_private_burg_or_hermite_candidate(tap,fs,support,burg,fallback);
                QVERIFY(shortSide&&shortSide->route==Route::hermite_support);
                const auto direct=declip_private_hermite_candidate(tap,fs,support);
                QVERIFY(direct);
                for(const auto* candidate:{&*fit,&*guard,&*shortSide}){
                    QVERIFY(candidate->full_amount==direct->full_amount);
                    QVERIFY(candidate->postfit.impact_pass&&candidate->postfit.numerical_changes==1U);
                    for(std::size_t ch=0;ch<channels;++ch)
                        for(std::size_t i=0;i<x.size();++i)
                            QCOMPARE(std::bit_cast<std::uint64_t>(candidate->pcm[ch][i]),
                                std::bit_cast<std::uint64_t>(direct->pcm[ch][i]));
                }
                // Failed Hermite guard, invalid configuration, withheld
                // authority, provider refusal and cancellation cannot repair.
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,spec,unstable,{0.,0.}));
                auto invalid=burg;invalid.reflection_limit=0.;
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,spec,invalid,fallback));
                invalid=burg;invalid.cos64=nullptr;
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,spec,invalid,fallback));
                invalid=burg;invalid.cos64=+[](double) noexcept -> std::optional<double>{return {};};
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,spec,invalid,fallback));
                auto denied=spec;denied.preflight.policy=Gate::unknown;
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,denied,unstable,fallback));
                denied=spec;denied.review.actual_prefit_positive=false;
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,denied,unstable,fallback));
                std::atomic<bool> cancel{true};
                QVERIFY(!declip_private_burg_or_hermite_candidate(tap,fs,spec,unstable,fallback,&cancel));
            }
        }
    }
    const std::array<double,3> flat{0.,0.,0.},alternating{1.,-1.,1.};
    auto reason=Failure::reflection;
    QVERIFY(!declip_burg_centered_reference(flat,1,0.,1.,nullptr,&reason));
    QVERIFY(reason==Failure::denominator);
    QVERIFY(!declip_burg_centered_reference(alternating,1,0.,1.,nullptr,&reason));
    QVERIFY(reason==Failure::reflection);
    QVERIFY(!declip_burg_centered_reference(alternating,0,0.,1.,nullptr,&reason));
    QVERIFY(reason==Failure::none);
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_burg_centered_reference(alternating,1,0.,1.,&cancel,&reason));
    QVERIFY(reason==Failure::none);
}

void ParametricEqTest::declipPrivateBurgCandidate()
{
    using namespace rgsml::dsp::internal;
    using Gate=DeclipEvidenceGate;
    using Polarity=DeclipH10Polarity;
    // Exactly the previously qualified three-frame cosine fixture.
    const auto cos64=+[](double theta) noexcept -> std::optional<double>{
        if(theta==0x1.921fb54442d18p-1)return 0x1.6a09e667f3bcdp-1;
        if(theta==0x1.921fb54442d18p+0)return 0x1.1a62633145c07p-54;
        if(theta==0x1.2d97c7f3321d2p+1)return -0x1.6a09e667f3bccp-1;
        return {};
    };
    const DeclipPrivateBurgSpec burg{.25,0.,1.,cos64};
    const std::array<DeclipEvidenceInterval,3> latent{{{.5,.5},{.5,.5},{.5,.5}}};
    const std::array<double,3> radii{};
    for(const std::uint64_t fs:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{Polarity::positive,Polarity::negative}){
                const double sign=polarity==Polarity::positive?1.:-1.;
                const std::array<double,11> x{-0.,sign*.25,sign*.375,sign*.5,
                    sign*.125,sign*.125,sign*.125,sign*.5,sign*.375,sign*.25,0.};
                const std::array<double,11> other{0.,-.25,-0.,.125,-.125,.25,-.25,0.,-0.,.125,0.};
                std::array<std::span<const double>,2> planes{x,other};
                const auto tap=std::span<const std::span<const double>>(planes).first(channels);
                const std::array<DeclipH10Region,1> records{{{0,4,7,polarity}}};
                DeclipPrerequisiteInput pre{};
                pre.preflight.fill(Gate::pass);
                pre.authorization=pre.duration=pre.policy=pre.independent_evidence=pre.policy_assessment=Gate::pass;
                const DeclipPostfitPremises review{true,true,true,false,true,true,true,
                    Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,
                    DeclipPostfitRisk::bounded,Gate::pass,false,true};
                const DeclipPrivateHermiteSpec spec{records,0,3,1,2,3,{5,6},100.,2.,4.,
                    latent,radii,{.125,.125},
                    {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
                    pre,{1.,1.,1.},review,3,2*channels*x.size(),1};
                const auto candidate=declip_private_burg_candidate(tap,fs,spec,burg);
                QVERIFY(candidate&&candidate->pcm.size()==channels);
                QVERIFY(candidate->postfit.impact_pass&&candidate->postfit.numerical_changes==1U);
                const auto left=tap[0].subspan(1,3),right=tap[0].subspan(7,3);
                const auto f=declip_burg_side_reference(left,1,2,.25,0.,1.,false);
                const auto b=declip_burg_side_reference(right,1,2,.25,0.,1.,true);
                QVERIFY(f&&b);
                const std::array<double,3> reverse{right[2],right[1],right[0]};
                const auto pf=declip_burg_predict_reference(left,*f,3);
                const auto pb=declip_burg_predict_reference(reverse,*b,3);
                QVERIFY(pf&&pb);
                const auto fused=declip_fusion_reference(*pf,*pb,cos64);
                QVERIFY(fused);
                const auto expected=declip_positive_amount_reference(tap[0].subspan(4,3),*fused,100.);
                QVERIFY(expected&&candidate->full_amount.size()==3U);
                for(std::size_t i=0;i<3;++i)
                    QCOMPARE(std::bit_cast<std::uint64_t>(candidate->full_amount[i]),
                        std::bit_cast<std::uint64_t>((*expected)[i]));
                for(std::size_t ch=0;ch<channels;++ch){
                    for(std::size_t i=0;i<x.size();++i){
                        const auto want=ch==0&&i==5?(*expected)[1]:tap[ch][i];
                        QCOMPARE(std::bit_cast<std::uint64_t>(candidate->pcm[ch][i]),
                            std::bit_cast<std::uint64_t>(want));
                    }
                }
                QVERIFY(!declip_private_hermite_candidate(tap,fs,spec));
                auto invalid=burg;invalid.cos64=nullptr;
                QVERIFY(!declip_private_burg_candidate(tap,fs,spec,invalid));
                invalid=burg;invalid.cos64=+[](double) noexcept -> std::optional<double>{return {};};
                QVERIFY(!declip_private_burg_candidate(tap,fs,spec,invalid));
                invalid=burg;invalid.energy_floor=1.;
                QVERIFY(!declip_private_burg_candidate(tap,fs,spec,invalid));
                auto denied=spec;denied.order=4;
                QVERIFY(!declip_private_burg_candidate(tap,fs,denied,burg));
                denied=spec;denied.review.actual_prefit_positive=false;
                QVERIFY(!declip_private_burg_candidate(tap,fs,denied,burg));
                denied=spec;denied.preflight.policy=Gate::unknown;
                QVERIFY(!declip_private_burg_candidate(tap,fs,denied,burg));
                denied=spec;denied.peak_ratio=0.;
                QVERIFY(!declip_private_burg_candidate(tap,fs,denied,burg));
                std::atomic<bool> cancel{true};
                QVERIFY(!declip_private_burg_candidate(tap,fs,spec,burg,&cancel));
            }
        }
    }
}

void ParametricEqTest::declipPrivateHermiteCandidate()
{
    using namespace rgsml::dsp::internal;
    using Gate=DeclipEvidenceGate;
    using Polarity=DeclipH10Polarity;
    const std::array<DeclipEvidenceInterval,2> latent{{{.5,.5},{.5,.5}}};
    const std::array<double,2> radii{};
    for(const std::uint64_t fs:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{Polarity::positive,Polarity::negative}){
                const double sign=polarity==Polarity::positive?1.:-1.;
                const std::array<double,9> x{-0.,sign*.125,sign*.25,sign*.375,
                    sign*.375,sign*.375,sign*.25,sign*.125,0.};
                const std::array<double,9> other{0.,-.25,-0.,.125,-.125,.25,-.25,0.,-0.};
                std::array<std::span<const double>,2> planes{x,other};
                const auto tap=std::span<const std::span<const double>>(planes).first(channels);
                const std::array<DeclipH10Region,1> records{{{0,3,5,polarity}}};
                DeclipPrerequisiteInput pre{};
                pre.preflight.fill(Gate::pass);
                pre.authorization=pre.duration=pre.policy=pre.independent_evidence=pre.policy_assessment=Gate::pass;
                const DeclipPostfitPremises review{true,true,true,false,true,true,true,
                    Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,
                    DeclipPostfitRisk::bounded,Gate::pass,false,true};
                const DeclipPrivateHermiteSpec spec{records,0,3,4,2,2,{4,5},100.,2.,4.,
                    latent,radii,{.375,.375},
                    {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
                    pre,{1.,1.,1.},review,2,2*channels*x.size(),1};
                const auto candidate=declip_private_hermite_candidate(tap,fs,spec);
                QVERIFY(candidate&&candidate->pcm.size()==channels);
                QVERIFY(candidate->postfit.impact_pass&&candidate->postfit.numerical_changes==1U);
                // Independent direct replay of the full original R, not
                // a shortened scope-dependent Hermite interpolation.
                const auto direct=declip_hermite_stage_reference(tap[0].subspan(0,3),
                    tap[0].subspan(5,3),2,2.,4.);
                QVERIFY(direct&&direct->safe_prediction);
                const auto expected=declip_positive_amount_reference(tap[0].subspan(3,2),
                    *direct->safe_prediction,100.);
                QVERIFY(expected&&candidate->full_amount.size()==2U);
                for(std::size_t i=0;i<2;++i)
                    QCOMPARE(std::bit_cast<std::uint64_t>(candidate->full_amount[i]),
                        std::bit_cast<std::uint64_t>((*expected)[i]));
                for(std::size_t ch=0;ch<channels;++ch){
                    QCOMPARE(candidate->pcm[ch].size(),x.size());
                    for(std::size_t i=0;i<x.size();++i){
                        const auto want=ch==0&&i==4?(*expected)[1]:tap[ch][i];
                        QCOMPARE(std::bit_cast<std::uint64_t>(candidate->pcm[ch][i]),
                            std::bit_cast<std::uint64_t>(want));
                    }
                }
                auto denied=spec;denied.review.actual_prefit_positive=false;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.preflight.independent_evidence=Gate::unknown;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.evidence.coverage=Gate::unknown;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.max_repair_frames=1; // full R, not scope length
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.order=1; // both sides sufficient: no forced fallback
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.impact.global_peak=0.;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.tap_pair_sample_cap-=1;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                denied=spec;denied.amount=0.;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                const std::array<DeclipH10Region,2> blocked{{{0,2,3,polarity},{0,3,5,polarity}}};
                denied=spec;denied.records=blocked;denied.record_cap=2;denied.ordinal=1;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,denied));
                std::atomic<bool> cancel{true};
                QVERIFY(!declip_private_hermite_candidate(tap,fs,spec,&cancel));
                auto corrupt=x;corrupt.back()=std::numeric_limits<double>::quiet_NaN();
                planes[0]=corrupt;
                QVERIFY(!declip_private_hermite_candidate(tap,fs,spec));
                planes[0]=x;
                if(channels==2){
                    auto foreign=other;foreign.back()=std::numeric_limits<double>::quiet_NaN();
                    planes[1]=foreign;
                    QVERIFY(!declip_private_hermite_candidate(tap,fs,spec));
                }
            }
        }
    }
}

void ParametricEqTest::declipCrossReferenceConsolidation()
{
    using namespace rgsml::dsp::internal;
    namespace impact=dehum_impact_exact_detail;
    using Gate=DeclipEvidenceGate;
    using Review=DeclipPostfitReview;
    using Route=DeclipPostfitRoute;
    const auto env=declip_cc1_reference(2,{0.,0.},{1.,1.},{0.,0.},2);
    QVERIFY(env&&env->denominator==6U);
    // Exact 1/3 and 2/3 latent endpoints: independent hand derivation
    // gives each error difference -1/48, full -1/24. Multiplication
    // by denominator 6 yields represented -1/8 and -1/4.
    const std::array<double,4> original{-0.,.5,.5,1.},actual{-0.,.25,.5,1.};
    const std::array<double,2> finalAmount{.25,.75};
    const std::array<std::span<const double>,1> x{original},y{actual};
    const DeclipH10Region region{0,1,3,DeclipH10Polarity::positive};
    const std::array<DeclipReferenceInterval,1> first{{{1,2}}};
    const DeclipPostfitImpactLimits limits{.25,.0625,.25};
    const auto result=declip_cb1_cb2_context_reference(x,y,48000,region,finalAmount,
        *env,first,limits,2,8,1);
    QVERIFY(result&&result->impact_pass&&result->numerical_changes==1U);
    const auto fullExpected=impact::mean_square_bound(.25,1);
    const auto scopedExpected=impact::mean_square_bound(.125,1);
    QVERIFY(fullExpected&&scopedExpected);
    QVERIFY(result->full.denominator==6U&&result->actual.denominator==6U);
    QVERIFY(result->full.lower.negative&&result->full.upper==result->full.lower&&
        result->full.upper.magnitude==*fullExpected);
    QVERIFY(result->actual.lower.negative&&result->actual.upper==result->actual.lower&&
        result->actual.upper.magnitude==*scopedExpected);
    QVERIFY(result->components.size()==1U&&result->components[0].score.denominator==6U&&
        result->components[0].score.upper==result->actual.upper);
    const DeclipPostfitPremises p{true,true,true,false,false,true,true,
        Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,
        DeclipPostfitRisk::bounded,Gate::pass,false,true};
    // Even exact conditional benefit does not establish actual prefit.
    QVERIFY(declip_cb2_review_reference(*result,Route::certified,p)==Review::abstain);
    QVERIFY(declip_cb2_review_reference(*result,Route::explicit_intent,p)==Review::abstain);
    auto wrong=*env;wrong.denominator=1;
    QVERIFY(!declip_cb1_cb2_context_reference(x,y,48000,region,finalAmount,wrong,first,limits,2,8,1));
    wrong=*env;wrong.bounds.pop_back();
    QVERIFY(!declip_cb1_cb2_context_reference(x,y,48000,region,finalAmount,wrong,first,limits,2,8,1));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_cb1_cb2_context_reference(x,y,48000,region,finalAmount,*env,first,limits,2,8,1,&cancel));
    // Dyadic endpoint route and rational route must agree after scaling,
    // with identical actual PCM, impact and change counts.
    const auto dyadicEnv=declip_cc1_reference(2,{.625,.625},{.625,.625},{0.,0.},2);
    const std::array<DeclipEvidenceInterval,2> dyadic{{{.625,.625},{.625,.625}}};
    QVERIFY(dyadicEnv);
    const auto plain=declip_cb1_cb2_reference(x,y,48000,region,finalAmount,dyadic,first,limits,2,8,1);
    const auto rational=declip_cb1_cb2_context_reference(x,y,48000,region,finalAmount,*dyadicEnv,first,limits,2,8,1);
    QVERIFY(plain&&rational&&plain->actual.denominator==1U&&rational->actual.denominator==6U);
    const std::array<std::uint32_t,1> factor{6};
    impact::Energy scaled{};
    QVERIFY(impact::add_product(scaled,plain->actual.upper.magnitude,factor));
    QVERIFY(rational->actual.upper.magnitude==scaled&&rational->actual.upper.negative==plain->actual.upper.negative);
    QVERIFY(rational->impact_pass==plain->impact_pass&&rational->global_peak==plain->global_peak&&
        rational->bit_changes==plain->bit_changes&&rational->numerical_changes==plain->numerical_changes);
}

void ParametricEqTest::declipPostfitReference()
{
    using namespace rgsml::dsp::internal;
    using Gate=DeclipEvidenceGate;
    using Route=DeclipPostfitRoute;
    using Risk=DeclipPostfitRisk;
    using Review=DeclipPostfitReview;
    namespace impact=dehum_impact_exact_detail;
    const DeclipPostfitPremises all{true,true,true,false,true,true,true,
        Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Risk::bounded,Gate::pass,false,true};
    const DeclipPostfitImpactLimits limits{.125,.015625,.125};
    const DeclipPostfitImpactLimits generous{1.,1.,1.};
    const auto verifyScore=[](const declip_postfit_detail::Score& score,double lo,double hi){
        const auto expectedLo=impact::mean_square_bound(std::abs(lo),1);
        const auto expectedHi=impact::mean_square_bound(std::abs(hi),1);
        QVERIFY(expectedLo&&expectedHi);
        QVERIFY(score.lower.negative==(lo<0.)&&score.upper.negative==(hi<0.));
        QVERIFY(score.lower.magnitude==*expectedLo&&score.upper.magnitude==*expectedHi);
    };
    std::size_t cases=0;
    for(const std::uint64_t rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{DeclipH10Polarity::positive,DeclipH10Polarity::negative}){
                const double sign=polarity==DeclipH10Polarity::positive?1.:-1.;
                for(int variant=0;variant<4;++variant){
                    const std::size_t length=3+static_cast<std::size_t>(variant);
                    const std::size_t frames=length+2;
                    std::vector<double> original(frames,sign*.5),candidate,untargeted(frames,.25),z(length);
                    original.front()=-0.;original.back()=.125;
                    untargeted.front()=-0.;
                    std::vector<DeclipEvidenceInterval> latent(length);
                    for(std::size_t j=0;j<length;++j){
                        const double truth=.5+double(1+j%2)/32.;
                        latent[j]={truth-1./128.,truth+1./128.};
                        const double multiplier=variant==0?.5:variant==1?1.:variant==2?3.:(j==0?3.:1.);
                        z[j]=sign*(.5+multiplier*(truth-.5));
                    }
                    const DeclipH10Region region{channels-1,1,static_cast<std::int64_t>(length+1),polarity};
                    const std::array<std::span<const double>,2> aa{
                        channels==1?std::span<const double>{original}:std::span<const double>{untargeted},original};
                    const auto x=std::span<const std::span<const double>>{aa}.first(channels);
                    for(int scopeCase=0;scopeCase<4;++scopeCase){
                        std::vector<DeclipReferenceInterval> scope;
                        if(scopeCase==1)scope.push_back({1,length+1});
                        if(scopeCase>=2)scope.push_back({1,2});
                        if(scopeCase==3)scope.push_back({length,length+1});
                        candidate=original;
                        for(const auto part:scope)
                            for(std::size_t j=part.start;j<part.end;++j)candidate[j]=z[j-1];
                        const std::array<std::span<const double>,2> bb{
                            channels==1?std::span<const double>{candidate}:std::span<const double>{untargeted},candidate};
                        const auto y=std::span<const std::span<const double>>{bb}.first(channels);
                        const auto result=declip_cb1_cb2_reference(x,y,rate,region,z,latent,scope,
                            limits,length,2*channels*frames,2);
                        QVERIFY(result);
                        // Independent exhaustive box corners, using small dyadic
                        // squared-error differences rather than d*(v+u-2t).
                        double fullLo=std::numeric_limits<double>::infinity(),fullHi=-fullLo;
                        double actualLo=fullLo,actualHi=-fullLo;
                        for(std::size_t corner=0;corner<(std::size_t{1}<<length);++corner){
                            double f=0.,s=0.;
                            for(std::size_t j=0;j<length;++j){
                                const double t=((corner>>j)&1U)?latent[j].upper:latent[j].lower;
                                const double before=sign*original[j+1]-t;
                                const double after=sign*z[j]-t;
                                const double actualAfter=sign*candidate[j+1]-t;
                                f+=after*after-before*before;
                                s+=actualAfter*actualAfter-before*before;
                            }
                            fullLo=std::min(fullLo,f);fullHi=std::max(fullHi,f);
                            actualLo=std::min(actualLo,s);actualHi=std::max(actualHi,s);
                        }
                        verifyScore(result->full,fullLo,fullHi);
                        verifyScore(result->actual,actualLo,actualHi);
                        std::size_t changed=0;
                        double globalPeak=0.;
                        bool impactPass=true;
                        QVERIFY(result->components.size()==scope.size());
                        for(std::size_t k=0;k<scope.size();++k){
                            const auto part=scope[k];
                            double peak=0.,energy=0.;
                            for(std::size_t j=part.start;j<part.end;++j){
                                const double delta=candidate[j]-original[j];
                                peak=std::max(peak,std::abs(delta));energy+=delta*delta;++changed;
                            }
                            const bool pp=peak<=limits.component_peak;
                            const bool mp=energy<=limits.component_ms*double(part.end-part.start);
                            const auto exactPeak=impact::delta(0.,peak);
                            const auto exactEnergy=impact::mean_square_bound(energy,1);
                            QVERIFY(exactPeak&&exactEnergy);
                            QVERIFY(result->components[k].peak==*exactPeak&&result->components[k].square_sum==*exactEnergy);
                            QVERIFY(result->components[k].peak_pass==pp&&result->components[k].ms_pass==mp);
                            globalPeak=std::max(globalPeak,peak);impactPass=impactPass&&pp&&mp;
                        }
                        impactPass=impactPass&&globalPeak<=limits.global_peak;
                        QVERIFY(result->impact_pass==impactPass);
                        QVERIFY(result->numerical_changes==changed&&result->bit_changes==changed);
                        const auto gp=impact::delta(0.,globalPeak);
                        QVERIFY(gp&&result->global_peak==*gp);
                        if(impactPass&&changed){
                            const auto expected=actualHi<0.?Review::review_required:Review::abstain;
                            QVERIFY(declip_cb2_review_reference(*result,Route::certified,all)==expected);
                            const auto expectedIntent=actualLo>0.?Review::abstain:Review::review_required;
                            QVERIFY(declip_cb2_review_reference(*result,Route::explicit_intent,all)==expectedIntent);
                        }
                        auto missingPrefit=all;missingPrefit.actual_prefit_positive=false;
                        QVERIFY(declip_cb2_review_reference(*result,Route::explicit_intent,missingPrefit)!=Review::review_required);
                        const auto audition=declip_cb2_audition_reference(x,y,rate,region,z,latent,scope,
                            generous,length,2*channels*frames,2,Route::certified,all,1,1,.5,2*channels*frames);
                        QCOMPARE(audition.has_value(),changed!=0&&actualHi<0.);
                        if(audition){
                            QVERIFY(audition->begin==0U&&audition->end==frames&&audition->common_gain==.5);
                            for(std::size_t ch=0;ch<channels;++ch)
                                for(std::size_t j=0;j<frames;++j){
                                    QVERIFY(std::bit_cast<std::uint64_t>(audition->a[ch][j])==std::bit_cast<std::uint64_t>(x[ch][j]));
                                    QVERIFY(std::bit_cast<std::uint64_t>(audition->b[ch][j])==std::bit_cast<std::uint64_t>(y[ch][j]));
                                }
                        }
                        ++cases;
                    }
                }
            }
        }
    }
    QCOMPARE(cases,std::size_t{384});
    // Full-R improvement, actual first-component harm; no substitution.
    const std::array<double,5> input{-0.,.5,.5,.5,.125},output{-0.,.6875,.5,.5,.125};
    const std::array<double,3> z{.6875,.625,.625};
    const std::array<DeclipEvidenceInterval,3> latent{{{.5625,.5625},{.625,.625},{.625,.625}}};
    const std::array<std::span<const double>,1> x{input},y{output};
    const std::array<DeclipReferenceInterval,1> first{{{1,2}}};
    const DeclipH10Region region{0,1,4,DeclipH10Polarity::positive};
    const auto harm=declip_cb1_cb2_reference(x,y,48000,region,z,latent,first,generous,3,10,1);
    QVERIFY(harm&&harm->full.upper.negative&&declip_postfit_detail::positive(harm->actual.lower));
    QVERIFY(declip_cb2_review_reference(*harm,Route::explicit_intent,all)==Review::abstain);
    const std::array<double,5> goodOutput{-0.,.5625,.5,.5,.125};
    const std::array<double,3> goodZ{.5625,.625,.625};
    const std::array<std::span<const double>,1> goodY{goodOutput};
    const auto good=declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,first,generous,3,10,1);
    QVERIFY(good&&good->actual.upper.negative);
    constexpr std::array<Gate,3> gates{Gate::pass,Gate::fail,Gate::unknown};
    for(std::size_t code=0;code<243;++code){
        auto p=all;auto digits=code;
        const std::array<Gate*,5> fields{&p.full_region_guards,&p.scope_projection,&p.actual_verification,&p.local_risk,&p.impact};
        for(auto* field:fields){*field=gates[digits%3];digits/=3;}
        for(const auto route:{Route::certified,Route::explicit_intent})
            QVERIFY(declip_cb2_review_reference(*good,route,p)==(code==0?Review::review_required:Review::abstain));
    }
    auto unknown=all;unknown.benefit_evidence=Gate::unknown;
    QVERIFY(declip_cb2_review_reference(*good,Route::certified,unknown)==Review::abstain);
    QVERIFY(declip_cb2_review_reference(*good,Route::explicit_intent,unknown)==Review::review_required);
    unknown.exact_candidate_intent=false;
    QVERIFY(declip_cb2_review_reference(*good,Route::explicit_intent,unknown)==Review::abstain);
    auto failed=all;failed.benefit_evidence=Gate::fail;
    QVERIFY(declip_cb2_review_reference(*good,Route::explicit_intent,failed)==Review::abstain);
    auto contradicted=all;contradicted.contrary_evidence=true;
    QVERIFY(declip_cb2_review_reference(*good,Route::explicit_intent,contradicted)==Review::abstain);
    const std::array<DeclipReferenceInterval,2> adjacent{{{1,2},{2,3}}};
    QVERIFY(!declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,adjacent,generous,3,10,2));
    auto tampered=goodOutput;tampered[0]=0.;
    const std::array<std::span<const double>,1> badY{tampered};
    QVERIFY(!declip_cb1_cb2_reference(x,badY,48000,region,goodZ,latent,first,generous,3,10,1));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,first,generous,3,10,1,&cancel));
    QVERIFY(!declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,first,generous,3,9,1));
    QVERIFY(!declip_cb2_audition_reference(x,goodY,48000,region,goodZ,latent,first,
        generous,3,10,1,Route::certified,all,1,1,0.,10));
    const DeclipPostfitImpactLimits equality{.0625,.00390625,.0625};
    const auto atLimit=declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,first,equality,3,10,1);
    QVERIFY(atLimit&&atLimit->impact_pass);
    auto below=equality;below.component_ms=std::nextafter(equality.component_ms,0.);
    const auto belowLimit=declip_cb1_cb2_reference(x,goodY,48000,region,goodZ,latent,first,below,3,10,1);
    QVERIFY(belowLimit&&!belowLimit->impact_pass);
    QVERIFY(declip_cb2_review_reference(*belowLimit,Route::explicit_intent,all)==Review::abstain);
    const std::array<double,5> otherInput{-0.,2.,.25,.25,.25},otherTampered{0.,2.,.25,.25,.25};
    const std::array<std::span<const double>,2> stereoX{input,otherInput},stereoY{goodOutput,otherInput},
        stereoBad{goodOutput,otherTampered};
    QVERIFY(!declip_cb1_cb2_reference(stereoX,stereoBad,48000,region,goodZ,latent,first,generous,3,20,1));
    QVERIFY(declip_cb1_cb2_reference(stereoX,stereoY,48000,region,goodZ,latent,first,generous,3,20,1));
    QVERIFY(!declip_cb2_audition_reference(stereoX,stereoY,48000,region,goodZ,latent,first,
        generous,3,20,1,Route::certified,all,1,1,1.,20));
    QVERIFY(declip_cb2_audition_reference(stereoX,stereoY,48000,region,goodZ,latent,first,
        generous,3,20,1,Route::certified,all,1,1,.5,20));
    QVERIFY(!declip_cb2_audition_reference(stereoX,stereoY,48000,region,goodZ,latent,first,
        generous,3,20,1,Route::certified,all,1,1,.5,19));
    // Sign-zero changes may be bit differences but never an audible offer.
    const std::array<double,1> minus{-0.},plus{0.};
    const std::array<std::span<const double>,1> zx{minus},zy{plus};
    const std::array<DeclipEvidenceInterval,1> zeroLatent{{{0.,0.}}};
    const std::array<DeclipReferenceInterval,1> single{{{0,1}}};
    const auto zero=declip_cb1_cb2_reference(zx,zy,48000,{0,0,1,DeclipH10Polarity::positive},
        plus,zeroLatent,single,generous,1,2,1);
    QVERIFY(zero&&zero->bit_changes==1U&&zero->numerical_changes==0U);
    QVERIFY(declip_cb2_review_reference(*zero,Route::explicit_intent,all)==Review::no_candidate);
}

void ParametricEqTest::declipContextPrerequisitesReference()
{
    using namespace rgsml::dsp::internal;
    using Gate=DeclipEvidenceGate;
    using Strict=DeclipEvidenceStrict;
    using EStatus=DeclipEvidenceStatus;
    using CStatus=DeclipContextStatus;
    using PStatus=DeclipPrerequisiteStatus;
    using Stage=DeclipPrerequisiteStage;
    const auto exactUnits=[](double v){
        DcReferenceExactSum total;
        if(!total.add(v,1))return DeclipEvidenceUnits{};
        return total.sum_units();
    };
    // Independent discrete recurrence, not the closed-form envelope.
    // Small integer / 64 scenes ensure exact represented arithmetic.
    std::size_t recurrenceCount=0;
    for(std::size_t length=1;length<=12;++length)
        for(int start=-3;start<=3;++start)
            for(int slope=-2;slope<=2;++slope)
                for(int second=-2;second<=2;++second){
                    std::vector<double> truth(length+2);
                    truth[0]=start/64.;truth[1]=(start+slope)/64.;
                    for(std::size_t j=2;j<truth.size();++j)
                        truth[j]=2*truth[j-1]-truth[j-2]+second/64.;
                    const auto exactEnv=declip_cc1_reference(length,{truth.front(),truth.front()},
                        {truth.back(),truth.back()},{second/64.,second/64.},length);
                    const auto wider=declip_cc1_reference(length,{truth.front()-.125,truth.front()+.125},
                        {truth.back()-.125,truth.back()+.125},{second/64.-.125,second/64.+.125},length);
                    QVERIFY(exactEnv&&wider&&exactEnv->denominator==2*(length+1));
                    QVERIFY(exactEnv->bounds.size()==length&&wider->bounds.size()==length);
                    for(std::size_t j=0;j<length;++j){
                        const auto expected=exactUnits(truth[j+1]*static_cast<double>(exactEnv->denominator));
                        QVERIFY(exactEnv->bounds[j].first==expected&&exactEnv->bounds[j].second==expected);
                        QVERIFY(declip_evidence_detail::compare(wider->bounds[j].first,expected)<=0);
                        QVERIFY(declip_evidence_detail::compare(wider->bounds[j].second,expected)>=0);
                    }
                    ++recurrenceCount;
                }
    QCOMPARE(recurrenceCount,std::size_t{2100});
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_cc1_reference(3,{0.,0.},{0.,0.},{0.,0.},3,&cancel));
    QVERIFY(!declip_cc1_reference(3,{0.,0.},{0.,0.},{.1,-.1},3));
    QVERIFY(!declip_cc1_reference(3,{0.,0.},{0.,0.},{0.,0.},2));
    QVERIFY(!declip_cc1_reference(std::size_t{1}<<20,{0.,0.},{0.,0.},{0.,0.},std::size_t{1}<<20));
    const auto fractional=declip_cc1_reference(2,{0.,0.},{1.,1.},{0.,0.},2);
    QVERIFY(fractional&&fractional->denominator==6U);
    QVERIFY(fractional->bounds[0].first==exactUnits(2.)&&fractional->bounds[1].first==exactUnits(4.));
    const DeclipContextPremises contextPass{Gate::pass,Gate::pass,Gate::pass,Gate::pass};
    const DeclipEvidencePremises evidencePass{Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass};
    const std::array<double,3> radii{};
    DeclipEvidenceResult strictReceipt;
    for(const std::uint64_t rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{DeclipH10Polarity::positive,DeclipH10Polarity::negative}){
                const double sign=polarity==DeclipH10Polarity::positive?1.:-1.;
                for(int variant=0;variant<3;++variant){
                    const double anchor=variant==0?.4375:variant==1?.5:.3125;
                    const double curvature=variant==1?0.:-.125;
                    std::array<double,7> selected{0.,sign*anchor,sign*.5,sign*.5,sign*.5,sign*anchor,0.};
                    std::array<double,7> other{0.,.1,.2,.3,.4,.5,.6};
                    const std::array<std::span<const double>,2> planes{
                        channels==1?std::span<const double>{selected}:std::span<const double>{other},
                        std::span<const double>{selected}};
                    const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
                    const DeclipH10Region target{channels-1,2,5,polarity};
                    const std::array<DeclipH10Region,1> records{target};
                    const DeclipEvidenceInterval k{curvature,curvature};
                    const auto result=declip_cc1_ce2_native_reference(tap,rate,records,0,1,0.,0.,k,
                        contextPass,radii,{.5,.5},evidencePass,3,7*channels,1);
                    QVERIFY(result.denominator==8U&&result.evidence.status==EStatus::conditional);
                    QVERIFY(result.evidence.full_strict==(variant==0?Strict::forced:Strict::excluded));
                    QVERIFY(result.evidence.native_premises&&result.evidence.samples.size()==3U);
                    if(variant==0)strictReceipt=result.evidence;
                    const auto wide=declip_cc1_ce2_native_reference(tap,rate,records,0,1,.25,.25,{-.25,.25},
                        contextPass,radii,{.5,.5},evidencePass,3,7*channels,1);
                    QVERIFY(wide.evidence.status==EStatus::conditional&&wide.evidence.full_strict!=Strict::forced);
                    auto missing=contextPass;missing.anchors=Gate::unknown;
                    const auto absent=declip_cc1_ce2_native_reference(tap,rate,records,0,1,0.,0.,k,
                        missing,radii,{.5,.5},evidencePass,3,7*channels,1);
                    QVERIFY(absent.evidence.status==EStatus::withheld&&!absent.evidence.full_strict);
                    auto missingEvidence=evidencePass;missingEvidence.binding=Gate::unknown;
                    const auto unknownResult=declip_cc1_ce2_native_reference(tap,rate,records,0,1,0.,0.,k,
                        contextPass,radii,{.5,.5},missingEvidence,3,7*channels,1);
                    QVERIFY(unknownResult.evidence.status==EStatus::withheld&&!unknownResult.evidence.full_strict);
                    QVERIFY(declip_cc1_native_reference(tap,rate,records,0,0,0.,0.,k,contextPass,3,7*channels,1).status==CStatus::unavailable);
                    const std::array<DeclipH10Region,2> blocked{{{channels-1,0,2,polarity},target}};
                    QVERIFY(declip_cc1_native_reference(tap,rate,blocked,1,4,0.,0.,k,contextPass,3,7*channels,2).status==CStatus::unavailable);
                    const std::array<DeclipH10Region,2> rightBlocked{{target,{channels-1,5,7,polarity}}};
                    QVERIFY(declip_cc1_native_reference(tap,rate,rightBlocked,0,4,0.,0.,k,contextPass,3,7*channels,2).status==CStatus::unavailable);
                    const std::array<DeclipH10Region,2> unordered{{target,{channels-1,0,2,polarity}}};
                    QVERIFY(declip_cc1_native_reference(tap,rate,unordered,0,1,0.,0.,k,contextPass,3,7*channels,2).status==CStatus::invalid);
                    if(channels==2){
                        const std::array<DeclipH10Region,2> cross{{{0,0,7,polarity},target}};
                        QVERIFY(declip_cc1_native_reference(tap,rate,cross,1,1,0.,0.,k,contextPass,3,7*channels,2).status==CStatus::conditional);
                        other[0]=std::numeric_limits<double>::quiet_NaN();
                    }else selected[0]=std::numeric_limits<double>::quiet_NaN();
                    QVERIFY(declip_cc1_native_reference(tap,rate,records,0,1,0.,0.,k,contextPass,3,7*channels,1).status==CStatus::invalid);
                }
            }
        }
    }
    const DeclipPrerequisiteInput all{{Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
        false,false,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass};
    constexpr std::array<Gate,3> gates{Gate::pass,Gate::fail,Gate::unknown};
    constexpr std::array<Stage,6> firstStages{Stage::source_resolution,Stage::source_global,Stage::dependency,
        Stage::freshness,Stage::configuration,Stage::carrier};
    for(std::size_t code=0;code<729;++code){
        auto input=all;
        auto digits=code;
        std::optional<std::size_t> first;
        for(std::size_t j=0;j<6;++j){
            input.preflight[j]=gates[digits%3];digits/=3;
            if(!first&&input.preflight[j]!=Gate::pass)first=j;
        }
        for(const bool neutral:{false,true}){
            input.amount_zero=neutral;
            const auto outcome=declip_cc2_prerequisites(input,strictReceipt);
            if(first){
                QVERIFY(outcome.blocked_at==firstStages[*first]);
                QVERIFY(outcome.status==(input.preflight[*first]==Gate::fail?PStatus::failed:PStatus::withheld));
            }else QVERIFY(outcome.status==(neutral?PStatus::validated_neutral:PStatus::conditional_prerequisites_met));
        }
    }
    constexpr std::array<Stage,5> laterStages{Stage::authorization,Stage::duration,Stage::policy,
        Stage::full_strict_evidence,Stage::policy_assessment};
    for(std::size_t code=0;code<243;++code){
        auto input=all;auto digits=code;
        const std::array<Gate*,5> fields{&input.authorization,&input.duration,&input.policy,
            &input.independent_evidence,&input.policy_assessment};
        std::optional<std::size_t> first;
        for(std::size_t j=0;j<fields.size();++j){
            *fields[j]=gates[digits%3];digits/=3;
            if(!first&&*fields[j]!=Gate::pass)first=j;
        }
        const auto outcome=declip_cc2_prerequisites(input,strictReceipt);
        if(first){
            QVERIFY(outcome.blocked_at==laterStages[*first]);
            QVERIFY(outcome.status==(*fields[*first]==Gate::fail?PStatus::failed:PStatus::withheld));
        }else QVERIFY(outcome.status==PStatus::conditional_prerequisites_met);
        input.valid_empty=true;
        QVERIFY(declip_cc2_prerequisites(input,{}).status==PStatus::validated_neutral);
    }
    auto absentReceipt=strictReceipt;absentReceipt.native_premises.reset();
    auto invalidAssessment=all;invalidAssessment.policy_assessment=static_cast<Gate>(99);
    const auto withheld=declip_cc2_prerequisites(invalidAssessment,absentReceipt);
    QVERIFY(withheld.status==PStatus::withheld&&withheld.blocked_at==Stage::full_strict_evidence);
    auto notForced=strictReceipt;notForced.full_strict=Strict::possible;
    QVERIFY(declip_cc2_prerequisites(all,notForced).status==PStatus::withheld);
    QVERIFY(declip_cc2_prerequisites(all,strictReceipt,&cancel).status==PStatus::invalid);
}

void ParametricEqTest::declipConditionalEvidenceReference()
{
    using namespace rgsml::dsp::internal;
    using Strict=DeclipEvidenceStrict;
    using Status=DeclipEvidenceStatus;
    using Gate=DeclipEvidenceGate;
    using Row=DeclipEvidenceSample;
    std::vector<DeclipEvidenceInterval> intervals;
    for(int lo=1;lo<=3;++lo)
        for(int hi=lo;hi<=3;++hi)
            intervals.push_back({double(lo),double(hi)});
    std::vector<Row> records;
    for(const auto latent:intervals)
        for(const auto observed:intervals)records.push_back({latent,observed});
    // Independent half-unit enumeration. Integer endpoints ensure that
    // all weak and strict feasibility cases have a half-unit witness.
    // Enumerate the actual min(t,r) law, not the CE1 interval formula.
    std::size_t comparisons=0;
    for(const auto rail:intervals)for(const auto first:records)for(const auto second:records){
        const std::array<Row,2> rows{first,second};
        std::array<bool,2> strict{},nonstrict{};
        bool feasible=false,full=false;
        int minRail=7,maxRail=0;
        for(int rr=2;rr<=6;++rr){
            const double rv=rr*.5;
            if(rv<rail.lower||rv>rail.upper)continue;
            for(int t0=2;t0<=6;++t0)for(int t1=2;t1<=6;++t1){
                const std::array<double,2> tt{t0*.5,t1*.5};
                bool valid=true;
                for(std::size_t k=0;k<2;++k){
                    const double v=std::min(tt[k],rv);
                    valid=valid&&tt[k]>=rows[k].latent.lower&&tt[k]<=rows[k].latent.upper&&
                        v>=rows[k].observed.lower&&v<=rows[k].observed.upper;
                }
                if(!valid)continue;
                feasible=true;minRail=std::min(minRail,rr);maxRail=std::max(maxRail,rr);
                full=full||(tt[0]>rv&&tt[1]>rv);
                for(std::size_t k=0;k<2;++k){
                    strict[k]=strict[k]||tt[k]>rv;
                    nonstrict[k]=nonstrict[k]||tt[k]<=rv;
                }
            }
        }
        const auto actual=declip_ce1_reference(rows,rail,2);
        if(!feasible){
            QVERIFY(actual.status==Status::inconsistent&&!actual.common_rail&&actual.samples.empty()&&!actual.full_strict);
        }else{
            QVERIFY(actual.status==Status::conditional&&actual.common_rail&&actual.samples.size()==2U);
            DcReferenceExactSum lower,upper;
            QVERIFY(lower.add(minRail*.5,1)&&upper.add(maxRail*.5,1));
            QVERIFY(actual.common_rail->first==lower.sum_units()&&actual.common_rail->second==upper.sum_units());
            for(std::size_t k=0;k<2;++k)
                QVERIFY(actual.samples[k]==(!strict[k]?Strict::excluded:nonstrict[k]?Strict::possible:Strict::forced));
            const bool allForced=!nonstrict[0]&&!nonstrict[1];
            QVERIFY(actual.full_strict==(allForced?Strict::forced:full?Strict::possible:Strict::excluded));
        }
        ++comparisons;
    }
    QCOMPARE(comparisons,std::size_t{7776});
    const std::array<Row,1> good{{{{.75,.875},{.5,.5}}}};
    std::atomic<bool> cancel{true};
    QVERIFY(declip_ce1_reference(good,{.5,.5},1,&cancel).status==Status::invalid);
    QVERIFY(declip_ce1_reference(good,{.5,.5},0).status==Status::invalid);
    QVERIFY(declip_ce1_reference(good,{.75,.5},1).status==Status::invalid);

    const DeclipEvidencePremises all{Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass};
    const std::array<double,3> radii{};
    for(const std::uint64_t rate:{44100U,48000U,88200U,96000U,176400U,192000U}){
        for(const std::size_t channels:{1U,2U}){
            for(const auto polarity:{DeclipH10Polarity::positive,DeclipH10Polarity::negative}){
                const double observed=polarity==DeclipH10Polarity::positive?.5:-.5;
                std::array<double,5> selected{0.,observed,observed,observed,0.};
                std::array<double,5> other{.1,.2,.3,.4,.5};
                const std::array<std::span<const double>,2> planes{
                    channels==1?std::span<const double>{selected}:std::span<const double>{other},
                    std::span<const double>{selected}};
                const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
                const DeclipH10Region region{channels-1,1,4,polarity};
                for(int variant=0;variant<3;++variant){
                    std::array<DeclipEvidenceInterval,3> latent{{{.75,.875},{.75,.875},{.75,.875}}};
                    if(variant==1)latent.fill({.5,.5});
                    if(variant==2)latent[1]={.5,.5};
                    const auto result=declip_ce2_native_reference(tap,rate,region,latent,radii,
                        {.5,.5},all,3,5*channels);
                    QVERIFY(result.status==Status::conditional&&result.samples.size()==3U);
                    QVERIFY(result.full_strict==(variant==0?Strict::forced:Strict::excluded));
                    QVERIFY(result.samples[0]==(variant==1?Strict::excluded:Strict::forced));
                    QVERIFY(result.samples[1]==(variant==0?Strict::forced:Strict::excluded));
                    auto missing=all;missing.binding=Gate::unknown;
                    const auto withheld=declip_ce2_native_reference(tap,rate,region,latent,radii,
                        {.5,.5},missing,3,5*channels);
                    QVERIFY(withheld.status==Status::withheld&&!withheld.common_rail&&withheld.samples.empty()&&!withheld.full_strict);
                    QVERIFY(withheld.native_premises&&withheld.native_premises->binding==Gate::unknown);
                    auto contradiction=all;contradiction.mechanism=Gate::fail;
                    const auto refused=declip_ce2_native_reference(tap,rate,region,latent,radii,{.5,.5},
                        contradiction,3,5*channels);
                    QVERIFY(refused.status==Status::withheld&&!refused.full_strict&&refused.native_premises&&
                        refused.native_premises->mechanism==Gate::fail);
                    QVERIFY(declip_ce2_native_reference(tap,rate,region,latent,radii,{.5,.5},
                        all,2,5*channels).status==Status::invalid);
                    QVERIFY(declip_ce2_native_reference(tap,rate,region,latent,radii,{.5,.5},
                        all,3,5*channels-1).status==Status::invalid);
                    QVERIFY(declip_ce2_native_reference(tap,rate,region,latent,radii,{.5,.5},
                        all,3,5*channels,&cancel).status==Status::invalid);
                }
                // Validate also the unselected channel and frames outside R.
                if(channels==2)other[0]=std::numeric_limits<double>::quiet_NaN();
                else selected[0]=std::numeric_limits<double>::quiet_NaN();
                const std::array<DeclipEvidenceInterval,3> latent{{{.75,.875},{.75,.875},{.75,.875}}};
                QVERIFY(declip_ce2_native_reference(tap,rate,region,latent,radii,
                    {.5,.5},all,3,5*channels).status==Status::invalid);
            }
        }
    }
    // A sub-ulp nonzero observation radius must not collapse to zero:
    // r may be slightly below the exact observed .5 and strict loss
    // then becomes possible even when latent is exactly .5.
    const std::array<double,1> sample{.5},tiny{std::numeric_limits<double>::denorm_min()};
    const std::array<std::span<const double>,1> mono{sample};
    const std::array<DeclipEvidenceInterval,1> touch{{{.5,.5}}};
    const DeclipH10Region singleton{0,0,1,DeclipH10Polarity::positive};
    const auto subUlpEvidence=declip_ce2_native_reference(mono,48000,singleton,touch,tiny,
        {.25,.5},all,1,1);
    QVERIFY(subUlpEvidence.status==Status::conditional&&subUlpEvidence.full_strict==Strict::possible&&subUlpEvidence.common_rail);
    DcReferenceExactSum exactLower;
    QVERIFY(exactLower.add(.5,2)&&exactLower.add(-tiny[0],2));
    QVERIFY(subUlpEvidence.common_rail->first==exactLower.sum_units());
}

void ParametricEqTest::declipHermiteGuardedStageReference()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,1> left{0.25},right{0.75};
    const auto safe=declip_hermite_stage_reference(left,right,3,2.0,2.0);
    QVERIFY(safe&&!safe->missing_endpoint&&safe->prediction_evaluated);
    QVERIFY(safe->guard&&safe->guard->peak_pass&&safe->guard->energy_pass&&safe->safe_prediction);
    const auto raw=declip_hermite_prediction_reference(left,right,3);
    QVERIFY(raw&&*raw==*safe->safe_prediction);
    const auto unsafe=declip_hermite_stage_reference(left,right,3,0.5,2.0);
    QVERIFY(unsafe&&unsafe->prediction_evaluated&&unsafe->guard&&!unsafe->guard->peak_pass);
    QVERIFY(!unsafe->safe_prediction);
    const auto missing=declip_hermite_stage_reference({},right,3,2.0,2.0);
    QVERIFY(missing&&missing->missing_endpoint&&!missing->prediction_evaluated&&!missing->guard&&!missing->safe_prediction);
    const std::array<double,3> huge{0.,0.,(std::numeric_limits<double>::max)()};
    std::feclearexcept(FE_ALL_EXCEPT);
    const auto unknown=declip_hermite_stage_reference(huge,right,3,2.0,2.0);
    QVERIFY(unknown&&!unknown->missing_endpoint&&!unknown->prediction_evaluated&&!unknown->guard&&!unknown->safe_prediction);
    QCOMPARE(std::fetestexcept(FE_OVERFLOW|FE_INVALID|FE_DIVBYZERO),0);
    std::feclearexcept(FE_ALL_EXCEPT);
    QVERIFY(!declip_hermite_stage_reference(left,right,3,-1.0,2.0));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_hermite_stage_reference(left,right,3,2.0,2.0,&cancel));
}

void ParametricEqTest::declipFullRegionScatterReference()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,8> input{-0.0,1.0,2.0,3.0,4.0,5.0,-0.0,7.0};
    const std::array<double,4> staged{20.0,30.0,-0.0,50.0};
    const DeclipReferenceInterval region{2,6},scope{3,5};
    const auto full=declip_crop_staged_region_reference(input,region,staged,scope,{0,8});
    QVERIFY(full&&full->size()==8U);
    for(std::size_t n=0;n<input.size();++n){
        const auto expected=n>=3&&n<5?staged[n-2]:input[n];
        QCOMPARE(std::bit_cast<std::uint64_t>((*full)[n]),std::bit_cast<std::uint64_t>(expected));
    }
    // Exhaust every window; clipping changes emission, never fit/staged indexing.
    for(std::size_t a=0;a<=input.size();++a)
        for(std::size_t b=a;b<=input.size();++b){
            const auto part=declip_crop_staged_region_reference(input,region,staged,scope,{a,b});
            QVERIFY(part&&part->size()==b-a);
            for(std::size_t n=a;n<b;++n)
                QCOMPARE(std::bit_cast<std::uint64_t>((*part)[n-a]),std::bit_cast<std::uint64_t>((*full)[n]));
        }
    const auto none=declip_crop_staged_region_reference(input,region,staged,{0,2},{0,8});
    QVERIFY(none&&none->size()==input.size());
    for(std::size_t n=0;n<input.size();++n)
        QCOMPARE(std::bit_cast<std::uint64_t>((*none)[n]),std::bit_cast<std::uint64_t>(input[n]));
    QVERIFY(!declip_crop_staged_region_reference(input,region,std::span<const double>(staged).first(3),scope,{0,8}));
    QVERIFY(!declip_crop_staged_region_reference(input,{5,2},staged,scope,{0,8}));
    QVERIFY(!declip_crop_staged_region_reference(input,region,staged,{0,9},{0,8}));
    auto corrupt=input;corrupt.back()=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!declip_crop_staged_region_reference(corrupt,region,staged,scope,{0,1}));
    auto bad=staged;bad.back()=std::numeric_limits<double>::infinity();
    QVERIFY(!declip_crop_staged_region_reference(input,region,bad,scope,{0,1}));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_crop_staged_region_reference(input,region,staged,scope,{0,8},&cancel));
}

void ParametricEqTest::declipFusionAndAmountReference()
{
    using namespace rgsml::dsp::internal;
    // Bounded fixture only: cos(real binary64 argument) rounded once.
    // 100-decimal-digit offline reference, no runtime libm certification.
    const auto cos64=+[](double theta) noexcept -> std::optional<double>{
        if(theta==0x1.921fb54442d18p-1)return 0x1.6a09e667f3bcdp-1;
        if(theta==0x1.921fb54442d18p+0)return 0x1.1a62633145c07p-54;
        if(theta==0x1.2d97c7f3321d2p+1)return -0x1.6a09e667f3bccp-1;
        return {};
    };
    const std::array<double,3> f{1.,2.,3.},b{10.,20.,30.};
    const auto fused=declip_fusion_reference(f,b,cos64);
    QVERIFY(fused&&fused->size()==3U);
    QVERIFY(std::abs((*fused)[0]-(31.0-29.0/std::sqrt(2.0))/2.0)<1e-14);
    QCOMPARE((*fused)[1],11.0);
    QVERIFY(std::abs((*fused)[2]-(13.0+7.0/std::sqrt(2.0))/2.0)<1e-14);
    QVERIFY(!declip_fusion_reference(f,b,nullptr));
    const auto bad=+[](double) noexcept -> std::optional<double>{return 1.1;};
    QVERIFY(!declip_fusion_reference(f,b,bad));
    const std::array<double,2> no_fixture{1.,2.};
    QVERIFY(!declip_fusion_reference(no_fixture,no_fixture,cos64));
    const std::array<double,3> original{1.,-2.,-0.0},repair{3.,2.,-0.0};
    const auto mixed=declip_positive_amount_reference(original,repair,25.0);
    QVERIFY(mixed&&mixed->size()==3U);
    QCOMPARE((*mixed)[0],1.5);
    QCOMPARE((*mixed)[1],-1.0);
    QVERIFY(std::signbit((*mixed)[2]));
    const std::array<double,1> positive{1.0},negative_zero{-0.0};
    const auto full=declip_positive_amount_reference(positive,negative_zero,100.0);
    QVERIFY(full&&(*full)[0]==0.0&&!std::signbit((*full)[0]));
    QVERIFY(!declip_positive_amount_reference(original,repair,0.0));
    QVERIFY(!declip_positive_amount_reference(original,repair,101.0));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_fusion_reference(f,b,cos64,&cancel));
    QVERIFY(!declip_positive_amount_reference(original,repair,25.0,&cancel));
}

void ParametricEqTest::declipHermiteFullRegionReference()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,3> left{0.0,0.0625,0.3125};
    const std::array<double,3> right{0.75,0.75,0.75};
    for(std::size_t count:{1U,2U,3U}){
        const auto l=std::span<const double>(left).last(count);
        const auto h=declip_hermite_prediction_reference(l,right,3);
        QVERIFY(h&&h->size()==3U);
        const double slope=count==1?0.0:count==2?0.25:0.34375;
        // Exact dyadic u, independently evaluated polynomial.
        for(std::size_t j=0;j<3;++j){
            const double u=static_cast<double>(j+1)/4.0;
            const double expected=0.3125+(0.75-0.3125)*(3*u*u-2*u*u*u)
                +4*slope*u*(1-u)*(1-u);
            QCOMPARE((*h)[j],expected);
        }
    }
    const std::array<double,2> l{0.125,0.25},r{0.75,0.875};
    const auto h=declip_hermite_prediction_reference(l,r,2);
    QVERIFY(h&&h->size()==2U);
    QVERIFY(std::abs((*h)[0]-11.0/27.0)<1e-14);
    QVERIFY(std::abs((*h)[1]-16.0/27.0)<1e-14);
    QVERIFY(!declip_hermite_prediction_reference({},r,2));
    QVERIFY(!declip_hermite_prediction_reference(l,r,0));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_hermite_prediction_reference(l,r,2,&cancel));
    const std::array<double,3> huge{0.,0.,(std::numeric_limits<double>::max)()};
    std::feclearexcept(FE_ALL_EXCEPT);
    QVERIFY(!declip_hermite_prediction_reference(huge,r,2));
    QCOMPARE(std::fetestexcept(FE_OVERFLOW|FE_INVALID|FE_DIVBYZERO),0);
    std::feclearexcept(FE_ALL_EXCEPT);
}

void ParametricEqTest::declipRawPredictionGuards()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,2> raw{0.125,0.375};
    const std::array<double,1> pred{0.625};
    const auto g=declip_lpc_raw_guard_reference(raw,pred,2.0,4.0);
    QVERIFY(g&&g->peak_pass&&!g->energy_pass);
    QCOMPARE(g->context_mean_square,5.0/64.0);
    QCOMPARE(g->prediction_mean_square,25.0/64.0);
    QCOMPARE(g->energy_bound,20.0/64.0);
    const std::array<double,3> repeated{0.625,0.625,0.625};
    const auto repeat=declip_lpc_raw_guard_reference(raw,repeated,2.0,4.0);
    QVERIFY(repeat&&repeat->prediction_mean_square==g->prediction_mean_square&&!repeat->energy_pass);
    const auto equal=declip_lpc_raw_guard_reference(raw,raw,1.0,1.0);
    QVERIFY(equal&&equal->peak_pass&&equal->energy_pass);
    const std::array<double,1> zero{-0.0},one{1.0};
    const auto neutral=declip_lpc_raw_guard_reference(zero,zero,1.0,1.0);
    const auto nonzero=declip_lpc_raw_guard_reference(zero,one,1.0,1.0);
    QVERIFY(neutral&&neutral->peak_pass&&neutral->energy_pass);
    QVERIFY(nonzero&&!nonzero->peak_pass&&!nonzero->energy_pass);
    const std::array<double,2> right{0.5,-0.5};
    const auto hermite=declip_hermite_raw_guard_reference(raw,right,pred,2.0,4.0);
    QVERIFY(hermite&&hermite->peak_pass&&hermite->energy_pass);
    QCOMPARE(hermite->context_peak,0.5);
    QCOMPARE(hermite->context_mean_square,21.0/128.0);
    QVERIFY(!declip_hermite_raw_guard_reference(raw,{},pred,2.0,4.0));
    QVERIFY(!declip_lpc_raw_guard_reference(raw,{},2.0,4.0));
    QVERIFY(!declip_lpc_raw_guard_reference(raw,pred,-1.0,4.0));
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_lpc_raw_guard_reference(raw,pred,2.0,4.0,&cancel));
    const std::array<double,1> huge{(std::numeric_limits<double>::max)()};
    std::feclearexcept(FE_ALL_EXCEPT);
    QVERIFY(!declip_lpc_raw_guard_reference(raw,huge,2.0,4.0));
    const std::array<double,1> two{2.0};
    QVERIFY(!declip_lpc_raw_guard_reference(two,pred,(std::numeric_limits<double>::max)(),1.0));
    QCOMPARE(std::fetestexcept(FE_OVERFLOW|FE_INVALID|FE_DIVBYZERO),0);
    std::feclearexcept(FE_ALL_EXCEPT);
}

void ParametricEqTest::declipBurgCommonWindowReference()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,4> y{1.,-1.,1.,-1.};
    const auto model=declip_burg_centered_reference(y,2,1.0,1.0);
    QVERIFY(model&&model->coefficients.size()==3U&&model->reflections.size()==2U);
    QVERIFY(std::abs(model->reflections[0]-6.0/7.0)<1e-14);
    QVERIFY(std::abs(model->reflections[1]+4.0/53.0)<1e-14);
    QVERIFY(std::abs(model->coefficients[1]-42.0/53.0)<1e-14);
    QVERIFY(std::abs(model->coefficients[2]+4.0/53.0)<1e-14);
    QVERIFY(!declip_burg_centered_reference(y,2,1.0,6.0/7.0));
    const std::array<double,2> raw{0.125,0.375};
    const auto side=declip_burg_side_reference(raw,1,2,0.25,0.015625,1.0,false);
    QVERIFY(side&&side->mean==0.25&&side->lambda==0.0078125);
    const auto reversed=declip_burg_side_reference(raw,1,2,0.25,0.015625,1.0,true);
    QVERIFY(reversed&&reversed->mean==side->mean&&reversed->lambda==side->lambda);
    const auto prediction=declip_burg_predict_reference(raw,*side,3);
    QVERIFY(prediction&&prediction->size()==3U);
    QCOMPARE((*prediction)[0],side->mean-side->coefficients[1]*(raw.back()-side->mean));
    QVERIFY(!declip_burg_side_reference(raw,1,3,0.25,0.015625,1.0,false));
    QVERIFY(!declip_burg_side_reference(raw,1,2,0.25,0.016,1.0,false));
    const std::array<double,4> constant{0.125,0.125,0.125,0.125};
    QVERIFY(!declip_burg_side_reference(constant,1,2,0.25,0.015625,1.0,false));
    const std::array<double,2> huge{(std::numeric_limits<double>::max)(),(std::numeric_limits<double>::max)()};
    std::feclearexcept(FE_ALL_EXCEPT);
    QVERIFY(!declip_burg_side_reference(huge,1,2,0.25,0.015625,1.0,false));
    QCOMPARE(std::fetestexcept(FE_OVERFLOW|FE_INVALID|FE_DIVBYZERO),0);
    std::feclearexcept(FE_ALL_EXCEPT);
    std::atomic<bool> cancel{true};
    QVERIFY(!declip_burg_centered_reference(y,2,1.0,1.0,&cancel));
}

void ParametricEqTest::declipCheckedRnPreventiveArithmetic()
{
    using namespace rgsml::dsp::internal;
    QVERIFY(declip_reference_rn_environment());
    const double hi=(std::numeric_limits<double>::max)();
    const double tiny=std::numeric_limits<double>::denorm_min();
    const auto flags=FE_OVERFLOW|FE_INVALID|FE_DIVBYZERO;
    std::feclearexcept(FE_ALL_EXCEPT);
    const auto add=declip_checked_add(hi,0x1p969);
    QVERIFY(add&&*add==hi);
    QVERIFY(!declip_checked_add(hi,0x1p970));
    QVERIFY(!declip_checked_add(-hi,-hi));
    QVERIFY(!declip_checked_sub(hi,-hi));
    QVERIFY(!declip_checked_mul(hi,2.0));
    QVERIFY(!declip_checked_div(hi,0.5));
    QVERIFY(!declip_checked_div(0.0,0.0));
    QVERIFY(!declip_checked_div(1.0,-0.0));
    QVERIFY(!declip_checked_mul(1.0,std::numeric_limits<double>::infinity()));
    const auto keep=declip_checked_mul(hi,1.0);
    QVERIFY(keep&&*keep==hi);
    const auto gradual=declip_checked_mul(tiny,1.0);
    QVERIFY(gradual&&*gradual==tiny);
    const auto z=declip_checked_mul(-0.0,1.0);
    QVERIFY(z&&std::signbit(*z));
    const auto q=declip_checked_div(1.0,3.0);
    QVERIFY(q&&*q==1.0/3.0);
    QCOMPARE(std::fetestexcept(flags),0);
    std::feclearexcept(FE_ALL_EXCEPT);
}

void ParametricEqTest::impulseReferenceSelectedOnlyReconstruction()
{
    using namespace rgsml::dsp::internal;
    const auto equal=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    const std::array<ImpulseReferenceRecord,3> records{{{0,16,17},{0,18,19},{0,35,36}}};
    const std::array<ImpulseReferenceDomain,1> domains{{{0,0,64}}};
    const std::array<std::uint8_t,3> selected{1,0,1},empty{0,0,0};
    ImpulseReferenceParameters params{2,12,2,4,8,1e-4,1e-10,128,10000,false};
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.}){
        std::vector<double> left(64),right(64,-0.0);
        for(std::size_t i=0;i<left.size();++i)left[i]=0.2*std::cos(0.27*static_cast<double>(i));
        const auto clean=left;
        left[16]=10.;left[18]=-9.;left[35]=8.;left[0]=-0.0;
        const std::array<std::span<const double>,2> input{left,right};
        const auto full=impulse_reference_crop(input,fs,records,domains,selected,params,0,64);
        const auto crop=impulse_reference_crop(input,fs,records,domains,selected,params,12,40);
        const auto neutral=impulse_reference_crop(input,fs,records,domains,empty,params,0,64);
        QVERIFY(full&&crop&&neutral);
        for(std::size_t i=0;i<64;++i){
            QVERIFY(equal((*full)[1][i],right[i]));
            QVERIFY(equal((*neutral)[0][i],left[i]));
            if(i!=16&&i!=35)QVERIFY(equal((*full)[0][i],left[i]));
            if(i>=12&&i<40)QVERIFY(equal((*crop)[0][i-12],(*full)[0][i]));
        }
        QVERIFY(std::abs((*full)[0][16]-clean[16])<0.03);
        QVERIFY(std::abs((*full)[0][35]-clean[35])<0.03);
        // No known masked amplitude may influence the fit or RHS.
        left[16]=-20.;left[18]=30.;left[35]=-40.;
        const auto changed=impulse_reference_crop(input,fs,records,domains,selected,params,0,64);
        QVERIFY(changed&&equal((*changed)[0][16],(*full)[0][16])&&equal((*changed)[0][35],(*full)[0][35]));
        QVERIFY(equal((*changed)[0][18],30.));
        auto single=params;single.singleton_record=true;
        QVERIFY(!impulse_reference_crop(input,fs,records,domains,selected,single,0,64));
        auto limited=params;limited.matrix_element_cap=1;
        QVERIFY(!impulse_reference_crop(input,fs,records,domains,selected,limited,0,64));
        left.back()=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!impulse_reference_crop(input,fs,records,domains,empty,params,0,1));
    }
}

void ParametricEqTest::impulseReferenceLeastSquares()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,8> a{1.,2.,3.,1.,-1.,2.,2.,-1.};
    const std::array<double,4> b{0.,5.,-4.,5.}; // exact A*[2,-1]
    const auto fit=impulse_reference_least_squares(a,4,2,b,1e-10,64);
    QVERIFY(fit);
    QVERIFY(std::abs((*fit)[0]-2.)<1e-12);
    QVERIFY(std::abs((*fit)[1]+1.)<1e-12);
    const auto again=impulse_reference_least_squares(a,4,2,b,1e-10,64);
    QVERIFY(again&&*again==*fit);
    const std::array<double,6> duplicate{1.,1.,2.,2.,3.,3.};
    const std::array<double,3> rhs{1.,2.,3.};
    QVERIFY(!impulse_reference_least_squares(duplicate,3,2,rhs,1e-10,64));
    const std::array<double,4> diagonal{1.,0.,0.,1e-6};
    const std::array<double,2> target{1.,1e-6};
    QVERIFY(!impulse_reference_least_squares(diagonal,2,2,target,1e-5,64));
    const auto small_case=impulse_reference_least_squares(diagonal,2,2,target,1e-7,64);
    QVERIFY(small_case&&std::abs((*small_case)[0]-1.)<1e-12&&std::abs((*small_case)[1]-1.)<1e-12);
    QVERIFY(!impulse_reference_least_squares(a,4,2,b,1e-10,1));
    QVERIFY(!impulse_reference_least_squares(a,4,2,b,0.,64));
    auto invalid=a;invalid[0]=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!impulse_reference_least_squares(invalid,4,2,b,1e-10,64));
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_reference_least_squares(a,4,2,b,1e-10,64,&cancel));
}

void ParametricEqTest::noiseReferenceFullTapAndProfile()
{
    using namespace rgsml::dsp::internal;
    const auto equal=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.}){
        for(std::int64_t window:{4,8,12,20}){
            std::vector<double> left(37),right(37);
            for(std::size_t n=0;n<left.size();++n){
                left[n]=0.25*std::cos(static_cast<double>(n)*0.4);
                right[n]=left[n]*0.5;
            }
            left[0]=-0.0;right[0]=-0.0;
            const std::array<std::span<const double>,2> stereo{left,right};
            const std::array<std::span<const double>,1> mono{left};
            const std::array<std::int64_t,2> starts{0,window/4};
            const auto profile=noise_reference_profile(stereo,fs,window,0,37,starts,20);
            const auto mp=noise_reference_profile(mono,fs,window,0,37,starts,20);
            QVERIFY(profile&&mp);
            for(std::size_t k=0;k<profile->size();++k)
                QVERIFY(std::abs((*profile)[k]-1.25*(*mp)[k])<1e-12);
            const std::vector<double> saturated(profile->size(),1000.0),zero(profile->size(),0.0);
            for(const auto& band:{std::optional<NoiseReferenceBand>{},std::optional<NoiseReferenceBand>{{4000.,8000.}}}){
                const auto full=noise_reference_crop(stereo,fs,window,saturated,0.5,band,0,37,20);
                const auto crop=noise_reference_crop(stereo,fs,window,saturated,0.5,band,3,33,20);
                const auto neutral=noise_reference_crop(stereo,fs,window,zero,0.0,band,0,37,20);
                QVERIFY(full&&crop&&neutral);
                for(std::size_t ch=0;ch<2;++ch)for(std::size_t n=0;n<37;++n){
                    QVERIFY(equal((*neutral)[ch][n],stereo[ch][n]));
                    if(!band)QVERIFY(std::abs((*full)[ch][n]-0.5*stereo[ch][n])<1e-13);
                    if(n>=3&&n<33)QVERIFY(equal((*crop)[ch][n-3],(*full)[ch][n]));
                }
            }
            const auto shortInput=std::array<std::span<const double>,1>{std::span<const double>{left}.first(1)};
            QVERIFY(noise_reference_crop(shortInput,fs,window,saturated,0.5,std::nullopt,0,1,20));
            QVERIFY(!noise_reference_crop(stereo,fs,window,saturated,1.0,std::nullopt,0,37,window-1));
            const std::array<std::int64_t,2> duplicate{0,0};
            QVERIFY(!noise_reference_profile(stereo,fs,window,0,37,duplicate,20));
            left.back()=std::numeric_limits<double>::quiet_NaN();
            QVERIFY(!noise_reference_crop(stereo,fs,window,zero,1.0,std::nullopt,0,1,20));
        }
    }
    const std::array<double,1> x{0.125};
    const std::array<std::span<const double>,1> input{x};
    const std::array<double,3> profile{1.,1.,1.};
    std::atomic<bool> cancel{true};
    QVERIFY(!noise_reference_crop(input,48000.,4,profile,0.0,std::nullopt,0,1,4,&cancel));
}

void ParametricEqTest::noiseReferenceCanonicalGrid()
{
    using namespace rgsml::dsp::internal;
    for(std::int64_t window:{4,8,12,16,20,32})for(std::int64_t tap=1;tap<=41;++tap){
        const auto grid=NoiseReferenceGrid::create(tap,window);
        QVERIFY(grid);
        QCOMPARE(grid->hop(),window/4);
        QCOMPARE(grid->first_index(),std::int64_t{-3});
        for(std::int64_t n=0;n<tap;++n){
            std::int64_t count=0;
            double norm=0.0;
            for(auto j=grid->first_index();j<=grid->last_index();++j){
                const auto f=grid->frame(j);
                QVERIFY(f&&f->read_begin>=0&&f->read_end<=tap);
                if(n>=f->read_begin&&n<f->read_end){
                    ++count;
                    const auto m=n-f->start;
                    const double win=(1.0-std::cos(2.0*std::numbers::pi*
                        static_cast<double>(m)/static_cast<double>(window)))/2.0;
                    norm+=win*win;
                }
            }
            QCOMPARE(count,std::int64_t{4});
            QVERIFY(std::abs(norm-1.5)<1e-14);
        }
        QVERIFY(!grid->frame(-4));
        QVERIFY(!grid->frame(grid->last_index()+1));
    }
    const auto grid=NoiseReferenceGrid::create(64,12);
    QVERIFY(grid);
    const std::array<std::int64_t,3> valid{3,6,12};
    QVERIFY(grid->profile_support_valid(3,24,valid));
    const std::array<std::int64_t,2> duplicate{3,3},noncanonical{4,6},partial{3,15},padding{-3,0};
    QVERIFY(!grid->profile_support_valid(3,24,duplicate));
    QVERIFY(!grid->profile_support_valid(3,24,noncanonical));
    QVERIFY(!grid->profile_support_valid(3,24,partial));
    QVERIFY(!grid->profile_support_valid(0,24,padding));
    QVERIFY(!grid->profile_support_valid(0,24,{}));
    QVERIFY(!NoiseReferenceGrid::create(0,4));
    QVERIFY(!NoiseReferenceGrid::create(64,6));
    QVERIFY(!NoiseReferenceGrid::create((std::numeric_limits<std::int64_t>::max)(),4));
}

void ParametricEqTest::dehumRobustIntervalReference()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,2> x{1.0,0.0},y{0.0,0.0},h{1.0,0.0};
    const auto b=dehum_robust_interval(x,y,h,0.25);
    QVERIFY(b&&b->lower<=-1.5&&b->upper>=-0.5&&b->upper<0.0);
    const auto zero=dehum_robust_interval(x,x,h,100.0);
    QVERIFY(zero&&zero->lower==0.0&&zero->upper==0.0);
    const auto uncertain=dehum_robust_interval(x,y,h,1.0);
    QVERIFY(uncertain&&uncertain->lower<=-3.0&&uncertain->upper>=1.0);
    const std::array<double,2> signedZero{-0.0,0.0};
    const auto z=dehum_robust_interval(signedZero,y,h,1.0);
    QVERIFY(z&&z->lower==0.0&&z->upper==0.0);
    QVERIFY(!dehum_robust_interval(x,y,h,-0.1));
    QVERIFY(!dehum_robust_interval(x,y,h,std::numeric_limits<double>::infinity()));
    auto bad=h;bad[1]=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!dehum_robust_interval(x,y,bad,0.0));
    const std::array<double,2> extreme{(std::numeric_limits<double>::max)(),0.0};
    QVERIFY(!dehum_robust_interval(extreme,y,h,0.0));
    // Dyadic exact arithmetic witnesses in a small range, independently
    // evaluate all allowed endpoint disturbances on one coordinate.
    for(double a:{-2.,-0.5,0.,0.5,2.})for(double v:{-1.,-0.25,0.,0.25,1.})
        for(double estimate:{-1.,0.,1.})for(double r:{0.,0.25,1.}){
            const std::array<double,1> xx{a},yy{v},hh{estimate};
            const auto actual=dehum_robust_interval(xx,yy,hh,r);
            QVERIFY(actual);
            const auto delta=v-a;
            for(double trueHum:{estimate-r,estimate+r}){
                const auto exact=delta*delta+2.0*trueHum*delta;
                QVERIFY(actual->lower<=exact&&actual->upper>=exact);
            }
        }
}

















void ParametricEqTest::dehumHE1BoundedMultiSupportScan()
{
    using namespace rgsml::analysis::internal;
    const std::array<double,8> l{0.,.1,.2,.3,-.4,.2,.1,0.};
    const std::array<double,8> r{.3,-.2,0.,.1,.2,.5,.1,-.2};
    const std::array<std::span<const double>,2> stereo{l,r};
    const std::array<double,3> f{49.125,50.,50.875};
    const std::array<DehumHE1Support,2> supports{{{2,6},{0,3}}};
    const auto scan=dehum_he1_scan(stereo,supports,44100,f,42);
    QVERIFY(scan&&scan->terms==42U&&scan->series.size()==4U);
    for(std::size_t i=0;i<4;++i){
        const auto s=i/2,c=i%2;
        const auto& row=scan->series[i];
        QCOMPARE(row.support_ordinal,s);
        QCOMPARE(row.channel,c);
        const auto expected=dehum_he1_projection(stereo[c],supports[s].begin,supports[s].end,
            44100,f,42);
        QVERIFY(expected&&row.amplitudes==*expected);
    }
    QVERIFY(!dehum_he1_scan(stereo,supports,44100,f,41));
    auto duplicate=supports;duplicate[1]=duplicate[0];
    QVERIFY(!dehum_he1_scan(stereo,duplicate,44100,f,42));
    auto invalid=r;invalid[7]=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,2> bad{l,invalid};
    QVERIFY(!dehum_he1_scan(bad,supports,44100,f,42));
    const std::array<std::span<const double>,2> uneven{l,std::span<const double>(r).first(7)};
    QVERIFY(!dehum_he1_scan(uneven,supports,44100,f,42));
    const std::array<std::span<const double>,1> mono{l};
    const auto one=dehum_he1_scan(mono,supports,44100,f,21);
    QVERIFY(one&&one->terms==21U&&one->series.size()==2U);
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_he1_scan(stereo,supports,44100,f,42,&cancel));
}

void ParametricEqTest::dehumHE1RecoveredProjection()
{
    using rgsml::analysis::internal::dehum_he1_projection;
    const std::array<double,3> f{49.125,50.,50.875};
    for(const auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL}){
        const std::size_t n=static_cast<std::size_t>(fs/20);
        std::vector<double> x(n+4,0.);
        for(std::size_t j=0;j<n;++j)
            x[j+2]=.04*std::sin(2.*std::numbers::pi*50.*static_cast<double>(j)/static_cast<double>(fs))
                   +.015*std::cos(2.*std::numbers::pi*87.3*static_cast<double>(j)/static_cast<double>(fs));
        const auto result=dehum_he1_projection(x,2,n+2,fs,f,n*f.size());
        QVERIFY(result&&result->size()==f.size());
        // Independent nominal complex-sum oracle, sin^2 periodic Hann,
        // unscaled input and negative exponent, not the historic loop.
        for(std::size_t k=0;k<f.size();++k){
            std::complex<double> sum{};
            double ws=0.;
            for(std::size_t j=0;j<n;++j){
                const auto i=static_cast<double>(j);
                const double s=std::sin(std::numbers::pi*i/static_cast<double>(n));
                const double window=s*s;
                ws+=window;
                sum+=window*x[j+2]*std::polar(1.,-2.*std::numbers::pi*f[k]*i/static_cast<double>(fs));
            }
            const auto expected=2.*std::abs(sum)/ws;
            QVERIFY(std::abs((*result)[k]-expected)<=2e-14);
        }
        QVERIFY(!dehum_he1_projection(x,2,n+2,fs,f,n*f.size()-1));
        x[0]=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!dehum_he1_projection(x,2,n+2,fs,f,n*f.size()));
    }
    const std::array<double,4> silent{};
    const auto zero=dehum_he1_projection(silent,0,4,44100,f,12);
    QVERIFY((zero&&*zero==std::vector<double>{0.,0.,0.}));
    QVERIFY(!dehum_he1_projection(silent,0,4,32000,f,12));
    auto bad=f;bad[2]=bad[1];
    QVERIFY(!dehum_he1_projection(silent,0,4,44100,bad,12));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_he1_projection(silent,0,4,44100,f,12,&cancel));
}














void ParametricEqTest::dehumReferenceStrictBenefit()
{
    using namespace rgsml::dsp::internal;
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    const std::array<double,1> x{1.},y{0.},h{1.},clean{0.};
    const auto check=[&](std::span<const double> a,std::span<const double> b,
        std::span<const double> hum,double r,bool delta_present,bool strict){
        const auto out=dehum_reference_strict_benefit(a,b,hum,r,a.size(),true);
        QVERIFY(out);
        QCOMPARE(out->nonzero_delta,delta_present);
        QCOMPARE(out->strictly_negative_upper,strict);
    };
    check(x,y,h,0.,true,true);
    check(x,y,h,std::nextafter(.5,0.),true,true);
    check(x,y,h,.5,true,false);
    check(x,y,h,std::nextafter(.5,1.),true,false);
    check(x,y,clean,0.,true,false);
    check(x,x,h,huge,false,false);
    const std::array<double,1> small_case{tiny},big{huge},opposite{-huge};
    check(small_case,y,small_case,0.,true,true);
    check(small_case,y,small_case,tiny,true,false);
    check(big,opposite,big,0.,true,false);
    check(big,y,big,huge*.25,true,true);
    check(big,y,big,huge*.5,true,false);
    const std::array<double,2> xx{1.,-1.},yy{0.,0.},hh{1.,-1.};
    check(xx,yy,hh,.5,true,true);
    check(xx,yy,hh,1.,true,false);
    const auto projection=[](std::span<const double> a,std::span<const double> b,
        std::span<const double> hum,double r,std::optional<std::uint64_t> expected){
        const auto out=dehum_reference_strict_benefit(a,b,hum,r,a.size(),true,nullptr,true);
        QVERIFY(out);
        QCOMPARE(out->finite_negative_upper.has_value(),expected.has_value());
        if(expected)QCOMPARE(std::bit_cast<std::uint64_t>(*out->finite_negative_upper),*expected);
    };
    projection(x,y,h,0.,0xbff0000000000000ULL);
    projection(x,y,h,.25,0xbfe0000000000000ULL);
    projection(x,y,h,.5,{});
    projection(x,y,h,std::nextafter(.5,0.),0xbca0000000000000ULL);
    projection(xx,yy,hh,.5,0xbfe2bec333018866ULL);
    projection(small_case,y,small_case,0.,{});
    projection(big,y,big,0.,0xffefffffffffffffULL);
    projection(x,x,h,0.,{});
    projection(x,y,clean,0.,{});
    QVERIFY(!dehum_reference_strict_benefit(x,y,h,0.,1,true)->finite_negative_upper);
    const auto general=[](std::span<const double> a,std::span<const double> b,
        std::span<const double> hum,double r,std::optional<double> expected){
        const auto out=dehum_reference_strict_benefit(a,b,hum,r,a.size(),true,nullptr,true);
        QVERIFY(out);
        QCOMPARE(out->finite_upper.has_value(),expected.has_value());
        if(expected)QCOMPARE(std::bit_cast<std::uint64_t>(*out->finite_upper),
            std::bit_cast<std::uint64_t>(*expected));
    };
    general(x,y,h,0.,-1.);
    general(x,y,h,.5,0.);
    general(x,y,h,.75,.5);
    general(x,y,clean,.5,2.);
    general(x,x,h,huge,0.);
    general(small_case,y,small_case,0.,0.);
    general(small_case,y,clean,0.,tiny);
    general(big,y,clean,0.,{});
    const std::array<std::span<const double>,2> px{x,x},py{y,y},ph{h,h};
    const auto planar=dehum_reference_strict_benefit_planar(px,py,ph,.5,2,true,nullptr,true);
    QVERIFY(planar&&planar->finite_upper&&planar->strictly_negative_upper);
    QCOMPARE(std::bit_cast<std::uint64_t>(*planar->finite_upper),std::uint64_t{0xbfe2bec333018866ULL});
    QVERIFY(!dehum_reference_strict_benefit_planar(px,py,ph,.5,1,true));
    const std::array<std::span<const double>,2> ragged{x,xx};
    QVERIFY(!dehum_reference_strict_benefit_planar(px,py,ragged,.5,2,true));
    // Opposite signed cross terms exactly cancel.
    const std::array<double,2> mixed{1.,1.};
    check(xx,yy,mixed,0.,true,false);
    QVERIFY(!dehum_reference_strict_benefit(x,y,h,0.,1,false));
    QVERIFY(!dehum_reference_strict_benefit(x,y,h,0.,0,true));
    QVERIFY(!dehum_reference_strict_benefit(x,y,h,-tiny,1,true));
    QVERIFY(!dehum_reference_strict_benefit(x,y,hh,0.,1,true));
    const std::array<double,1> invalid{std::numeric_limits<double>::quiet_NaN()};
    QVERIFY(!dehum_reference_strict_benefit(x,y,invalid,0.,1,true));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_strict_benefit(x,y,h,0.,1,true,&cancel));
}

void ParametricEqTest::dehumReferenceTransferBound()
{
    using namespace rgsml::dsp::internal;
    using namespace dehum_impact_exact_detail;
    const DehumReferenceTransferPremises all{true,true,true,true,true};
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    const auto check=[&](double k,double rho,double eta,double expected){
        const auto out=dehum_reference_transfer_bound(k,rho,eta,all);
        QVERIFY(out&&out->finite_upper);
        QCOMPARE(std::bit_cast<std::uint64_t>(*out->finite_upper),
            std::bit_cast<std::uint64_t>(expected));
        const auto cap=mean_square_bound(expected,1);
        QVERIFY(cap&&compare(out->exact_units,*cap)<=0);
        if(expected>0.){
            const auto prior=mean_square_bound(std::nextafter(expected,0.),1);
            QVERIFY(prior&&compare(out->exact_units,*prior)>0);
        }
    };
    check(.5,.25,.125,.25);
    check(0.,huge,-0.,0.);
    check(tiny,tiny,0.,tiny);
    check(.5,tiny,0.,tiny);
    check(1.,1.,tiny,std::nextafter(1.,2.));
    check(1.,huge,0.,huge);
    check(.5,huge,0.,huge*.5);
    check(1.,std::nextafter((std::numeric_limits<double>::min)(),0.),
        tiny,(std::numeric_limits<double>::min)());
    const auto overflow=dehum_reference_transfer_bound(1.,huge,tiny,all);
    QVERIFY(overflow&&!overflow->finite_upper);
    const auto huge_product=dehum_reference_transfer_bound(huge,huge,huge,all);
    QVERIFY(huge_product&&!huge_product->finite_upper);
    for(unsigned mask=0;mask<32U;++mask){
        const DehumReferenceTransferPremises p{(mask&1U)!=0,(mask&2U)!=0,
            (mask&4U)!=0,(mask&8U)!=0,(mask&16U)!=0};
        QCOMPARE(dehum_reference_transfer_bound(1.,1.,0.,p).has_value(),mask==31U);
    }
    for(double invalid:{-tiny,std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()}){
        QVERIFY(!dehum_reference_transfer_bound(invalid,1.,0.,all));
        QVERIFY(!dehum_reference_transfer_bound(1.,invalid,0.,all));
        QVERIFY(!dehum_reference_transfer_bound(1.,1.,invalid,all));
    }
}

void ParametricEqTest::dehumReferenceReviewRoutes()
{
    using namespace rgsml::dsp::internal;
    using R=DehumReferenceReviewRoute;
    using S=DehumReferenceReviewState;
    DehumReferenceReviewPremises base{};
    base.complete=base.current=base.exact_binding=base.candidate_present=true;
    base.private_render_verified=base.review_authorized=true;
    base.independent_risk_policy=base.risk_admissible=true;
    base.technical=base.spectral=base.local=true;
    base.certified_selector_winner=base.independent_causal_evidence=true;
    base.certified_upper=-.125;
    base.exact_human_intent=base.independent_impact_policy=true;
    base.impact=true;
    for(auto route:{R::certified,R::explicit_intent}){
        for(unsigned mask=0;mask<32U;++mask){
            auto p=base;
            p.complete=(mask&1U)!=0;
            p.current=(mask&2U)!=0;
            p.exact_binding=(mask&4U)!=0;
            p.cancelled=(mask&8U)!=0;
            p.candidate_present=(mask&16U)!=0;
            const auto expected=(mask&15U)!=7U?S::withhold:
                p.candidate_present?S::review_required:S::no_candidate;
            QVERIFY(classify_dehum_reference_review(route,p)==expected);
        }
        for(unsigned mask=0;mask<32U;++mask){
            auto p=base;
            p.private_render_verified=(mask&1U)!=0;
            p.review_authorized=(mask&2U)!=0;
            p.independent_risk_policy=(mask&4U)!=0;
            p.risk_admissible=(mask&8U)!=0;
            p.contrary_evidence=(mask&16U)!=0;
            QVERIFY(classify_dehum_reference_review(route,p)==
                (mask==15U?S::review_required:S::abstain));
        }
        const std::array<std::optional<bool>,3> vals{std::nullopt,false,true};
        for(auto tech:vals)for(auto spec:vals)for(auto loc:vals){
            auto p=base;p.technical=tech;p.spectral=spec;p.local=loc;
            const auto expected=tech==true&&spec==true&&loc==true?
                S::review_required:S::abstain;
            QVERIFY(classify_dehum_reference_review(route,p)==expected);
        }
    }
    auto p=base;p.certified_upper.reset();
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::abstain);
    QVERIFY(classify_dehum_reference_review(R::explicit_intent,p)==S::review_required);
    p.certified_upper=0.;
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::abstain);
    p.certified_upper=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::abstain);
    p=base;p.independent_causal_evidence=false;
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::abstain);
    p=base;p.certified_selector_winner=false;
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::abstain);
    p=base;p.exact_human_intent=false;
    QVERIFY(classify_dehum_reference_review(R::explicit_intent,p)==S::abstain);
    QVERIFY(classify_dehum_reference_review(R::certified,p)==S::review_required);
    p=base;p.independent_impact_policy=false;
    QVERIFY(classify_dehum_reference_review(R::explicit_intent,p)==S::abstain);
    p=base;p.impact.reset();
    QVERIFY(classify_dehum_reference_review(R::explicit_intent,p)==S::abstain);
    p.impact=false;
    QVERIFY(classify_dehum_reference_review(R::explicit_intent,p)==S::abstain);
}

void ParametricEqTest::dehumReferenceCommonGainAudition()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,5> left{-0.,2.,-2.,.25,.5},right{.5,-.5,0.,-.25,0.};
    const std::array<double,5> fixed{-0.,1.5,-1.5,.25,.5};
    const std::array<std::span<const double>,2> x{left,right},y{fixed,right};
    for(auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL}){
        const auto out=dehum_reference_audition(x,y,fs,1,3,1,1,.5,true,20);
        QVERIFY(out&&out->begin==0U&&out->end==4U&&out->native_rate==fs);
        QCOMPARE(out->common_gain,.5);
        QCOMPARE(out->a.size(),std::size_t{2});
        QCOMPARE(out->b.size(),std::size_t{2});
        for(std::size_t c=0;c<2;++c)
            for(std::size_t i=0;i<4;++i){
                QCOMPARE(std::bit_cast<std::uint64_t>(out->a[c][i]),std::bit_cast<std::uint64_t>(x[c][i]));
                QCOMPARE(std::bit_cast<std::uint64_t>(out->b[c][i]),std::bit_cast<std::uint64_t>(y[c][i]));
            }
    }
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,1.,true,20));
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,.5,false,20));
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,.5,true,19));
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,0.,true,20));
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,1.01,true,20));
    const auto all=dehum_reference_audition(x,y,44100,1,3,
        (std::numeric_limits<std::size_t>::max)(),(std::numeric_limits<std::size_t>::max)(),.5,true,20);
    QVERIFY(all&&all->begin==0U&&all->end==5U);
    // Exact product exceeds one but would round to one in binary64.
    const std::array<double,1> over{std::nextafter(1.,2.)};
    const std::array<std::span<const double>,1> z{over};
    QVERIFY(!dehum_reference_audition(z,z,44100,0,1,0,0,std::nextafter(1.,0.),true,2));
    auto damaged=fixed;damaged.back()=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,2> bad{damaged,right};
    QVERIFY(!dehum_reference_audition(x,bad,44100,1,3,1,1,.5,true,20));
    // Monitoring-only projection of the represented sample/gain pair.
    using dehum_audition_detail::project_sample;
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto sign=std::uint64_t{1}<<63;
    const auto verify=[](double sample,double gain,std::uint64_t expected){
        const auto v=project_sample(sample,gain);
        QVERIFY(v.has_value());
        QCOMPARE(std::bit_cast<std::uint64_t>(*v),expected);
    };
    verify(2.,.5,0x3ff0000000000000ULL);
    verify(-1.5,.5,0xbfe8000000000000ULL);
    verify(-0.,.5,sign);
    verify(tiny,.5,0U);
    verify(-tiny,.5,sign);
    verify(3.*tiny,.5,2U);
    verify(5.*tiny,.5,2U);
    verify(std::nextafter((std::numeric_limits<double>::min)(),0.),1.,0x000fffffffffffffULL);
    verify((std::numeric_limits<double>::min)(),1.,0x0010000000000000ULL);
    verify(std::nextafter(1.,2.),.5,0x3fe0000000000001ULL);
    QVERIFY(!project_sample(std::nextafter(1.,2.),std::nextafter(1.,0.)));
    QVERIFY(!project_sample(std::numeric_limits<double>::infinity(),.5));
    QVERIFY(!project_sample(.5,0.));
    QVERIFY(!project_sample(.5,1.01));
    for(auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL}){
        const auto m=dehum_reference_monitoring_pair(x,y,fs,1,3,1,1,.5,true,20,16);
        QVERIFY(m&&m->begin==0U&&m->end==4U&&m->native_rate==fs);
        QCOMPARE(m->common_gain,.5);
        for(std::size_t c=0;c<2;++c)
            for(std::size_t i=0;i<4;++i){
                QCOMPARE(std::bit_cast<std::uint64_t>(m->a[c][i]),
                    std::bit_cast<std::uint64_t>(x[c][i]*.5));
                QCOMPARE(std::bit_cast<std::uint64_t>(m->b[c][i]),
                    std::bit_cast<std::uint64_t>(y[c][i]*.5));
            }
        QCOMPARE(left[1],2.);
        QCOMPARE(fixed[1],1.5);
        QCOMPARE(std::bit_cast<std::uint64_t>(left[0]),sign);
    }
    const auto full=dehum_reference_monitoring_pair(x,y,44100,0,5,0,0,.5,true,20,20);
    QVERIFY(full&&full->begin==0U&&full->end==5U);
    QVERIFY(!dehum_reference_monitoring_pair(x,y,44100,1,3,1,1,.5,true,20,15));
    QVERIFY(!dehum_reference_monitoring_pair(x,y,44100,1,3,1,1,.5,true,19,16));
    QVERIFY(!dehum_reference_monitoring_pair(x,y,44100,1,3,1,1,.5,false,20,16));
    QVERIFY(!dehum_reference_monitoring_pair(x,y,44100,1,3,1,1,1.,true,20,16));
    QVERIFY(!dehum_reference_monitoring_pair(x,bad,44100,1,3,1,1,.5,true,20,16));
    const std::array<double,3> near_zero{-tiny,3.*tiny,5.*tiny};
    const std::array<std::span<const double>,1> nz{near_zero};
    const auto quiet=dehum_reference_monitoring_pair(nz,nz,44100,0,3,0,0,.5,true,6,6);
    QVERIFY(quiet);
    QCOMPARE(std::bit_cast<std::uint64_t>(quiet->a[0][0]),sign);
    QCOMPARE(std::bit_cast<std::uint64_t>(quiet->a[0][1]),std::uint64_t{2});
    QCOMPARE(std::bit_cast<std::uint64_t>(quiet->b[0][2]),std::uint64_t{2});
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_audition(x,y,44100,1,3,1,1,.5,true,20,&cancel));
    QVERIFY(!dehum_reference_monitoring_pair(x,y,44100,1,3,1,1,.5,true,20,16,&cancel));
}

void ParametricEqTest::dehumReferenceExactImpact()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,4> zero{},changed{0.,0.,0.,1.};
    const std::array<std::span<const double>,2> x{zero,zero},y{changed,zero};
    const std::array<DehumReferenceImpactScale,2> scales{{{4,4,1.,.25},{2,2,1.,.25}}};
    const auto result=dehum_reference_impact(x,y,scales,1.,3,24);
    QVERIFY(result&&result->global_peak_pass&&!result->all_pass);
    QCOMPARE(result->sample_comparisons,std::size_t{24});
    QCOMPARE(result->rows.size(),std::size_t{6});
    QVERIFY(result->rows[0].peak_pass&&result->rows[0].mean_square_pass);
    QVERIFY(result->rows[4].peak_pass&&!result->rows[4].mean_square_pass);
    QVERIFY(result->rows[5].peak_pass&&result->rows[5].mean_square_pass);
    auto equal=scales;equal[1].mean_square_limit=.5;
    const auto pass=dehum_reference_impact(x,y,equal,1.,3,24);
    QVERIFY(pass&&pass->all_pass);
    const auto global=dehum_reference_impact(x,y,equal,.5,3,24);
    QVERIFY(global&&!global->global_peak_pass&&!global->all_pass);
    QVERIFY(!dehum_reference_impact(x,y,scales,1.,2,24));
    QVERIFY(!dehum_reference_impact(x,y,scales,1.,3,23));
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    const std::array<DehumReferenceImpactScale,1> extremes{{{1,1,huge,huge}}};
    const std::array<double,1> low{-huge},high{huge};
    const std::array<std::span<const double>,1> a{low},b{high};
    const auto extreme=dehum_reference_impact(a,b,extremes,huge,1,2);
    QVERIFY(extreme&&!extreme->global_peak_pass&&!extreme->rows[0].mean_square_pass);
    const std::array<double,1> sub{tiny},nil{0.};
    const std::array<std::span<const double>,1> c{nil},e{sub};
    const std::array<DehumReferenceImpactScale,1> strict{{{1,1,tiny,0.}}};
    const auto subnormal=dehum_reference_impact(c,e,strict,tiny,1,2);
    QVERIFY(subnormal&&subnormal->global_peak_pass&&subnormal->rows[0].peak_pass&&
        !subnormal->rows[0].mean_square_pass);
    const std::array<double,1> minus{-tiny},one{1.};
    const std::array<std::span<const double>,1> f{minus},g{one};
    const std::array<DehumReferenceImpactScale,1> rounded_trap{{{1,1,1.,1.}}};
    const auto trap=dehum_reference_impact(f,g,rounded_trap,1.,1,2);
    QVERIFY(trap&&!trap->global_peak_pass&&!trap->rows[0].peak_pass&&!trap->rows[0].mean_square_pass);
    const std::array<double,1> inf{std::numeric_limits<double>::infinity()};
    const std::array<std::span<const double>,1> bad{inf};
    QVERIFY(!dehum_reference_impact(c,bad,strict,tiny,1,2));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_impact(x,y,scales,1.,3,24,&cancel));
}

void ParametricEqTest::dehumReferenceImpactNativeGeometry()
{
    using namespace rgsml::dsp::internal;
    const std::array<DehumReferenceImpactScale,3> scales{{{4,3,.5,.25},{12,5,1.,1.},{1,1,0.,0.}}};
    const auto geometry=dehum_reference_impact_geometry(10,scales,.75,16);
    QVERIFY(geometry&&geometry->windows.size()==16U&&geometry->scales.size()==3U);
    const std::vector<DehumReferenceImpactWindow> expected{
        {0,0,4},{0,3,7},{0,6,10},{0,9,10},{1,0,10},{1,5,10},
        {2,0,1},{2,1,2},{2,2,3},{2,3,4},{2,4,5},{2,5,6},
        {2,6,7},{2,7,8},{2,8,9},{2,9,10}};
    QVERIFY(geometry->windows==expected);
    QCOMPARE(geometry->global_peak_limit,.75);
    for(std::size_t s=0;s<scales.size();++s)
        for(std::size_t n=0;n<10;++n)
            QVERIFY(std::any_of(geometry->windows.begin(),geometry->windows.end(),
                [&](const auto& w){return w.scale==s&&w.begin<=n&&n<w.end;}));
    QVERIFY(!dehum_reference_impact_geometry(10,scales,.75,15));
    QVERIFY(!dehum_reference_impact_geometry(0,scales,.75,16));
    QVERIFY(!dehum_reference_impact_geometry(10,{},.75,16));
    QVERIFY(!dehum_reference_impact_geometry(10,scales,-1.,16));
    auto invalid=scales;invalid[2].hop=2;
    QVERIFY(!dehum_reference_impact_geometry(10,invalid,.75,16));
    invalid=scales;invalid[2].hop=0;
    QVERIFY(!dehum_reference_impact_geometry(10,invalid,.75,16));
    invalid=scales;invalid[2].mean_square_limit=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!dehum_reference_impact_geometry(10,invalid,.75,16));
    constexpr auto max=(std::numeric_limits<std::size_t>::max)();
    const std::array<DehumReferenceImpactScale,1> huge{{{max,max-1,0.,0.}}};
    const auto bounded=dehum_reference_impact_geometry(max,huge,0.,2);
    QVERIFY(bounded&&bounded->windows.size()==2U);
    QVERIFY((bounded->windows[0]==DehumReferenceImpactWindow{0,0,max}));
    QVERIFY((bounded->windows[1]==DehumReferenceImpactWindow{0,max-1,max}));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_impact_geometry(10,scales,.75,16,&cancel));
}

void ParametricEqTest::autohealCommonPlanReference()
{
    namespace ca=rgsml::dsp::internal::ca_study;
    using G=ca::Gate;using R=ca::Risk;using C=ca::Classification;
    using D=ca::Disposition;using U=ca::UnchangedReason;using A=ca::Decision;
    std::size_t classes=0,commitCases=0,bindingCases=0;
    for(bool candidate:{false,true})for(auto e:{G::fail,G::unknown,G::pass})
      for(auto g:{G::fail,G::unknown,G::pass})for(auto v:{G::fail,G::unknown,G::pass})
        for(auto risk:{R::unknown,R::low,R::bounded,R::unacceptable})
          for(unsigned mask=0;mask<8;++mask){
            const ca::ClassInput input{candidate,e,g,v,risk,(mask&1)!=0,(mask&2)!=0,(mask&4)!=0};
            const bool pass=e==G::pass&&g==G::pass&&v==G::pass&&(risk==R::low||risk==R::bounded);
            C expected=C::no_candidate;
            if(candidate)expected=!pass?C::abstention:
                risk==R::low&&(mask&3)==3?C::automatic_healing:(mask&4)?C::review_required:C::abstention;
            QVERIFY(ca::classify(input)==expected);++classes;
          }
    QCOMPARE(classes,std::size_t{1728});
    const ca::Root root{1,2,3,4,5,6,7,8};
    const ca::Stage first{11,21,31,41,51,61,71},second{12,22,32,42,52,62,72},third{13,23,33,43,53,63,73};
    const ca::Plan plan{root,{first,second,third}};
    const ca::CommitPremises allowed{true,true,true,true,true,true,true,true};
    const ca::ClassInput reviewClass{true,G::pass,G::pass,G::pass,R::bounded,false,false,true};
    const ca::ClassInput abstainClass{true,G::unknown,G::pass,G::pass,R::bounded,false,false,true};
    const ca::Binding b0{root,first,0,root.plan,root.native_pcm};
    const ca::Binding b1{root,second,1,101,201};
    const ca::Binding b2{root,third,2,102,201};
    const ca::ReviewEvidence review{b0,201,true,true,true,true,true,true};
    const ca::Consent accept{b0,201,A::accept};
    const ca::Receipt r0{b0,201,101,201,D::correction,U::none,
        true,true,true,true,true,true,false,false,false,reviewClass,review,accept};
    const ca::Receipt r1{b1,201,102,0,D::authorized_unchanged,U::abstained,
        true,true,true,true,true,true,true,true,true,abstainClass,{},{}};
    const ca::Receipt r2{b2,201,103,0,D::authorized_unchanged,U::no_op,
        true,true,true,true,true,true,true,true,true,abstainClass,{},{}};
    const std::array<ca::Receipt,3> receipts{r0,r1,r2};
    QVERIFY(ca::valid_plan(plan,3));
    const auto closed=ca::reconcile(plan,plan,receipts,allowed,3);
    QVERIFY(closed&&closed->final_input==201&&closed->final_derivation==103&&closed->corrections==1&&closed->unchanged==2);
    const ca::Plan empty{root,{}};
    for(unsigned mask=0;mask<256;++mask){
        const ca::CommitPremises p{(mask&1)!=0,(mask&2)!=0,(mask&4)!=0,(mask&8)!=0,
            (mask&16)!=0,(mask&32)!=0,(mask&64)!=0,(mask&128)!=0};
        QCOMPARE(ca::reconcile(plan,plan,receipts,p,3).has_value(),(mask&127)==127);
        QCOMPARE(ca::reconcile(empty,empty,{},p,3).has_value(),mask==255);
        commitCases+=2;
    }
    for(unsigned mask=0;mask<64;++mask){
        auto copy=receipts;
        auto& r=copy[0];
        r.complete=(mask&1)!=0;r.current=(mask&2)!=0;r.integrity=(mask&4)!=0;
        r.resources=(mask&8)!=0;r.verified=(mask&16)!=0;r.stage_authorized=(mask&32)!=0;
        QCOMPARE(ca::reconcile(plan,plan,copy,allowed,3).has_value(),mask==63);
        for(unsigned j=0;j<8;++j){
            auto unchanged=receipts;
            auto& u=unchanged[1];
            u.complete=r.complete;u.current=r.current;u.integrity=r.integrity;u.resources=r.resources;
            u.verified=r.verified;u.stage_authorized=r.stage_authorized;
            u.unchanged_policy=(j&1)!=0;u.explicit_terminal_disposition=(j&2)!=0;u.residual_recorded=(j&4)!=0;
            QCOMPARE(ca::reconcile(plan,plan,unchanged,allowed,3).has_value(),mask==63&&j==7);
            ++commitCases;
        }
        ++commitCases;
    }
    for(unsigned mask=0;mask<64;++mask)for(auto decision:{A::accept,A::reject,A::defer}){
        auto a=review;auto consent=accept;
        a.actual_render_verified=(mask&1)!=0;a.render_authorized=(mask&2)!=0;a.review_authorized=(mask&4)!=0;
        a.pair_verified=(mask&8)!=0;a.same_absolute_geometry=(mask&16)!=0;a.common_gain_verified=(mask&32)!=0;
        consent.decision=decision;
        QCOMPARE(ca::exact_accept(b0,201,a,consent),mask==63&&decision==A::accept);
        auto copy=receipts;copy[0].review=a;copy[0].consent=consent;
        QCOMPARE(ca::reconcile(plan,plan,copy,allowed,3).has_value(),mask==63&&decision==A::accept);
        ++commitCases;
    }
    // Same PCM is not sufficient after any common binding change.
    const std::array<ca::Tag ca::Root::*,8> rootFields{&ca::Root::resource,&ca::Root::revision,
        &ca::Root::native_pcm,&ca::Root::geometry,&ca::Root::owner,&ca::Root::epoch,&ca::Root::request,&ca::Root::plan};
    for(auto field:rootFields){
        auto changed=plan;++(changed.root.*field);
        QVERIFY(ca::first_invalidated(plan,changed,3)==0U);
        QVERIFY(!ca::reconcile(plan,changed,receipts,allowed,3));
        ++bindingCases;
    }
    const std::array<ca::Tag ca::Stage::*,7> stageFields{&ca::Stage::instance,&ca::Stage::module,
        &ca::Stage::parameters,&ca::Stage::scope,&ca::Stage::coverage,&ca::Stage::profile,&ca::Stage::policy};
    for(std::size_t i=0;i<3;++i)for(auto field:stageFields){
        auto changed=plan;changed.stages[i].*field+=1000;
        QVERIFY(ca::first_invalidated(plan,changed,3)==i);
        QVERIFY(!ca::reconcile(plan,changed,receipts,allowed,3));
        auto copy=receipts;copy[i].binding.stage=changed.stages[i];
        QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
        ++bindingCases;
    }
    auto copy=receipts;copy[1].derivation=104; // unchanged PCM, different upstream derivation
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;copy[2].binding.predecessor=101;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;std::swap(copy[0],copy[1]);
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    auto duplicate=plan;duplicate.stages[1].instance=first.instance;
    QVERIFY(!ca::valid_plan(duplicate,3));
    QVERIFY(!ca::valid_plan(plan,2));
    QVERIFY(!ca::reconcile(plan,plan,std::span<const ca::Receipt>(receipts).first(2),allowed,3));
    for(auto disposition:{D::pending,D::unresolved,D::failure}){
        copy=receipts;copy[1].disposition=disposition;
        QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    }
    copy=receipts;copy[0].consent->candidate=999;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;copy[0].consent->binding.root.revision++;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;copy[0].assessment.eligibility=G::unknown;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;copy[0].assessment.review_authority=false;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    copy=receipts;copy[0].assessment={true,G::pass,G::pass,G::pass,R::low,true,true,false};
    copy[0].review.reset();copy[0].consent.reset();
    QVERIFY(ca::reconcile(plan,plan,copy,allowed,3));
    copy[0].assessment.automatic_authority=false;
    QVERIFY(!ca::reconcile(plan,plan,copy,allowed,3));
    // Reject is an explicit terminal decision, not a proof of health.
    const ca::Plan single{root,{first}};
    auto rejected=r0;rejected.disposition=D::authorized_unchanged;rejected.unchanged_reason=U::rejected;
    rejected.output=root.native_pcm;rejected.unchanged_policy=rejected.explicit_terminal_disposition=rejected.residual_recorded=true;
    rejected.consent->decision=A::reject;
    const auto rejectedClosure=ca::reconcile(single,single,std::span<const ca::Receipt>(&rejected,1),allowed,3);
    QVERIFY(rejectedClosure&&rejectedClosure->corrections==0&&rejectedClosure->unchanged==1);
    rejected.consent->decision=A::defer;
    QVERIFY(!ca::reconcile(single,single,std::span<const ca::Receipt>(&rejected,1),allowed,3));
    std::atomic<bool> cancel{true};
    QVERIFY(!ca::reconcile(plan,plan,receipts,allowed,3,&cancel));
    // Disjoint writes do not establish independence when reads overlap.
    const auto F=[](std::array<int,3> x){x[1]=x[0]+1;return x;};
    const auto H=[](std::array<int,3> x){x[2]=x[1]+1;return x;};
    const std::array<int,3> x{1,0,0};
    QVERIFY(H(F(x))!=F(H(x)));
    QCOMPARE(H(F(x))[2],3);QCOMPARE(F(H(x))[2],1);
    qInfo("AH_CA_NATIVE classes=%llu closure_cases=%llu binding_cases=%llu",
        static_cast<unsigned long long>(classes),static_cast<unsigned long long>(commitCases),
        static_cast<unsigned long long>(bindingCases));
}

void ParametricEqTest::dcReferenceProspectiveReview()
{
    using namespace rgsml::dsp::internal;
    namespace ds=dc_study_detail;
    using Gate=DcStudyGate;
    using Route=DcStudyReviewRoute;
    using State=DcStudyReviewState;
    using Risk=DcStudyRisk;
    using Decision=DcStudyDecision;
    using Status=DcStudySelectionStatus;
    const auto score=[](double v){return DcStudyScore{v<0.,*ds::exact::mean_square_bound(std::abs(v),1)};};
    const DcStudySelection winner{Status::conditional_winner,std::size_t{0},false};
    const DcStudySelection noWinner{Status::unresolved,{},true};
    const DcStudyComparison good{false,false,true,DcStudyInterval{score(-2.),score(-1.),1},{}};
    const DcStudyReviewPremises base{true,true,true,true,true,true,true,true,true,true,false,true,
        {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},Risk::bounded,0};
    std::size_t gateCases=0;
    for(unsigned code=0;code<729;++code){
        auto p=base;auto digits=code;bool all=true;
        for(auto& gate:p.gates){gate=static_cast<Gate>(digits%3);digits/=3;all=all&&gate==Gate::pass;}
        for(auto risk:{Risk::unknown,Risk::low,Risk::bounded,Risk::high})
            for(auto route:{Route::certified,Route::explicit_intent}){
                p.risk=risk;
                const auto expected=all&&(risk==Risk::low||risk==Risk::bounded)?State::review_required:State::abstain;
                QVERIFY(dc_dr1_classify(route,p,true,&good,winner)==expected);
                ++gateCases;
            }
    }
    QCOMPARE(gateCases,std::size_t{5832});
    for(unsigned mask=0;mask<256;++mask){
        auto p=base;
        p.complete=(mask&1)!=0;p.current=(mask&2)!=0;p.bound=(mask&4)!=0;p.policy=(mask&8)!=0;
        p.route_authorized=(mask&16)!=0;p.render_authorized=(mask&32)!=0;
        p.review_authorized=(mask&64)!=0;p.candidate_present=(mask&128)!=0;
        const auto expected=(mask&15)!=15?State::withhold:(mask&112)!=112?State::abstain:
            !p.candidate_present?State::no_candidate:State::review_required;
        for(auto route:{Route::certified,Route::explicit_intent})QVERIFY(dc_dr1_classify(route,p,true,&good,winner)==expected);
    }
    std::atomic<bool> cancel{true};
    for(unsigned mask=0;mask<32;++mask)for(auto decision:{Decision::accept,Decision::reject,Decision::defer})
        for(auto route:{Route::certified,Route::explicit_intent}){
            const DcStudyStagePremises stage{(mask&1)!=0,(mask&2)!=0,(mask&4)!=0,(mask&8)!=0,(mask&16)!=0,decision};
            QCOMPARE(dc_dr1_stage(route,base,true,&good,winner,stage),mask==31&&decision==Decision::accept);
            QVERIFY(!dc_dr1_stage(route,base,true,&good,winner,stage,&cancel));
        }
    auto p=base;p.ordinal=1;
    QVERIFY(dc_dr1_classify(Route::certified,p,true,&good,winner)==State::abstain);
    p=base;p.exact_intent=false;
    QVERIFY(dc_dr1_classify(Route::explicit_intent,p,true,&good,winner)==State::abstain);
    p=base;p.actual_verified=false;
    QVERIFY(dc_dr1_classify(Route::certified,p,true,&good,winner)==State::abstain);
    p=base;p.contrary_evidence=true;
    QVERIFY(dc_dr1_classify(Route::explicit_intent,p,true,&good,winner)==State::abstain);
    QVERIFY(dc_dr1_classify(Route::certified,base,true,&good,winner,&cancel)==State::withhold);
    QVERIFY(dc_dr1_classify(Route::certified,base,true,nullptr,winner)==State::withhold);
    auto malformed=good;malformed.interval=DcStudyInterval{score(2.),score(1.),1};
    QVERIFY(dc_dr1_classify(Route::explicit_intent,base,true,&malformed,winner)==State::withhold);
    const auto endpoint=[](double v){
        DcReferenceExactSum sum;if(!sum.add(v,1))return std::optional<DcReferenceBiasEndpoint>{};
        return dc_reference_bias_endpoint(sum,0.);
    };
    const auto bits=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    constexpr std::size_t n=32;
    std::size_t geometries=0,renders=0,certified=0,unknownIntent=0,harmVeto=0;
    for(auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL})
      for(std::size_t channels:{1U,2U})for(double sign:{-1.,1.}){
        const std::array<double,2> biasValue{sign/16.,-sign/8.};
        std::array<std::array<double,n>,2> x{};
        for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<n;++i)
            x[ch][i]=biasValue[ch]+(static_cast<int>(i%7)-3)/256.;
        const std::array<std::span<const double>,2> xp{x[0],x[1]};
        const auto source=std::span<const std::span<const double>>(xp).first(channels);
        const std::array<std::optional<DcStudyBias>,2> tight{
            DcStudyBias{*endpoint(biasValue[0]),*endpoint(biasValue[0])},
            DcStudyBias{*endpoint(biasValue[1]),*endpoint(biasValue[1])}},missing{};
        const auto truth=std::span<const std::optional<DcStudyBias>>(tight).first(channels);
        const auto absent=std::span<const std::optional<DcStudyBias>>(missing).first(channels);
        const std::array<DcStudyImpactLimits,2> limits{{{.25,.0625,0.},{.25,.0625,0.}}};
        const auto lim=std::span<const DcStudyImpactLimits>(limits).first(channels);
        for(bool full:{false,true}){
            const std::array<DcStudyScope,2> scope{{{full?0U:4U,full?n:n-4},{full?0U:8U,full?n:n-2}}};
            const auto scopes=std::span<const DcStudyScope>(scope).first(channels);
            for(double multiplier:{1.,-1.,0.}){
                auto y=x;
                for(std::size_t ch=0;ch<channels;++ch)
                    for(auto i=scope[ch].begin;i<scope[ch].end;++i)
                        if(multiplier!=0.)y[ch][i]=x[ch][i]-multiplier*biasValue[ch];
                const std::array<std::span<const double>,2> yp{y[0],y[1]};
                const auto candidate=std::span<const std::span<const double>>(yp).first(channels);
                const auto actual=dc_ds_reference(source,candidate,fs,scopes,truth,lim,true,64);
                const auto unknown=dc_ds_reference(source,candidate,fs,scopes,absent,lim,true,64);
                QVERIFY(actual&&unknown&&actual->interval);
                const std::array<DcStudyReceipt,1> receipts{{{0,true,true,true,actual->no_op,
                    {Gate::pass,Gate::pass,Gate::pass,actual->impact_pass?Gate::pass:Gate::fail},actual->interval}}};
                const auto selection=dc_ds1_select(1,receipts,{true,true,true,true,1},1);
                const auto make=[&](Route route,const auto& premises,const auto& b,const auto& sel,
                    bool independent,double gain,std::size_t cap,const std::atomic<bool>* stop=nullptr){
                    return dc_dr1_pair(route,premises,source,candidate,fs,scopes,b,lim,independent,sel,gain,cap,stop);
                };
                const auto pair=make(Route::certified,base,truth,selection,true,.5,2*n*channels);
                QCOMPARE(pair.has_value(),full&&multiplier==1.);
                auto intent=base;intent.independent_benefit=false;
                const auto hypothetical=make(Route::explicit_intent,intent,absent,noWinner,true,.5,2*n*channels);
                QCOMPARE(hypothetical.has_value(),full&&multiplier!=0.);
                const auto measured=make(Route::explicit_intent,intent,truth,noWinner,true,.5,2*n*channels);
                QCOMPARE(measured.has_value(),full&&multiplier==1.);
                if(pair){
                    QCOMPARE(pair->begin,std::size_t{0});QCOMPARE(pair->end,n);
                    QCOMPARE(pair->native_rate,static_cast<std::uint64_t>(fs));QCOMPARE(pair->common_gain,.5);
                    for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<n;++i){
                        QVERIFY(bits(pair->a[ch][i],source[ch][i]));
                        QVERIFY(bits(pair->b[ch][i],candidate[ch][i]));
                    }
                    QVERIFY(!make(Route::certified,base,truth,selection,false,.5,2*n*channels));
                    QVERIFY(!make(Route::certified,base,truth,selection,true,.5,2*n*channels-1));
                    QVERIFY(!make(Route::certified,base,truth,selection,true,0.,2*n*channels));
                    QVERIFY(!make(Route::certified,base,truth,selection,true,.5,2*n*channels,&cancel));
                    ++certified;
                }
                if(hypothetical)++unknownIntent;
                if(full&&multiplier==-1.){
                    QVERIFY(ds::order(actual->interval->lower,DcStudyScore{})>0);
                    QVERIFY(!measured&&hypothetical);
                    ++harmVeto;
                }
                auto noAuthority=base;noAuthority.route_authorized=false;
                for(auto route:{Route::certified,Route::explicit_intent})
                    QVERIFY(!make(route,noAuthority,truth,selection,true,.5,2*n*channels));
                ++renders;
            }
        }
        ++geometries;
    }
    QCOMPARE(geometries,std::size_t{24});QCOMPARE(renders,std::size_t{144});
    QCOMPARE(certified,std::size_t{24});QCOMPARE(unknownIntent,std::size_t{48});QCOMPARE(harmVeto,std::size_t{24});
    // Exact common gain overload: no independent normalization.
    const std::array<double,2> loud{2.,-0.},corrected{1.875,-.125};
    const std::array<std::span<const double>,1> aa{loud},bb{corrected};
    const std::array<DcStudyScope,1> scope{{{0,2}}};
    const std::array<std::optional<DcStudyBias>,1> bias{DcStudyBias{*endpoint(.125),*endpoint(.125)}};
    const std::array<DcStudyImpactLimits,1> lim{{{.25,.0625,0.}}};
    QVERIFY(!dc_dr1_pair(Route::certified,base,aa,bb,48000,scope,bias,lim,true,winner,1.,4));
    const auto safe=dc_dr1_pair(Route::certified,base,aa,bb,48000,scope,bias,lim,true,winner,.5,4);
    QVERIFY(safe&&bits(safe->a[0][1],-0.));
    qInfo("DC_DR1_NATIVE geometries=%llu renders=%llu certified=%llu unknown_intent=%llu harm_veto=%llu",
        static_cast<unsigned long long>(geometries),static_cast<unsigned long long>(renders),
        static_cast<unsigned long long>(certified),static_cast<unsigned long long>(unknownIntent),
        static_cast<unsigned long long>(harmVeto));
}

void ParametricEqTest::dcReferenceCandidateImpact()
{
    using namespace rgsml::dsp::internal;
    namespace ds=dc_study_detail;
    using Gate=DcStudyGate;
    using Status=DcStudySelectionStatus;
    const auto endpoint=[](double v){
        DcReferenceExactSum sum;
        if(!sum.add(v,1))return std::optional<DcReferenceBiasEndpoint>{};
        return dc_reference_bias_endpoint(sum,0.);
    };
    const auto bound=[&](double l,double u){return DcStudyBias{*endpoint(l),*endpoint(u)};};
    const auto score=[](double value){return DcStudyScore{value<0.,*ds::exact::mean_square_bound(std::abs(value),1)};};
    constexpr std::size_t n=32;
    std::size_t requests=0,renders=0,fullWinners=0,partialWinners=0;
    for(auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL})
      for(std::size_t channels:{1U,2U})for(double sign:{-1.,1.})for(bool full:{false,true}){
        const std::array<double,2> b{sign/16.,-sign/8.};
        std::array<std::array<double,n>,2> x{};
        for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<n;++i)
            x[ch][i]=b[ch]+(static_cast<int>(i%7)-3)/256.;
        x[0][0]=-0.;
        const std::array<std::span<const double>,2> xp{x[0],x[1]};
        const auto src=std::span<const std::span<const double>>(xp).first(channels);
        const std::array<DcStudyScope,2> scope{{{full?0U:4U,full?n:n-4},{full?0U:8U,full?n:n-2}}};
        const auto scopes=std::span<const DcStudyScope>(scope).first(channels);
        std::array<std::array<double,5>,2> grids{};
        for(std::size_t ch=0;ch<channels;++ch){
            grids[ch]={-b[ch],0.,b[ch]/2.,b[ch],2.*b[ch]};
            std::sort(grids[ch].begin(),grids[ch].end());
        }
        const std::array<std::span<const double>,2> gs{grids[0],grids[1]};
        const auto grid=dc_ds1_grid(src,fs,scopes,std::span<const std::span<const double>>(gs).first(channels),25,1600,64);
        QVERIFY(grid&&grid->offsets.size()==(channels==1?5U:25U));
        QVERIFY(!dc_ds1_grid(src,fs,scopes,std::span<const std::span<const double>>(gs).first(channels),grid->offsets.size()-1,1600,64));
        QVERIFY(!dc_ds1_grid(src,fs,scopes,std::span<const std::span<const double>>(gs).first(channels),25,grid->scope_samples*grid->offsets.size()-1,64));
        const std::array<std::optional<DcStudyBias>,2> tight{bound(b[0]-1./256.,b[0]+1./256.),bound(b[1]-1./256.,b[1]+1./256.)};
        const std::array<std::optional<DcStudyBias>,2> wide{bound(-.25,.25),bound(-.25,.25)},missing{};
        const std::array<DcStudyImpactLimits,2> caps{{{.25,.0625,0.},{.25,.0625,0.}}};
        const auto lim=std::span<const DcStudyImpactLimits>(caps).first(channels);
        std::vector<DcStudyReceipt> receipts,wideReceipts,missingReceipts;
        for(std::size_t ord=0;ord<grid->offsets.size();++ord){
            const auto& offsets=grid->offsets[ord];
            QCOMPARE(offsets[0],grids[0][channels==1?ord:ord/5]);
            if(channels==2)QCOMPARE(offsets[1],grids[1][ord%5]);
            auto y=x;
            for(std::size_t ch=0;ch<channels;++ch)
                for(auto i=scope[ch].begin;i<scope[ch].end;++i)
                    if(offsets[ch]!=0.)y[ch][i]=x[ch][i]-offsets[ch]; // study-only scalar subtraction
            const std::array<std::span<const double>,2> yp{y[0],y[1]};
            const auto dst=std::span<const std::span<const double>>(yp).first(channels);
            const auto narrow=dc_ds_reference(src,dst,fs,scopes,std::span<const std::optional<DcStudyBias>>(tight).first(channels),lim,true,64);
            const auto broad=dc_ds_reference(src,dst,fs,scopes,std::span<const std::optional<DcStudyBias>>(wide).first(channels),lim,true,64);
            const auto unknown=dc_ds_reference(src,dst,fs,scopes,std::span<const std::optional<DcStudyBias>>(missing).first(channels),lim,true,64);
            QVERIFY(narrow&&broad&&unknown&&narrow->interval&&broad->interval);
            double lower=0.,upper=0.,truth=0.;bool change=false,impact=true;
            for(std::size_t ch=0;ch<channels;++ch){
                double sum=0.,energy=0.,peak=0.;
                for(auto i=scope[ch].begin;i<scope[ch].end;++i){
                    const double d=y[ch][i]-x[ch][i];
                    sum+=d;energy+=d*d;peak=std::max(peak,std::abs(d));change=change||d!=0.;
                }
                const auto a=energy+2.*(b[ch]-1./256.)*sum;
                const auto c=energy+2.*(b[ch]+1./256.)*sum;
                lower+=std::min(a,c);upper+=std::max(a,c);truth+=energy+2.*b[ch]*sum;
                const auto& row=narrow->channels[ch];
                QCOMPARE(row.count,scope[ch].end-scope[ch].begin);
                QVERIFY(row.peak==*ds::exact::delta(0.,peak));
                QVERIFY(row.square_sum==*ds::exact::mean_square_bound(energy,1));
                QCOMPARE(row.entry_jump.has_value(),!full);QCOMPARE(row.exit_jump.has_value(),!full);
                if(!full){
                    QVERIFY(row.entry_jump->magnitude==endpoint(-offsets[ch])->numerator.magnitude);
                    QVERIFY(row.exit_jump->magnitude==endpoint(offsets[ch])->numerator.magnitude);
                    if(offsets[ch]!=0.)QVERIFY(row.entry_jump->negative!=row.exit_jump->negative);
                }
                const bool expected=peak<=.25&&energy<=.0625*row.count&&(full||offsets[ch]==0.);
                QCOMPARE(row.pass,expected);impact=impact&&expected;
            }
            QVERIFY(narrow->interval->denominator==1&&ds::order(narrow->interval->lower,score(lower))==0&&
                ds::order(narrow->interval->upper,score(upper))==0);
            QVERIFY(lower<=truth&&truth<=upper);
            QVERIFY(ds::order(broad->interval->lower,narrow->interval->lower)<=0&&
                ds::order(broad->interval->upper,narrow->interval->upper)>=0);
            QVERIFY(!broad->interval->upper.negative);
            QCOMPARE(narrow->no_op,!change);QCOMPARE(narrow->impact_pass,impact);
            if(narrow->interval->upper.negative)QVERIFY(truth<0.);
            QCOMPARE(unknown->interval.has_value(),!change);
            const std::array<DcStudyGate,4> gate{Gate::pass,Gate::pass,Gate::pass,impact?Gate::pass:Gate::fail};
            receipts.push_back({ord,true,true,true,!change,gate,narrow->interval});
            wideReceipts.push_back({ord,true,true,true,!change,gate,broad->interval});
            auto ug=gate;ug[1]=Gate::unknown;
            missingReceipts.push_back({ord,true,true,true,!change,ug,unknown->interval});
            ++renders;
        }
        const DcStudySelectionPremises p{true,true,true,true,1};
        const auto selected=dc_ds1_select(receipts.size(),receipts,p,25);
        QCOMPARE(selected.winner.has_value(),full);
        if(selected.winner){if(full)++fullWinners;else ++partialWinners;}
        QVERIFY(!dc_ds1_select(receipts.size(),wideReceipts,p,25).winner);
        QVERIFY(!dc_ds1_select(receipts.size(),missingReceipts,p,25).winner);
        std::reverse(receipts.begin(),receipts.end());
        QVERIFY(dc_ds1_select(receipts.size(),receipts,p,25).winner==selected.winner);
        const auto count=receipts.size();receipts.pop_back();
        QVERIFY(dc_ds1_select(count,receipts,p,25).status==Status::withhold);
        ++requests;
    }
    QCOMPARE(requests,std::size_t{48});QCOMPARE(renders,std::size_t{720});
    QCOMPARE(fullWinners,std::size_t{24});QCOMPARE(partialWinners,std::size_t{0});

    // Non-dyadic DM2 endpoints retained exactly; score numerator is
    // -5/16 with denominator 3, not a rounded 1/3.
    DcReferenceExactSum third;QVERIFY(third.add(1.,3));QVERIFY(third.add(0.,3));QVERIFY(third.add(0.,3));
    const auto t=dc_reference_bias_endpoint(third,0.);QVERIFY(t);
    const std::array<double,1> a{.5},b{.25};
    const std::array<std::span<const double>,1> aa{a},bb{b};
    const std::array<DcStudyScope,1> full{{{0,1}}};
    const std::array<std::optional<DcStudyBias>,1> thirds{DcStudyBias{*t,*t}};
    const std::array<DcStudyImpactLimits,1> limits{{{1.,1.,1.}}};
    const auto rational=dc_ds_reference(aa,bb,48000,full,thirds,limits,true,1);
    QVERIFY(rational&&rational->interval&&rational->interval->denominator==3);
    QVERIFY(ds::order(rational->interval->lower,score(-5./16.))==0&&ds::order(rational->interval->upper,score(-5./16.))==0);
    const std::array<double,2> c{-0.,0.},d{0.,0.},e{.25,-.25};
    const std::array<std::span<const double>,1> cc{c},dd{d},ee{e};
    const std::array<DcStudyScope,1> empty{{{1,1}}},whole{{{0,2}}};
    const std::array<std::optional<DcStudyBias>,1> missing{};
    QVERIFY(!dc_ds_reference(cc,dd,48000,empty,missing,limits,true,2));
    const auto bitOnly=dc_ds_reference(cc,dd,48000,whole,missing,limits,true,2);
    QVERIFY(bitOnly&&bitOnly->no_op&&!bitOnly->bitwise_identity&&bitOnly->interval);
    const auto cancels=dc_ds_reference(cc,ee,48000,whole,missing,limits,true,2);
    QVERIFY(cancels&&cancels->interval&&!cancels->no_op&&ds::order(cancels->interval->upper,score(.125))==0);
    const auto neutral=dc_ds_reference(cc,cc,48000,empty,missing,limits,true,2);
    QVERIFY(neutral&&neutral->no_op&&neutral->channels[0].count==0&&!neutral->channels[0].entry_jump&&!neutral->channels[0].exit_jump);
    std::atomic<bool> cancel{true};
    QVERIFY(!dc_ds_reference(cc,cc,48000,whole,missing,limits,true,2,&cancel));
    const DcStudySelectionPremises p{true,true,true,true,1};
    for(unsigned i=0;i<81;++i){
        auto code=i;std::array<Gate,4> gates{};bool fail=false,unknown=false;
        for(auto& gate:gates){gate=static_cast<Gate>(code%3);code/=3;fail=fail||gate==Gate::fail;unknown=unknown||gate==Gate::unknown;}
        const std::array<DcStudyReceipt,1> receipt{{{0,true,true,true,false,gates,DcStudyInterval{score(-2.),score(-1.),1}}}};
        const auto selected=dc_ds1_select(1,receipt,p,1);
        QVERIFY(selected.status==(fail?Status::no_certified_benefit:unknown?Status::unresolved:Status::conditional_winner));
    }
    qInfo("DC_DS_NATIVE requests=%llu renders=%llu full_winners=%llu partial_winners=%llu",
        static_cast<unsigned long long>(requests),static_cast<unsigned long long>(renders),
        static_cast<unsigned long long>(fullWinners),static_cast<unsigned long long>(partialWinners));
}

void ParametricEqTest::dcReferenceConditionalBiasInterval()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,5> x{.25,.25,.5,.5,.5};
    const std::array<std::span<const double>,1> source{x};
    const std::array<DcReferenceSupport,2> supports{{{0,0,2},{0,2,5}}};
    const auto measured=dc_reference_measure(source,44100,supports,2,5);
    QVERIFY(measured&&measured->observations.size()==2U);
    const std::array<std::optional<bool>,4> pass{true,true,true,true};
    const std::array<DcReferenceResidualBounds,2> bounds{{
        {supports[0],-.125,.125},{supports[1],.125,.375}}};
    const auto out=dc_reference_bias_interval(measured->observations,bounds,0,pass);
    QVERIFY(out&&out->state==DcReferenceBiasState::conditional_nonzero&&out->lower&&out->upper);
    DcReferenceExactSum anchor;QVERIFY(anchor.add(.125,1));
    const auto lo=dc_reference_bias_endpoint(anchor,0.);
    DcReferenceExactSum high;QVERIFY(high.add(.375,1));
    const auto hi=dc_reference_bias_endpoint(high,0.);
    QVERIFY(lo&&hi);
    QVERIFY(dc_reference_compare_bias(*lo,*out->lower)==0);
    QVERIFY(dc_reference_compare_bias(*hi,*out->upper)==0);
    auto wide=bounds;wide[0].upper=.25;wide[1].upper=.5;
    const auto zero=dc_reference_bias_interval(measured->observations,wide,0,pass);
    QVERIFY(zero&&zero->state==DcReferenceBiasState::zero_compatible);
    auto disjoint=bounds;disjoint[1].lower=-1.;disjoint[1].upper=0.;
    const auto bad=dc_reference_bias_interval(measured->observations,disjoint,0,pass);
    QVERIFY(bad&&bad->state==DcReferenceBiasState::inconsistent);
    for(auto& p:wide){p.lower=-1.;p.upper=1.;}
    for(unsigned i=0;i<81;++i){
        auto premises=pass;auto code=i;
        for(auto& p:premises){const auto k=code%3;code/=3;p=k==0?std::optional<bool>{}:std::optional<bool>{k==2};}
        const auto result=dc_reference_bias_interval(measured->observations,wide,0,premises);
        QVERIFY(result);
        QVERIFY(result->state==(i==80?DcReferenceBiasState::zero_compatible:DcReferenceBiasState::unavailable));
    }
    auto malformed=bounds;malformed[1].lower=1.;
    auto missing=pass;missing[0]={};
    QVERIFY(!dc_reference_bias_interval(measured->observations,malformed,0,missing));
    QVERIFY(!dc_reference_bias_interval(measured->observations,bounds,1,pass));
    const auto empty=dc_reference_bias_interval({}, {},0,pass);
    QVERIFY(empty&&empty->state==DcReferenceBiasState::unavailable);
    const auto tiny=std::numeric_limits<double>::denorm_min();
    DcReferenceExactSum third;QVERIFY(third.add(tiny,3));QVERIFY(third.add(0.,3));QVERIFY(third.add(0.,3));
    QVERIFY(third.mean_binary64()==0.);
    const auto exact=dc_reference_bias_endpoint(third,0.);
    const DcReferenceBiasEndpoint z{{false,{}},1};
    QVERIFY(exact&&dc_reference_compare_bias(*exact,z)==1);
    DcReferenceExactSum extreme;
    const auto huge=(std::numeric_limits<double>::max)();
    QVERIFY(extreme.add(huge,1));
    const auto twice=dc_reference_bias_endpoint(extreme,-huge);
    QVERIFY(twice&&dc_reference_compare_bias(*twice,*hi)==1);
    std::atomic<bool> cancel{true};
    QVERIFY(!dc_reference_bias_interval(measured->observations,bounds,0,pass,&cancel));
}

void ParametricEqTest::dcReferenceExactSupportMeasurement()
{
    using namespace rgsml::dsp::internal;
    const auto huge=(std::numeric_limits<double>::max)();
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const std::array<double,5> left{huge,-huge,3*tiny,.75,.75};
    const std::array<double,5> right{-1.,-1.,-.5,-.5,-0.};
    const std::array<std::span<const double>,2> stereo{left,right};
    const std::array<DcReferenceSupport,4> supports{{{0,0,3},{0,2,5},{0,3,5},{1,0,4}}};
    for(auto rate:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL}){
        const auto result=dc_reference_measure(stereo,rate,supports,4,12);
        QVERIFY(result&&result->contributions==12U&&result->observations.size()==4U);
        QCOMPARE(result->observations[0].rounded_mean,tiny);
        QCOMPARE(result->observations[1].rounded_mean,.5);
        QCOMPARE(result->observations[2].rounded_mean,.75);
        QCOMPARE(result->observations[3].rounded_mean,-.75);
        for(std::size_t i=0;i<supports.size();++i){
            const auto& record=result->observations[i];
            QVERIFY(record.support==supports[i]);
            QCOMPARE(record.sum.count(),static_cast<std::uint64_t>(supports[i].end-supports[i].begin));
        }
    }
    QVERIFY(!dc_reference_measure(stereo,44100,supports,3,12));
    QVERIFY(!dc_reference_measure(stereo,44100,supports,4,11));
    QVERIFY(!dc_reference_measure(stereo,32000,supports,4,12));
    auto invalid=supports;invalid[1]=invalid[0];
    QVERIFY(!dc_reference_measure(stereo,44100,invalid,4,12));
    invalid=supports;std::swap(invalid[0],invalid[1]);
    QVERIFY(!dc_reference_measure(stereo,44100,invalid,4,12));
    invalid=supports;invalid[3].end=6;
    QVERIFY(!dc_reference_measure(stereo,44100,invalid,4,12));
    const auto empty=dc_reference_measure(stereo,44100,{},1,1);
    QVERIFY(empty&&empty->observations.empty()&&empty->contributions==0U);
    auto damaged=right;damaged.back()=std::numeric_limits<double>::infinity();
    const std::array<std::span<const double>,2> invalid_source{left,damaged};
    QVERIFY(!dc_reference_measure(invalid_source,44100,supports,4,12));
    QVERIFY(!dc_reference_measure(invalid_source,44100,{},1,1));
    const std::array<std::span<const double>,1> mono{left};
    const auto m=dc_reference_measure(mono,44100,std::span<const DcReferenceSupport>(supports).first(3),3,8);
    QVERIFY(m&&m->observations.size()==3U);
    QVERIFY(!dc_reference_measure(mono,44100,supports,4,12));
    std::atomic<bool> cancel{true};
    QVERIFY(!dc_reference_measure(stereo,44100,supports,4,12,&cancel));
}

void ParametricEqTest::dcReferenceExactMeanProjection()
{
    using rgsml::dsp::internal::DcReferenceExactSum;
    struct Case {std::vector<std::uint64_t> input;std::uint64_t expected;};
    // Independent Python Fraction.from_float exact mean then binary64
    // conversion. These literal witnesses include signed underflow,
    // normal/subnormal boundary, ties, carry and extreme cancellation.
    const std::vector<Case> cases{
        {{0x0000000000000001ULL,0x0000000000000000ULL},0x0000000000000000ULL},
        {{0x8000000000000001ULL,0x0000000000000000ULL},0x8000000000000000ULL},
        {{0x0000000000000001ULL,0x0000000000000002ULL},0x0000000000000002ULL},
        {{0x0000000000000002ULL,0x0000000000000003ULL},0x0000000000000002ULL},
        {{0x000fffffffffffffULL,0x0010000000000000ULL},0x0010000000000000ULL},
        {{0x0010000000000000ULL,0x0010000000000001ULL},0x0010000000000000ULL},
        {{0x3ff0000000000000ULL,0x3ff0000000000001ULL},0x3ff0000000000000ULL},
        {{0x3ff0000000000001ULL,0x3ff0000000000002ULL},0x3ff0000000000002ULL},
        {{0x7fefffffffffffffULL,0x7fefffffffffffffULL},0x7fefffffffffffffULL},
        {{0x7fefffffffffffffULL,0x7fefffffffffffffULL,0x0000000000000000ULL},0x7fe5555555555555ULL},
        {{0x7fefffffffffffffULL,0xffefffffffffffffULL,0x0000000000000001ULL},0x0000000000000000ULL},
        {{0x7fefffffffffffffULL,0xffefffffffffffffULL,0x8000000000000003ULL},0x8000000000000001ULL},
        {{0x3ff0000000000000ULL,0x3ff0000000000000ULL,0x0000000000000000ULL},0x3fe5555555555555ULL},
        {{0x7fefffffffffffffULL,0xffefffffffffffffULL},0x0000000000000000ULL},
        {{0x8000000000000000ULL,0x0000000000000000ULL},0x0000000000000000ULL},
        {{0x7feffffffffffffeULL,0x7fefffffffffffffULL},0x7feffffffffffffeULL},
        {{0x3ff0000000000000ULL,0xbff0000000000000ULL,1,1,1},1},
        {{0x3fefffffffffffffULL,0x3ff0000000000000ULL},0x3ff0000000000000ULL},
        {{0x0010000000000000ULL,0x800fffffffffffffULL},0x0000000000000000ULL}
    };
    DcReferenceExactSum empty;
    QVERIFY(!empty.mean_binary64());
    for(const auto& item:cases){
        for(std::size_t split=0;split<=item.input.size();++split){
            DcReferenceExactSum l,r;
            for(std::size_t i=0;i<split;++i)QVERIFY(l.add(std::bit_cast<double>(item.input[i]),item.input.size()));
            for(std::size_t i=item.input.size();i>split;--i)
                QVERIFY(r.add(std::bit_cast<double>(item.input[i-1]),item.input.size()));
            QVERIFY(l.merge(r,item.input.size()));
            const auto mean=l.mean_binary64();
            QVERIFY(mean);
            QCOMPARE(std::bit_cast<std::uint64_t>(*mean),item.expected);
        }
    }
    // Exercise every power-of-two exponent and both signs. Exact single
    // sample identity except signed zero (canonical positive by DM1).
    for(int e=-1074;e<=1023;++e)
        for(const double sign:{-1.,1.}){
            const auto x=sign*std::ldexp(1.,e);
            DcReferenceExactSum a;
            QVERIFY(a.add(x,1));
            const auto mean=a.mean_binary64();
            QVERIFY(mean);
            QCOMPARE(std::bit_cast<std::uint64_t>(*mean),std::bit_cast<std::uint64_t>(x));
        }
    // Build count UINT64_MAX through logarithmic exact merges, not
    // billions of iterations. Also verify the cap and a repeated
    // negative subnormal at a huge denominator.
    DcReferenceExactSum all,block;
    QVERIFY(block.add(0.,1));
    constexpr auto max=(std::numeric_limits<std::uint64_t>::max)();
    for(unsigned i=0;i<63;++i){
        QVERIFY(all.merge(block,max));
        auto duplicate=block;
        QVERIFY(block.merge(duplicate,max));
    }
    QVERIFY(all.merge(block,max));
    QCOMPARE(all.count(),max);
    QVERIFY(all.mean_binary64()&&std::bit_cast<std::uint64_t>(*all.mean_binary64())==0U);
    QVERIFY(!all.add(0.,max));
    DcReferenceExactSum diluted;
    QVERIFY(diluted.add(-std::numeric_limits<double>::denorm_min(),max));
    QVERIFY(diluted.merge(block,max));
    QVERIFY(diluted.mean_binary64()&&std::bit_cast<std::uint64_t>(*diluted.mean_binary64())==0x8000000000000000ULL);
    DcReferenceExactSum negative;
    QVERIFY(negative.add(-std::numeric_limits<double>::denorm_min(),max));
    for(unsigned i=0;i<63;++i){
        auto copy=negative;
        QVERIFY(negative.merge(copy,max));
    }
    QVERIFY(negative.merge(block,max)==false);
    QCOMPARE(negative.count(),std::uint64_t{1}<<63);
    QVERIFY(negative.mean_binary64()&&std::bit_cast<std::uint64_t>(*negative.mean_binary64())==0x8000000000000001ULL);
}

void ParametricEqTest::dcReferenceExactContributionReducer()
{
    using rgsml::dsp::internal::DcReferenceExactSum;
    using M=DcReferenceExactSum::Magnitude;
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    DcReferenceExactSum all;
    const std::array<double,5> samples{huge,tiny,-huge,1.,-1.};
    for(double x:samples)QVERIFY(all.add(x,5));
    M one{};one[0]=1;
    QVERIFY((all.sum_units()==DcReferenceExactSum::SignedUnits{false,one}));
    QCOMPARE(all.count(),std::uint64_t{5});
    QVERIFY(!all.add(0.,5));
    QVERIFY(!all.add(std::numeric_limits<double>::infinity(),6));
    QVERIFY(!all.add(std::numeric_limits<double>::quiet_NaN(),6));
    QCOMPARE(all.count(),std::uint64_t{5});
    QVERIFY((all.sum_units()==DcReferenceExactSum::SignedUnits{false,one}));
    for(std::size_t split=0;split<=samples.size();++split){
        DcReferenceExactSum l,r;
        for(std::size_t i=0;i<split;++i)QVERIFY(l.add(samples[i],5));
        for(std::size_t i=samples.size();i>split;--i)QVERIFY(r.add(samples[i-1],5));
        const auto before=l.sum_units();
        QVERIFY(!l.merge(r,4));
        QVERIFY(l.sum_units()==before);
        QVERIFY(l.merge(r,5));
        QCOMPARE(l.count(),all.count());
        QVERIFY(l.sum_units()==all.sum_units());
    }
    DcReferenceExactSum negative;
    QVERIFY(negative.add(-tiny,2));QVERIFY(negative.add(-0.,2));
    QVERIFY((negative.sum_units()==DcReferenceExactSum::SignedUnits{true,one}));
    DcReferenceExactSum zero;
    QVERIFY(zero.add(-0.,2));QVERIFY(zero.add(0.,2));
    QVERIFY((zero.sum_units()==DcReferenceExactSum::SignedUnits{false,M{}}));
    // Carry across all 1074 low bits when subtracting one subnormal.
    DcReferenceExactSum borrow;
    QVERIFY(borrow.add(1.,2));QVERIFY(borrow.add(-tiny,2));
    const auto v=borrow.sum_units();
    QVERIFY(!v.negative);
    for(std::size_t i=0;i<16;++i)QCOMPARE(v.magnitude[i],(std::numeric_limits<std::uint64_t>::max)());
    QCOMPARE(v.magnitude[16],(std::uint64_t{1}<<50)-1);
    for(std::size_t i=17;i<v.magnitude.size();++i)QCOMPARE(v.magnitude[i],std::uint64_t{0});
    // Exact 2^k units for each binary64 power, no floating partial sum.
    for(int e=-1074;e<=1023;++e){
        DcReferenceExactSum single;
        QVERIFY(single.add(std::ldexp(1.,e),1));
        M expected{};
        const auto shift=static_cast<unsigned>(e+1074);
        expected[shift/64U]=std::uint64_t{1}<<(shift%64U);
        QVERIFY((single.sum_units()==DcReferenceExactSum::SignedUnits{false,expected}));
    }
}

void ParametricEqTest::dehumReferenceQOTransferBound()
{
    using namespace rgsml::dsp::internal;
    using namespace dehum_impact_exact_detail;
    const DehumQOTransferPremises all{true,true,true,true,true};
    const auto epsilon=[&](double a,double b,double q,double norm,double factors){
        return dehum_qo_reference_epsilon(a,b,q,norm,factors,all);
    };
    QVERIFY(epsilon(10.,30.,10.,2.,.5)==.5);
    QVERIFY(epsilon(10.,10.,30.,2.,.5)==.5);
    QVERIFY(epsilon(20.,20.,20.,2.,1.)==0.);
    QVERIFY(epsilon(5.,100.,20.,0.,12.)==0.);
    QVERIFY(epsilon(5.,100.,20.,1.,0.)==0.);
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    QVERIFY(epsilon(10.,30.,10.,tiny,1.)==tiny);
    QVERIFY(!epsilon(5.,100.,5.,huge,12.));
    // Independently check endpoint rational inequalities and minimality
    // using the exact represented ratio times (endpoint+pivot).
    for(double a:{5.,10.,20.,50.,100.})
        for(double q:{5.,10.,20.,50.,100.}){
            const auto ratio=dehum_qo_detail::endpoint_ratio(a,q);
            QVERIFY(ratio);
            const auto diff=delta(a,q),den=delta(-a,q),one=delta(0.,1.);
            QVERIFY(diff&&den&&one);
            Energy exact{},rounded{};
            const auto r=delta(0.,*ratio);
            QVERIFY(r&&add_product(exact,*diff,*one)&&add_product(rounded,*r,*den));
            QVERIFY(compare(rounded,exact)>=0);
            if(*ratio>0.){
                const auto prior=delta(0.,std::nextafter(*ratio,0.));Energy previous{};
                QVERIFY(prior&&add_product(previous,*prior,*den)&&compare(previous,exact)<0);
            }
        }
    for(unsigned mask=0;mask<32U;++mask){
        const DehumQOTransferPremises p{(mask&1U)!=0,(mask&2U)!=0,
            (mask&4U)!=0,(mask&8U)!=0,(mask&16U)!=0};
        QCOMPARE(dehum_qo_reference_epsilon(10.,30.,20.,1.,1.,p).has_value(),mask==31U);
    }
    QVERIFY(!epsilon(4.,30.,20.,1.,1.));
    QVERIFY(!epsilon(10.,101.,20.,1.,1.));
    QVERIFY(!epsilon(30.,10.,20.,1.,1.));
    QVERIFY(!epsilon(10.,30.,0.,1.,1.));
    QVERIFY(!epsilon(10.,30.,20.,-1.,1.));
    QVERIFY(!epsilon(10.,30.,20.,1.,std::numeric_limits<double>::quiet_NaN()));
    const DehumQOScorePremises score_all{true,true,true,true,true};
    const auto lower=[&](double shifted,double change,double hum,double r,double eps){
        return dehum_qo_reference_score_lower(shifted,change,hum,r,eps,score_all);
    };
    QVERIFY(lower(3.,2.,4.,.5,1.)==-11.);
    QVERIFY(lower(.5,.25,2.,1.,1.)==-4.);
    QVERIFY(lower(3.,2.,2.,.5,1.)==1.);
    QVERIFY(lower(2.,0.,1.,0.,1.)==0.);
    QVERIFY(lower(tiny,0.,0.,0.,0.)==0.);
    QVERIFY(lower(0.,0.,tiny,0.,0.)==-tiny);
    QVERIFY(lower(huge,0.,0.,0.,0.)==huge);
    QVERIFY(!lower(0.,0.,huge,0.,0.));
    QVERIFY(!lower(1.,1.,1.,-tiny,0.));
    QVERIFY(!lower(1.,1.,1.,0.,std::numeric_limits<double>::infinity()));
    // Exact dyadic scalar oracle, with independent clamping and sign.
    for(double shifted:{0.,.25,.5,1.,2.})
        for(double change:{0.,.5,1.})
            for(double hum:{0.,.5,1.,2.})
                for(double r:{0.,.25,1.})
                    for(double eps:{0.,.25,1.}){
                        const auto u=std::max(0.,shifted-eps);
                        const auto v=std::max(0.,change-eps);
                        const double exact=u*u-hum*hum+2.*r*v;
                        QVERIFY(lower(shifted,change,hum,r,eps)==exact);
                    }
    for(unsigned mask=0;mask<32U;++mask){
        const DehumQOScorePremises p{(mask&1U)!=0,(mask&2U)!=0,
            (mask&4U)!=0,(mask&8U)!=0,(mask&16U)!=0};
        QCOMPARE(dehum_qo_reference_score_lower(1.,1.,1.,0.,0.,p).has_value(),mask==31U);
    }
}

void ParametricEqTest::dehumReferenceQORestrictedSearch()
{
    using namespace rgsml::dsp::internal;
    const DehumQOReferencePremises all{true,true,true,true,true,true};
    const auto missing=[](std::size_t,std::size_t)->std::optional<DehumQOReferenceBound>{return {};};
    // Exhaustive finite vectors; independently supplied exact minimum
    // of each range is a symbolic oracle, not a physical Q enclosure.
    const std::array<double,5> alphabet{-2.,-1.,0.,1.,2.};
    for(std::size_t code=0;code<3125U;++code){
        std::array<double,5> values{};auto k=code;
        std::optional<std::size_t> winner;double best=0.;
        for(std::size_t i=0;i<values.size();++i){
            values[i]=alphabet[k%5];k/=5;
            if(values[i]<best){best=values[i];winner=i;}
        }
        const auto eval=[&](std::size_t i)->std::optional<double>{return values[i];};
        const auto proof=[&](std::size_t b,std::size_t e)->std::optional<DehumQOReferenceBound>{
            return DehumQOReferenceBound{*std::min_element(values.begin()+b,values.begin()+e),true,true,true};
        };
        const auto result=dehum_qo_reference_search(values.size(),values.size(),all,eval,proof);
        QVERIFY(result&&result->winner==winner);
        std::array<unsigned,5> coverage{};
        for(const auto& row:result->evaluated){
            QCOMPARE(row.upper,values[row.ordinal]);++coverage[row.ordinal];
        }
        for(const auto& row:result->pruned){
            QVERIFY(row.begin<row.end&&row.end<=values.size());
            for(auto i=row.begin;i<row.end;++i){
                ++coverage[i];
                QVERIFY(values[i]>=row.lower);
                QVERIFY(row.lower>row.incumbent_upper||
                    (row.exact_equality&&row.lower==row.incumbent_upper&&i>row.incumbent));
            }
        }
        for(auto seen:coverage)QCOMPARE(seen,1U);
        const auto exhaustive=dehum_qo_reference_search(values.size(),values.size(),all,eval,missing);
        QVERIFY(exhaustive&&exhaustive->winner==winner&&exhaustive->evaluated.size()==values.size()&&
            exhaustive->pruned.empty());
        const auto limited=dehum_qo_reference_search(values.size(),1,all,eval,proof);
        if(limited)QVERIFY(limited->winner==winner);
    }
    const auto equal=[](std::size_t)->std::optional<double>{return -1.;};
    const auto enclosure=[](std::size_t,std::size_t)->std::optional<DehumQOReferenceBound>{
        return DehumQOReferenceBound{-1.,true,true,false};
    };
    const auto ties=dehum_qo_reference_search(5,5,all,equal,enclosure);
    QVERIFY(ties&&ties->winner==0U&&ties->evaluated.size()==5U&&ties->pruned.empty());
    const auto unproven=[](std::size_t,std::size_t)->std::optional<DehumQOReferenceBound>{
        return DehumQOReferenceBound{9.,true,false,false};
    };
    const auto fallback=dehum_qo_reference_search(5,5,all,equal,unproven);
    QVERIFY(fallback&&fallback->winner==0U&&fallback->evaluated.size()==5U);
    QVERIFY(!dehum_qo_reference_search(5,1,all,equal,missing));
    auto unknown=all;unknown.independently_all_pass=false;
    QVERIFY(!dehum_qo_reference_search(5,5,unknown,equal,missing));
    const auto invalid=[](std::size_t,std::size_t)->std::optional<DehumQOReferenceBound>{
        return DehumQOReferenceBound{std::numeric_limits<double>::quiet_NaN(),true,true,true};
    };
    QVERIFY(!dehum_qo_reference_search(5,5,all,equal,invalid));
    std::atomic<bool> cancel{false};
    const auto interrupt=[&](std::size_t)->std::optional<double>{
        cancel.store(true,std::memory_order_release);return -1.;
    };
    QVERIFY(!dehum_qo_reference_search(5,5,all,interrupt,missing,&cancel));
    const auto empty=dehum_qo_reference_search(0,1,all,equal,missing);
    QVERIFY(empty&&!empty->winner&&empty->evaluated.empty()&&empty->pruned.empty());
}

void ParametricEqTest::dehumReferenceClassifiedPair()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using namespace rgsml::app::internal;
    using Route=DehumReferenceReviewRoute;
    constexpr std::size_t n=256;
    const auto bits=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    const std::array<double,3> f{49.,50.,51.},amplitude{0.,2.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> series{{{amplitude,zero}}};
    const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{EqFilterType::NOTCH,20.,{}}},
         {EqRouting::STEREO},{{n,16,n-16,8,8}}}}};
    const auto pass=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        return DehumGQStudyGates{true,true,true};
    };
    const DehumGQStudyPremises admitted{true,true,true,true,true};
    std::atomic<bool> cancel{true};
    std::size_t configurations=0,certified=0,intent=0;
    for(std::uint64_t fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL})
      for(std::size_t channels:{1U,2U}){
        std::array<double,n> left{},right{};
        for(std::size_t i=0;i<n;++i){
            left[i]=.25*std::sin(2.*std::numbers::pi_v<double>*50.*static_cast<double>(i)/static_cast<double>(fs));
            right[i]=left[i]*.5;
        }
        left[0]=-0.;right[0]=-0.;
        const std::array<std::span<const double>,2> planes{left,right};
        const auto source=std::span<const std::span<const double>>{planes}.first(channels);
        const auto he=dehum_reference_compose_he2(f,series,1,1,fs,1,budget);
        QVERIFY(he);
        const auto layout=channels==1?audio::ChannelLayout::MONO_C:audio::ChannelLayout::STEREO_LR;
        const auto search=dehum_reference_compose_gh(*he,branches,fs,layout,n);
        QVERIFY(search&&search->plans.size()==3U);
        const auto study=dehum_gq_reference_conditional_study(*search,source,source,fs,0.,3*n*channels,admitted,pass);
        QVERIFY(study&&study->selection.winner_ordinal);
        const auto ordinal=*study->selection.winner_ordinal;
        const auto rendered=dehum_gq_reference_rematerialize(*search,*study,ordinal,source,fs,true,true,n*channels);
        QVERIFY(rendered);
        std::array<std::span<const double>,2> outputs{};
        for(std::size_t ch=0;ch<channels;++ch)outputs[ch]=(*rendered)[ch];
        const auto candidate=std::span<const std::span<const double>>{outputs}.first(channels);
        DehumReferenceReviewPremises p{};
        p.complete=p.current=p.exact_binding=p.candidate_present=true;
        p.private_render_verified=p.review_authorized=true;
        p.independent_risk_policy=p.risk_admissible=true;
        p.technical=p.spectral=p.local=true;
        p.certified_selector_winner=p.independent_causal_evidence=true;
        p.certified_upper=study->receipts[ordinal].certified_upper;
        const auto cap=2*n*channels;
        const auto make=[&](const auto& bank,Route route,const auto& premises,
            std::span<const std::span<const double>> a,std::span<const std::span<const double>> b,
            bool bound,bool authorized,double gain,std::size_t work,const std::atomic<bool>* stop=nullptr){
            return dehum_gq_reference_classified_pair(*search,bank,ordinal,route,premises,a,b,fs,
                bound,authorized,20,20,gain,work,stop);
        };
        const auto pair=make(*study,Route::certified,p,source,candidate,true,true,.5,cap);
        QVERIFY(pair&&pair->ordinal==ordinal&&pair->route==Route::certified);
        QVERIFY(pair->source_digest==study->input_digest&&pair->candidate_digest==study->candidate_digests[ordinal]);
        QCOMPARE(pair->pair.begin,std::size_t{0});QCOMPARE(pair->pair.end,n);
        QCOMPARE(pair->pair.native_rate,fs);QCOMPARE(pair->pair.common_gain,.5);
        for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<n;++i){
            QVERIFY(bits(pair->pair.a[ch][i],source[ch][i]));
            QVERIFY(bits(pair->pair.b[ch][i],candidate[ch][i]));
            if(i<16||i>=n-16)QVERIFY(bits(source[ch][i],candidate[ch][i]));
        }
        ++certified;
        QVERIFY(!make(*study,Route::explicit_intent,p,source,candidate,true,true,.5,cap));
        QVERIFY(!make(*study,Route::certified,p,source,candidate,false,true,.5,cap));
        QVERIFY(!make(*study,Route::certified,p,source,candidate,true,false,.5,cap));
        QVERIFY(!make(*study,Route::certified,p,source,candidate,true,true,.5,cap-1));
        QVERIFY(!make(*study,Route::certified,p,source,candidate,true,true,0.,cap));
        QVERIFY(!make(*study,Route::certified,p,source,candidate,true,true,.5,cap,&cancel));
        auto stale=p;stale.current=false;
        QVERIFY(!make(*study,Route::certified,stale,source,candidate,true,true,.5,cap));
        stale=p;stale.private_render_verified=false;
        QVERIFY(!make(*study,Route::certified,stale,source,candidate,true,true,.5,cap));
        stale=p;stale.local.reset();
        QVERIFY(!make(*study,Route::certified,stale,source,candidate,true,true,.5,cap));
        auto wrong=*study;wrong.candidate_digests[ordinal][0]^=1U;
        QVERIFY(!make(wrong,Route::certified,p,source,candidate,true,true,.5,cap));
        wrong=*study;wrong.receipts.pop_back();
        QVERIFY(!make(wrong,Route::certified,p,source,candidate,true,true,.5,cap));
        auto altered=left;altered[0]=0.;
        auto alteredPlanes=planes;alteredPlanes[0]=altered;
        const auto changed=std::span<const std::span<const double>>{alteredPlanes}.first(channels);
        QVERIFY(!make(*study,Route::certified,p,changed,candidate,true,true,.5,cap));
        auto alteredCandidate=(*rendered)[0];alteredCandidate[32]=std::nextafter(alteredCandidate[32],1.);
        auto wrongPlanes=outputs;wrongPlanes[0]=alteredCandidate;
        QVERIFY(!make(*study,Route::certified,p,source,std::span<const std::span<const double>>{wrongPlanes}.first(channels),
            true,true,.5,cap));
        auto absent=admitted;absent.independent_bound=false;
        const auto unknown=dehum_gq_reference_conditional_study(*search,source,source,fs,0.,3*n*channels,absent,pass);
        QVERIFY(unknown&&unknown->selection.unresolved&&!unknown->selection.winner_ordinal);
        QVERIFY(!make(*unknown,Route::certified,p,source,candidate,true,true,.5,cap));
        p.exact_human_intent=p.independent_impact_policy=true;p.impact=true;
        p.independent_causal_evidence=false;p.certified_upper.reset();
        const auto explicitPair=make(*unknown,Route::explicit_intent,p,source,candidate,true,true,.5,cap);
        QVERIFY(explicitPair&&explicitPair->candidate_digest==pair->candidate_digest);
        // Actual full-origin AP1 comparison for TR2: explicit study
        // limits only, independent external impact policy stays required.
        const std::array<DehumReferenceImpactScale,2> scales{{{64,32,1.,1.},{13,7,1.,1.}}};
        const auto measure=[&](const auto& premises,bool policy,double global,std::size_t windows,
            std::size_t work,const std::atomic<bool>* stop=nullptr){
            return dehum_gq_reference_intent_impact_pair(*search,*unknown,ordinal,premises,
                source,candidate,fs,true,true,policy,scales,global,windows,work,4,3,.5,cap,stop);
        };
        const auto measured=measure(p,true,1.,64,4096*channels);
        const auto direct=dehum_reference_impact(source,candidate,scales,1.,64,4096*channels);
        QVERIFY(measured&&measured->pair&&direct&&direct->all_pass&&measured->impact.all_pass);
        QCOMPARE(measured->impact.sample_comparisons,direct->sample_comparisons);
        QCOMPARE(measured->impact.rows.size(),direct->rows.size());
        QVERIFY(measured->impact.global_peak_units==direct->global_peak_units);
        for(std::size_t j=0;j<direct->rows.size();++j){
            const auto& a=measured->impact.rows[j];const auto& b=direct->rows[j];
            QVERIFY(a.window==b.window&&a.channel==b.channel&&a.peak_units==b.peak_units&&
                a.square_sum_units==b.square_sum_units&&a.peak_pass==b.peak_pass&&a.mean_square_pass==b.mean_square_pass);
        }
        const auto failed=measure(p,true,0.,64,4096*channels);
        QVERIFY(failed&&!failed->impact.all_pass&&!failed->pair);
        QVERIFY(!measure(p,false,1.,64,4096*channels));
        QVERIFY(!measure(p,true,1.,1,4096*channels));
        QVERIFY(!measure(p,true,1.,64,1));
        QVERIFY(!measure(p,true,1.,64,4096*channels,&cancel));
        auto denied=p;denied.impact.reset();
        QVERIFY(!measure(denied,true,1.,64,4096*channels));
        denied=p;denied.independent_impact_policy=false;
        QVERIFY(!measure(denied,true,1.,64,4096*channels));
        // Fresh classified monitoring: separate permission, exact
        // common gain, same native crop, no mutation or re-filtering.
        const auto monitor=[&](const auto& bank,Route route,const auto& premises,bool monitorAllowed,
            bool limitsBound,double global,std::size_t projection,
            const std::atomic<bool>* stop=nullptr){
            return dehum_gq_reference_classified_monitoring(*search,bank,ordinal,route,premises,
                source,candidate,fs,true,true,monitorAllowed,limitsBound,scales,global,64,4096*channels,
                4,3,.5,cap,projection,stop);
        };
        const auto projection=2*channels*(n-25);
        auto certifiedPremises=p;certifiedPremises.independent_causal_evidence=true;
        certifiedPremises.certified_upper=study->receipts[ordinal].certified_upper;
        const auto monitorCertified=monitor(*study,Route::certified,certifiedPremises,true,false,0.,projection);
        const auto monitorIntent=monitor(*unknown,Route::explicit_intent,p,true,true,1.,projection);
        QVERIFY(monitorCertified&&monitorIntent);
        for(const auto* result:{&*monitorCertified,&*monitorIntent}){
            const auto& m=result->monitoring;
            QVERIFY(result->source_digest==study->input_digest&&result->candidate_digest==study->candidate_digests[ordinal]);
            QCOMPARE(m.begin,std::size_t{12});QCOMPARE(m.end,n-13);
            QCOMPARE(m.native_rate,fs);QCOMPARE(m.common_gain,.5);
            std::array<std::span<const double>,2> aa{},bb{};
            for(std::size_t ch=0;ch<channels;++ch){
                QCOMPARE(m.a[ch].size(),n-25);QCOMPARE(m.b[ch].size(),n-25);
                aa[ch]=m.a[ch];bb[ch]=m.b[ch];
                for(std::size_t i=m.begin;i<m.end;++i){
                    QVERIFY(bits(m.a[ch][i-m.begin],source[ch][i]*.5));
                    QVERIFY(bits(m.b[ch][i-m.begin],candidate[ch][i]*.5));
                }
            }
            const auto ah=rp_native_planar_pcm_sha256_v1(std::span<const std::span<const double>>{aa}.first(channels));
            const auto bh=rp_native_planar_pcm_sha256_v1(std::span<const std::span<const double>>{bb}.first(channels));
            QVERIFY(ah&&bh&&*ah==result->monitor_a_digest&&*bh==result->monitor_b_digest);
        }
        QVERIFY(monitorCertified->monitor_a_digest==monitorIntent->monitor_a_digest&&
            monitorCertified->monitor_b_digest==monitorIntent->monitor_b_digest);
        QVERIFY(!monitor(*unknown,Route::explicit_intent,p,true,true,0.,projection));
        QVERIFY(!monitor(*unknown,Route::explicit_intent,p,true,false,1.,projection));
        QVERIFY(!monitor(*unknown,Route::explicit_intent,p,false,true,1.,projection));
        QVERIFY(!monitor(*unknown,Route::explicit_intent,p,true,true,1.,projection-1));
        QVERIFY(!monitor(*unknown,Route::explicit_intent,p,true,true,1.,projection,&cancel));
        QVERIFY(!monitor(*unknown,Route::certified,certifiedPremises,true,true,1.,projection));
        QVERIFY(rp_native_planar_pcm_sha256_v1(source)==std::optional<RpNativePcmDigest>{study->input_digest});
        QVERIFY(rp_native_planar_pcm_sha256_v1(candidate)==std::optional<RpNativePcmDigest>{study->candidate_digests[ordinal]});
        p.impact.reset();
        QVERIFY(!make(*unknown,Route::explicit_intent,p,source,candidate,true,true,.5,cap));
        ++intent;++configurations;
      }
    QCOMPARE(configurations,std::size_t{12});QCOMPARE(certified,configurations);QCOMPARE(intent,configurations);
    qInfo("DEHUM_GQ_AP1_MONITOR_NATIVE configs=%llu measured_fail_refused=%llu exact_monitor_configs=%llu",
        static_cast<unsigned long long>(configurations),static_cast<unsigned long long>(intent),static_cast<unsigned long long>(certified));
    qInfo("DEHUM_GQ_AP2_NATIVE configs=%llu certified=%llu explicit_intent=%llu",
        static_cast<unsigned long long>(configurations),static_cast<unsigned long long>(certified),
        static_cast<unsigned long long>(intent));
}

void ParametricEqTest::dehumReferenceGQConditionalEvaluation()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using namespace rgsml::app::internal;
    constexpr std::size_t n=256;
    const std::array<double,3> f{49.,50.,51.},a{0.,2.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> series{{{a,zero}}};
    const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
    const auto he=dehum_reference_compose_he2(f,series,1,1,44100,1,budget);
    QVERIFY(he);
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{EqFilterType::NOTCH,20.,{}}},
         {EqRouting::STEREO},{{n,0,n,0,0}}}}};
    const auto search=dehum_reference_compose_gh(*he,branches,44100,audio::ChannelLayout::MONO_C,n);
    QVERIFY(search&&search->plans.size()==3U);
    std::array<double,n> hum{};
    for(std::size_t i=0;i<n;++i)hum[i]=.25*std::sin(2.*std::numbers::pi_v<double>*50.*static_cast<double>(i)/44100.);
    const std::array<std::span<const double>,1> pcm{hum};
    const DehumGQStudyPremises admitted{true,true,true,true,true};
    std::size_t calls=0;
    const auto gates=[&](const DehumReferenceIntegratedPlan& item,
        std::span<const std::span<const double>> x,
        std::span<const std::span<const double>> y)->std::optional<DehumGQStudyGates>{
        if(item.ordinal!=calls++||x.size()!=1||y.size()!=1||
           x.front().size()!=n||y.front().size()!=n||x.front().data()!=hum.data())return {};
        return DehumGQStudyGates{true,true,true};
    };
    const auto study=dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,gates);
    QVERIFY(study&&study->receipts.size()==3U&&study->evaluated_samples==3*n&&calls==3U);
    QVERIFY(study->selection.winner_ordinal&&!study->selection.unresolved);
    QVERIFY(study->native_rate==44100U&&study->frames==n&&study->channels==1U);
    QVERIFY(study->candidate_digests.size()==study->receipts.size());
    const auto input_hash=rp_native_planar_pcm_sha256_v1(pcm);
    QVERIFY(input_hash&&study->input_digest==*input_hash);
    const auto bytes=QByteArrayView(reinterpret_cast<const char*>(hum.data()),static_cast<qsizetype>(n*sizeof(double)));
    const auto direct_hash=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256);
    QVERIFY(QByteArray(reinterpret_cast<const char*>(input_hash->data()),32)==direct_hash);
    std::atomic<bool> hash_cancel{true};
    QVERIFY(!rp_native_planar_pcm_sha256_v1(pcm,&hash_cancel));

    double best=0.;std::optional<std::size_t> winner;
    for(const auto& row:study->receipts){
        const auto& p=search->plans[row.ordinal].plan;
        const auto y=dehum_reference_crop(pcm,44100.,p.routing,p.sections,p.region,0,n);
        QVERIFY(y);
        const auto direct=dehum_reference_strict_benefit(hum,(*y)[0],hum,0.,n,true,nullptr,true);
        QVERIFY(direct&&direct->finite_upper&&direct->finite_upper==row.certified_upper);
        const std::array<std::span<const double>,1> candidate{(*y)[0]};
        const auto digest=rp_native_planar_pcm_sha256_v1(candidate);
        QVERIFY(digest&&*digest==study->candidate_digests[row.ordinal]);
        if(*row.certified_upper<best){best=*row.certified_upper;winner=row.ordinal;}
    }
    QVERIFY(winner&&study->selection.winner_ordinal==winner);
    for(std::size_t ordinal=0;ordinal<search->plans.size();++ordinal){
        const auto verified=dehum_gq_reference_rematerialize(*search,*study,ordinal,pcm,44100,true,true,n);
        QVERIFY(verified&&verified->size()==1U);
        const auto& plan=search->plans[ordinal].plan;
        const auto direct=dehum_reference_crop(pcm,44100.,plan.routing,plan.sections,plan.region,0,n);
        QVERIFY(direct&&(*verified)[0].size()==n);
        for(std::size_t i=0;i<n;++i)
            QCOMPARE(std::bit_cast<std::uint64_t>((*verified)[0][i]),std::bit_cast<std::uint64_t>((*direct)[0][i]));
    }
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,pcm,44100,false,true,n));
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,pcm,44100,true,false,n));
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,pcm,48000,true,true,n));
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,pcm,44100,true,true,n-1));
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,3,pcm,44100,true,true,n));
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,pcm,44100,true,true,n,&hash_cancel));
    auto altered_input=hum;altered_input[0]=std::nextafter(altered_input[0],1.);
    const std::array<std::span<const double>,1> changed{altered_input};
    QVERIFY(!dehum_gq_reference_rematerialize(*search,*study,*winner,changed,44100,true,true,n));
    auto altered_study=*study;altered_study.candidate_digests[*winner][0]^=1U;
    QVERIFY(!dehum_gq_reference_rematerialize(*search,altered_study,*winner,pcm,44100,true,true,n));
    altered_study=*study;altered_study.receipts.pop_back();
    QVERIFY(!dehum_gq_reference_rematerialize(*search,altered_study,*winner,pcm,44100,true,true,n));
    altered_study=*study;altered_study.selection.winner_ordinal.reset();
    QVERIFY(!dehum_gq_reference_rematerialize(*search,altered_study,*winner,pcm,44100,true,true,n));
    auto wrong_plan=*search;
    wrong_plan.plans[*winner].plan=search->plans[(*winner+1)%search->plans.size()].plan;
    QVERIFY(!dehum_gq_reference_rematerialize(wrong_plan,*study,*winner,pcm,44100,true,true,n));
    auto absent=admitted;absent.independent_bound=false;calls=0;
    const auto unknown=dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,absent,gates);
    QVERIFY(unknown&&calls==3U&&unknown->selection.unresolved&&!unknown->selection.winner_ordinal);
    for(const auto& row:unknown->receipts)QVERIFY(!row.certified_upper);
    // Actual GQ2 receipt binding: synthetic external permissions
    // only, not authentic risk/impact policy or human consent.
    {
        using R=DehumReferenceReviewRoute;
        using S=DehumReferenceReviewState;
        DehumReferenceReviewPremises p{};
        p.complete=p.current=p.exact_binding=p.candidate_present=true;
        p.private_render_verified=p.review_authorized=true;
        p.independent_risk_policy=p.risk_admissible=true;
        p.technical=p.spectral=p.local=true;
        p.certified_selector_winner=p.independent_causal_evidence=true;
        p.certified_upper=study->receipts[*winner].certified_upper;
        p.exact_human_intent=p.independent_impact_policy=true;
        p.impact=true;
        const auto classify=[&](const auto& bank,std::size_t ord,R route){
            return dehum_gq_reference_review_receipt(*search,bank,ord,route,p);
        };
        QVERIFY(classify(*study,*winner,R::certified)==S::review_required);
        QVERIFY(classify(*study,(*winner+1)%3,R::certified)==S::abstain);
        QVERIFY(classify(*unknown,*winner,R::certified)==S::abstain);
        QVERIFY(classify(*unknown,*winner,R::explicit_intent)==S::review_required);
        auto missing=*study;missing.receipts[*winner].local.reset();
        const auto reselection=dehum_reference_reconcile_receipts(*search,missing.receipts,true,true,true,true);
        QVERIFY(reselection);missing.selection=*reselection;
        QVERIFY(classify(missing,*winner,R::explicit_intent)==S::abstain);
        p.technical=false;
        QVERIFY(classify(*study,*winner,R::certified)==S::abstain);
        p.technical=true;p.certified_upper=-12345.;
        QVERIFY(classify(*study,*winner,R::certified)==S::abstain);
        p.exact_binding=false;
        QVERIFY(classify(*study,*winner,R::explicit_intent)==S::withhold);
        p.exact_binding=true;
        auto incomplete=*study;incomplete.candidate_digests.pop_back();
        QVERIFY(classify(incomplete,*winner,R::explicit_intent)==S::withhold);
        QVERIFY(dehum_gq_reference_review_receipt(*search,*study,*winner,R::explicit_intent,p,&hash_cancel)==S::withhold);
    }
    // Actual existing AM-PAR executor. Stateless gate for parallel jobs;
    // no mutation of the canonical serial callback's counter.
    rgsml::app::offline::OfflineBatchExecutor executor;
    rgsml::app::offline::PlaybackAdmission playback;
    playback.publish(true);
    std::atomic<bool> parallel_cancel{false};
    using Profile=rgsml::app::offline::ProcessingProfile;
    const auto pass=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        return DehumGQStudyGates{true,true,true};
    };
    for(std::size_t lanes:{1U,4U,8U,16U}){
        playback.publish(true);
        const DehumGQStudyDispatch dispatch{executor,
            {&parallel_cancel,&playback,true,Profile::high_performance},lanes,true,true};
        const auto parallel=dehum_gq_reference_conditional_study(*search,pcm,pcm,
            44100,0.,3*n,admitted,pass,&parallel_cancel,&dispatch);
        QVERIFY(parallel&&parallel->selection.winner_ordinal==study->selection.winner_ordinal&&
            parallel->selection.unresolved==study->selection.unresolved&&
            parallel->evaluated_samples==study->evaluated_samples);
        QCOMPARE(parallel->receipts.size(),study->receipts.size());
        QVERIFY(parallel->input_digest==study->input_digest&&parallel->candidate_digests==study->candidate_digests);
        for(std::size_t i=0;i<parallel->receipts.size();++i){
            const auto& r=parallel->receipts[i];const auto& serial=study->receipts[i];
            QVERIFY(r.ordinal==serial.ordinal&&r.technical==serial.technical&&
                r.spectral==serial.spectral&&r.local==serial.local&&r.certified_upper==serial.certified_upper);
        }
        std::size_t total=0;
        for(const auto& batch:parallel->batches){QVERIFY(batch.reconciled());total+=batch.jobs;}
        QCOMPARE(total,std::size_t{3});
        QCOMPARE(parallel->batches.size(),lanes==1?std::size_t{3}:std::size_t{1});
    }
    // Full requested widths and a nondivisible tail on a genuine GH
    // family. Short tap bounds the synthetic witness runtime.
    constexpr std::size_t short_n=32,wide_count=17;
    auto wide_budget=budget;
    wide_budget.caps[4]=wide_budget.caps[5]=wide_budget.caps[6]=wide_count;
    const auto wide_he=dehum_reference_compose_he2(f,series,1,1,44100,1,wide_budget);
    QVERIFY(wide_he);
    auto wide_branches=branches;
    wide_branches[0].divisions=16;
    wide_branches[0].scopes={{short_n,0,short_n,0,0}};
    const auto wide=dehum_reference_compose_gh(*wide_he,wide_branches,44100,
        audio::ChannelLayout::MONO_C,short_n);
    QVERIFY(wide&&wide->plans.size()==wide_count);
    const std::array<std::span<const double>,1> short_pcm{std::span<const double>(hum).first(short_n)};
    const auto baseline=dehum_gq_reference_conditional_study(*wide,short_pcm,short_pcm,
        44100,0.,wide_count*short_n,admitted,pass);
    QVERIFY(baseline&&baseline->receipts.size()==wide_count);
    for(std::size_t lanes:{1U,4U,8U,16U}){
        playback.publish(true);
        const DehumGQStudyDispatch dispatch{executor,
            {&parallel_cancel,&playback,true,Profile::high_performance},lanes,true,true};
        const auto trial=dehum_gq_reference_conditional_study(*wide,short_pcm,short_pcm,
            44100,0.,wide_count*short_n,admitted,pass,&parallel_cancel,&dispatch);
        QVERIFY(trial&&trial->selection.winner_ordinal==baseline->selection.winner_ordinal&&
            trial->selection.unresolved==baseline->selection.unresolved);
        QCOMPARE(trial->receipts.size(),wide_count);
        QVERIFY(trial->candidate_digests==baseline->candidate_digests&&trial->input_digest==baseline->input_digest);
        QCOMPARE(trial->batches.size(),(wide_count+lanes-1)/lanes);
        std::size_t offset=0,companions=0;
        for(const auto& batch:trial->batches){
            QVERIFY(batch.reconciled());
            QCOMPARE(static_cast<std::size_t>(batch.jobs),std::min(lanes,wide_count-offset));
            offset+=batch.jobs;companions+=batch.companion_completed;
        }
        QCOMPARE(offset,wide_count);
        if(lanes==1)QCOMPARE(companions,std::size_t{0});
        for(std::size_t i=0;i<wide_count;++i){
            const auto& actual=trial->receipts[i];const auto& expected=baseline->receipts[i];
            QVERIFY(actual.ordinal==i&&actual.certified_upper==expected.certified_upper&&
                actual.technical==expected.technical&&actual.spectral==expected.spectral&&actual.local==expected.local);
        }
        qInfo("GQ2_AM_PAR: admitted width %zu, completed companion jobs %zu",lanes,companions);
    }
    playback.publish(true);
    const auto dispatch_ok=DehumGQStudyDispatch{executor,
        {&parallel_cancel,&playback,true,Profile::background},4,true,true};
    auto denied=dispatch_ok;denied.admitted_lanes=8;
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,pass,&parallel_cancel,&denied));
    auto no_scratch=dispatch_ok;no_scratch.independent_scratch_admission=false;
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,pass,&parallel_cancel,&no_scratch));
    auto unsafe_gates=dispatch_ok;unsafe_gates.parallel_safe_gates=false;
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,pass,&parallel_cancel,&unsafe_gates));
    playback.publish(false);
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,pass,&parallel_cancel,&dispatch_ok));
    playback.publish(true);
    parallel_cancel.store(true,std::memory_order_release);
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,pass,&parallel_cancel,&dispatch_ok));
    parallel_cancel.store(false,std::memory_order_release);
    playback.publish(true);
    const auto lose_idle=[&](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        playback.publish(false); // test-only concurrent invalidation
        return DehumGQStudyGates{true,true,true};
    };
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,
        admitted,lose_idle,&parallel_cancel,&dispatch_ok));
    playback.publish(true);
    const auto recovered=dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,
        admitted,pass,&parallel_cancel,&dispatch_ok);
    QVERIFY(recovered&&recovered->selection.winner_ordinal==study->selection.winner_ordinal);

    const auto reject=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        return DehumGQStudyGates{true,false,true};
    };
    const auto failed=dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,reject);
    QVERIFY(failed&&!failed->selection.winner_ordinal&&!failed->selection.unresolved);
    calls=0;
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n-1,admitted,gates));
    QVERIFY(calls==0U);
    absent=admitted;absent.current=false;
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,absent,gates));
    QVERIFY(calls==0U);
    auto invalid=*search;invalid.plans.back().ordinal=0;
    QVERIFY(!dehum_gq_reference_conditional_study(invalid,pcm,pcm,44100,0.,3*n,admitted,gates));
    QVERIFY(calls==0U);
    std::atomic<bool> cancel{false};
    const auto interrupt=[&](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{
        cancel.store(true,std::memory_order_release);
        return DehumGQStudyGates{true,true,true};
    };
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,interrupt,&cancel));
    const auto missing=[](const auto&,auto,auto)->std::optional<DehumGQStudyGates>{return {};};
    QVERIFY(!dehum_gq_reference_conditional_study(*search,pcm,pcm,44100,0.,3*n,admitted,missing));
    auto empty=*search;empty.plans.clear();empty.budget.used[5]=empty.budget.used[6]=0;
    const auto none=dehum_gq_reference_conditional_study(empty,pcm,pcm,44100,0.,n,admitted,missing);
    QVERIFY(none&&none->receipts.empty()&&!none->selection.winner_ordinal&&!none->selection.unresolved);
    auto bad=hum;bad.back()=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,1> malformed{bad};
    QVERIFY(!dehum_gq_reference_conditional_study(empty,pcm,malformed,44100,0.,n,admitted,missing));
}

void ParametricEqTest::dehumReferenceGQNominalEvaluation()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using namespace rgsml::analysis::internal;
    using namespace rgsml::app::internal;
    constexpr std::size_t n=22050;
    std::vector<double> x(n),hum(n);
    for(std::size_t i=0;i<n;++i){
        const auto time=static_cast<double>(i)/44100.;
        hum[i]=.04*std::sin(2.*std::numbers::pi*50.*time);
        x[i]=hum[i]+.01*std::cos(2.*std::numbers::pi*311.*time);
    }
    const std::array<std::span<const double>,1> input{x},oracle{hum};
    const std::array<DehumHE1Support,1> supports{{{0,n}}};
    const std::array<double,3> f{49.,50.,51.},zero{};
    const std::array<std::span<const double>,1> radii{zero};
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{EqFilterType::NOTCH,20.,{}}},
         {EqRouting::STEREO},{{static_cast<std::int64_t>(n),0,static_cast<std::int64_t>(n),0,0}}}}};
    const DehumReferenceWorkCounts caps{3*n,4,1,1,3,3,3};
    const auto search=dehum_gq_reference_search(input,supports,44100,f,radii,1,branches,caps);
    QVERIFY(search&&search->plans.size()==3U);
    const auto study=dehum_gq_reference_nominal_study(*search,input,oracle,44100,0.,3*n);
    QVERIFY(study&&study->records.size()==3U&&study->unknown_receipts.size()==3U&&study->nominal_best);
    const auto selected=dehum_reference_reconcile_receipts(*search,study->unknown_receipts,true,true,true,true);
    QVERIFY(selected&&!selected->winner_ordinal&&selected->unresolved);
    double best=0.;
    std::optional<std::size_t> winner;
    for(const auto& record:study->records){
        const auto& p=search->plans[record.ordinal].plan;
        const auto y=dehum_reference_crop(input,44100.,p.routing,p.sections,p.region,0,n);
        QVERIFY(y);
        // Independent nominal difference-of-squared-error identity.
        double error_difference=0.;
        for(std::size_t i=0;i<n;++i){
            const auto residual=(*y)[0][i]-(x[i]-hum[i]);
            error_difference+=residual*residual-hum[i]*hum[i];
        }
        QVERIFY(std::abs(error_difference-record.score)<1e-10);
        if(record.score<best){best=record.score;winner=record.ordinal;}
    }
    QVERIFY(study->nominal_best==winner);
    QVERIFY(!dehum_gq_reference_nominal_study(*search,input,oracle,44100,0.,3*n-1));
    QVERIFY(!dehum_gq_reference_nominal_study(*search,input,oracle,44100,-1.,3*n));
    auto damaged=*search;damaged.plans[2].ordinal=1;
    QVERIFY(!dehum_gq_reference_nominal_study(damaged,input,oracle,44100,0.,3*n));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_gq_reference_nominal_study(*search,input,oracle,44100,0.,3*n,&cancel));
}

void ParametricEqTest::dehumReferenceGQ2NativeMatrix()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using namespace rgsml::analysis::internal;
    using rgsml::app::internal::dehum_gq_reference_search;
    using rgsml::app::internal::dehum_gq_reference_nominal_study;
    const DehumReferenceWorkCounts caps{4000000,120,40,200,300,1000,1000};
    std::size_t configs=0,plans=0,rendered=0,compared_samples=0;
    for(const auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL})
        for(std::size_t channels=1;channels<=2;++channels)
            for(const bool harmonic:{true,false}){
                const auto n=static_cast<std::size_t>(fs/2);
                const std::uint64_t f0=harmonic?50:60;
                const double base=static_cast<double>(f0);
                const double rate=static_cast<double>(fs);
                // Deterministic noise-free variant of GQ2 scene; count
                // oracle independently executed with unchanged Python v0.27.
                std::vector<std::vector<double>> pcm(channels,std::vector<double>(n));
                std::vector<std::vector<double>> hum=pcm;
                for(std::size_t c=0;c<channels;++c)
                    for(std::size_t i=0;i<n;++i){
                        const auto time=static_cast<double>(i)/rate;
                        const auto ch=static_cast<double>(c);
                        hum[c][i]=.04*std::sin(2.*std::numbers::pi*(base+.2)*time+.3+ch*.3)
                            +.015*std::sin(2.*std::numbers::pi*2.*(base+.2)*time+.5-ch*.2);
                        pcm[c][i]=hum[c][i]+.035*std::sin(2.*std::numbers::pi*(base+7.)*time+ch*.6)
                            +.06*std::sin(2.*std::numbers::pi*311.*time);
                    }
                std::vector<std::span<const double>> input,oracle;
                for(const auto& ch:pcm)input.push_back(ch);
                for(const auto& ch:hum)oracle.push_back(ch);
                const std::array<DehumHE1Support,1> supports{{{0,n}}};
                const std::array<double,6> f{base-1.,base,base+1.,2.*base-1.,2.*base,2.*base+1.},zero{};
                const std::vector<std::span<const double>> radii(channels,std::span<const double>(zero));
                DehumReferenceBranch branch{std::nullopt,2,2,
                    {{EqFilterType::NOTCH,20.,{}},{EqFilterType::BELL,60.,-18.}},
                    {EqRouting::STEREO},{{static_cast<std::int64_t>(n),0,static_cast<std::int64_t>(n),0,0}}};
                if(harmonic)branch.harmonic=DehumReferenceHarmonicBranch{{{f0-1,1},{f0+1,1}},{1,2}};
                const std::array<DehumReferenceBranch,1> branches{branch};
                const auto result=dehum_gq_reference_search(input,supports,fs,f,radii,2,branches,caps);
                const auto count=channels*(harmonic?36U:60U);
                QVERIFY(result&&result->plans.size()==count);
                const DehumReferenceWorkCounts expected{channels*n*6,channels*9,channels*3,
                    channels*(harmonic?5U:3U),channels*(harmonic?9U:12U),count,count};
                QVERIFY(result->budget.used==expected);
                const auto sample_cap=count*channels*n;
                const auto study=dehum_gq_reference_nominal_study(*result,input,oracle,fs,0.,sample_cap);
                QVERIFY(study&&study->records.size()==count&&study->unknown_receipts.size()==count);
                rendered+=study->records.size();compared_samples+=sample_cap;
                double minimum=0.;std::optional<std::size_t> nominal_best;
                auto unknown=study->unknown_receipts;
                for(std::size_t i=0;i<count;++i){
                    const auto& p=result->plans[i];
                    QCOMPARE(p.ordinal,i);
                    QCOMPARE(p.channel,i/(count/channels));
                    QCOMPARE(p.support_ordinal,std::size_t{0});
                    QCOMPARE(p.branch_ordinal,std::size_t{0});
                    QVERIFY(p.fundamental.has_value()==harmonic);
                    QVERIFY(!p.plan.sections.empty()&&p.plan.sections.size()<=2U);
                    const auto& record=study->records[i];
                    QCOMPARE(record.ordinal,i);
                    QVERIFY(std::isfinite(record.score));
                    if(record.score<minimum){minimum=record.score;nominal_best=i;}
                    QVERIFY(unknown[i].ordinal==i&&!unknown[i].technical&&!unknown[i].spectral
                        &&!unknown[i].local&&!unknown[i].certified_upper);
                }
                QVERIFY(study->nominal_best==nominal_best);
                std::reverse(unknown.begin(),unknown.end());
                const auto selection=dehum_reference_reconcile_receipts(*result,unknown,true,true,true,true);
                QVERIFY(selection&&!selection->winner_ordinal&&selection->unresolved);
                ++configs;plans+=count;
            }
    QCOMPARE(configs,std::size_t{24});
    QCOMPARE(plans,std::size_t{1728});
    QCOMPARE(rendered,plans);
    QCOMPARE(compared_samples,std::size_t{154728000});
    qInfo("GQ2_NATIVE_NOMINAL_RENDER_MATRIX: 24 configurations, 1728 renders, 154728000 channel-frame comparisons, no certified winner");
}

void ParametricEqTest::dehumReferenceGQScanComposition()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using namespace rgsml::analysis::internal;
    using rgsml::app::internal::dehum_gq_reference_search;
    constexpr std::size_t n=22050;
    std::vector<double> x(n);
    for(std::size_t i=0;i<n;++i)x[i]=.04*std::sin(2.*std::numbers::pi*50.*static_cast<double>(i)/44100.);
    const std::array<std::span<const double>,1> input{x};
    const std::array<DehumHE1Support,1> supports{{{0,n}}};
    const std::array<double,3> f{49.,50.,51.},zero{};
    const std::array<std::span<const double>,1> radii{zero};
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{EqFilterType::NOTCH,20.,{}}},
         {EqRouting::STEREO},{{static_cast<std::int64_t>(n),0,static_cast<std::int64_t>(n),0,0}}}}};
    const DehumReferenceWorkCounts caps{3*n,4,1,1,3,3,3};
    const auto result=dehum_gq_reference_search(input,supports,44100,f,radii,1,branches,caps);
    QVERIFY(result&&result->plans.size()==3U&&result->budget.used==caps);
    for(std::size_t i=0;i<3;++i){
        QCOMPARE(result->plans[i].ordinal,i);
        QCOMPARE(result->plans[i].plan.sections[0].frequency_hz,49.+static_cast<double>(i));
    }
    for(std::size_t i=0;i<caps.size();++i){
        auto small_case=caps;--small_case[i];
        QVERIFY(!dehum_gq_reference_search(input,supports,44100,f,radii,1,branches,small_case));
    }
    QVERIFY(!dehum_gq_reference_search(input,supports,44100,f,{},1,branches,caps));
    auto invalid=branches;invalid[0].divisions=0;
    QVERIFY(!dehum_gq_reference_search(input,supports,44100,f,radii,1,invalid,caps));
    std::fill(x.begin(),x.end(),0.);
    const auto empty=dehum_gq_reference_search(input,supports,44100,f,radii,1,branches,caps);
    QVERIFY(empty&&empty->plans.empty()&&empty->budget.used[0]==3*n);
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_gq_reference_search(input,supports,44100,f,radii,1,branches,caps,&cancel));
}

void ParametricEqTest::dehumReferenceCompleteGQReceipts()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    const std::array<double,3> f{49.,50.,51.},a{0.,2.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> input{{{a,zero}}};
    const DehumReferenceSearchBudget budget{{100,4,1,1,3,3,3},{12,0,0,0,0,0,0}};
    const auto he=dehum_reference_compose_he2(f,input,1,1,44100,1,budget);
    QVERIFY(he);
    const std::array<DehumReferenceBranch,1> branches{{
        {std::nullopt,2,1,{{EqFilterType::NOTCH,20.,{}}},
         {EqRouting::STEREO},{{100,0,100,0,0}}}}};
    const auto search=dehum_reference_compose_gh(*he,branches,44100,audio::ChannelLayout::MONO_C,100);
    QVERIFY(search&&search->plans.size()==3U);
    std::array<DehumReferenceComparison,3> receipts{{
        {0,true,true,true,-2.},{1,true,true,true,-2.},{2,true,true,{},std::nullopt}}};
    const auto evaluate=[&](std::span<const DehumReferenceComparison> rows){
        return dehum_reference_reconcile_receipts(*search,rows,true,true,true,true);
    };
    auto selected=evaluate(receipts);
    QVERIFY(selected&&selected->winner_ordinal==0U&&selected->unresolved);
    std::reverse(receipts.begin(),receipts.end());
    selected=evaluate(receipts);
    QVERIFY(selected&&selected->winner_ordinal==0U&&selected->unresolved);
    QVERIFY(!evaluate(std::span<const DehumReferenceComparison>(receipts).first(2)));
    auto malformed=receipts;malformed[0].ordinal=malformed[1].ordinal;
    QVERIFY(!evaluate(malformed));
    malformed=receipts;malformed[0].ordinal=3;
    QVERIFY(!evaluate(malformed));
    QVERIFY(!dehum_reference_reconcile_receipts(*search,receipts,true,true,true,false));
    QVERIFY(!dehum_reference_reconcile_receipts(*search,receipts,false,true,true,true));
    QVERIFY(!dehum_reference_reconcile_receipts(*search,receipts,true,false,true,true));
    QVERIFY(!dehum_reference_reconcile_receipts(*search,receipts,true,true,false,true));
    auto damaged=*search;damaged.budget.used[6]=2;
    QVERIFY(!dehum_reference_reconcile_receipts(damaged,receipts,true,true,true,true));
    damaged=*search;damaged.plans[1].ordinal=0;
    QVERIFY(!dehum_reference_reconcile_receipts(damaged,receipts,true,true,true,true));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_reconcile_receipts(*search,receipts,true,true,true,true,&cancel));
    // Integrate the exact numerical receipt with the existing selector,
    // using actual full-origin renders of the same immutable study tap.
    std::array<double,100> hum{};
    for(std::size_t i=0;i<hum.size();++i)
        hum[i]=.25*std::sin(2.*std::numbers::pi_v<double>*50.*static_cast<double>(i)/44100.);
    const std::array<std::span<const double>,1> pcm{hum};
    const DehumReferenceReceiptPremises admitted{true,true,true,true,true,true,true,true};
    std::array<DehumReferenceComparison,3> measured{};
    std::optional<std::size_t> best_ordinal;
    double best_upper=0.;
    for(const auto& item:search->plans){
        const auto& p=item.plan;
        const auto rendered=dehum_reference_crop(pcm,44100.,p.routing,p.sections,p.region,0,100);
        QVERIFY(rendered&&rendered->size()==1U);
        const std::array<std::span<const double>,1> output{(*rendered)[0]};
        const auto receipt=dehum_reference_pair_receipt(item.ordinal,pcm,output,pcm,
            0.,100,admitted);
        QVERIFY(receipt&&receipt->certified_upper);
        const auto direct=dehum_reference_strict_benefit(hum,(*rendered)[0],hum,0.,100,true,nullptr,true);
        QVERIFY(direct&&direct->finite_upper==receipt->certified_upper);
        measured[item.ordinal]=*receipt;
        if(*receipt->certified_upper<best_upper){
            best_upper=*receipt->certified_upper;best_ordinal=item.ordinal;
        }
    }
    QVERIFY(best_ordinal.has_value());
    const auto scored=evaluate(measured);
    QVERIFY(scored&&scored->winner_ordinal==best_ordinal&&!scored->unresolved);
    std::reverse(measured.begin(),measured.end());
    const auto reversed=evaluate(measured);
    QVERIFY(reversed&&reversed->winner_ordinal==best_ordinal&&!reversed->unresolved);
    const auto no_op=dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,100,admitted);
    QVERIFY(no_op&&no_op->certified_upper==0.);
    auto absent=admitted;absent.independent_bound=false;
    const auto unknown=dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,100,absent);
    QVERIFY(unknown&&!unknown->certified_upper);
    absent=admitted;absent.current=false;
    QVERIFY(!dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,100,absent));
    absent=admitted;absent.actual_pair_verified=false;
    QVERIFY(!dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,100,absent));
    QVERIFY(!dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,99,admitted));
    QVERIFY(!dehum_reference_pair_receipt(0,pcm,pcm,pcm,0.,100,admitted,&cancel));
    for(auto& row:receipts){row.technical={};row.spectral={};row.local={};row.certified_upper={};}
    selected=evaluate(receipts);
    QVERIFY(selected&&!selected->winner_ordinal&&selected->unresolved);
}

void ParametricEqTest::dehumReferenceCumulativeGH()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    const std::array<double,6> f{49.,50.,51.,99.,100.,101.},a{0.,2.,0.,0.,1.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,1> input{{{a,zero}}};
    const DehumReferenceSearchBudget budget{{100,9,3,9,100,36,36},{36,0,0,0,0,0,0}};
    const auto he=dehum_reference_compose_he2(f,input,1,1,44100,2,budget);
    QVERIFY(he);
    const DehumReferenceBranch independent{std::nullopt,2,2,
        {{EqFilterType::NOTCH,20.,{}}},{EqRouting::STEREO},{{100,0,100,0,0}}};
    auto harmonic=independent;
    harmonic.harmonic=DehumReferenceHarmonicBranch{{{49,1},{51,1}},{1,2}};
    const std::array<DehumReferenceBranch,2> branches{harmonic,independent};
    const auto out=dehum_reference_compose_gh(*he,branches,44100,audio::ChannelLayout::MONO_C,100);
    QVERIFY(out&&out->plans.size()==36U);
    const DehumReferenceWorkCounts expected{36,9,3,8,21,36,36};
    QVERIFY(out->budget.used==expected);
    const std::array<std::size_t,6> sizes{3,3,3,3,9,15};
    std::size_t ordinal=0;
    for(std::size_t group=0;group<sizes.size();++group)
        for(std::size_t local=0;local<sizes[group];++local){
            const auto& p=out->plans[ordinal];
            QCOMPARE(p.ordinal,ordinal++);
            QCOMPARE(p.branch_ordinal,group%2);
            QCOMPARE(p.local_ordinal,local);
            QVERIFY(p.probes==he->series[0].sets[group/2]);
            QVERIFY(p.fundamental.has_value()==(group%2==0));
            QVERIFY(p.assignment.empty()==(group%2!=0));
        }
    auto small_case=*he;small_case.budget.caps[6]=35;
    QVERIFY(!dehum_reference_compose_gh(small_case,branches,44100,audio::ChannelLayout::MONO_C,100));
    small_case=*he;// The last independent branch requires two residual line slots,
    // even though it charges only one assignment. Python GH rejects cap 8.
    small_case.budget.caps[3]=8;
    QVERIFY(!dehum_reference_compose_gh(small_case,branches,44100,audio::ChannelLayout::MONO_C,100));
    small_case=*he;small_case.budget.caps[5]=35;
    QVERIFY(!dehum_reference_compose_gh(small_case,branches,44100,audio::ChannelLayout::MONO_C,100));
    const std::array<DehumReferenceSeriesInput,2> trailing_empty{{{a,zero},{zero,zero}}};
    auto empty_budget=budget;empty_budget.caps[1]=10;
    const auto trailing=dehum_reference_compose_he2(f,trailing_empty,2,1,44100,2,empty_budget);
    QVERIFY(trailing&&trailing->series[1].sets.empty()&&trailing->budget.used[2]==3U);
    const std::array<DehumReferenceSeriesInput,1> silent{{{zero,zero}}};
    const auto empty=dehum_reference_compose_he2(f,silent,1,1,44100,2,budget);
    QVERIFY(empty);
    auto invalid=branches;invalid[1].divisions=0;
    QVERIFY(!dehum_reference_compose_gh(*empty,invalid,44100,audio::ChannelLayout::MONO_C,100));
    const auto none=dehum_reference_compose_gh(*empty,branches,44100,audio::ChannelLayout::MONO_C,100);
    QVERIFY(none&&none->plans.empty());
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_compose_gh(*he,branches,44100,audio::ChannelLayout::MONO_C,100,&cancel));
}

void ParametricEqTest::dehumReferenceCumulativeHE2()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,6> f{49.,50.,51.,99.,100.,101.};
    const std::array<double,6> two{0.,2.,0.,0.,1.,0.},one{0.,2.,0.,0.,0.,0.},zero{};
    const std::array<DehumReferenceSeriesInput,4> input{{{two,zero},{one,zero},{zero,zero},{two,zero}}};
    const DehumReferenceSearchBudget budget{{100,23,7,10,10,10,10},{72,0,0,0,0,0,0}};
    const auto out=dehum_reference_compose_he2(f,input,2,2,44100,2,budget);
    QVERIFY(out&&out->series.size()==4U);
    const DehumReferenceWorkCounts expected{72,23,7,0,0,0,0};
    QVERIFY(out->budget.used==expected);
    const std::vector<std::vector<std::size_t>> both{{1},{4},{1,4}};
    QVERIFY(out->series[0].sets==both&&out->series[3].sets==both);
    QVERIFY(out->series[2].sets.empty()&&out->series[2].peaks.size()==6U);
    for(std::size_t i=0;i<4;++i){
        QCOMPARE(out->series[i].support_ordinal,i/2);
        QCOMPARE(out->series[i].channel,i%2);
    }
    auto small_case=budget;small_case.caps[1]=22;
    QVERIFY(!dehum_reference_compose_he2(f,input,2,2,44100,2,small_case));
    small_case=budget;small_case.caps[2]=6;
    QVERIFY(!dehum_reference_compose_he2(f,input,2,2,44100,2,small_case));
    auto invalid=input;invalid[3].radii={};
    QVERIFY(!dehum_reference_compose_he2(f,invalid,2,2,44100,2,budget));
    QVERIFY(!dehum_reference_compose_he2(f,input,4,2,44100,2,budget));
    QVERIFY(budget.used[1]==0U&&budget.used[2]==0U);
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_compose_he2(f,input,2,2,44100,2,budget,&cancel));
}

void ParametricEqTest::dehumReferenceExactBandProjection()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    const auto f=dehum_reference_frequency_from_binary64(49.125);
    QVERIFY((f&&*f==F{393,8}));
    const auto p=dehum_reference_frequency_from_binary64(std::nextafter(50.,51.));
    QVERIFY(p&&dehum_reference_frequency_binary64(*p)==std::nextafter(50.,51.));
    QVERIFY(!dehum_reference_frequency_from_binary64(std::numeric_limits<double>::denorm_min()));
    QVERIFY(!dehum_reference_frequency_from_binary64(-1.));
    QVERIFY(!dehum_reference_frequency_from_binary64(0.));
    QVERIFY(!dehum_reference_frequency_from_binary64((std::numeric_limits<double>::max)()));
    for(unsigned n=1;n<1000;++n){
        const double x=static_cast<double>(n)/32.;
        const auto exact=dehum_reference_frequency_from_binary64(x);
        QVERIFY(exact&&dehum_reference_frequency_binary64(*exact)==x);
    }
    const std::array<DehumReferenceSearchBand,3> bands{{
        {1,49.125,50.5},{3,50.5,60.},{5,99.125,100.5}}};
    const std::array<std::size_t,2> selected{1,5};
    const auto out=dehum_reference_project_disjoint_bands(bands,selected,44100);
    QVERIFY(out&&out->size()==2U);
    QVERIFY(((*out)[0].low==F{393,8}&&(*out)[0].high==F{101,2}));
    QVERIFY(((*out)[1].low==F{793,8}&&(*out)[1].high==F{201,2}));
    const std::array<std::size_t,2> touching{1,3},reversed{5,1},duplicate{1,1},missing{1,4};
    QVERIFY(!dehum_reference_project_disjoint_bands(bands,touching,44100));
    QVERIFY(!dehum_reference_project_disjoint_bands(bands,reversed,44100));
    QVERIFY(!dehum_reference_project_disjoint_bands(bands,duplicate,44100));
    QVERIFY(!dehum_reference_project_disjoint_bands(bands,missing,44100));
    auto invalid=bands;invalid[1].high=22050.;
    QVERIFY(!dehum_reference_project_disjoint_bands(invalid,selected,44100));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_project_disjoint_bands(bands,selected,44100,&cancel));
}

void ParametricEqTest::dehumReferenceDisjointSpectralSets()
{
    using namespace rgsml::dsp::internal;
    const std::array<DehumReferenceSearchBand,4> bands{{
        {1,40.,49.},{3,49.,60.},{5,61.,70.},{7,71.,80.}}};
    const auto actual=dehum_reference_disjoint_sets(bands,3,20,11);
    const std::vector<std::vector<std::size_t>> expected{
        {1},{3},{5},{7},{1,5},{1,7},{3,5},{3,7},{5,7},{1,5,7},{3,5,7}};
    QVERIFY(actual&&actual->cells==20U&&actual->sets==expected);
    QVERIFY(!dehum_reference_disjoint_sets(bands,3,19,11));
    QVERIFY(!dehum_reference_disjoint_sets(bands,3,20,10));
    for(unsigned code=0;code<243U;++code){
        auto remaining=code;
        std::array<DehumReferenceSearchBand,5> input{};
        double low=10.;
        for(std::size_t i=0;i<input.size();++i){
            low+=1.+static_cast<double>(remaining%3U);remaining/=3U;
            input[i]={2*i+1,low,low+2.};
        }
        for(std::size_t cap=1;cap<=5;++cap){
            std::vector<std::vector<std::size_t>> oracle;
            for(unsigned mask=1;mask<32U;++mask){
                if(static_cast<std::size_t>(std::popcount(mask))>cap)continue;
                std::vector<std::size_t> chosen;
                std::optional<double> end;
                bool valid=true;
                for(std::size_t i=0;i<input.size();++i)if(mask&(1U<<i)){
                    if(end&&input[i].low<=*end){valid=false;break;}
                    chosen.push_back(input[i].probe_index);end=input[i].high;
                }
                if(valid)oracle.push_back(std::move(chosen));
            }
            std::sort(oracle.begin(),oracle.end(),[](const auto& a,const auto& b){
                return a.size()!=b.size()?a.size()<b.size():a<b;
            });
            const auto out=dehum_reference_disjoint_sets(input,cap,36,oracle.size());
            QVERIFY(out&&out->sets==oracle);
            QVERIFY(!dehum_reference_disjoint_sets(input,cap,36,oracle.size()-1));
        }
    }
    const auto empty=dehum_reference_disjoint_sets({},3,1,1);
    QVERIFY(empty&&empty->cells==1U&&empty->sets.empty());
    auto invalid=bands;invalid[1].probe_index=invalid[0].probe_index;
    QVERIFY(!dehum_reference_disjoint_sets(invalid,3,20,11));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_disjoint_sets(bands,3,20,11,&cancel));
}

void ParametricEqTest::dehumReferenceConditionalSpectralPeaks()
{
    using namespace rgsml::dsp::internal;
    using K=DehumConditionalPeakKind;
    const std::array<double,3> f{49.,50.,51.};
    for(unsigned code=0;code<4096U;++code){
        auto remaining=code;
        std::array<double,3> a{},r{};
        for(auto& x:a){x=remaining%4U;remaining/=4U;}
        for(auto& x:r){x=remaining%4U;remaining/=4U;}
        const auto out=dehum_reference_conditional_peaks(f,a,r,44100,3);
        QVERIFY(out&&out->size()==3U);
        const double lower=std::max(0.,a[1]-r[1]),upper=a[1]+r[1];
        const double adjacent_upper=std::max(a[0]+r[0],a[2]+r[2]);
        const double adjacent_lower=std::max({0.,a[0]-r[0],a[2]-r[2]});
        const auto expected=lower>adjacent_upper?K::strict:upper<=adjacent_lower?K::not_strict:K::unresolved;
        QVERIFY((*out)[0].kind==K::edge_unassessed&&(*out)[2].kind==K::edge_unassessed);
        QVERIFY((*out)[1].kind==expected);
        QVERIFY((*out)[1].search_band.has_value()==(expected==K::strict));
    }
    const auto tiny=std::numeric_limits<double>::denorm_min();
    const auto huge=(std::numeric_limits<double>::max)();
    QVERIFY(dehum_reference_compare_one_to_three(huge,huge,tiny,0.)<0);
    QVERIFY(dehum_reference_compare_one_to_three(huge,huge,huge,huge)<0);
    QVERIFY(dehum_reference_compare_one_to_three(2*tiny,tiny,tiny,0.)==0);
    QVERIFY(dehum_reference_compare_one_to_three(1.,.5,.25,.25)==0);
    QVERIFY(dehum_reference_compare_one_to_three(1.,.5,.25,tiny)>0);
    const std::array<double,3> a{1.,2.,1.},r{0.,1.,0.};
    const auto unresolved=dehum_reference_conditional_peaks(f,a,r,44100,3);
    QVERIFY(unresolved&&(*unresolved)[1].kind==K::unresolved);
    auto invalid=r;invalid[0]=-1.;
    QVERIFY(!dehum_reference_conditional_peaks(f,a,invalid,44100,3));
    QVERIFY(!dehum_reference_conditional_peaks(f,a,{},44100,3));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_conditional_peaks(f,a,r,44100,3,&cancel));
}

void ParametricEqTest::dehumReferenceNominalSpectralPeaks()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,7> f{40.,48.,49.,51.,60.,72.,80.};
    for(unsigned code=0;code<2187U;++code){
        auto remaining=code;
        std::array<double,7> a{};
        for(auto& value:a){value=static_cast<double>(remaining%3U);remaining/=3U;}
        const auto out=dehum_reference_nominal_peaks(f,a,44100,7);
        QVERIFY(out&&out->size()==7U);
        for(std::size_t i=0;i<f.size();++i){
            const auto& r=(*out)[i];
            QCOMPARE(r.probe_index,i);
            QCOMPARE(r.frequency,f[i]);QCOMPARE(r.amplitude,a[i]);
            if(i==0||i==f.size()-1){
                QVERIFY(r.kind==DehumNominalPeakKind::edge_unassessed&&!r.search_band);
            }else{
                const bool strict=a[i]>std::max(a[i-1],a[i+1]);
                QVERIFY(r.kind==(strict?DehumNominalPeakKind::strict:DehumNominalPeakKind::not_strict));
                QVERIFY(r.search_band.has_value()==strict);
                if(strict){
                    QCOMPARE(r.search_band->first,f[i-1]);
                    QCOMPARE(r.search_band->second,f[i+1]);
                }
            }
        }
    }
    const std::array<double,7> a{0.,1.,0.,1.,0.,0.,1.};
    const auto out=dehum_reference_nominal_peaks(f,a,44100,7);
    QVERIFY(out&&(*out)[1].search_band&&(*out)[3].search_band);
    QCOMPARE((*out)[1].search_band->second,(*out)[3].search_band->first); // touching alternatives preserved
    QVERIFY(!dehum_reference_nominal_peaks(f,a,44100,6));
    auto bad=f;bad[6]=22050.;
    QVERIFY(!dehum_reference_nominal_peaks(bad,a,44100,7));
    bad=f;bad[2]=bad[1];
    QVERIFY(!dehum_reference_nominal_peaks(bad,a,44100,7));
    auto invalid=a;invalid[0]=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!dehum_reference_nominal_peaks(f,invalid,44100,7));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_nominal_peaks(f,a,44100,7,&cancel));
}

void ParametricEqTest::dehumReferenceCompleteIndependentPlans()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using B=DehumReferenceFrequencyBand;
    const std::array<B,3> bands{{{{10,1},{11,1}},{{49,1},{51,1}},{{99,1},{101,1}}}};
    const std::array<DehumReferenceShapeOption,1> options{{{EqFilterType::NOTCH,20.,{}}}};
    const std::array<EqRouting,1> routes{EqRouting::STEREO};
    const std::array<DehumT1Geometry,1> scopes{{{100,0,100,0,0}}};
    const auto plans=dehum_reference_materialize_independent(bands,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,3,9,15);
    QVERIFY(plans&&plans->grid_work_upper==9U&&plans->grid_nodes==6U&&plans->plans.size()==15U);
    for(std::size_t i=0;i<15;++i){
        const auto& p=plans->plans[i];
        QCOMPARE(p.provenance.ordinal,i);
        if(i<6){
            QCOMPARE(p.sections.size(),std::size_t{1});
            QCOMPARE(p.provenance.choices[0].line_index,i<3?std::size_t{1}:std::size_t{2});
            QCOMPARE(p.sections[0].frequency_hz,static_cast<double>(i<3?49+i:99+i-3));
        }else{
            QCOMPARE(p.sections.size(),std::size_t{2});
            QCOMPARE(p.sections[0].frequency_hz,static_cast<double>(49+(i-6)/3));
            QCOMPARE(p.sections[1].frequency_hz,static_cast<double>(99+(i-6)%3));
        }
    }
    QVERIFY(!dehum_reference_materialize_independent(bands,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,3,8,15));
    QVERIFY(!dehum_reference_materialize_independent(bands,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,3,9,14));
    const std::array<B,1> outside{{{{10,1},{11,1}}}};
    const auto empty=dehum_reference_materialize_independent(outside,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,1,3,3);
    QVERIFY(empty&&empty->grid_work_upper==3U&&empty->grid_nodes==0U&&empty->plans.empty());
    auto invalid=options;invalid[0].depth_db=-1.;
    QVERIFY(!dehum_reference_materialize_independent(outside,44100,
        audio::ChannelLayout::MONO_C,100,2,invalid,routes,scopes,2,1,3,3));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_materialize_independent(bands,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,3,9,15,&cancel));
}

void ParametricEqTest::dehumReferenceCompleteHarmonicPlans()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using B=DehumReferenceFrequencyBand;
    const std::array<B,2> bands{{{{49,1},{51,1}},{{99,1},{101,1}}}};
    const std::array<std::uint64_t,4> k{1,2,3,4};
    const B f0{{1,1},{100,1}};
    const std::array<DehumReferenceShapeOption,1> options{{{EqFilterType::NOTCH,20.,{}}}};
    const std::array<EqRouting,1> routes{EqRouting::STEREO};
    const std::array<DehumT1Geometry,1> scopes{{{100,0,100,0,0}}};
    const auto plans=dehum_reference_materialize_harmonic(bands,k,f0,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,6,6,18);
    QVERIFY(plans&&plans->assignments==6U&&plans->grid_nodes==6U&&plans->plans.size()==18U);
    for(std::size_t i=0;i<18;++i){
        const auto& p=plans->plans[i];
        QCOMPARE(p.ordinal,i);
        QCOMPARE(p.assignment_ordinal,i<9?std::size_t{0}:std::size_t{4});
        QCOMPARE(p.grid_ordinal,(i%9)/3);
        QCOMPARE(p.plan.provenance.ordinal,i%3);
        const auto& twin=plans->plans[(i+9)%18];
        QVERIFY(p.assignment!=twin.assignment);
        QVERIFY(p.plan.sections.size()==twin.plan.sections.size());
        for(std::size_t j=0;j<p.plan.sections.size();++j)
            QCOMPARE(p.plan.sections[j].frequency_hz,twin.plan.sections[j].frequency_hz);
    }
    QVERIFY(!dehum_reference_materialize_harmonic(bands,k,f0,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,6,6,17));
    const std::array<std::uint64_t,2> incompatible{1,3};
    const auto empty=dehum_reference_materialize_harmonic(bands,incompatible,f0,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,2,1,1);
    QVERIFY(empty&&empty->assignments==1U&&empty->grid_nodes==0U&&empty->plans.empty());
    auto invalid=options;invalid[0].q=1.;
    QVERIFY(!dehum_reference_materialize_harmonic(bands,incompatible,f0,44100,
        audio::ChannelLayout::MONO_C,100,2,invalid,routes,scopes,2,2,1,1));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_materialize_harmonic(bands,k,f0,44100,
        audio::ChannelLayout::MONO_C,100,2,options,routes,scopes,2,6,6,18,&cancel));
}

void ParametricEqTest::dehumReferencePhysicalPlanGroup()
{
    using namespace rgsml::dsp;
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    const std::vector<std::vector<F>> lines{{{49,1},{50,1}}, {}, {{100,1}}};
    const std::array<DehumReferenceShapeOption,2> options{{
        {EqFilterType::NOTCH,20.,{}},{EqFilterType::BELL,60.,-18.}}};
    const std::array<EqRouting,2> routes{EqRouting::STEREO,EqRouting::MID};
    const std::array<DehumT1Geometry,2> scopes{{{100,0,100,0,0},{100,10,90,2,2}}};
    const auto plans=dehum_reference_materialize_group(lines,44100,audio::ChannelLayout::STEREO_LR,
        100,options,routes,scopes,2,56);
    QVERIFY(plans&&plans->size()==56U);
    for(std::size_t i=0;i<plans->size();++i){
        const auto& p=(*plans)[i];
        QCOMPARE(p.provenance.ordinal,i);
        QVERIFY(dehum_p1_p3_structurally_valid(p.routing,p.sections,44100.,audio::ChannelLayout::STEREO_LR));
        QVERIFY(dehum_t1_geometry_valid(p.region));
        for(std::size_t j=0;j<p.sections.size();++j){
            const auto c=p.provenance.choices[j];
            const auto& s=p.sections[j];
            QVERIFY(c.line_index!=1U&&s.enabled);
            QCOMPARE(s.frequency_hz,static_cast<double>(lines[c.line_index][c.choice_index/2].numerator));
            QVERIFY(s.shape==options[c.choice_index%2].shape);
            QCOMPARE(s.q,options[c.choice_index%2].q);
            QVERIFY(s.depth_db==options[c.choice_index%2].depth_db);
        }
    }
    QVERIFY((*plans)[0].sections.size()==1U&&(*plans)[0].sections[0].frequency_hz==49.);
    QVERIFY((*plans)[24].sections.size()==2U);
    QVERIFY((*plans)[55].sections[0].frequency_hz==50.);
    QVERIFY(!dehum_reference_materialize_group(lines,44100,audio::ChannelLayout::STEREO_LR,
        100,options,routes,scopes,2,55));
    QVERIFY(!dehum_reference_materialize_group(lines,44100,audio::ChannelLayout::MONO_C,
        100,options,routes,scopes,2,56));
    const std::vector<std::vector<F>> empty(2);
    const auto none=dehum_reference_materialize_group(empty,44100,audio::ChannelLayout::STEREO_LR,
        100,options,routes,scopes,2,56);
    QVERIFY(none&&none->empty());
    auto invalid=options;invalid[1].depth_db=0.;
    QVERIFY(!dehum_reference_materialize_group(empty,44100,audio::ChannelLayout::STEREO_LR,
        100,invalid,routes,scopes,2,56));
    auto duplicate=options;duplicate[1]=duplicate[0];
    QVERIFY(!dehum_reference_materialize_group(empty,44100,audio::ChannelLayout::STEREO_LR,
        100,duplicate,routes,scopes,2,56));
    auto bad_scope=scopes;bad_scope[1].source_frames=101;
    QVERIFY(!dehum_reference_materialize_group(empty,44100,audio::ChannelLayout::STEREO_LR,
        100,options,routes,bad_scope,2,56));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_materialize_group(lines,44100,audio::ChannelLayout::STEREO_LR,
        100,options,routes,scopes,2,56,&cancel));
}

void ParametricEqTest::dehumReferenceExactBinary64Centres()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    const auto bits=[](F f){
        const auto value=dehum_reference_frequency_binary64(f);
        return value?std::bit_cast<std::uint64_t>(*value):std::uint64_t{0};
    };
    QCOMPARE(bits({1,3}),std::uint64_t{0x3fd5555555555555ULL});
    QCOMPARE(bits({2,3}),std::uint64_t{0x3fe5555555555555ULL});
    QCOMPARE(bits({9007199254740993ULL,1}),std::uint64_t{0x4340000000000000ULL});
    QCOMPARE(bits({9007199254740995ULL,1}),std::uint64_t{0x4340000000000002ULL});
    const auto max=(std::numeric_limits<std::uint64_t>::max)();
    QCOMPARE(bits({max,1}),std::uint64_t{0x43f0000000000000ULL});
    QCOMPARE(bits({1,max}),std::uint64_t{0x3bf0000000000000ULL});
    QCOMPARE(bits({max,max}),std::uint64_t{0x3ff0000000000000ULL});
    QVERIFY(!dehum_reference_frequency_binary64({0,1}));
    QVERIFY(!dehum_reference_frequency_binary64({1,0}));
    // Both integer operands exactly representable here: one native division
    // under the test suite's RN environment is an independent small oracle.
    for(std::uint64_t n=1;n<=64;++n)
        for(std::uint64_t d=1;d<=64;++d)
            QCOMPARE(bits({n,d}),std::bit_cast<std::uint64_t>(static_cast<double>(n)/static_cast<double>(d)));
    const std::vector<std::vector<F>> grids{{{20,1},{41,2}}, {}, {{19845,1}}};
    const auto out=dehum_reference_binary64_centres(grids,44100);
    QVERIFY((out&&*out==std::vector<std::vector<double>>{{20.,20.5},{},{19845.}}));
    const std::vector<std::vector<F>> out_of_range{{{19846,1}}};
    QVERIFY(!dehum_reference_binary64_centres(out_of_range,44100));
    QVERIFY(dehum_reference_binary64_centres(out_of_range,48000));
    const std::vector<std::vector<F>> collision{{{50,1},{5000000000000000001ULL,100000000000000000ULL}}};
    QVERIFY(dehum_frequency_compare(collision[0][0],collision[0][1])<0);
    QVERIFY(!dehum_reference_binary64_centres(collision,44100));
    const std::vector<std::vector<F>> cross_collision{{collision[0][0]},{collision[0][1]}};
    QVERIFY(!dehum_reference_binary64_centres(cross_collision,44100));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_binary64_centres(grids,44100,&cancel));
}


void ParametricEqTest::dehumReferenceCompleteHarmonicGrids()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    using B=DehumReferenceFrequencyBand;
    const std::array<B,2> bands{{{{49,1},{51,1}},{{99,1},{101,1}}}};
    const std::array<std::uint64_t,4> k{1,2,3,4};
    const B f0{{1,1},{100,1}};
    const auto out=dehum_reference_harmonic_grids(bands,k,f0,44100,2,6,6);
    QVERIFY(out&&out->assignment_count==6U&&out->grid_count==6U&&out->nodes.size()==6U);
    const std::array<F,3> first{{{99,2},{50,1},{101,2}}};
    const std::array<F,3> second{{{99,4},{25,1},{101,4}}};
    for(std::size_t j=0;j<3;++j){
        const auto& a=out->nodes[j];
        const auto& b=out->nodes[j+3];
        QVERIFY(a.assignment_ordinal==0U&&b.assignment_ordinal==4U);
        QVERIFY(a.grid_ordinal==j&&b.grid_ordinal==j);
        QVERIFY(a.fundamental==first[j]&&b.fundamental==second[j]);
        QVERIFY(a.lines==b.lines); // duplicate physical banks, distinct hypotheses
        QVERIFY(a.assignment!=b.assignment);
        QVERIFY(a.lines.size()==2U&&a.lines[0].size()==1U&&a.lines[1].size()==1U);
    }
    QVERIFY(!dehum_reference_harmonic_grids(bands,k,f0,44100,2,6,5));
    QVERIFY(!dehum_reference_harmonic_grids(bands,k,f0,44100,2,5,6));
    const std::array<B,2> points{{{{50,1},{50,1}},{{100,1},{100,1}}}};
    const auto single=dehum_reference_harmonic_grids(points,k,f0,44100,200,6,2);
    QVERIFY(single&&single->grid_count==2U&&single->nodes.size()==2U);
    const std::array<std::uint64_t,2> invalid_k{1,3};
    const auto empty=dehum_reference_harmonic_grids(bands,invalid_k,f0,44100,2,2,1);
    QVERIFY(empty&&empty->assignment_count==1U&&empty->grid_count==0&&empty->nodes.empty());
    const std::array<B,2> low_bands{{{{10,1},{10,1}},{{20,1},{20,1}}}};
    const std::array<std::uint64_t,2> low_k{1,2};
    const auto low=dehum_reference_harmonic_grids(low_bands,low_k,f0,44100,2,2,1);
    QVERIFY(low&&low->nodes.size()==1U);
    QVERIFY(low->nodes[0].lines[0].empty());
    QVERIFY((low->nodes[0].lines[1]==std::vector<F>{{20,1}}));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_harmonic_grids(bands,k,f0,44100,2,6,6,&cancel));
}

void ParametricEqTest::dehumReferenceTechnicalFrequencyGrids()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    using B=DehumReferenceFrequencyBand;
    const std::array<B,4> bands{{{{1,1},{19,1}},{{19,1},{21,1}},{{50,1},{51,1}},{{19844,1},{19846,1}}}};
    // Touching observed closed bands are invalid, even outside the filter envelope.
    QVERIFY(!dehum_reference_independent_grids(bands,44100,2,20));
    auto disjoint=bands;disjoint[0].high={18,1};
    const auto grids=dehum_reference_independent_grids(disjoint,44100,2,9);
    QVERIFY(grids&&grids->size()==4U&&(*grids)[0].empty());
    QVERIFY(((*grids)[1]==std::vector<F>{{20,1},{41,2},{21,1}}));
    QVERIFY(((*grids)[2]==std::vector<F>{{50,1},{101,2},{51,1}}));
    QVERIFY(((*grids)[3]==std::vector<F>{{19844,1},{39689,2},{19845,1}}));
    QVERIFY(!dehum_reference_independent_grids(disjoint,44100,2,8));
    QVERIFY(!dehum_reference_independent_grids(disjoint,32000,2,20));
    const std::array<std::uint64_t,4> k{1,2,1984,1985};
    const auto centres=dehum_reference_harmonic_centres(k,{10,1},44100);
    QVERIFY(centres&&centres->size()==4U);
    QVERIFY(!(*centres)[0]&&!(*centres)[3]);
    QVERIFY(((*centres)[1]&&*(*centres)[1]==F{20,1}));
    QVERIFY(((*centres)[2]&&*(*centres)[2]==F{19840,1}));
    const auto at48=dehum_reference_harmonic_centres(k,{10,1},48000);
    QVERIFY((at48&&(*at48)[3]&&*(*at48)[3]==F{19850,1}));
    for(const auto fs:{44100ULL,48000ULL,88200ULL,96000ULL,176400ULL,192000ULL}){
        const auto technical=dehum_reference_technical_frequency_band(fs);
        QVERIFY((technical&&technical->low==F{20,1}));
        QVERIFY((technical->high==F{fs==44100ULL?19845ULL:20000ULL,1}));
    }
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_independent_grids(disjoint,44100,2,20,&cancel));
    QVERIFY(!dehum_reference_harmonic_centres(k,{10,1},44100,&cancel));
}

void ParametricEqTest::dehumReferenceExactFrequencyGrid()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    using B=DehumReferenceFrequencyBand;
    const auto grid=dehum_reference_frequency_grid(B{{99,2},{101,2}},2,3);
    QVERIFY((grid&&*grid==std::vector<F>{{99,2},{50,1},{101,2}}));
    const auto singleton=dehum_reference_frequency_grid(B{{100,2},{50,1}},100,1);
    QVERIFY((singleton&&*singleton==std::vector<F>{{50,1}}));
    QVERIFY(!dehum_reference_frequency_grid(B{{99,2},{101,2}},2,2));
    QVERIFY(!dehum_reference_frequency_grid(B{{2,1},{1,1}},1,2));
    QVERIFY(!dehum_reference_frequency_grid(B{{1,1},{2,1}},0,2));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_frequency_grid(B{{1,1},{2,1}},1,2,&cancel));
    const auto max=(std::numeric_limits<std::uint64_t>::max)();
    QVERIFY(!dehum_frequency_multiply({max,1},2));
    const auto product=dehum_frequency_multiply({1,max},max);
    QVERIFY((product&&*product==F{1,1}));
    QVERIFY(!dehum_frequency_add({max,1},{1,1}));
    QVERIFY(!dehum_reference_frequency_grid(B{{1,max},{2,max}},2,3));
    for(std::uint64_t lo=1;lo<=8;++lo)
        for(std::uint64_t hi=lo+1;hi<=10;++hi)
            for(std::uint64_t m=1;m<=12;++m){
                const auto nodes=dehum_reference_frequency_grid(B{{lo,3},{hi,3}},m,13);
                QVERIFY(nodes&&nodes->size()==m+1);
                for(std::uint64_t j=0;j<=m;++j){
                    const auto n=(*nodes)[static_cast<std::size_t>(j)];
                    // Small independent cross-product oracle.
                    QCOMPARE(n.numerator*(3*m),n.denominator*(lo*(m-j)+hi*j));
                }
            }
}

void ParametricEqTest::dehumReferenceHarmonicAssignmentSearch()
{
    using namespace rgsml::dsp::internal;
    using B=DehumReferenceFrequencyBand;
    const B f0{{1,1},{100,1}};
    const DehumReferenceFrequency nyquist{22050,1};
    const std::array<B,2> bands{{{{49,1},{51,1}},{{99,1},{101,1}}}};
    const std::array<std::uint64_t,4> k{1,2,3,4};
    const auto actual=dehum_reference_harmonic_hypotheses(bands,k,f0,nyquist,6);
    QVERIFY(actual&&actual->assignment_count==6U);
    QCOMPARE(actual->compatible.size(),std::size_t{2});
    QCOMPARE(actual->compatible[0].assignment_ordinal,std::size_t{0});
    QCOMPARE(actual->compatible[1].assignment_ordinal,std::size_t{4});
    QVERIFY((actual->compatible[0].indices==std::vector<std::uint64_t>{1,2}));
    QVERIFY((actual->compatible[1].indices==std::vector<std::uint64_t>{2,4}));
    const auto repeat=dehum_reference_harmonic_hypotheses(bands,k,f0,nyquist,6);
    QVERIFY(repeat&&repeat->compatible==actual->compatible);
    QVERIFY(!dehum_reference_harmonic_hypotheses(bands,k,f0,nyquist,5));
    const std::array<std::uint64_t,1> short_k{1};
    const auto empty=dehum_reference_harmonic_hypotheses(bands,short_k,f0,nyquist,2);
    QVERIFY(empty&&empty->assignment_count==0&&empty->compatible.empty());
    const std::array<std::uint64_t,2> invalid{2,1};
    QVERIFY(!dehum_reference_harmonic_hypotheses(bands,invalid,f0,nyquist,2));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_harmonic_hypotheses(bands,k,f0,nyquist,6,&cancel));
    for(std::size_t n=1;n<=12;++n)
        for(std::size_t b=1;b<=n+1;++b){
            std::size_t expected=0;
            for(unsigned mask=1;mask<(1U<<n);++mask)
                if(static_cast<std::size_t>(std::popcount(mask))==b)++expected;
            const auto cap=std::max({b,expected,std::size_t{1}});
            const auto count=dehum_reference_assignment_count(n,b,cap);
            QVERIFY(count&&*count==expected);
            if(expected>b)QVERIFY(!dehum_reference_assignment_count(n,b,expected-1));
        }
    const auto max=(std::numeric_limits<std::size_t>::max)();
    QVERIFY(!dehum_reference_assignment_count(max,2,max));
}

void ParametricEqTest::dehumReferenceExactHarmonicIntersection()
{
    using namespace rgsml::dsp::internal;
    using F=DehumReferenceFrequency;
    using B=DehumReferenceFrequencyBand;
    const F nyquist{22050,1};
    const B f0{{40,1},{70,1}};
    const std::array<B,2> bands{{{{49,1},{51,1}},{{99,1},{101,1}}}};
    const std::array<std::uint64_t,2> k12{1,2},k13{1,3},k23{2,3};
    const auto a=dehum_reference_harmonic_intersection(bands,k12,f0,nyquist);
    QVERIFY(a&&a->compatible);
    QVERIFY((a->compatible->low==F{99,2}));
    QVERIFY((a->compatible->high==F{101,2}));
    for(const auto& k:{k13,k23}){
        const auto b=dehum_reference_harmonic_intersection(bands,k,f0,nyquist);
        QVERIFY(b&&!b->compatible);
    }
    const std::array<B,2> points{{{{100,2},{50,1}},{{150,1},{150,1}}}};
    const auto point=dehum_reference_harmonic_intersection(points,k13,f0,nyquist);
    QVERIFY(point&&point->compatible);
    QVERIFY((point->compatible->low==F{50,1}));
    QVERIFY(point->compatible->low==point->compatible->high);
    const std::array<std::uint64_t,2> bad{1,1};
    QVERIFY(!dehum_reference_harmonic_intersection(bands,bad,f0,nyquist));
    const std::array<B,2> touching{{{{49,1},{51,1}},{{51,1},{52,1}}}};
    QVERIFY(!dehum_reference_harmonic_intersection(touching,k12,f0,nyquist));
    const std::array<B,2> invalid{{{{1,1},{2,1}},{{3,1},{1,0}}}};
    QVERIFY(!dehum_reference_harmonic_intersection(invalid,k12,f0,nyquist));
    const auto max=std::numeric_limits<std::uint64_t>::max();
    QVERIFY(dehum_frequency_compare({max,max-1},{max-1,max-2})<0);
    QVERIFY(dehum_frequency_compare({max-1,max},{max-2,max-1})>0);
    QVERIFY(dehum_frequency_compare({max,max},{1,1})==0);
    QVERIFY(!dehum_frequency_divide({1,max},2));
    const auto reduced=dehum_frequency_divide({max,max},2);
    QVERIFY((reduced&&*reduced==F{1,2}));
    for(std::uint64_t n=1;n<=10;++n)
        for(std::uint64_t m=1;m<=10;++m)
            for(std::uint64_t p=1;p<=10;++p)
                for(std::uint64_t q=1;q<=10;++q){
                    const int expected=n*q<p*m?-1:n*q>p*m?1:0;
                    QCOMPARE(dehum_frequency_compare({n,m},{p,q}),expected);
                }
}

void ParametricEqTest::dehumReferenceCanonicalBankOrdinals()
{
    using namespace rgsml::dsp::internal;
    const std::array<std::size_t,4> weights{2,0,1,2};
    const auto plans=dehum_reference_bank_ordinals(weights,2,2,2,52);
    QVERIFY(plans&&plans->size()==52U);
    // Independent literal list of size-ordered subsets and Cartesian choices.
    const std::vector<std::vector<DehumReferenceBankChoice>> expected{
        {{0,0}},{{0,1}},{{2,0}},{{3,0}},{{3,1}},
        {{0,0},{2,0}},{{0,1},{2,0}},
        {{0,0},{3,0}},{{0,0},{3,1}},{{0,1},{3,0}},{{0,1},{3,1}},
        {{2,0},{3,0}},{{2,0},{3,1}}
    };
    std::size_t ordinal=0;
    for(const auto& bank:expected)
        for(std::size_t r=0;r<2;++r)
            for(std::size_t s=0;s<2;++s){
                const auto& item=(*plans)[ordinal];
                QCOMPARE(item.ordinal,ordinal);
                QVERIFY(item.choices==bank);
                QCOMPARE(item.route_index,r);
                QCOMPARE(item.scope_index,s);
                ++ordinal;
            }
    const auto repeated=dehum_reference_bank_ordinals(weights,2,2,2,52);
    QVERIFY(repeated&&*repeated==*plans);
    QVERIFY(!dehum_reference_bank_ordinals(weights,2,2,2,51));
    const std::array<std::size_t,3> none{};
    const auto empty=dehum_reference_bank_ordinals(none,2,1,1,1);
    QVERIFY(empty&&empty->empty());
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_bank_ordinals(weights,2,2,2,52,&cancel));
}

void ParametricEqTest::dehumReferenceBoundedSearchCounting()
{
    using namespace rgsml::dsp::internal;
    // Independent exhaustive subset oracle on every five-line weight vector.
    for(unsigned code=0;code<243U;++code){
        auto remaining=code;
        std::array<std::size_t,5> weights{};
        for(auto& weight:weights){weight=remaining%3U;remaining/=3U;}
        for(std::size_t cap=1;cap<=5;++cap){
            std::size_t expected=0;
            for(unsigned mask=1;mask<32U;++mask){
                if(static_cast<std::size_t>(std::popcount(mask))>cap)continue;
                std::size_t ways=1;
                for(std::size_t i=0;i<weights.size();++i)
                    if(mask&(1U<<i))ways*=weights[i];
                expected+=ways;
            }
            expected*=6;
            const auto actual=dehum_reference_bank_count(weights,cap,2,3,std::max(expected,std::size_t{1}));
            QVERIFY(actual&&*actual==expected);
            if(expected>1)QVERIFY(!dehum_reference_bank_count(weights,cap,2,3,expected-1));
        }
    }
    std::array<std::size_t,13> ones{};ones.fill(1);
    const auto full=dehum_reference_bank_count(ones,12,1,1,8190);
    QVERIFY(full&&*full==8190U);
    QVERIFY(!dehum_reference_bank_count(ones,12,1,1,8189));
    const std::array<std::size_t,2> extreme{(std::numeric_limits<std::size_t>::max)(),1};
    QVERIFY(!dehum_reference_bank_count(extreme,2,1,1,(std::numeric_limits<std::size_t>::max)()));
    QVERIFY(!dehum_reference_bank_count(ones,13,1,1,10000));
    DehumReferenceSearchBudget budget{{4,5,6,7,8,9,10},{}};
    QVERIFY(budget.charge({1,1,1,1,1,1,1}));
    const auto before=budget.used;
    for(std::size_t i=0;i<7;++i){
        DehumReferenceWorkCounts delta{};delta[i]=budget.caps[i];
        QVERIFY(!budget.charge(delta));
        QVERIFY(budget.used==before);
    }
    QVERIFY(budget.charge({3,4,5,6,7,8,9}));
    QVERIFY(budget.used==budget.caps);
    QVERIFY(!budget.charge({0,0,0,0,0,0,1}));
    QVERIFY(budget.used==budget.caps);
    DehumReferenceSearchBudget invalid{};
    QVERIFY(!invalid.charge({}));
}

void ParametricEqTest::dehumReferenceCertifiedSubsetSelection()
{
    using namespace rgsml::dsp::internal;
    const auto select=[](auto&& list){
        return select_dehum_reference(list,list.size(),true,true,true,false);
    };
    const std::array<DehumReferenceComparison,5> plans{{
        {0,true,true,true,-2.0},
        {1,true,true,true,-2.0},
        {2,true,true,std::nullopt,-100.0},
        {3,true,false,true,-100.0},
        {4,true,true,true,0.0}}};
    auto result=select(plans);
    QVERIFY(result&&result->winner_ordinal&&*result->winner_ordinal==0U&&result->unresolved);
    auto reverse=plans;std::reverse(reverse.begin(),reverse.end());
    result=select(reverse);
    QVERIFY(result&&result->winner_ordinal&&*result->winner_ordinal==0U&&result->unresolved);
    auto bad=plans;bad[4].ordinal=0;
    QVERIFY(!select(bad));
    bad=plans;bad[4].certified_upper=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!select(bad));
    QVERIFY(!select_dehum_reference(plans,6,true,true,true,false));
    QVERIFY(!select_dehum_reference(plans,5,false,true,true,false));
    QVERIFY(!select_dehum_reference(plans,5,true,false,true,false));
    QVERIFY(!select_dehum_reference(plans,5,true,true,false,false));
    QVERIFY(!select_dehum_reference(plans,5,true,true,true,true));
    const std::array<DehumReferenceComparison,2> noBenefit{{{0,true,true,true,-0.0},{1,true,true,true,1.0}}};
    result=select(noBenefit);
    QVERIFY(result&&!result->winner_ordinal&&!result->unresolved);
    auto unresolved=noBenefit;unresolved[0].certified_upper.reset();
    result=select(unresolved);
    QVERIFY(result&&!result->winner_ordinal&&result->unresolved);
    const std::array<DehumReferenceComparison,0> empty{};
    result=select(empty);
    QVERIFY(result&&!result->winner_ordinal&&!result->unresolved);
}


void ParametricEqTest::impulseCrossReferenceConsolidation()
{
    using namespace rgsml::dsp::internal;
    namespace is=impulse_score_detail;
    using Gate=ImpulseSelectionGate;
    using Route=ImpulseReviewRoute;
    using State=ImpulseReviewState;
    using Risk=ImpulseReviewRisk;
    using Decision=ImpulseReviewDecision;
    using Status=ImpulseSelectionStatus;
    using Render=ImpulseHypotheticalStatus;
    using Curvature=ImpulseCurvatureState;
    const auto bits=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    std::array<double,64> clean{},left{},right{};
    for(std::size_t i=0;i<64;++i){
        const auto j=static_cast<double>(i)-32.;
        clean[i]=.0625+j/1024.+j*j/65536.;
    }
    left=clean;left[15]+=1./64.;left[19]-=1./64.;
    left[16]+=.25;left[18]+=.25;left[20]-=.25;right=clean;right[0]=-0.;
    const auto originalLeft=left,originalRight=right;
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<ImpulseHypothesisSupport,1> supports{{{0,16,19}}};
    const std::array<std::size_t,2> lengths{1,2};
    const std::array<ImpulseReferenceRecord,1> known{{{0,20,21}}};
    const std::array<ImpulseReferenceDomain,1> domains{{{0,0,64}}};
    const std::array<ImpulseUncertainAnchor,1> narrow{{{0,15,19,1./32768.,1./64.,1./64.,true,true}}};
    auto broad=narrow;broad[0].left_radius=2.;broad[0].right_radius=2.;
    const std::array<ImpulseHypothesisSupport,1> protect{{{0,16,19}}};
    std::atomic<bool> cancel{true};
    std::size_t configs=0,attempted=0,rendered=0,reviewable=0,harmVeto=0;
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
        const auto bank=impulse_ih1_reference(tap,supports,lengths,{5,7});
        QVERIFY(bank&&bank->rows.size()==5U);
        const auto flags=impulse_ih2_reference(*bank,{},true,5);
        const auto protectedFlags=impulse_ih2_reference(*bank,protect,true,5);
        QVERIFY(flags&&protectedFlags);
        for(const auto& flag:*protectedFlags)QVERIFY(flag.write_overlap&&!flag.eligible_for_private_projection);
        QVERIFY(!impulse_ih2_reference(*bank,protect,false,5));
        std::vector<Curvature> states,unknown;
        for(const auto& row:bank->rows){
            states.push_back(impulse_io2_reference(row.observation,.01,true,true));
            unknown.push_back(impulse_io2_reference(row.observation,.01,false,true));
        }
        const auto tight=impulse_ir1_box(tap,narrow,true,3,128);
        const auto wide=impulse_ir1_box(tap,broad,true,3,128);
        const auto absent=impulse_ir1_box(tap,{},true,3,128);
        QVERIFY(tight&&wide&&absent&&tight->denominator==wide->denominator);
        // Same observed PCM admits a second hypothetical latent signal:
        // the transient is legitimate, s=x. This is not a causal provider.
        auto legitimate=*wide;
        for(auto& c:legitimate.coordinates){
            const auto v=is::arithmetic::scale(*declip_evidence_detail::sum(tap[c.channel][c.index]),c.denominator);
            QVERIFY(v&&declip_evidence_detail::compare(c.lower,*v)<=0&&declip_evidence_detail::compare(*v,c.upper)<=0);
            c.lower=*v;c.upper=*v;
        }
        for(bool singleton:{false,true}){
            const std::array<ImpulseReferenceParameters,2> grid{{
                {2,12,2,4,8,1e-4,1e-10,128,10000,singleton},
                {4,12,4,4,8,1e-4,1e-10,128,10000,singleton}}};
            const auto plan=impulse_im1_reference(*bank,states,*flags,known,domains,grid,singleton,true,{2,18,32,64});
            const auto guarded=impulse_im1_reference(*bank,states,*protectedFlags,known,domains,grid,singleton,true,{2,18,32,64});
            const auto unjustified=impulse_im1_reference(*bank,unknown,*flags,known,domains,grid,singleton,true,{2,18,32,64});
            QVERIFY(plan&&guarded&&unjustified&&guarded->alternatives.empty()&&unjustified->alternatives.empty());
            QCOMPARE(guarded->reasons.size(),bank->rows.size());
            const ImpulseSelectionPremises premises{true,true,true,true,tight->denominator};
            QVERIFY(impulse_is2_reference(0,{},premises,64).status==Status::no_candidate);
            // Preserve distinct alternatives even when they cover the same samples.
            const std::vector<Curvature> all(5,Curvature::incompatible);
            const auto geometry=impulse_im1_reference(*bank,all,*flags,known,domains,grid,singleton,true,{2,18,32,64});
            QVERIFY(geometry);
            std::size_t sameMask=0;
            for(const auto& alternative:geometry->alternatives){
                unsigned mask=0;
                for(auto ordinal:alternative){
                    const auto& c=geometry->coordinates[ordinal];
                    for(auto i=c.begin;i<c.end;++i)mask|=1U<<static_cast<unsigned>(i-16);
                }
                if(mask==3U)++sameMask;
            }
            QCOMPARE(sameMask,std::size_t{2});
            std::vector<ImpulseSelectionReceipt> receipts,uncertain;
            const auto noop=impulse_im2_noop(tap,fs,*plan,true);
            QVERIFY(noop);
            std::vector<std::span<const double>> neutral;
            for(const auto& plane:*noop)neutral.emplace_back(plane);
            const auto zero=impulse_is1_reference(tap,neutral,*absent,true,3,128);
            QVERIFY(zero&&zero->interval&&zero->no_op&&zero->bitwise_identity);
            for(std::size_t a=0;a<plan->alternatives.size();++a)for(std::size_t p=0;p<grid.size();++p){
                const auto result=impulse_im2_reference(tap,fs,*plan,a,p,true);
                QVERIFY(result);++attempted;
                const auto ordinal=receipts.size();
                if(result->status!=Render::rendered){
                    QVERIFY(result->pcm.empty());
                    receipts.push_back({ordinal,true,true,false,false,Gate::unknown,Gate::pass,Gate::pass,{}});
                    uncertain.push_back(receipts.back());continue;
                }
                ++rendered;
                std::vector<std::span<const double>> output;
                for(const auto& plane:result->pcm)output.emplace_back(plane);
                const auto t=impulse_is1_reference(tap,output,*tight,true,3,128);
                const auto w=impulse_is1_reference(tap,output,*wide,true,3,128);
                QVERIFY(t&&w&&t->interval&&w->interval&&!w->interval->upper.negative);
                receipts.push_back({ordinal,true,true,true,t->no_op,Gate::pass,Gate::pass,Gate::pass,t->interval});
                uncertain.push_back(receipts.back());uncertain.back().interval=w->interval;
            }
            const auto selected=impulse_is2_reference(plan->expanded_plans,receipts,premises,64);
            QVERIFY(selected.status==Status::conditional_winner&&selected.winner);
            QVERIFY(!impulse_is2_reference(plan->expanded_plans,uncertain,premises,64).winner);
            auto reordered=receipts;std::reverse(reordered.begin(),reordered.end());
            QVERIFY(impulse_is2_reference(plan->expanded_plans,reordered,premises,64).winner==selected.winner);
            reordered.front().current=false;
            QVERIFY(impulse_is2_reference(plan->expanded_plans,reordered,premises,64).status==Status::withhold);
            for(auto& receipt:reordered){receipt.current=true;receipt.evidence=Gate::unknown;}
            QVERIFY(!impulse_is2_reference(plan->expanded_plans,reordered,premises,64).winner);
            const auto a=*selected.winner/grid.size(),p=*selected.winner%grid.size();
            const auto winner=impulse_im2_reference(tap,fs,*plan,a,p,true);
            const auto records=impulse_im2_records(*plan,a);
            QVERIFY(winner&&winner->status==Render::rendered&&records);
            const auto crop=impulse_reference_crop(tap,fs,records->records,domains,records->selected,grid[p],12,24);
            QVERIFY(crop);
            for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<64;++i){
                bool selectedSample=false;
                for(auto ordinal:plan->alternatives[a]){
                    const auto& c=plan->coordinates[ordinal];
                    selectedSample=selectedSample||(c.channel==ch&&c.begin<=i&&i<c.end);
                }
                if(!selectedSample)QVERIFY(bits(winner->pcm[ch][i],tap[ch][i]));
                if(i>=12&&i<24)QVERIFY(bits((*crop)[ch][i-12],winner->pcm[ch][i]));
            }
            std::vector<std::span<const double>> output;
            for(const auto& plane:winner->pcm)output.emplace_back(plane);
            const auto harm=impulse_is1_reference(tap,output,legitimate,true,3,128);
            const auto missing=impulse_is1_reference(tap,output,*absent,true,3,128);
            QVERIFY(harm&&harm->interval&&is::order(harm->interval->lower,ImpulseScore{})>0);
            QVERIFY(missing&&!missing->interval&&!missing->no_op);
            ImpulseReviewPremises offer{true,true,true,true,true,true,true,true,
                {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
                Risk::bounded,false,receipts[*selected.winner].interval,true,*selected.winner,selected,false};
            QVERIFY(impulse_ir2_review(Route::certified,offer)==State::review_required);
            QVERIFY(impulse_ir2_review(Route::explicit_intent,offer)==State::abstain);
            ++reviewable;
            const ImpulseReviewStagePremises stage{true,true,true,true,true,Decision::accept};
            auto deferred=stage;deferred.decision=Decision::defer;
            QVERIFY(impulse_ir2_stage(Route::certified,offer,stage));
            QVERIFY(!impulse_ir2_stage(Route::certified,offer,deferred));
            QVERIFY(!impulse_ir2_stage(Route::certified,offer,stage,&cancel));
            auto noEvidence=offer;noEvidence.benefit.reset();noEvidence.independently_justified_benefit=false;
            noEvidence.exact_human_intent=true;noEvidence.gates[1]=Gate::unknown;
            QVERIFY(impulse_ir2_review(Route::certified,noEvidence)==State::abstain);
            QVERIFY(impulse_ir2_review(Route::explicit_intent,noEvidence)==State::abstain);
            offer.benefit=harm->interval;offer.exact_human_intent=true;
            QVERIFY(impulse_ir2_review(Route::certified,offer)==State::abstain);
            QVERIFY(impulse_ir2_review(Route::explicit_intent,offer)==State::abstain);
            QVERIFY(!impulse_ir2_stage(Route::explicit_intent,offer,stage));
            ++harmVeto;
            ++configs;
        }
      }
    QCOMPARE(configs,std::size_t{24});
    QCOMPARE(reviewable,configs);QCOMPARE(harmVeto,configs);
    QVERIFY(attempted>rendered&&rendered>0);
    for(std::size_t i=0;i<64;++i){
        QVERIFY(bits(left[i],originalLeft[i])&&bits(right[i],originalRight[i]));
    }
    qInfo("IMPULSE_CROSS_NATIVE attempted=%llu rendered=%llu certified_review_configs=%llu causal_twin_harm_veto_configs=%llu",
        static_cast<unsigned long long>(attempted),static_cast<unsigned long long>(rendered),
        static_cast<unsigned long long>(reviewable),static_cast<unsigned long long>(harmVeto));
}

void ParametricEqTest::impulseUncertaintyReviewReference()
{
    using namespace rgsml::dsp::internal;
    namespace is=impulse_score_detail;
    using Gate=ImpulseSelectionGate;
    using Route=ImpulseReviewRoute;
    using State=ImpulseReviewState;
    using Risk=ImpulseReviewRisk;
    using Decision=ImpulseReviewDecision;
    using Status=ImpulseSelectionStatus;
    using Render=ImpulseHypotheticalStatus;
    using Curvature=ImpulseCurvatureState;
    std::array<double,9> pcm{};
    std::size_t boundCases=0;
    for(std::size_t m=2;m<=8;++m)
      for(int l=-2;l<=2;++l)for(int r=-2;r<=2;++r)
        for(int k=0;k<=2;++k)for(int ra=0;ra<=2;++ra)for(int rb=0;rb<=2;++rb){
            pcm[0]=l*.125;pcm[m]=r*.125;
            const std::array<std::span<const double>,1> tap{pcm};
            const std::array<ImpulseUncertainAnchor,1> anchors{{{0,0,m,k*.125,ra*.125,rb*.125,true,true}}};
            const auto box=impulse_ir1_box(tap,anchors,true,8,9);
            QVERIFY(box&&box->coordinates.size()==m-1&&box->denominator==2*m);
            auto wider=anchors;wider[0].left_radius+=.125;wider[0].right_radius+=.125;
            const auto wide=impulse_ir1_box(tap,wider,true,8,9);
            QVERIFY(wide);
            for(std::size_t i=1;i<m;++i){
                // Independent small integer oracle, numerator in 1/8,
                // denominator 2*m. No rounded rational center.
                const int mi=static_cast<int>(m-i),ii=static_cast<int>(i),mm=static_cast<int>(m);
                const int z=2*(mi*l+ii*r),rad=k*mm*ii*mi+2*(mi*ra+ii*rb);
                const auto lo=declip_evidence_detail::sum((z-rad)*.125);
                const auto hi=declip_evidence_detail::sum((z+rad)*.125);
                const auto& c=box->coordinates[i-1];
                QVERIFY(lo&&hi&&c.channel==0&&c.index==i&&c.denominator==2*m);
                QVERIFY(declip_evidence_detail::compare(c.lower,*lo)==0&&
                    declip_evidence_detail::compare(c.upper,*hi)==0);
                QVERIFY(declip_evidence_detail::compare(wide->coordinates[i-1].lower,c.lower)<=0&&
                    declip_evidence_detail::compare(c.upper,wide->coordinates[i-1].upper)<=0);
            }
            if(ra==0&&rb==0){
                const std::array<ImpulseCleanAnchor,1> exact{{{0,0,m,k*.125,true,true}}};
                const auto prior=impulse_is1_box(tap,exact,true,8,9);
                QVERIFY(prior&&prior->denominator==box->denominator);
                for(std::size_t j=0;j<prior->coordinates.size();++j){
                    QVERIFY(declip_evidence_detail::compare(prior->coordinates[j].lower,box->coordinates[j].lower)==0);
                    QVERIFY(declip_evidence_detail::compare(prior->coordinates[j].upper,box->coordinates[j].upper)==0);
                }
            }
            ++boundCases;
        }
    QCOMPARE(boundCases,std::size_t{4725});
    const std::array<std::span<const double>,1> tap{pcm};
    const std::array<ImpulseUncertainAnchor,2> anchors{{{0,0,3,.125,.25,.5,true,true},{0,4,8,.125,.5,.25,true,true}}};
    const auto mixed=impulse_ir1_box(tap,anchors,true,5,9);
    QVERIFY(mixed&&mixed->denominator==24U&&mixed->coordinates.size()==5U);
    auto malformed=anchors;malformed[0].left_radius=-.125;
    QVERIFY(!impulse_ir1_box(tap,malformed,true,5,9));
    malformed=anchors;malformed[0].anchors_justified=false;
    QVERIFY(!impulse_ir1_box(tap,malformed,true,5,9));
    malformed=anchors;malformed[0].curvature_justified=false;
    QVERIFY(!impulse_ir1_box(tap,malformed,true,5,9));
    malformed=anchors;malformed[1].left=1;
    QVERIFY(!impulse_ir1_box(tap,malformed,true,5,9));
    QVERIFY(!impulse_ir1_box(tap,anchors,false,5,9));
    QVERIFY(!impulse_ir1_box(tap,anchors,true,4,9));
    QVERIFY(!impulse_ir1_box(tap,anchors,true,5,8));
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_ir1_box(tap,anchors,true,5,9,&cancel));
    const auto empty=impulse_ir1_box(tap,{},true,1,9);
    QVERIFY(empty&&empty->coordinates.empty()&&empty->denominator==1U);
    std::array<double,9> changed=pcm;changed[0]+=.125;
    const std::array<std::span<const double>,1> other{changed};
    const auto missing=impulse_is1_reference(tap,other,*mixed,true,5,9);
    QVERIFY(missing&&!missing->interval&&!missing->no_op);
    const auto scalar=[](double v){
        return ImpulseScore{v<0.,*is::exact::mean_square_bound(std::abs(v),1)};
    };
    const auto interval=[&](double l,double u){return ImpulseScoreInterval{scalar(l),scalar(u),24};};
    const ImpulseSelectionResult selection{Status::conditional_winner,std::size_t{3},0,false};
    const ImpulseReviewPremises base{true,true,true,true,true,true,true,true,
        {Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass,Gate::pass},
        Risk::bounded,false,interval(-4.,-2.),true,3,selection,true};
    std::size_t reviewCases=0;
    for(unsigned code=0;code<729;++code){
        auto digits=code;auto p=base;bool all=true;
        for(auto& gate:p.gates){gate=static_cast<Gate>(digits%3);digits/=3;all=all&&gate==Gate::pass;}
        for(auto risk:{Risk::unknown,Risk::low,Risk::bounded,Risk::high})
            for(auto route:{Route::certified,Route::explicit_intent}){
                p.risk=risk;
                const auto expected=all&&(risk==Risk::low||risk==Risk::bounded)?State::review_required:State::abstain;
                QVERIFY(impulse_ir2_review(route,p)==expected);
                ++reviewCases;
            }
    }
    QCOMPARE(reviewCases,std::size_t{5832});
    for(unsigned mask=0;mask<256;++mask){
        auto p=base;
        p.complete=(mask&1)!=0;p.current=(mask&2)!=0;p.exact_binding=(mask&4)!=0;p.policy=(mask&8)!=0;
        p.candidate_present=(mask&16)!=0;p.actual_private_render_verified=(mask&32)!=0;
        p.private_render_authorized=(mask&64)!=0;p.review_authorized=(mask&128)!=0;
        const auto expected=(mask&15)!=15?State::withhold:!p.candidate_present?State::no_candidate:
            (mask&224)!=224?State::abstain:State::review_required;
        for(auto route:{Route::certified,Route::explicit_intent})QVERIFY(impulse_ir2_review(route,p)==expected);
    }
    auto p=base;p.benefit.reset();p.independently_justified_benefit=false;
    QVERIFY(impulse_ir2_review(Route::certified,p)==State::abstain);
    QVERIFY(impulse_ir2_review(Route::explicit_intent,p)==State::review_required);
    p.exact_human_intent=false;
    QVERIFY(impulse_ir2_review(Route::explicit_intent,p)==State::abstain);
    p=base;p.selection.winner=2;
    QVERIFY(impulse_ir2_review(Route::certified,p)==State::abstain);
    p=base;p.benefit=interval(1.,2.);
    for(auto route:{Route::certified,Route::explicit_intent}){
        QVERIFY(impulse_ir2_review(route,p)==State::abstain);
        auto contrary=base;contrary.contrary_evidence=true;
        QVERIFY(impulse_ir2_review(route,contrary)==State::abstain);
        QVERIFY(impulse_ir2_review(route,base,&cancel)==State::withhold);
    }
    p=base;p.benefit=interval(-1.,0.);
    QVERIFY(impulse_ir2_review(Route::certified,p)==State::abstain);
    p=base;p.benefit=interval(2.,1.);
    QVERIFY(impulse_ir2_review(Route::explicit_intent,p)==State::withhold);
    std::size_t stageCases=0;
    for(unsigned mask=0;mask<32;++mask)
      for(auto decision:{Decision::accept,Decision::reject,Decision::defer})
        for(auto route:{Route::certified,Route::explicit_intent}){
            const ImpulseReviewStagePremises stage{(mask&1)!=0,(mask&2)!=0,(mask&4)!=0,
                (mask&8)!=0,(mask&16)!=0,decision};
            QCOMPARE(impulse_ir2_stage(route,base,stage),mask==31&&decision==Decision::accept);
            QVERIFY(!impulse_ir2_stage(route,base,stage,&cancel));
            ++stageCases;
        }
    QCOMPARE(stageCases,std::size_t{192});
    // Actual candidate renders, independently fixed anchor uncertainty.
    std::array<double,64> clean{},left{},right{};
    for(std::size_t i=0;i<64;++i){
        const auto j=static_cast<double>(i)-32.;
        clean[i]=.0625+j/1024.+j*j/65536.;
    }
    left=clean;left[15]+=1./64.;left[19]-=1./64.;
    left[16]+=.25;left[18]+=.25;left[20]-=.25;right=clean;
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<ImpulseHypothesisSupport,1> supports{{{0,16,19}}};
    const std::array<std::size_t,2> lengths{1,2};
    const std::array<ImpulseReferenceRecord,1> known{{{0,20,21}}};
    const std::array<ImpulseReferenceDomain,1> domains{{{0,0,64}}};
    const std::array<ImpulseUncertainAnchor,1> narrow{{{0,15,19,1./32768.,1./64.,1./64.,true,true}}};
    auto broad=narrow;broad[0].left_radius=2.;broad[0].right_radius=2.;
    std::size_t configs=0,attempted=0,rendered=0,winners=0;
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto source=std::span<const std::span<const double>>{planes}.first(channels);
        const auto bank=impulse_ih1_reference(source,supports,lengths,{5,7});
        QVERIFY(bank);
        const auto flags=impulse_ih2_reference(*bank,{},true,5);
        QVERIFY(flags);
        std::vector<Curvature> states;
        for(const auto& row:bank->rows)states.push_back(impulse_io2_reference(row.observation,.01,true,true));
        const auto tight=impulse_ir1_box(source,narrow,true,3,128);
        const auto wide=impulse_ir1_box(source,broad,true,3,128);
        QVERIFY(tight&&wide&&tight->denominator==wide->denominator);
        auto truth=*tight;
        for(auto& c:truth.coordinates){
            const auto v=is::arithmetic::scale(*declip_evidence_detail::sum(clean[c.index]),c.denominator);
            QVERIFY(v&&declip_evidence_detail::compare(c.lower,*v)<=0&&declip_evidence_detail::compare(*v,c.upper)<=0);
            c.lower=*v;c.upper=*v;
        }
        for(bool singleton:{false,true}){
            const std::array<ImpulseReferenceParameters,2> grid{{
                {2,12,2,4,8,1e-4,1e-10,128,10000,singleton},
                {4,12,4,4,8,1e-4,1e-10,128,10000,singleton}}};
            const auto plan=impulse_im1_reference(*bank,states,*flags,known,domains,grid,singleton,true,{2,18,32,64});
            QVERIFY(plan);
            std::vector<ImpulseSelectionReceipt> receipts,wideReceipts;
            for(std::size_t a=0;a<plan->alternatives.size();++a)for(std::size_t j=0;j<grid.size();++j){
                const auto result=impulse_im2_reference(source,fs,*plan,a,j,true);
                QVERIFY(result);++attempted;
                const auto ordinal=receipts.size();
                if(result->status!=Render::rendered){
                    receipts.push_back({ordinal,true,true,false,false,Gate::unknown,Gate::pass,Gate::pass,{}});
                    wideReceipts.push_back(receipts.back());continue;
                }
                std::vector<std::span<const double>> output;
                for(const auto& plane:result->pcm)output.emplace_back(plane);
                const auto t=impulse_is1_reference(source,output,*tight,true,3,128);
                const auto w=impulse_is1_reference(source,output,*wide,true,3,128);
                const auto actual=impulse_is1_reference(source,output,truth,true,3,128);
                QVERIFY(t&&w&&actual&&t->interval&&w->interval&&actual->interval);
                QVERIFY(is::order(w->interval->lower,t->interval->lower)<=0&&
                    is::order(t->interval->upper,w->interval->upper)<=0);
                QVERIFY(is::order(t->interval->lower,actual->interval->lower)<=0&&
                    is::order(actual->interval->upper,t->interval->upper)<=0);
                if(t->interval->upper.negative)QVERIFY(actual->interval->upper.negative);
                QVERIFY(!w->interval->upper.negative);
                receipts.push_back({ordinal,true,true,true,t->no_op,Gate::pass,Gate::pass,Gate::pass,t->interval});
                wideReceipts.push_back(receipts.back());wideReceipts.back().interval=w->interval;
                ++rendered;
            }
            const ImpulseSelectionPremises premises{true,true,true,true,tight->denominator};
            const auto selected=impulse_is2_reference(plan->expanded_plans,receipts,premises,64);
            const auto withheld=impulse_is2_reference(plan->expanded_plans,wideReceipts,premises,64);
            QVERIFY(selected.status!=Status::invalid&&selected.status!=Status::withhold);
            QVERIFY(!withheld.winner);
            if(selected.winner){
                auto offer=base;offer.candidate_ordinal=*selected.winner;offer.selection=selected;
                offer.benefit=receipts[*selected.winner].interval;
                QVERIFY(impulse_ir2_review(Route::certified,offer)==State::review_required);
                offer.gates[1]=Gate::unknown;
                QVERIFY(impulse_ir2_review(Route::certified,offer)==State::abstain);
                QVERIFY(impulse_ir2_review(Route::explicit_intent,offer)==State::abstain);
                ++winners;
            }
            ++configs;
        }
      }
    QCOMPARE(configs,std::size_t{24});
    QVERIFY(attempted>rendered&&rendered>0&&winners>0);
    qInfo("IR1_IR2_NATIVE attempted=%llu rendered=%llu narrow_winner_configs=%llu wide_winner_configs=0",
        static_cast<unsigned long long>(attempted),static_cast<unsigned long long>(rendered),
        static_cast<unsigned long long>(winners));
}

void ParametricEqTest::impulseRobustSelectionReference()
{
    using namespace rgsml::dsp::internal;
    namespace is=impulse_score_detail;
    using Gate=ImpulseSelectionGate;
    using Status=ImpulseSelectionStatus;
    using Render=ImpulseHypotheticalStatus;
    using Curvature=ImpulseCurvatureState;
    const auto score=[](double numerator){
        return ImpulseScore{numerator<0.,*is::exact::mean_square_bound(std::abs(numerator),1)};
    };
    const auto interval=[&](double l,double u,std::uint64_t denominator){
        return ImpulseScoreInterval{score(l),score(u),denominator};
    };
    std::array<double,7> x{0.,0.,0.,0.,0.,0.,1.},y=x;
    const std::array<std::span<const double>,1> xx{x},yy{y};
    const std::array<ImpulseCleanAnchor,2> anchors{{{0,0,2,.25,true,true},{0,3,6,.25,true,true}}};
    const auto box=impulse_is1_box(xx,anchors,true,3,7);
    QVERIFY(box&&box->coordinates.size()==3U&&box->denominator==12U);
    // Independent integer corner oracle: coordinates expressed in 1/24.
    // The last two chord centers are non-dyadic (1/3 and 2/3).
    const std::array<std::size_t,3> indices{1,4,5};
    const std::array<int,3> lo{-3,2,10},hi{3,14,22};
    std::size_t cornerCases=0;
    for(unsigned a=0;a<27;++a)for(unsigned b=0;b<27;++b){
        auto ac=a,bc=b;
        std::array<int,3> ax{},by{};
        for(std::size_t j=0;j<3;++j){
            ax[j]=(static_cast<int>(ac%3)-1)*12;ac/=3;
            by[j]=(static_cast<int>(bc%3)-1)*12;bc/=3;
            x[indices[j]]=ax[j]/24.;y[indices[j]]=by[j]/24.;
        }
        int minimum=1000000,maximum=-1000000;
        for(unsigned mask=0;mask<8;++mask){
            int numerator=0;
            for(std::size_t j=0;j<3;++j){
                const auto s=(mask&(1U<<j))?hi[j]:lo[j];
                numerator+=(by[j]-ax[j])*(by[j]+ax[j]-2*s);
            }
            minimum=std::min(minimum,numerator);maximum=std::max(maximum,numerator);
        }
        const auto actual=impulse_is1_reference(xx,yy,*box,true,3,7);
        QVERIFY(actual&&actual->interval&&actual->interval->denominator==12U);
        QVERIFY(minimum%12==0&&maximum%12==0);
        QVERIFY(is::order(actual->interval->lower,score(minimum/48.))==0);
        QVERIFY(is::order(actual->interval->upper,score(maximum/48.))==0);
        QCOMPARE(actual->no_op,a==b);
        QCOMPARE(actual->bitwise_identity,a==b);
        ++cornerCases;
    }
    QCOMPARE(cornerCases,std::size_t{729});
    const auto empty=impulse_is1_box(xx,{},true,1,7);
    QVERIFY(empty&&empty->denominator==1U);
    y=x;y[0]=-0.;
    const auto signedZero=impulse_is1_reference(xx,yy,*empty,true,1,7);
    QVERIFY(signedZero&&signedZero->interval&&signedZero->no_op&&!signedZero->bitwise_identity);
    y[0]=.5;
    const auto missing=impulse_is1_reference(xx,yy,*box,true,3,7);
    QVERIFY(missing&&!missing->interval&&!missing->no_op);
    y=x;
    auto badAnchor=anchors;badAnchor[0].endpoints_justified=false;
    QVERIFY(!impulse_is1_box(xx,badAnchor,true,3,7));
    badAnchor=anchors;badAnchor[0].curvature_justified=false;
    QVERIFY(!impulse_is1_box(xx,badAnchor,true,3,7));
    badAnchor=anchors;badAnchor[1]={0,0,3,.25,true,true};
    QVERIFY(!impulse_is1_box(xx,badAnchor,true,3,7));
    QVERIFY(!impulse_is1_box(xx,anchors,true,2,7));
    QVERIFY(!impulse_is1_box(xx,anchors,true,3,6));
    QVERIFY(!impulse_is1_box(xx,anchors,false,3,7));
    auto duplicate=*box;duplicate.coordinates[1]=duplicate.coordinates[0];
    QVERIFY(!impulse_is1_reference(xx,yy,duplicate,true,3,7));
    auto wrongDenominator=*box;wrongDenominator.denominator=24;
    QVERIFY(!impulse_is1_reference(xx,yy,wrongDenominator,true,3,7));
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_is1_box(xx,anchors,true,3,7,&cancel));
    QVERIFY(!impulse_is1_reference(xx,yy,*box,true,3,7,&cancel));
    const auto maxFinite=(std::numeric_limits<double>::max)();
    const std::array<double,3> ex{maxFinite,-maxFinite,maxFinite},ey{maxFinite,maxFinite,maxFinite};
    const std::array<std::span<const double>,1> exx{ex},eyy{ey};
    const std::array<ImpulseCleanAnchor,1> extremeAnchor{{{0,0,2,0.,true,true}}};
    const auto extremeBox=impulse_is1_box(exx,extremeAnchor,true,1,3);
    QVERIFY(extremeBox);
    const auto extreme=impulse_is1_reference(exx,eyy,*extremeBox,true,1,3);
    QVERIFY(extreme&&extreme->interval&&extreme->interval->upper.negative);

    const ImpulseSelectionPremises premises{true,true,true,true,12};
    const ImpulseSelectionReceipt base{0,true,true,true,false,Gate::pass,Gate::pass,Gate::pass,interval(-4.,-2.,12)};
    std::size_t classifierCases=0;
    for(auto a:{Gate::fail,Gate::unknown,Gate::pass})
      for(auto b:{Gate::fail,Gate::unknown,Gate::pass})
        for(auto c:{Gate::fail,Gate::unknown,Gate::pass})
          for(auto aa:{Gate::fail,Gate::unknown,Gate::pass})
            for(auto bb:{Gate::fail,Gate::unknown,Gate::pass})
              for(auto cc:{Gate::fail,Gate::unknown,Gate::pass}){
                std::array<ImpulseSelectionReceipt,2> rs{base,base};
                rs[0].technical=a;rs[0].evidence=b;rs[0].local_risk=c;
                rs[1].ordinal=1;rs[1].technical=aa;rs[1].evidence=bb;rs[1].local_risk=cc;
                rs[1].interval=interval(-6.,-3.,12);
                const auto passes=[](Gate t,Gate e,Gate r){return t==Gate::pass&&e==Gate::pass&&r==Gate::pass;};
                const auto unresolved=[](Gate t,Gate e,Gate r){
                    return t!=Gate::fail&&e!=Gate::fail&&r!=Gate::fail&&
                        (t==Gate::unknown||e==Gate::unknown||r==Gate::unknown);
                };
                const bool hasWinner=passes(aa,bb,cc)||passes(a,b,c);
                const std::size_t winnerOrdinal=passes(aa,bb,cc)?1U:0U;
                const auto matchesWinner=[&](const std::optional<std::size_t>& actual){
                    return actual.has_value()==hasWinner&&(!hasWinner||actual.value_or(2U)==winnerOrdinal);
                };
                const auto expected=hasWinner?Status::conditional_winner:
                    (unresolved(a,b,c)||unresolved(aa,bb,cc))?Status::unresolved:Status::no_certified_benefit;
                const auto result=impulse_is2_reference(2,rs,premises,2);
                QVERIFY(result.status==expected&&matchesWinner(result.winner));
                std::reverse(rs.begin(),rs.end());
                const auto reverse=impulse_is2_reference(2,rs,premises,2);
                QVERIFY(reverse.status==expected&&matchesWinner(reverse.winner));
                ++classifierCases;
            }
    QCOMPARE(classifierCases,std::size_t{729});
    std::array<ImpulseSelectionReceipt,2> tie{base,base};tie[1].ordinal=1;
    QVERIFY(impulse_is2_reference(2,tie,premises,2).winner==0U);
    tie[1].current=false;
    QVERIFY(impulse_is2_reference(2,tie,premises,2).status==Status::withhold);
    tie[1]=base;tie[1].ordinal=1;tie[1].rendered=false;tie[1].interval.reset();
    tie[0].interval=interval(-2.,0.,12);
    QVERIFY(impulse_is2_reference(2,tie,premises,2).status==Status::unresolved);
    tie[1].technical=Gate::fail;
    QVERIFY(impulse_is2_reference(2,tie,premises,2).status==Status::no_certified_benefit);
    tie[1].ordinal=0;
    QVERIFY(impulse_is2_reference(2,tie,premises,2).status==Status::invalid);
    tie[1].ordinal=1;
    tie[0].interval=interval(-2.,-1.,6);
    QVERIFY(impulse_is2_reference(2,tie,premises,2).status==Status::invalid);
    QVERIFY(impulse_is2_reference(2,std::span<const ImpulseSelectionReceipt>{tie}.last(1),premises,2).status==Status::withhold);
    QVERIFY(impulse_is2_reference(0,{},premises,1).status==Status::no_candidate);
    auto stale=premises;stale.policy=false;
    QVERIFY(impulse_is2_reference(0,{},stale,1).status==Status::withhold);
    QVERIFY(impulse_is2_reference(0,{},premises,1,&cancel).status==Status::withhold);

    std::array<double,64> clean{},left{},right{};
    for(std::size_t i=0;i<64;++i){
        const auto j=static_cast<double>(i)-32.;
        clean[i]=.0625+j/1024.+j*j/65536.;
    }
    left=clean;left[16]+=.25;left[18]+=.25;left[20]-=.25;right=clean;
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<ImpulseHypothesisSupport,1> supports{{{0,16,19}}};
    const std::array<std::size_t,2> lengths{1,2};
    const std::array<ImpulseReferenceRecord,1> known{{{0,20,21}}};
    const std::array<ImpulseReferenceDomain,1> domains{{{0,0,64}}};
    const std::array<ImpulseCleanAnchor,1> evidence{{{0,15,19,1./32768.,true,true}}};
    std::size_t configs=0,attempted=0,rendered=0,winners=0;
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
        const auto bank=impulse_ih1_reference(tap,supports,lengths,{5,7});
        QVERIFY(bank);
        const auto flags=impulse_ih2_reference(*bank,{},true,5);
        QVERIFY(flags);
        std::vector<Curvature> states;
        for(const auto& row:bank->rows)states.push_back(impulse_io2_reference(row.observation,.01,true,true));
        const auto common=impulse_is1_box(tap,evidence,true,3,128);
        QVERIFY(common);
        // Oracle clean values used only for post-score containment.
        auto truth=*common;
        for(auto& c:truth.coordinates){
            const auto v=is::arithmetic::scale(*declip_evidence_detail::sum(clean[c.index]),c.denominator);
            QVERIFY(v&&declip_evidence_detail::compare(c.lower,*v)<=0&&declip_evidence_detail::compare(*v,c.upper)<=0);
            c.lower=*v;c.upper=*v;
        }
        for(bool singleton:{false,true}){
            const std::array<ImpulseReferenceParameters,2> grid{{
                {2,12,2,4,8,1e-4,1e-10,128,10000,singleton},
                {4,12,4,4,8,1e-4,1e-10,128,10000,singleton}}};
            const auto plan=impulse_im1_reference(*bank,states,*flags,known,domains,grid,singleton,true,{2,18,32,64});
            QVERIFY(plan);
            std::vector<ImpulseSelectionReceipt> receipts;
            std::vector<std::optional<ImpulseScoreInterval>> actualTruth;
            for(std::size_t a=0;a<plan->alternatives.size();++a)for(std::size_t p=0;p<grid.size();++p){
                const auto result=impulse_im2_reference(tap,fs,*plan,a,p,true);
                QVERIFY(result);
                const auto ordinal=receipts.size();
                ++attempted;
                if(result->status!=Render::rendered){
                    receipts.push_back({ordinal,true,true,false,false,Gate::unknown,Gate::pass,Gate::pass,{}});
                    actualTruth.push_back({});continue;
                }
                std::vector<std::span<const double>> output;
                for(const auto& plane:result->pcm)output.emplace_back(plane);
                const auto s=impulse_is1_reference(tap,output,*common,true,3,128);
                const auto t=impulse_is1_reference(tap,output,truth,true,3,128);
                QVERIFY(s&&t&&s->interval&&t->interval);
                QVERIFY(is::order(s->interval->lower,t->interval->lower)<=0&&
                    is::order(t->interval->upper,s->interval->upper)<=0);
                if(s->interval->upper.negative)QVERIFY(t->interval->upper.negative);
                receipts.push_back({ordinal,true,true,true,s->no_op,Gate::pass,Gate::pass,Gate::pass,s->interval});
                actualTruth.push_back(t->interval);
                ++rendered;
            }
            const ImpulseSelectionPremises p{true,true,true,true,common->denominator};
            const auto result=impulse_is2_reference(plan->expanded_plans,receipts,p,64);
            QVERIFY(result.status!=Status::invalid&&result.status!=Status::withhold);
            if(result.winner){
                QVERIFY(actualTruth[*result.winner]&&actualTruth[*result.winner]->upper.negative);
                ++winners;
            }
            std::reverse(receipts.begin(),receipts.end());
            QVERIFY(impulse_is2_reference(plan->expanded_plans,receipts,p,64).winner==result.winner);
            for(auto& receipt:receipts)receipt.evidence=Gate::unknown;
            QVERIFY(!impulse_is2_reference(plan->expanded_plans,receipts,p,64).winner);
            ++configs;
        }
      }
    QCOMPARE(configs,std::size_t{24});
    QVERIFY(attempted>rendered&&rendered>0&&winners>0);
    qInfo("IS1_IS2_NATIVE attempted=%llu rendered=%llu conditional_winner_configs=%llu",
        static_cast<unsigned long long>(attempted),static_cast<unsigned long long>(rendered),
        static_cast<unsigned long long>(winners));
}

void ParametricEqTest::impulseAlternativeAdapterReference()
{
    using namespace rgsml::dsp::internal;
    using State=ImpulseCurvatureState;
    using Status=ImpulseHypotheticalStatus;
    const auto bits=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    std::vector<double> left(64),right(64,-0.);
    for(std::size_t i=0;i<64;++i)left[i]=.2*std::cos(.27*static_cast<double>(i));
    left[0]=-0.;left[16]=10.;left[18]=8.;left[20]=-9.;
    const std::array<std::span<const double>,2> planes{left,right};
    const std::array<ImpulseHypothesisSupport,1> supports{{{0,16,19}}};
    const std::array<std::size_t,2> lengths{1,2};
    const std::array<ImpulseReferenceRecord,1> known{{{0,20,21}}};
    const std::array<ImpulseReferenceDomain,1> domains{{{0,0,64}}};
    const auto bank=impulse_ih1_reference(planes,supports,lengths,{5,7});
    QVERIFY(bank&&bank->rows.size()==5U);
    const auto flags=impulse_ih2_reference(*bank,{},true,5);
    QVERIFY(flags);
    const std::array<ImpulseReferenceParameters,2> joint{{
        {2,12,2,4,8,1e-4,1e-10,128,10000,false},
        {4,12,4,4,8,1e-4,1e-10,128,10000,false}}};
    std::size_t combinatorial=0;
    for(unsigned mask=0;mask<32;++mask){
        std::vector<State> states(5,State::not_excluded);
        for(std::size_t j=0;j<5;++j)if(mask&(1U<<j))states[j]=State::incompatible;
        for(std::size_t k=1;k<=3;++k){
            std::vector<std::vector<std::size_t>> oracle;
            for(unsigned subset=1;subset<32;++subset){
                if((subset&mask)!=subset)continue;
                std::vector<std::size_t> chosen;
                for(std::size_t j=0;j<5;++j)if(subset&(1U<<j))chosen.push_back(j);
                if(chosen.size()>k)continue;
                bool disjoint=true;
                for(std::size_t a=0;a<chosen.size();++a)for(std::size_t b=a+1;b<chosen.size();++b){
                    const auto& x=bank->rows[chosen[a]].coordinate;
                    const auto& y=bank->rows[chosen[b]].coordinate;
                    for(std::size_t i=x.begin;i<x.end;++i)for(std::size_t j=y.begin;j<y.end;++j)
                        if(x.channel==y.channel&&i==j)disjoint=false;
                }
                if(disjoint)oracle.push_back(chosen);
            }
            std::sort(oracle.begin(),oracle.end(),[](const auto& a,const auto& b){
                return a.size()!=b.size()?a.size()<b.size():a<b;
            });
            const auto plan=impulse_im1_reference(*bank,states,*flags,known,domains,joint,false,true,{k,24,32,64});
            QVERIFY(plan&&plan->alternatives==oracle&&plan->expanded_plans==2*oracle.size());
            if(oracle.size()>1){
                QVERIFY(!impulse_im1_reference(*bank,states,*flags,known,domains,joint,false,true,{k,24,oracle.size()-1,64}));
                QVERIFY(!impulse_im1_reference(*bank,states,*flags,known,domains,joint,false,true,{k,24,32,2*oracle.size()-1}));
            }
            QVERIFY(!impulse_im1_reference(*bank,states,*flags,known,domains,joint,false,true,{k,plan->dp_cells-1,32,64}));
            ++combinatorial;
        }
    }
    QCOMPARE(combinatorial,std::size_t{96});
    std::vector<State> all(5,State::incompatible);
    const std::array<ImpulseReferenceRecord,1> inside{{{0,17,18}}};
    const std::array<ImpulseReferenceDomain,1> narrow{{{0,16,18}}};
    auto protectedFlags=*flags;
    protectedFlags[0]={false,true,false};
    const auto filtered=impulse_im1_reference(*bank,all,protectedFlags,inside,narrow,joint,false,true,{2,18,32,64});
    QVERIFY(filtered&&filtered->alternatives.empty());
    QVERIFY(filtered->reasons[0].endpoint_protected&&filtered->reasons[1].known_overlap);
    QVERIFY(filtered->reasons.back().outside_domain);
    auto invalidGrid=joint;invalidGrid[1]=invalidGrid[0];
    const std::vector<State> emptyStates(5,State::unavailable);
    QVERIFY(!impulse_im1_reference(*bank,emptyStates,*flags,known,domains,invalidGrid,false,true,{2,18,32,64}));
    QVERIFY(!impulse_im1_reference(*bank,all,*flags,known,domains,joint,false,false,{2,18,32,64}));
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_im1_reference(*bank,all,*flags,known,domains,joint,false,true,{2,18,32,64},&cancel));

    std::size_t configurations=0,attempted=0,rendered=0,rejected=0;
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.})
      for(std::size_t channels:{1U,2U}){
        const auto tap=std::span<const std::span<const double>>{planes}.first(channels);
        const auto current=impulse_ih1_reference(tap,supports,lengths,{5,7});
        QVERIFY(current);
        const auto protection=impulse_ih2_reference(*current,{},true,5);
        QVERIFY(protection);
        std::vector<State> observations;
        for(const auto& row:current->rows)observations.push_back(impulse_io2_reference(row.observation,.01,true,true));
        for(bool singleton:{false,true}){
            auto grid=joint;for(auto& p:grid)p.singleton_record=singleton;
            const auto plan=impulse_im1_reference(*current,observations,*protection,known,domains,grid,singleton,true,{2,18,32,64});
            QVERIFY(plan&&!plan->alternatives.empty());
            const auto noop=impulse_im2_noop(tap,fs,*plan,true);
            QVERIFY(noop&&!impulse_im2_noop(tap,fs,*plan,false));
            for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<64;++i)
                QVERIFY(bits((*noop)[ch][i],tap[ch][i]));
            for(std::size_t a=0;a<plan->alternatives.size();++a){
                const auto records=impulse_im2_records(*plan,a);
                QVERIFY(records&&records->records.size()==plan->alternatives[a].size()+1);
                std::size_t nuisance=0;
                for(std::size_t j=0;j<records->records.size();++j)
                    if(!records->selected[j]){
                        QVERIFY(records->records[j].channel==0&&records->records[j].begin==20&&records->records[j].end==21);
                        ++nuisance;
                    }
                QCOMPARE(nuisance,std::size_t{1});
                for(std::size_t p=0;p<grid.size();++p){
                    const auto result=impulse_im2_reference(tap,fs,*plan,a,p,true);
                    const auto direct=impulse_reference_crop(tap,fs,records->records,domains,records->selected,grid[p],0,64);
                    QVERIFY(result);
                    QCOMPARE(result->status==Status::rendered,direct.has_value());
                    ++attempted;
                    if(!direct){QVERIFY(result->pcm.empty());++rejected;continue;}
                    ++rendered;
                    for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<64;++i){
                        QVERIFY(bits(result->pcm[ch][i],(*direct)[ch][i]));
                        bool selected=false;
                        for(auto ordinal:plan->alternatives[a]){
                            const auto& c=plan->coordinates[ordinal];
                            selected=selected||(c.channel==ch&&c.begin<=i&&i<c.end);
                        }
                        if(!selected)QVERIFY(bits(result->pcm[ch][i],tap[ch][i]));
                    }
                    const auto replay=impulse_im2_reference(tap,fs,*plan,a,p,true);
                    QVERIFY(replay&&replay->status==Status::rendered);
                    for(std::size_t ch=0;ch<channels;++ch)for(std::size_t i=0;i<64;++i)
                        QVERIFY(bits(replay->pcm[ch][i],result->pcm[ch][i]));
                }
            }
            QVERIFY(!impulse_im2_reference(tap,fs,*plan,0,0,false));
            QVERIFY(!impulse_im2_reference(tap,fs,*plan,0,0,true,&cancel));
            QVERIFY(!impulse_im2_reference(tap,fs,*plan,plan->alternatives.size(),0,true));
            ++configurations;
        }
      }
    QCOMPARE(configurations,std::size_t{24});
    QCOMPARE(attempted,rendered+rejected);
    QVERIFY(rendered>0&&rejected>0);
    qInfo("IM1_IM2_NATIVE attempted=%llu rendered=%llu rejected=%llu",
        static_cast<unsigned long long>(attempted),static_cast<unsigned long long>(rendered),
        static_cast<unsigned long long>(rejected));
}

void ParametricEqTest::impulseChordHypothesesReference()
{
    using namespace rgsml::dsp::internal;
    using namespace impulse_chord_detail;
    using State=ImpulseCurvatureState;
    const std::array<ImpulseObservationHypothesis,6> hypotheses{{{1,2},{1,3},{1,4},{2,3},{2,4},{3,4}}};
    std::size_t cases=0;
    for(unsigned code=0;code<243;++code){
        auto digits=code;
        std::array<double,5> pcm{};
        for(auto& v:pcm){v=(static_cast<int>(digits%3)-1)*.25;digits/=3;}
        const auto rows=impulse_io1_reference(pcm,hypotheses,6,10);
        QVERIFY(rows&&rows->size()==6U);
        for(std::size_t h=0;h<hypotheses.size();++h){
            const auto& row=(*rows)[h];
            const auto a=hypotheses[h].begin,b=hypotheses[h].end,m=b-a+1;
            QVERIFY(row.denominator==m&&row.residuals.size()==m-1);
            // Independent integer oracle on the quarter-FS lattice.
            const auto l=static_cast<int>(4*pcm[a-1]),r=static_cast<int>(4*pcm[b]);
            int peak=0,energy=0,kn=0,kd=1;
            for(std::size_t i=1;i<m;++i){
                const int num=static_cast<int>(m)*static_cast<int>(4*pcm[a-1+i])-
                    static_cast<int>(m-i)*l-static_cast<int>(i)*r;
                const auto expected=declip_evidence_detail::sum(num*.25);
                QVERIFY(expected&&declip_evidence_detail::compare(row.residuals[i-1],*expected)==0);
                peak=std::max(peak,std::abs(num));energy+=num*num;
                const int cn=2*std::abs(num),cd=static_cast<int>(m*i*(m-i));
                if(cn*kd>kn*cd){kn=cn;kd=cd;}
            }
            QVERIFY(row.peak_numerator==*exact::delta(0.,peak*.25));
            QVERIFY(row.energy_numerator==*exact::mean_square_bound(energy/16.,1));
            const auto compareK=ratio_compare(row.curvature_numerator,row.curvature_denominator,
                *exact::delta(0.,kn*.25),static_cast<std::uint64_t>(kd));
            QVERIFY(compareK&&*compareK==0);
            for(int k=0;k<=4;++k){
                const auto expected=kn>k*kd?State::incompatible:State::not_excluded;
                QVERIFY(impulse_io2_reference(row,k*.25,true,true)==expected);
            }
            QVERIFY(impulse_io2_reference(row,0.,false,true)==State::unavailable);
            QVERIFY(impulse_io2_reference(row,0.,true,false)==State::unavailable);
            QVERIFY(impulse_io2_reference(row,-1.,true,true)==State::invalid);
            ++cases;
        }
    }
    QCOMPARE(cases,std::size_t{1458});
    const std::array<double,5> flat{0.,.5,.5,.5,0.};
    const std::array<ImpulseObservationHypothesis,1> plateau{{{2,3}}};
    const auto hidden=impulse_io1_reference(flat,plateau,1,1);
    QVERIFY(hidden&&impulse_io2_reference(hidden->front(),0.,true,true)==State::not_excluded);
    const auto maxFinite=(std::numeric_limits<double>::max)();
    const std::array<double,3> extreme{-maxFinite,maxFinite,-maxFinite};
    const std::array<ImpulseObservationHypothesis,1> center{{{1,2}}};
    const auto ext=impulse_io1_reference(extreme,center,1,1);
    QVERIFY(ext&&impulse_io2_reference(ext->front(),maxFinite,true,true)==State::incompatible);
    const double tiny=std::numeric_limits<double>::denorm_min();
    const std::array<double,3> subnormal{0.,tiny,0.};
    const auto sub=impulse_io1_reference(subnormal,center,1,1);
    QVERIFY(sub&&impulse_io2_reference(sub->front(),tiny,true,true)==State::incompatible);
    QVERIFY(impulse_io2_reference(sub->front(),2*tiny,true,true)==State::not_excluded);
    QVERIFY(!impulse_io1_reference(flat,hypotheses,5,10));
    QVERIFY(!impulse_io1_reference(flat,hypotheses,6,9));
    const auto empty=impulse_io1_reference(flat,{},1,1);
    QVERIFY(empty&&empty->empty());
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_io1_reference(flat,hypotheses,6,10,&cancel));
    const std::array<double,8> left{0.,.25,0.,-.25,0.,.5,0.,0.};
    const std::array<double,8> right{0.,0.,.25,0.,-.25,0.,0.,0.};
    const std::array<std::span<const double>,2> stereo{left,right};
    const std::array<std::size_t,3> lengths{1,2,3};
    std::size_t geometryCases=0,flagCases=0;
    for(std::size_t split=2;split<7;++split){
        const std::array<ImpulseHypothesisSupport,3> supports{{{0,1,split},{0,split,7},{1,1,7}}};
        std::vector<ImpulseHypothesisCoordinate> expected;
        std::size_t terms=0;
        for(std::size_t j=0;j<supports.size();++j)
            for(std::size_t a=supports[j].begin;a<supports[j].end;++a)
                for(std::size_t b=a+1;b<=supports[j].end;++b)
                    if(std::find(lengths.begin(),lengths.end(),b-a)!=lengths.end()){
                        expected.push_back({supports[j].channel,j,a,b});terms+=b-a;
                    }
        const auto bank=impulse_ih1_reference(stereo,supports,lengths,{expected.size(),terms});
        QVERIFY(bank&&bank->rows.size()==expected.size()&&bank->residual_terms==terms);
        for(std::size_t i=0;i<expected.size();++i)QVERIFY(bank->rows[i].coordinate==expected[i]);
        QVERIFY(!impulse_ih1_reference(stereo,supports,lengths,{expected.size()-1,terms}));
        QVERIFY(!impulse_ih1_reference(stereo,supports,lengths,{expected.size(),terms-1}));
        for(std::size_t ch=0;ch<2;++ch)
            for(std::size_t a=0;a<8;++a)for(std::size_t b=a+1;b<=8;++b){
                const std::array<ImpulseHypothesisSupport,1> protect{{{ch,a,b}}};
                const auto flags=impulse_ih2_reference(*bank,protect,true,expected.size());
                QVERIFY(flags&&flags->size()==expected.size());
                for(std::size_t i=0;i<expected.size();++i){
                    const auto& h=expected[i];bool write=false,endpoint=false;
                    if(h.channel==ch)for(std::size_t n=a;n<b;++n){
                        for(std::size_t j=h.begin;j<h.end;++j)write=write||j==n;
                        endpoint=endpoint||n==h.begin-1||n==h.end;
                    }
                    const auto& flag=(*flags)[i];
                    QVERIFY(flag.write_overlap==write&&flag.endpoint_overlap==endpoint&&
                        flag.eligible_for_private_projection==(!write&&!endpoint));
                    ++flagCases;
                }
                QVERIFY(!impulse_ih2_reference(*bank,protect,false,expected.size()));
            }
        QVERIFY(!impulse_ih2_reference(*bank,{},true,expected.size()-1));
        QVERIFY(!impulse_ih2_reference(*bank,{},true,expected.size(),&cancel));
        ++geometryCases;
    }
    QCOMPARE(geometryCases,std::size_t{5});
    QVERIFY(flagCases>9000U);
    const std::array<ImpulseHypothesisSupport,1> support{{{0,1,2}}};
    const std::array<std::size_t,1> longOnly{3};
    const auto noHypotheses=impulse_ih1_reference(stereo,support,longOnly,{1,1});
    QVERIFY(noHypotheses&&noHypotheses->rows.empty());
    const std::array<std::size_t,2> duplicate{1,1};
    QVERIFY(!impulse_ih1_reference(stereo,support,duplicate,{1,1}));
    auto bad=right;bad.back()=std::numeric_limits<double>::quiet_NaN();
    const std::array<std::span<const double>,2> invalid{left,bad};
    QVERIFY(!impulse_ih1_reference(invalid,support,longOnly,{1,1}));
    QVERIFY(!impulse_ih1_reference(stereo,support,lengths,{10,10},&cancel));
}

void ParametricEqTest::impulseObservationOverlappingPreflight()
{
    using namespace rgsml::dsp::internal;
    const std::array<double,8> x{0.,1.,-1.,2.,3.,4.,5.,6.};
    const std::array<ImpulseObservationHypothesis,4> regions{{{1,2},{1,4},{2,5},{5,7}}};
    const auto work=impulse_observation_preflight(x,regions,4,9);
    QVERIFY(work&&work->hypotheses==4U&&work->residual_terms==9U);
    QVERIFY(!impulse_observation_preflight(x,regions,3,9));
    QVERIFY(!impulse_observation_preflight(x,regions,4,8));
    auto duplicate=regions;duplicate[1]=duplicate[0];
    QVERIFY(!impulse_observation_preflight(x,duplicate,4,9));
    auto unordered=regions;std::swap(unordered[0],unordered[1]);
    QVERIFY(!impulse_observation_preflight(x,unordered,4,9));
    auto edge=regions;edge[0].begin=0;
    QVERIFY(!impulse_observation_preflight(x,edge,4,9));
    edge=regions;edge[3].end=x.size();
    QVERIFY(!impulse_observation_preflight(x,edge,4,10));
    auto invalid=x;invalid[0]=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!impulse_observation_preflight(invalid,{},4,9));
    const auto empty=impulse_observation_preflight(x,{},4,9);
    QVERIFY(empty&&empty->hypotheses==0&&empty->residual_terms==0);
    QVERIFY(!impulse_observation_preflight(x,{},0,9));
    std::atomic<bool> cancel{true};
    QVERIFY(!impulse_observation_preflight(x,regions,4,9,&cancel));
}

void ParametricEqTest::impulseReferenceDependencyComponents()
{
    using namespace rgsml::dsp::internal;
    const std::array<ImpulseReferenceRecord,4> records{{{0,10,12},{0,14,15},{0,30,31},{1,10,11}}};
    const std::array<ImpulseReferenceDomain,2> domains{{{0,0,64},{1,0,64}}};
    const std::array<std::uint8_t,4> selected{1,0,1,1};
    const auto joint=impulse_reference_components(64,2,records,domains,selected,4,4,4,40,false);
    QVERIFY(joint);
    QCOMPARE(joint->size(),std::size_t{3});
    QCOMPARE((*joint)[0].first_record,std::size_t{0});
    QCOMPARE((*joint)[0].end_record,std::size_t{2}); // nuisance included, not selected
    QCOMPARE((*joint)[0].begin,std::int64_t{10});
    QCOMPARE((*joint)[0].end,std::int64_t{15});
    QCOMPARE((*joint)[0].left_support,std::int64_t{10});
    QCOMPARE((*joint)[0].right_support,std::int64_t{15});
    QVERIFY(!impulse_reference_components(64,2,records,domains,selected,4,4,4,40,true));
    const std::array<std::uint8_t,4> isolated{0,0,1,1};
    const auto single=impulse_reference_components(64,2,records,domains,isolated,4,4,4,40,true);
    QVERIFY(single&&single->size()==2U);
    auto partial=domains;partial[0].begin=11;
    QVERIFY(!impulse_reference_components(64,2,records,partial,selected,4,4,4,40,false));
    auto overlap=records;overlap[1].begin=11;
    QVERIFY(!impulse_reference_components(64,2,overlap,domains,selected,4,4,4,40,false));
    QVERIFY(!impulse_reference_components(64,2,records,domains,selected,4,4,1,40,false));
    QVERIFY(!impulse_reference_components(64,2,records,domains,selected,4,4,4,4,false));
    const std::array<std::uint8_t,4> empty{0,0,0,0};
    const auto neutral=impulse_reference_components(64,2,records,domains,empty,4,4,4,40,false);
    QVERIFY(neutral&&neutral->empty());
    QVERIFY(!impulse_reference_components(64,2,overlap,domains,empty,4,4,4,40,false));
}

void ParametricEqTest::noiseReferencePooledGainAndMask()
{
    using namespace rgsml::dsp::internal;
    QCOMPARE(*noise_reference_gain(0.0,100.0,0.2,1.0),1.0);
    QCOMPARE(*noise_reference_gain(2.0,0.0,0.2,1.0),1.0);
    QCOMPARE(*noise_reference_gain(2.0,2.0,0.25,1.0),0.25);
    QCOMPARE(*noise_reference_gain(2.0,1.0,0.25,1.0),0.5);
    QCOMPARE(*noise_reference_gain(2.0,1.0,0.75,1.0),0.75);
    QCOMPARE(*noise_reference_gain(2.0,1.0,0.25,0.5),0.75);
    QCOMPARE(*noise_reference_gain(1.0,(std::numeric_limits<double>::max)(),0.0,1.0),0.0);
    QVERIFY(!noise_reference_gain(0.0,-1.0,1.0,0.0));
    QVERIFY(!noise_reference_gain(0.0,0.0,1.1,0.0));
    QVERIFY(!noise_reference_gain(0.0,0.0,1.0,-0.1));
    QVERIFY(!noise_reference_gain(std::numeric_limits<double>::infinity(),0.0,1.0,0.0));
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.}){
        QCOMPARE(*dehiss_reference_weight(0.0,fs,4000.0,8000.0),0.0);
        QCOMPARE(*dehiss_reference_weight(4000.0,fs,4000.0,8000.0),0.0);
        QVERIFY(std::abs(*dehiss_reference_weight(6000.0,fs,4000.0,8000.0)-0.5)<1e-14);
        QCOMPARE(*dehiss_reference_weight(8000.0,fs,4000.0,8000.0),1.0);
        QCOMPARE(*dehiss_reference_weight(fs/2.0,fs,4000.0,8000.0),1.0);
        QVERIFY(!dehiss_reference_weight(0.0,fs,8000.0,8000.0));
        QVERIFY(!dehiss_reference_weight(0.0,fs,4000.0,fs));
        for(double e:{0.,0.125,1.,2.,32.})for(double p:{0.,0.125,1.,2.,64.})
            for(double gmin:{0.,0.25,0.5,1.})for(double weight:{0.,0.25,0.5,1.}){
                const auto actual=noise_reference_gain(e,p,gmin,weight);
                QVERIFY(actual);
                const long double g0=e==0.0?1.0L:std::max(static_cast<long double>(gmin),
                    1.0L-static_cast<long double>(p)/static_cast<long double>(e));
                const long double expected=1.0L-static_cast<long double>(weight)*(1.0L-g0);
                QVERIFY(std::abs(static_cast<long double>(*actual)-expected)<1e-14L);
            }
    }
}

void ParametricEqTest::dehumReferenceExplicitBankAndCrop()
{
    using namespace rgsml::dsp::internal;
    const auto bit_equal=[](double a,double b){return std::bit_cast<std::uint64_t>(a)==std::bit_cast<std::uint64_t>(b);};
    std::vector<double> left(128),right(128);
    for(std::size_t i=0;i<left.size();++i){
        left[i]=0.1*std::sin(static_cast<double>(i)*0.13);
        right[i]=-0.2*std::cos(static_cast<double>(i)*0.07);
    }
    left[0]=-0.0;right[0]=-0.0;
    const std::array<std::span<const double>,2> stereo{left,right};
    const std::array<std::span<const double>,1> mono{left};
    const std::array<DehumSectionPreflight,2> bank{{
        {EqFilterType::NOTCH,1000.0,100.0,std::nullopt,true},
        {EqFilterType::BELL,2000.0,5.0,-60.0,true}}};
    auto disabled=bank;
    for(auto& section:disabled)section.enabled=false;
    const DehumT1Geometry full{128,0,128,0,0},local{128,10,110,8,8};
    for(double fs:{44100.,48000.,88200.,96000.,176400.,192000.}){
        // Independent complex-frequency evaluation, no product tolerance.
        const auto bell=make_bell_section(2000.0,-60.0,5.0,fs);
        const auto notch=make_notch_section(1000.0,100.0,fs);
        QVERIFY(bell&&notch);
        const auto response=[&](const BiquadCoefficients& x,double f){
            const auto z=std::polar(1.0,-2.0*std::numbers::pi*f/fs);
            return std::abs((x.b0+x.b1*z+x.b2*z*z)/(1.0+x.a1*z+x.a2*z*z));
        };
        QVERIFY(std::abs(response(bell.value()->coeffs,2000.)-0.001)<1e-8);
        QVERIFY(response(notch.value()->coeffs,1000.)<1e-8);
        for(const auto routing:{EqRouting::STEREO,EqRouting::LEFT,EqRouting::RIGHT,EqRouting::MID,EqRouting::SIDE}){
            const auto whole=dehum_reference_crop(stereo,fs,routing,bank,full,0,128);
            const auto partial=dehum_reference_crop(stereo,fs,routing,bank,local,0,128);
            const auto crop=dehum_reference_crop(stereo,fs,routing,bank,local,7,115);
            const auto neutral=dehum_reference_crop(stereo,fs,routing,disabled,full,0,128);
            QVERIFY(whole&&partial&&crop&&neutral);
            for(std::size_t ch=0;ch<2;++ch)for(std::size_t n=0;n<128;++n){
                QVERIFY(bit_equal((*neutral)[ch][n],stereo[ch][n]));
                if(n<=10||n>=109||(routing==EqRouting::LEFT&&ch==1)||(routing==EqRouting::RIGHT&&ch==0))
                    QVERIFY(bit_equal((*partial)[ch][n],stereo[ch][n]));
                if(n>=17&&n<=102)
                    QVERIFY(bit_equal((*partial)[ch][n],(*whole)[ch][n]));
                if(n>=7&&n<115)QVERIFY(bit_equal((*crop)[ch][n-7],(*partial)[ch][n]));
            }
        }
        const auto one=dehum_reference_crop(mono,fs,EqRouting::STEREO,bank,local,0,128);
        const auto two=dehum_reference_crop(stereo,fs,EqRouting::STEREO,bank,local,0,128);
        QVERIFY(one&&two);
        for(std::size_t i=0;i<128;++i)QVERIFY(bit_equal((*one)[0][i],(*two)[0][i]));
        QVERIFY(!dehum_reference_crop(mono,fs,EqRouting::LEFT,bank,full,0,128));
    }
    auto malformed=disabled;malformed[0].q=101.0;
    QVERIFY(!dehum_reference_crop(stereo,48000.,EqRouting::MID,malformed,full,0,128));
    std::atomic<bool> cancel{true};
    QVERIFY(!dehum_reference_crop(stereo,48000.,EqRouting::STEREO,bank,full,0,128,&cancel));
    left.back()=std::numeric_limits<double>::quiet_NaN();
    QVERIFY(!dehum_reference_crop(stereo,48000.,EqRouting::STEREO,disabled,full,0,1));
}

void ParametricEqTest::parameterValidationAndRanges()
{
    const auto valid_uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();

    // Frequency ranges [20, 20000]
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{20.0, 0.0, 0.707}));
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{20000.0, 0.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{19.9, 0.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{20000.1, 0.0, 0.707}));

    // Gain ranges [-18, +18]
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, -18.0, 0.707}));
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 18.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, -18.1, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 18.1, 0.707}));

    // Q ranges [0.10, 12]
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.10}));
    QVERIFY(EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 12.0}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.099}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 12.01}));

    // Non-finite parameters
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{std::numeric_limits<double>::quiet_NaN(), 0.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, std::numeric_limits<double>::quiet_NaN(), 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, std::numeric_limits<double>::quiet_NaN()}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{std::numeric_limits<double>::infinity(), 0.0, 0.707}));

    // Mismatched payload
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, NotchPayload{1000.0, 1.0}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::NOTCH, EqRouting::STEREO, BellPayload{1000.0, 0.0, 1.0}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::LOW_SHELF, EqRouting::STEREO, PassPayload{1000.0, SlopeDbPerOctave::DB_12}));

    // Invalid casted enums
    const auto invalid_filter = static_cast<EqFilterType>(99);
    const auto invalid_routing = static_cast<EqRouting>(99);
    const auto invalid_slope = static_cast<SlopeDbPerOctave>(99);
    QVERIFY(!EqBandParameters::create(valid_uuid, true, invalid_filter, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, invalid_routing, BellPayload{1000.0, 0.0, 0.707}));
    QVERIFY(!EqBandParameters::create(valid_uuid, true, EqFilterType::HIGH_PASS, EqRouting::STEREO, PassPayload{1000.0, invalid_slope}));

    // Band count [1, 6]
    std::vector<EqBandParameters> bands;
    QVERIFY(!ParametricEqParameters::create(bands)); // 0 bands
    for (int i = 0; i < 6; ++i) {
        std::string uuid_str = "10000000-0000-0000-0000-00000000000" + std::to_string(i + 1);
        auto uuid = *rgsml::core::Uuid::parse(uuid_str).value();
        bands.push_back(*EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.707}).value());
    }
    QVERIFY(ParametricEqParameters::create(bands)); // 6 bands
    auto extra_uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000007").value();
    bands.push_back(*EqBandParameters::create(extra_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.707}).value());
    QVERIFY(!ParametricEqParameters::create(bands)); // 7 bands

    // Duplicate band ID
    std::vector<EqBandParameters> dup_bands;
    dup_bands.push_back(*EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 0.0, 0.707}).value());
    dup_bands.push_back(*EqBandParameters::create(valid_uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{2000.0, 0.0, 0.707}).value());
    QVERIFY(!ParametricEqParameters::create(dup_bands));
}

void ParametricEqTest::multibandEqCapacityAndCascadeEquivalence()
{
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto descriptor=ModuleDescriptor::create(ModuleDescriptorSpec{
        .type_id="rgsml.dsp.multiband-eq",
        .display_name_key="rgsml.dsp.multiband-eq.name",
        .categories={ModuleCategory::FILTER_EQ},
        .allowed_stages={ProcessingStage::MASTER},
        .allowed_segments={ChainSegment::MANUAL},
        .duplicable=true,
        .bypassable=true,
        .placement_class=PlacementClass::INLINE_CHAIN,
        .terminal_slot=std::nullopt,
        .must_precede={},
        .must_follow={},
        .recommended_before={},
        .recommended_after={},
        .must_be_last=false,
        .single_active_instance=false,
        .algorithm_version="1.0.0",
        .parameter_schema_id="rgsml.dsp.multiband-eq.parameters/1.0.0"});
    QVERIFY(descriptor);
    QVERIFY(!MultiBandEqParameters::create({}));
    // Regression: the saved neutral 20 kHz slot is identity at 44.1 kHz.
    // A real boost/cut beyond the guard must still fail; PEQ is unchanged.
    {
        const auto bandId=*core::Uuid::parse("bc000000-0000-4000-8000-000000000099").value();
        const auto neutral=EqBandParameters::create(bandId,true,EqFilterType::BELL,
            EqRouting::STEREO,BellPayload{20000.,0.,4.});QVERIFY(neutral);
        const auto active=EqBandParameters::create(bandId,true,EqFilterType::BELL,
            EqRouting::STEREO,BellPayload{20000.,-1.,4.});QVERIFY(active);
        const auto bank=MultiBandEqParameters::create({*neutral.value()});QVERIFY(bank);
        const auto bad=MultiBandEqParameters::create({*active.value()});QVERIFY(bad);
        const auto fs=*core::SampleRate::create(44100).value();
        const DspProcessSpec spec{format(audio::ChannelLayout::STEREO_LR,44100.),
            audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(4)};
        auto module=MultiBandEqModule::create(*descriptor.value(),*bank.value());QVERIFY(module);
        auto rejected=MultiBandEqModule::create(*descriptor.value(),*bad.value());QVERIFY(rejected);
        const auto requirements=module.value()->get()->runtime_requirements(spec);QVERIFY(requirements);
        QCOMPARE(requirements.value()->effective_tail_frames.value(),0);
        QVERIFY(module.value()->get()->prepare(spec));
        QVERIFY(!rejected.value()->get()->runtime_requirements(spec));
        QVERIFY(!rejected.value()->get()->prepare(spec));
        const std::vector<double> left{0.25,-0.5,0.0,0.125},right{-0.125,0.0,0.5,-0.25};
        const auto input=make_buffer(spec.audio_format,0,left,right);
        auto output=make_buffer(spec.audio_format,0,left,right);QVERIFY(input&&output);
        QVERIFY(module.value()->get()->process(input.value()->view(),output.value()->mutable_view(),
            DspProcessContext{frame_range(0,4),true,true}));
        const auto l=*output.value()->view().channel(0).value();
        const auto r=*output.value()->view().channel(1).value();
        QVERIFY(std::equal(l.begin(),l.end(),left.begin(),left.end()));
        QVERIFY(std::equal(r.begin(),r.end(),right.begin(),right.end()));
        const std::vector<double> hz{20.,1000.,19845.};
        const auto curve=evaluate_multiband_eq_response(*bank.value(),hz,fs);QVERIFY(curve);
        for(const auto& point:*curve.value())QVERIFY(point.transfer_function==std::complex<double>(1.,0.));
        QVERIFY(!evaluate_multiband_eq_response(*bad.value(),hz,fs));
        const auto peq=ParametricEqParameters::create({*neutral.value()});QVERIFY(peq);
        QVERIFY(!evaluate_parametric_eq_response(*peq.value(),hz,fs));
    }
    for(bool mixed:{false,true}){
        std::vector<EqBandParameters> bands;
        constexpr std::array<EqRouting,5> routings{EqRouting::STEREO,EqRouting::MID,
            EqRouting::SIDE,EqRouting::LEFT,EqRouting::RIGHT};
        for(std::size_t i=0;i<33U;++i){
            core::Uuid::Bytes bytes{};bytes[0]=0xbc;bytes[6]=0x40;bytes[8]=0x80;
            bytes[15]=static_cast<std::uint8_t>(i+1U);
            const auto band=EqBandParameters::create(core::Uuid{bytes},i%7U!=0U,
                EqFilterType::BELL,mixed?routings[i%routings.size()]:EqRouting::STEREO,
                BellPayload{100.0*std::exp2(static_cast<double>(i)/6.0),
                    i%2U==0U?0.8:-0.6,1.3});
            QVERIFY(band);bands.push_back(*band.value());
        }
        QVERIFY(!MultiBandEqParameters::create(bands));
        bands.pop_back();
        const auto params=MultiBandEqParameters::create(bands);
        QVERIFY(params);
        QVERIFY(params.value()->bands()==bands);
        QVERIFY(!ParametricEqParameters::create(bands));
        QVERIFY(!MultiBandEqParameters::create({bands.front(),bands.front()}));
        const auto nil=EqBandParameters::create(core::Uuid{},true,EqFilterType::BELL,
            EqRouting::STEREO,BellPayload{});
        QVERIFY(nil);
        QVERIFY(!MultiBandEqParameters::create({*nil.value()}));
        QVERIFY(!MultiBandEqModule::create(eq_descriptor(*registry.value()),*params.value()));
        for(const double fs:{44100.0,96000.0}){
            const auto rate=core::SampleRate::create(static_cast<std::int64_t>(fs));
            QVERIFY(rate);
            auto module=MultiBandEqModule::create(*descriptor.value(),*params.value());
            QVERIFY(module);
            QVERIFY(module.value()->get()->parameters()==*params.value());
            constexpr std::size_t n=2048U;
            const auto layout=rgsml::audio::ChannelLayout::STEREO_LR;
            const DspProcessSpec spec{format(layout,fs),
                rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                frame_count(static_cast<std::int64_t>(n))};
            QVERIFY(module.value()->get()->prepare(spec));
            std::vector<double> left(n),right(n);
            for(std::size_t i=0;i<n;++i){
                left[i]=0.22*std::sin(static_cast<double>(i)*0.119);
                right[i]=0.19*std::cos(static_cast<double>(i)*0.071);
            }
            const auto input=make_buffer(spec.audio_format,0,left,right);
            auto output=make_buffer(spec.audio_format,0,left,right);
            QVERIFY(input&&output);
            const DspProcessContext ctx{frame_range(0,static_cast<std::int64_t>(n)),true,true};
            const auto processed=module.value()->get()->process(
                input.value()->view(),output.value()->mutable_view(),ctx);
            QVERIFY2(processed,processed?"":processed.error()->message().c_str());
            auto currentL=left,currentR=right;
            const std::vector<double> hz{0.,50.,200.,1000.,4000.,10000.};
            const auto curve=evaluate_multiband_eq_response(*params.value(),hz,*rate.value());
            QVERIFY(curve);
            std::vector<std::complex<double>> expected(hz.size(),{1.0,0.0});
            std::int64_t settling=0;
            for(std::size_t start=0;start<bands.size();start+=6U){
                const auto end=(std::min)(bands.size(),start+6U);
                const auto block=ParametricEqParameters::create(std::vector<EqBandParameters>(
                    bands.begin()+static_cast<std::ptrdiff_t>(start),
                    bands.begin()+static_cast<std::ptrdiff_t>(end)));
                QVERIFY(block);
                auto eq=make_eq_module(*registry.value(),*block.value());
                const auto requirements=eq->runtime_requirements(spec);
                QVERIFY(requirements);
                settling+=requirements.value()->effective_tail_frames.value();
                QVERIFY(eq->prepare(spec));
                auto blockInput=make_buffer(spec.audio_format,0,currentL,currentR);
                auto blockOutput=make_buffer(spec.audio_format,0,currentL,currentR);
                QVERIFY(blockInput&&blockOutput);
                QVERIFY(eq->process(blockInput.value()->view(),blockOutput.value()->mutable_view(),ctx));
                const auto l=*blockOutput.value()->view().channel(0).value();
                const auto r=*blockOutput.value()->view().channel(1).value();
                currentL.assign(l.begin(),l.end());currentR.assign(r.begin(),r.end());
                const auto response=evaluate_parametric_eq_response(*block.value(),hz,*rate.value());
                QVERIFY(response);
                for(std::size_t j=0;j<hz.size();++j)expected[j]*=(*response.value())[j].transfer_function;
            }
            const auto requirements=module.value()->get()->runtime_requirements(spec);
            QVERIFY(requirements);
            QCOMPARE(requirements.value()->effective_tail_frames.value(),settling);
            const auto actualL=*output.value()->view().channel(0).value();
            const auto actualR=*output.value()->view().channel(1).value();
            QVERIFY(std::equal(actualL.begin(),actualL.end(),currentL.begin(),currentL.end()));
            QVERIFY(std::equal(actualR.begin(),actualR.end(),currentR.begin(),currentR.end()));
            for(std::size_t j=0;j<hz.size();++j)
                QVERIFY(std::abs((*curve.value())[j].transfer_function-expected[j])<1e-12);
            module.value()->get()->reset();
            for(std::size_t start=0;start<n;start+=127U){
                const auto end=(std::min)(n,start+127U);
                const auto lo=static_cast<std::ptrdiff_t>(start);
                const auto hi=static_cast<std::ptrdiff_t>(end);
                std::vector<double> chunkL(left.begin()+lo,left.begin()+hi);
                std::vector<double> chunkR(right.begin()+lo,right.begin()+hi);
                auto chunkIn=make_buffer(spec.audio_format,static_cast<std::int64_t>(start),chunkL,chunkR);
                auto chunkOut=make_buffer(spec.audio_format,static_cast<std::int64_t>(start),chunkL,chunkR);
                QVERIFY(chunkIn&&chunkOut);
                QVERIFY(module.value()->get()->process(chunkIn.value()->view(),chunkOut.value()->mutable_view(),
                    DspProcessContext{frame_range(static_cast<std::int64_t>(start),static_cast<std::int64_t>(end)),
                        start==0U,end==n}));
                const auto l=*chunkOut.value()->view().channel(0).value();
                const auto r=*chunkOut.value()->view().channel(1).value();
                QVERIFY(std::equal(l.begin(),l.end(),currentL.begin()+lo,currentL.begin()+hi));
                QVERIFY(std::equal(r.begin(),r.end(),currentR.begin()+lo,currentR.begin()+hi));
            }
        }
    }
}

void ParametricEqTest::routingAndMidSideMath()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    const double fs = 48000.0;
    const std::size_t n = 256;

    std::vector<double> in_l(n, 0.0);
    std::vector<double> in_r(n, 0.0);
    in_l[0] = 1.0;
    in_r[0] = 0.5;

    const auto sqrt2 = std::numbers::sqrt2;

    for (const auto routing : {EqRouting::STEREO, EqRouting::LEFT, EqRouting::RIGHT, EqRouting::MID, EqRouting::SIDE}) {
        auto band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, routing, BellPayload{1000.0, 6.0, 0.707}).value();
        std::vector<EqBandParameters> bands{band};
        auto params = *ParametricEqParameters::create(bands).value();
        auto module = make_eq_module(*registry.value(), params);

        const DspProcessSpec spec{
            format(rgsml::audio::ChannelLayout::STEREO_LR, fs),
            rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            frame_count(static_cast<std::int64_t>(n))};
        QVERIFY(module->prepare(spec));

        auto input = make_buffer(rgsml::audio::ChannelLayout::STEREO_LR, 0, in_l, in_r);
        auto output = make_buffer(rgsml::audio::ChannelLayout::STEREO_LR, 0, in_l, in_r);

        QVERIFY(module->process(
            input.value()->view(), output.value()->mutable_view(),
            DspProcessContext{frame_range(0, static_cast<std::int64_t>(n)), true, true}));

        const auto actual_l = *output.value()->view().channel(0).value();
        const auto actual_r = *output.value()->view().channel(1).value();

        std::vector<double> expected_l(n, 0.0);
        std::vector<double> expected_r(n, 0.0);

        if (routing == EqRouting::STEREO) {
            IndependentCascadeTdf2State o2_l({BELL_1K_PLUS6_Q0707});
            IndependentCascadeTdf2State o2_r({BELL_1K_PLUS6_Q0707});
            o2_l.process_block(in_l, expected_l);
            o2_r.process_block(in_r, expected_r);
        } else if (routing == EqRouting::LEFT) {
            IndependentCascadeTdf2State o2_l({BELL_1K_PLUS6_Q0707});
            o2_l.process_block(in_l, expected_l);
            expected_r = in_r;
        } else if (routing == EqRouting::RIGHT) {
            expected_l = in_l;
            IndependentCascadeTdf2State o2_r({BELL_1K_PLUS6_Q0707});
            o2_r.process_block(in_r, expected_r);
        } else if (routing == EqRouting::MID) {
            std::vector<double> mid(n, 0.0);
            std::vector<double> side(n, 0.0);
            for (std::size_t i = 0; i < n; ++i) {
                mid[i] = (in_l[i] + in_r[i]) / sqrt2;
                side[i] = (in_l[i] - in_r[i]) / sqrt2;
            }
            std::vector<double> proc_mid(n, 0.0);
            IndependentCascadeTdf2State o2_mid({BELL_1K_PLUS6_Q0707});
            o2_mid.process_block(mid, proc_mid);
            for (std::size_t i = 0; i < n; ++i) {
                expected_l[i] = (proc_mid[i] + side[i]) / sqrt2;
                expected_r[i] = (proc_mid[i] - side[i]) / sqrt2;
            }
        } else if (routing == EqRouting::SIDE) {
            std::vector<double> mid(n, 0.0);
            std::vector<double> side(n, 0.0);
            for (std::size_t i = 0; i < n; ++i) {
                mid[i] = (in_l[i] + in_r[i]) / sqrt2;
                side[i] = (in_l[i] - in_r[i]) / sqrt2;
            }
            std::vector<double> proc_side(n, 0.0);
            IndependentCascadeTdf2State o2_side({BELL_1K_PLUS6_Q0707});
            o2_side.process_block(side, proc_side);
            for (std::size_t i = 0; i < n; ++i) {
                expected_l[i] = (mid[i] + proc_side[i]) / sqrt2;
                expected_r[i] = (mid[i] - proc_side[i]) / sqrt2;
            }
        }

        verify_rendered_against_o2(actual_l, expected_l);
        verify_rendered_against_o2(actual_r, expected_r);
    }
}

void ParametricEqTest::canonicalChunkSizesInvariance()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    auto band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 6.0, 1.0}).value();
    std::vector<EqBandParameters> bands;
    bands.push_back(band);
    auto params = *ParametricEqParameters::create(bands).value();

    const std::size_t total_samples = 65536;
    std::vector<double> impulse(total_samples, 0.0);
    impulse[0] = 1.0;

    auto mod1 = make_eq_module(*registry.value(), params);
    const DspProcessSpec spec1{
        format(rgsml::audio::ChannelLayout::MONO_C, 48000.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(static_cast<std::int64_t>(total_samples))};
    QVERIFY(mod1->prepare(spec1));

    auto in1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    auto out1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    QVERIFY(mod1->process(
        in1.value()->view(), out1.value()->mutable_view(),
        DspProcessContext{frame_range(0, static_cast<std::int64_t>(total_samples)), true, true}));

    const auto res1 = *out1.value()->view().channel(0).value();

    // Canonical chunk matrix test: same-build bit-identical output against one-block reference separately for EACH fixed chunk size
    const std::array<std::size_t, 13> canonical_chunks{1, 2, 3, 7, 31, 64, 127, 256, 511, 1024, 4096, 8191, 65536};
    for (const std::size_t chunk_size : canonical_chunks) {
        auto mod = make_eq_module(*registry.value(), params);
        QVERIFY(mod->prepare(spec1));

        std::vector<double> out_samples(total_samples, 0.0);
        std::size_t offset = 0;
        while (offset < total_samples) {
            const std::size_t count = std::min(chunk_size, total_samples - offset);
            std::vector<double> chunk_in(impulse.begin() + offset, impulse.begin() + offset + count);
            auto in_chunk = make_buffer(rgsml::audio::ChannelLayout::MONO_C, static_cast<std::int64_t>(offset), chunk_in);
            auto out_chunk = make_buffer(rgsml::audio::ChannelLayout::MONO_C, static_cast<std::int64_t>(offset), chunk_in);

            QVERIFY(mod->process(
                in_chunk.value()->view(), out_chunk.value()->mutable_view(),
                DspProcessContext{frame_range(static_cast<std::int64_t>(offset), static_cast<std::int64_t>(offset + count)), true, true}));

            const auto chunk_res = *out_chunk.value()->view().channel(0).value();
            std::copy(chunk_res.begin(), chunk_res.end(), out_samples.begin() + offset);
            offset += count;
        }

        for (std::size_t i = 0; i < total_samples; ++i) {
            QCOMPARE(res1[i], out_samples[i]);
        }
    }
}

void ParametricEqTest::deterministicRaggedPartitionInvariance()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    auto band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 6.0, 1.0}).value();
    std::vector<EqBandParameters> bands{band};
    auto params = *ParametricEqParameters::create(bands).value();

    const std::size_t total_samples = 65536;
    std::vector<double> impulse(total_samples, 0.0);
    impulse[0] = 1.0;

    auto mod1 = make_eq_module(*registry.value(), params);
    const DspProcessSpec spec1{
        format(rgsml::audio::ChannelLayout::MONO_C, 48000.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(static_cast<std::int64_t>(total_samples))};
    QVERIFY(mod1->prepare(spec1));

    auto in1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    auto out1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    QVERIFY(mod1->process(
        in1.value()->view(), out1.value()->mutable_view(),
        DspProcessContext{frame_range(0, static_cast<std::int64_t>(total_samples)), true, true}));

    const auto res1 = *out1.value()->view().channel(0).value();

    // Deterministic ragged partition test using fixed nonrepeating sequence and final remainder
    const std::array<std::size_t, 11> ragged_chunks{1, 13, 2, 97, 3, 512, 19, 7, 2048, 11, 4000};
    auto mod2 = make_eq_module(*registry.value(), params);
    QVERIFY(mod2->prepare(spec1));

    std::vector<double> out2_samples(total_samples, 0.0);
    std::size_t offset = 0;
    std::size_t chunk_idx = 0;
    while (offset < total_samples) {
        const std::size_t chunk = ragged_chunks[chunk_idx % ragged_chunks.size()];
        const std::size_t count = std::min(chunk, total_samples - offset);
        std::vector<double> chunk_in(impulse.begin() + offset, impulse.begin() + offset + count);
        auto in_chunk = make_buffer(rgsml::audio::ChannelLayout::MONO_C, static_cast<std::int64_t>(offset), chunk_in);
        auto out_chunk = make_buffer(rgsml::audio::ChannelLayout::MONO_C, static_cast<std::int64_t>(offset), chunk_in);

        QVERIFY(mod2->process(
            in_chunk.value()->view(), out_chunk.value()->mutable_view(),
            DspProcessContext{frame_range(static_cast<std::int64_t>(offset), static_cast<std::int64_t>(offset + count)), true, true}));

        const auto chunk_res = *out_chunk.value()->view().channel(0).value();
        std::copy(chunk_res.begin(), chunk_res.end(), out2_samples.begin() + offset);
        offset += count;
        chunk_idx++;
    }

    for (std::size_t i = 0; i < total_samples; ++i) {
        QCOMPARE(res1[i], out2_samples[i]);
    }
}

void ParametricEqTest::multibandCanonicalOrderAndDisabledBands()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid1 = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    const auto uuid2 = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000002").value();

    auto band1 = *EqBandParameters::create(uuid1, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 6.0, 0.707}).value();
    auto band2 = *EqBandParameters::create(uuid2, false, EqFilterType::BELL, EqRouting::STEREO, BellPayload{280.0, -6.0, 0.707}).value();

    std::vector<EqBandParameters> bands{band1, band2};
    auto params_with_disabled = *ParametricEqParameters::create(bands).value();

    std::vector<EqBandParameters> single_band{band1};
    auto params_single = *ParametricEqParameters::create(single_band).value();

    auto mod_with_disabled = make_eq_module(*registry.value(), params_with_disabled);
    auto mod_single = make_eq_module(*registry.value(), params_single);

    const DspProcessSpec spec{
        format(rgsml::audio::ChannelLayout::MONO_C, 48000.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(100)};
    QVERIFY(mod_with_disabled->prepare(spec));
    QVERIFY(mod_single->prepare(spec));

    // Compare runtime requirements between enabled-only and enabled + disabled band
    auto reqs_disabled = mod_with_disabled->runtime_requirements(spec);
    auto reqs_single = mod_single->runtime_requirements(spec);
    QVERIFY(reqs_disabled);
    QVERIFY(reqs_single);
    QCOMPARE(reqs_disabled.value()->execution_model, reqs_single.value()->execution_model);
    QCOMPARE(reqs_disabled.value()->algorithmic_latency_frames.value(), reqs_single.value()->algorithmic_latency_frames.value());
    QCOMPARE(reqs_disabled.value()->look_ahead_frames.value(), reqs_single.value()->look_ahead_frames.value());
    QCOMPARE(reqs_disabled.value()->pre_context_frames.value(), reqs_single.value()->pre_context_frames.value());
    QCOMPARE(reqs_disabled.value()->post_context_frames.value(), reqs_single.value()->post_context_frames.value());
    QCOMPARE(reqs_disabled.value()->effective_tail_frames.value(), reqs_single.value()->effective_tail_frames.value());
    QCOMPARE(reqs_disabled.value()->requires_prepass, reqs_single.value()->requires_prepass);

    std::vector<double> impulse(100, 0.0);
    impulse[0] = 1.0;

    auto in1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    auto out1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    auto in2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
    auto out2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);

    QVERIFY(mod_with_disabled->process(in1.value()->view(), out1.value()->mutable_view(), DspProcessContext{frame_range(0, 100), true, true}));
    QVERIFY(mod_single->process(in2.value()->view(), out2.value()->mutable_view(), DspProcessContext{frame_range(0, 100), true, true}));

    const auto res1 = *out1.value()->view().channel(0).value();
    const auto res2 = *out2.value()->view().channel(0).value();
    for (std::size_t i = 0; i < 100; ++i) {
        QCOMPARE(res1[i], res2[i]);
    }
}

void ParametricEqTest::zeroGainFiltersStructuralSemantics()
{
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    const double fs = 48000.0;

    struct ZeroCase {
        EqFilterType type;
        EqBandPayload payload;
    };

    const std::array<ZeroCase, 3> cases{{
        {EqFilterType::BELL, BellPayload{1000.0, 0.0, 0.707}},
        {EqFilterType::LOW_SHELF, ShelfPayload{100.0, 0.0, 0.5}},
        {EqFilterType::HIGH_SHELF, ShelfPayload{10000.0, 0.0, 0.5}},
    }};

    for (const auto& zc : cases) {
        auto band = *EqBandParameters::create(uuid, true, zc.type, EqRouting::STEREO, zc.payload).value();
        std::vector<EqBandParameters> bands{band};
        auto params = *ParametricEqParameters::create(bands).value();

        auto prod_coeffs = internal::compute_parametric_eq_coefficients(params, fs);
        QVERIFY(prod_coeffs);
        QCOMPARE(prod_coeffs.value()->bands.size(), std::size_t{1});
        QCOMPARE(prod_coeffs.value()->bands[0].sections.size(), std::size_t{1});

        const auto& section = prod_coeffs.value()->bands[0].sections[0];
        QVERIFY(section.settling_frames > 0);
        QVERIFY(section.rmax > 0.0);

        auto registry = ModuleRegistry::create_dsp_package_v1();
        auto module = make_eq_module(*registry.value(), params);

        const DspProcessSpec spec{
            format(rgsml::audio::ChannelLayout::MONO_C, fs),
            rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            frame_count(100)};
        QVERIFY(module->prepare(spec));

        std::vector<double> impulse(100, 0.0);
        impulse[0] = 1.0;

        auto in = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);
        auto out = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, impulse);

        QVERIFY(module->process(in.value()->view(), out.value()->mutable_view(), DspProcessContext{frame_range(0, 100), true, true}));

        const auto res = *out.value()->view().channel(0).value();
        for (std::size_t i = 0; i < 100; ++i) {
            QCOMPARE(res[i], impulse[i]);
        }
    }
}

void ParametricEqTest::settlingAndRuntimeRequirements()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    auto band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{100.0, 12.0, 10.0}).value();
    std::vector<EqBandParameters> bands;
    bands.push_back(band);
    auto params = *ParametricEqParameters::create(bands).value();
    auto module = make_eq_module(*registry.value(), params);

    const DspProcessSpec spec{
        format(rgsml::audio::ChannelLayout::STEREO_LR, 48000.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(256)};

    auto reqs = module->runtime_requirements(spec);
    QVERIFY(reqs);
    QCOMPARE(reqs.value()->execution_model, DspExecutionModel::STREAMING_CAUSAL);
    QCOMPARE(reqs.value()->algorithmic_latency_frames.value(), std::int64_t{0});
    QCOMPARE(reqs.value()->look_ahead_frames.value(), std::int64_t{0});
    QVERIFY(reqs.value()->effective_tail_frames.value() > 0);
    QCOMPARE(reqs.value()->pre_context_frames.value(), reqs.value()->effective_tail_frames.value());
    QCOMPARE(reqs.value()->post_context_frames.value(), reqs.value()->effective_tail_frames.value());
    QVERIFY(!reqs.value()->requires_prepass);
}

void ParametricEqTest::rejectsInvalidAndNonFinite()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();

    // Frequency > 0.45 * Fs
    auto high_freq_band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{20000.0, 0.0, 0.707}).value();
    std::vector<EqBandParameters> bands;
    bands.push_back(high_freq_band);
    auto params = *ParametricEqParameters::create(bands).value();
    auto module = make_eq_module(*registry.value(), params);

    // Fs = 44100 -> 0.45 * Fs = 19845 Hz < 20000 Hz
    const DspProcessSpec spec{
        format(rgsml::audio::ChannelLayout::STEREO_LR, 44100.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(256)};
    auto prep_status = module->prepare(spec);
    QVERIFY(!prep_status);
    QCOMPARE(prep_status.error()->code(), rgsml::core::ErrorCode::OutOfRange);

    // Mono layout with non-STEREO routing (MID, SIDE, LEFT, RIGHT)
    for (const auto non_stereo : {EqRouting::MID, EqRouting::SIDE, EqRouting::LEFT, EqRouting::RIGHT}) {
        auto non_stereo_band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, non_stereo, BellPayload{1000.0, 0.0, 0.707}).value();
        std::vector<EqBandParameters> mono_bands{non_stereo_band};
        auto mono_params = *ParametricEqParameters::create(mono_bands).value();
        auto mono_module = make_eq_module(*registry.value(), mono_params);
        const DspProcessSpec mono_spec{
            format(rgsml::audio::ChannelLayout::MONO_C, 48000.0),
            rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
            frame_count(256)};
        auto mono_prep = mono_module->prepare(mono_spec);
        QVERIFY(!mono_prep);
        QCOMPARE(mono_prep.error()->code(), rgsml::core::ErrorCode::InvalidArgument);
    }
}

void ParametricEqTest::rejectionAtomicityAndPreparedState()
{
    auto registry = ModuleRegistry::create_dsp_package_v1();
    const auto uuid = *rgsml::core::Uuid::parse("10000000-0000-0000-0000-000000000001").value();
    auto band = *EqBandParameters::create(uuid, true, EqFilterType::BELL, EqRouting::STEREO, BellPayload{1000.0, 6.0, 0.707}).value();
    std::vector<EqBandParameters> bands{band};
    auto params = *ParametricEqParameters::create(bands).value();

    auto module_a = make_eq_module(*registry.value(), params);
    auto module_b = make_eq_module(*registry.value(), params);

    const DspProcessSpec spec{
        format(rgsml::audio::ChannelLayout::MONO_C, 48000.0),
        rgsml::audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(10)};

    QVERIFY(module_a->prepare(spec));
    QVERIFY(module_b->prepare(spec));

    // Advance both modules identically with valid audio so IIR states are non-zero and identical
    std::vector<double> valid_block(10, 0.5);
    auto in_a1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, valid_block);
    auto out_a1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, valid_block);
    auto in_b1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, valid_block);
    auto out_b1 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 0, valid_block);

    QVERIFY(module_a->process(in_a1.value()->view(), out_a1.value()->mutable_view(), DspProcessContext{frame_range(0, 10), true, true}));
    QVERIFY(module_b->process(in_b1.value()->view(), out_b1.value()->mutable_view(), DspProcessContext{frame_range(0, 10), true, true}));

    const auto res_a1 = *out_a1.value()->view().channel(0).value();
    const auto res_b1 = *out_b1.value()->view().channel(0).value();
    for (std::size_t i = 0; i < 10; ++i) {
        QCOMPARE(res_a1[i], res_b1[i]);
    }

    // On module A only, submit a finite sample sequence that causes processing failure (e.g. std::numeric_limits<double>::max())
    std::vector<double> finite_invalid_block(10, std::numeric_limits<double>::max());
    auto in_fail = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, finite_invalid_block);
    auto out_fail = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, finite_invalid_block);

    auto status_a = module_a->process(in_fail.value()->view(), out_fail.value()->mutable_view(), DspProcessContext{frame_range(10, 20), true, true});
    QVERIFY(!status_a);
    QCOMPARE(status_a.error()->code(), rgsml::core::ErrorCode::InvalidAudioSample);

    // Feed the next identical valid block to both A and B
    std::vector<double> next_valid_block(10, 0.25);
    auto in_a2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, next_valid_block);
    auto out_a2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, next_valid_block);
    auto in_b2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, next_valid_block);
    auto out_b2 = make_buffer(rgsml::audio::ChannelLayout::MONO_C, 10, next_valid_block);

    QVERIFY(module_a->process(in_a2.value()->view(), out_a2.value()->mutable_view(), DspProcessContext{frame_range(10, 20), true, true}));
    QVERIFY(module_b->process(in_b2.value()->view(), out_b2.value()->mutable_view(), DspProcessContext{frame_range(10, 20), true, true}));

    const auto res_a2 = *out_a2.value()->view().channel(0).value();
    const auto res_b2 = *out_b2.value()->view().channel(0).value();
    for (std::size_t i = 0; i < 10; ++i) {
        QCOMPARE(res_a2[i], res_b2[i]); // State atomicity proof
    }
}

}  // namespace
}  // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::ParametricEqTest)

#include "test_parametric_eq.moc"
