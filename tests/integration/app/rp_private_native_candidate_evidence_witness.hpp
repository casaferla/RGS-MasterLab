#pragma once
#include "internal/rp_private_review_product_port.hpp"
#include <QJsonDocument>

namespace rgsml::app::internal::candidate_evidence_witness {
using Evidence=RpPrivateNativeCandidateEvidence;
using Probe=Evidence::Probe;
using Port=RpPrivateReviewProductPort;
using Input=Probe::Input;

// Synthetic fallback observations exercise only diagnostic math and
// serialization; the Product route below must reprobe a real endpoint.
inline bool numeric(const Evidence::Observation& exact,const std::shared_ptr<const Input>& input){
    const auto candidate=Evidence::capture(exact,input);
    const auto views=input->views();
    if(!candidate||!views)return false;
    const auto check=[&](const audio::AudioBufferView& view,const Evidence::Arm& arm){
        double peak=0.;
        for(std::size_t ch=0;ch<view.format().channel_count();++ch){
            const auto samples=view.channel(ch);
            if(!samples)return false;
            for(const auto x:*samples.value())peak=std::max(peak,std::abs(x));
        }
        // Independent scalar reference, no device or analog claim.
        return arm.native_sample_peak==peak&&
            arm.projected_sample_peak==peak*views->common_gain;
    };
    return check(views->without_intervention,candidate->a)&&check(views->with_intervention,candidate->b);
}
}
