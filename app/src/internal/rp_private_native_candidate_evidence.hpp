#pragma once
#include "rp_private_windows_review_preflight.hpp"
#include <QJsonObject>

namespace rgsml::app::internal {
// Non-audible software evidence for the future controlled audition.
// Not an issuer, transport token, physical protection or consent record.
struct RpPrivateNativeCandidateEvidence final {
    using Probe=RpPrivateWindowsReviewPreflight;
    using Observation=Probe::NativeEndpointReceipt;
    struct Arm final {
        double native_sample_peak{},projected_sample_peak{};
    };
    Observation observation;
    Arm a,b;
    // Recompute exact crop identity using the existing canonical reference.
    // No PCM is copied or installed; these are sample peaks, not true peaks.
    [[nodiscard]] static std::optional<Arm> measure(const audio::AudioBufferView& view,
        double gain,const RpNativePcmDigest& native,const RpNativePcmDigest& projected,
        const std::atomic<bool>* cancel=nullptr){
        const auto stop=[&]{return cancelled(cancel);};
        const auto h=rp_native_view_digest(view,cancel);
        if(!h||*h!=native||stop())return {};
        const auto g=rp_private_review_projected_digest(view,gain,stop);
        if(!g||*g!=projected||stop())return {};
        Arm out{};
        for(std::size_t ch=0;ch<view.format().channel_count();++ch){
            const auto plane=view.channel(ch);
            if(!plane)return {};
            for(const auto x:*plane.value()){
                if(stop()||!std::isfinite(x))return {};
                const auto y=dsp::internal::dehum_audition_detail::project_sample(x,gain);
                if(!y)return {};
                out.native_sample_peak=std::max(out.native_sample_peak,std::abs(x));
                out.projected_sample_peak=std::max(out.projected_sample_peak,std::abs(*y));
            }
        }
        return stop()?std::nullopt:std::optional<Arm>{out};
    }
    [[nodiscard]] static std::optional<RpPrivateNativeCandidateEvidence> capture(
        const Observation& exact,const std::shared_ptr<const Probe::Input>& input,
        const std::atomic<bool>* cancel=nullptr){
        if(!input||cancelled(cancel)||!Probe::exact_native_observation(exact,exact)||
           exact.input_identity.lock()!=input||exact.input_identity.owner_before(input)||
           input.owner_before(exact.input_identity)||
           !Probe::exact_receipt(exact.parked,Probe::Receipt{input->binding(),exact.parked.mode,exact.parked.worker})||
           (exact.parked.mode!=Probe::Mode::finite&&exact.parked.mode!=Probe::Mode::protected_loop)||
           !exact.endpoint.well_formed()||exact.endpoint.qualification_only||
           exact.endpoint.parked!=exact.parked.worker)return {};
        const auto views=input->views();
        if(!views)return {};
        const auto& receipt=exact.parked.binding.receipt;
        const auto geometry=RpPrivateReviewPreflightGeometry::make(*views,(std::numeric_limits<std::size_t>::max)());
        if(!geometry||*geometry!=receipt.geometry||exact.endpoint.common_gain!=geometry->common_gain||
           exact.endpoint.native_rate_hz!=static_cast<int>(geometry->format.sample_rate().value())||
           exact.endpoint.channels!=static_cast<int>(geometry->format.channel_count()))return {};
        const auto a=measure(views->without_intervention,geometry->common_gain,receipt.a_native,receipt.a_projected,cancel);
        const auto b=measure(views->with_intervention,geometry->common_gain,receipt.b_native,receipt.b_projected,cancel);
        if(!a||!b||cancelled(cancel)||!input->structurally_live()||
           !Probe::exact_native_observation(exact,exact))return {};
        return RpPrivateNativeCandidateEvidence{exact,*a,*b};
    }
    // Portable evidence data only. Do not serialize resource paths or raw
    // endpoint IDs. A copied report is never an admission capability.
    [[nodiscard]] QJsonObject report()const{
        const auto& binding=observation.parked.binding;
        const auto& receipt=binding.receipt;
        const auto& g=receipt.geometry;
        const auto& endpoint=observation.endpoint;
        const auto digest=[](const RpNativePcmDigest& d){
            return QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(d.data()),
                static_cast<qsizetype>(d.size())).toHex());
        };
        const auto frame=[](auto value){return QString::number(static_cast<qlonglong>(value.value()));};
        const auto arm=[&](const Arm& x,const RpNativePcmDigest& n,const RpNativePcmDigest& p){
            return QJsonObject{{"native_sha256",digest(n)},{"projected_sha256",digest(p)},
                {"native_sample_peak",x.native_sample_peak},{"projected_sample_peak",x.projected_sample_peak}};
        };
        return QJsonObject{
            {"schema","AH_NATIVE_CANDIDATE_EVIDENCE_V1"},{"scope","software_observation_only"},
            {"physical_protection_verified",false},{"audition_authorized",false},{"pcm_installed",false},
            {"family",static_cast<int>(binding.family)},{"ordinal",QString::number(static_cast<qulonglong>(binding.ordinal))},
            {"predecessor_sha256",digest(binding.predecessor)},{"candidate_sha256",digest(binding.candidate)},
            {"source_begin",frame(g.source.begin())},{"source_end",frame(g.source.end())},
            {"crop_begin",frame(g.crop.begin())},{"crop_end",frame(g.crop.end())},
            {"mode",observation.parked.mode==Probe::Mode::finite?"finite":"protected_loop"},
            {"native_rate_hz",endpoint.native_rate_hz},{"preferred_rate_hz",endpoint.preferred_rate_hz},
            {"channels",endpoint.channels},{"encoding",endpoint.encoding==platform::windows::InterventionDeviceEncoding::ieee_f32?"ieee_f32":"pcm_s16"},
            {"endpoint_sha256",QString::fromLatin1(QCryptographicHash::hash(
                QByteArray::fromStdString(endpoint.opaque_endpoint_id),QCryptographicHash::Sha256).toHex())},
            {"last_installation",QString::number(static_cast<qulonglong>(observation.parked.worker.last_installation))},
            {"common_gain",g.common_gain},{"projected_arms_equal",receipt.a_projected==receipt.b_projected},
            {"A_without_intervention",arm(a,receipt.a_native,receipt.a_projected)},
            {"B_with_intervention",arm(b,receipt.b_native,receipt.b_projected)}
        };
    }
private:
    [[nodiscard]] static bool cancelled(const std::atomic<bool>* flag)noexcept{
        return flag&&flag->load(std::memory_order_acquire);
    }
};
}
