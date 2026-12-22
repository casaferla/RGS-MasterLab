#pragma once
#include "dc_reference_dr.hpp"
#include "dehum_reference_audition.hpp"

namespace rgsml::dsp::internal {
// DR1 private reference pair, not a real offer or transport token.
// Reuse only the common-gain exact arithmetic, not Dehum policy.
struct DcStudyReviewPair final {
    std::size_t ordinal;
    DcStudyReviewRoute route;
    std::size_t begin,end;
    std::uint64_t native_rate;
    double common_gain;
    std::vector<std::vector<double>> a,b;
};
[[nodiscard]] inline std::optional<DcStudyReviewPair> dc_dr1_pair(
    DcStudyReviewRoute route,const DcStudyReviewPremises& p,
    std::span<const std::span<const double>> source,std::span<const std::span<const double>> candidate,
    std::uint64_t fs,std::span<const DcStudyScope> scopes,
    std::span<const std::optional<DcStudyBias>> bias,std::span<const DcStudyImpactLimits> limits,
    bool independent_exact_limits,
    const DcStudySelection& selection,
    double common_gain,std::size_t sample_cap,const std::atomic<bool>* cancel=nullptr){
    using namespace dc_study_detail;
    if(stopped(cancel)||!independent_exact_limits||(source.size()!=1&&source.size()!=2)||
       source.front().empty()||scopes.size()!=source.size()||
       source.front().size()>sample_cap/(2*source.size()))return {};
    const auto n=source.front().size();
    for(const auto& s:scopes)if(s.begin!=0||s.end!=n)return {};
    const auto actual=dc_ds_reference(source,candidate,fs,scopes,bias,limits,p.bound,sample_cap/2,cancel);
    if(!actual||dc_dr1_classify(route,p,true,&*actual,selection,cancel)!=
       DcStudyReviewState::review_required)return {};
    auto pair=dehum_reference_audition(source,candidate,fs,0,n,0,0,common_gain,
        p.review_authorized,sample_cap,cancel);
    if(!pair||stopped(cancel))return {};
    return DcStudyReviewPair{p.ordinal,route,pair->begin,pair->end,pair->native_rate,pair->common_gain,
        std::move(pair->a),std::move(pair->b)};
}
} // namespace rgsml::dsp::internal
