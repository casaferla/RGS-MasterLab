#pragma once
#include "rp_private_declip_review.hpp"
#include "rp_private_noise_request.hpp"
#include "rp_private_review_pair.hpp"
#include "rp_private_review_views.hpp"
#include <variant>

namespace rgsml::app::internal {
class RpPrivateSerialClosure;
// Owner-issued private read capability; retains the exact already charged
// pair. Neither the pin nor a digest is a transport or consent grant.
class RpPrivateReviewPin final {
public:
    enum class Family {declip,declick,decrackle,denoise,dehiss};
    [[nodiscard]] Family family()const noexcept{return family_;}
    [[nodiscard]] std::size_t ordinal()const noexcept{return ordinal_;}
    [[nodiscard]] const RpNativePcmDigest& predecessor_digest()const noexcept{return predecessorDigest_;}
    [[nodiscard]] const RpNativePcmDigest& candidate_digest()const noexcept{return candidateDigest_;}
    [[nodiscard]] bool structurally_live()const noexcept{
        return std::visit([](const auto& pair){return pair&&pair->structurally_live();},pair_);
    }
    // A view already borrowed cannot be retracted. Retain the pin and
    // require owner revalidation before use; no device installation.
    [[nodiscard]] std::optional<RpPrivateReviewViews> views()const{
        return std::visit([this](const auto& pair)->std::optional<RpPrivateReviewViews>{
            if(!pair)return {};
            const auto planes=rp_private_review_view_planes(*pair,source_);
            if(!planes||!pair->structurally_live())return {};
            const auto& g=planes->geometry;
            return RpPrivateReviewViews{
                audio::AudioBufferView{source_.format(),source_.timebase(),g.local,g.count,planes->a},
                audio::AudioBufferView{source_.format(),source_.timebase(),g.local,g.count,planes->b},
                g.source,g.crop,planes->common_gain};
        },pair_);
    }
private:
    friend class RpPrivateSerialClosure;
    using ClipPair=std::shared_ptr<const RpPrivateDeclipReviewPair>;
    using ImpulsePair=std::shared_ptr<const RpPrivateReviewPair<RpPrivateImpulseResult>>;
    using NoisePair=std::shared_ptr<const RpPrivateReviewPair<RpPrivateNoiseResult>>;
    using Pair=std::variant<ClipPair,ImpulsePair,NoisePair>;
    RpPrivateReviewPin(Pair pair,Family family,std::size_t ordinal,
        RpPrivateSerialPlan::Intent intent,audio::AudioBufferView source,
        RpNativePcmDigest predecessorDigest,RpNativePcmDigest candidateDigest)
        :pair_(std::move(pair)),family_(family),ordinal_(ordinal),intent_(std::move(intent)),
         source_(source),predecessorDigest_(predecessorDigest),candidateDigest_(candidateDigest){}
    const Pair pair_;
    const Family family_;
    const std::size_t ordinal_;
    const RpPrivateSerialPlan::Intent intent_;
    const audio::AudioBufferView source_;
    const RpNativePcmDigest predecessorDigest_,candidateDigest_;
};
}
