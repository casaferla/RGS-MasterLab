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

inline bool refusal(const Evidence::Observation& exact,const std::shared_ptr<const Input>& input){
    auto bad=exact;bad.endpoint.qualification_only=true;
    if(Evidence::capture(bad,input))return false;
    bad=exact;bad.endpoint.common_gain=0.;
    if(Evidence::capture(bad,input))return false;
    bad=exact;bad.endpoint.native_rate_hz=1;
    if(Evidence::capture(bad,input))return false;
    bad=exact;bad.parked.binding.receipt.a_native[0]^=1U;
    if(Evidence::capture(bad,input))return false;
    bad=exact;bad.parked.binding.receipt.b_projected[0]^=1U;
    if(Evidence::capture(bad,input))return false;
    bad=exact;bad.input_identity.reset();
    if(Evidence::capture(bad,input))return false;
    std::atomic<bool> cancel{true};
    const auto views=input->views();
    if(!views||Evidence::capture(exact,input,&cancel))return false;
    const auto& receipt=exact.parked.binding.receipt;
    auto wrongNative=receipt.a_native;wrongNative[0]^=1U;
    auto wrongProjected=receipt.a_projected;wrongProjected[0]^=1U;
    return !Evidence::measure(views->without_intervention,views->common_gain,wrongNative,receipt.a_projected)&&
        !Evidence::measure(views->without_intervention,views->common_gain,receipt.a_native,wrongProjected)&&
        !Evidence::measure(views->without_intervention,views->common_gain,receipt.a_native,receipt.a_projected,&cancel);
}

inline bool report(const Evidence::Observation& exact,const std::shared_ptr<const Input>& input){
    const auto candidate=Evidence::capture(exact,input);
    if(!candidate)return false;
    const auto packet=candidate->report();
    const auto check=[&](const char* key,const audio::AudioBufferView& view){
        const auto arm=packet.value(QLatin1String(key)).toObject();
        return arm.value("native_sha256").toString()==rp_native_pcm_sha256_v1(view)&&
            arm.value("projected_sha256").toString().size()==64&&
            arm.value("native_sample_peak").isDouble()&&arm.value("projected_sample_peak").isDouble();
    };
    const auto views=input->views();
    if(!views||!check("A_without_intervention",views->without_intervention)||
       !check("B_with_intervention",views->with_intervention))return false;
    const auto encoded=QJsonDocument(packet).toJson(QJsonDocument::Compact);
    const auto roundtrip=QJsonDocument::fromJson(encoded).object();
    return roundtrip==packet&&packet.value("schema").toString()==QStringLiteral("AH_NATIVE_CANDIDATE_EVIDENCE_V1")&&
        packet.value("scope").toString()==QStringLiteral("software_observation_only")&&
        packet.value("audition_authorized")==QJsonValue(false)&&
        packet.value("physical_protection_verified")==QJsonValue(false)&&
        packet.value("pcm_installed")==QJsonValue(false)&&
        packet.value("endpoint_sha256").toString().size()==64&&
        !packet.contains("opaque_endpoint_id")&&
        packet.value("common_gain").toDouble()==views->common_gain&&
        packet.value("projected_arms_equal").toBool()==
            (exact.parked.binding.receipt.a_projected==exact.parked.binding.receipt.b_projected);
}

inline bool product(Port& port,Probe::Chain& chain,const Probe::Chain::DownstreamTap& tap,
    const std::shared_ptr<const Input>& input,Probe::Mode mode,bool native,QObject& root,
    const Evidence::Observation& observed){
    std::atomic<bool> cancel{true};
    if(port.inspect_native_candidate_evidence(chain,tap,input,mode,false)||
       port.inspect_native_candidate_evidence(chain,tap,input,mode,true,&cancel)||
       port.inspect_native_candidate_evidence(chain,tap,{},mode,true))return false;
    root.setProperty("monitorExclusive",true);
    const auto blocked=port.inspect_native_candidate_evidence(chain,tap,input,mode,true);
    root.setProperty("monitorExclusive",false);
    if(blocked)return false;
    const auto packet=port.inspect_native_candidate_evidence(chain,tap,input,mode,true);
    if(bool(packet)!=native||!port.ready()||port.retained()||!port.recovery_key().isEmpty())return false;
    if(packet){
        const auto expected=Evidence::capture(observed,input);
        if(!expected||expected->report()!=*packet)return false;
        // Only a freshly observed actual endpoint may emit the packet.
        qInfo().noquote()<<"AH_NATIVE_CANDIDATE_EVIDENCE"<<
            QString::fromUtf8(QJsonDocument(*packet).toJson(QJsonDocument::Compact));
    }
    return true;
}
}
