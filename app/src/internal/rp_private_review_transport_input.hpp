#pragma once
#include "rp_private_review_preflight_result.hpp"
#include <rgsml/dsp/dc_observation.hpp>
#include <functional>

namespace rgsml::app::internal {
// Development-only stopped-installation input. A distinct owner grant
// admits this exact evidence; it never grants PLAY, consent or staging.
class RpPrivateReviewTransportInput final {
public:
    using Evidence=RpPrivateReviewPreflightResult;
    struct Binding final {
        dsp::RawDcObservationRequest source;
        RpPrivateReviewPin::Family family;
        std::size_t ordinal;
        RpNativePcmDigest predecessor,candidate;
        RpPrivateReviewPreflightReceipt receipt;
    };
    using Authority=std::function<std::weak_ptr<const void>(
        const std::shared_ptr<const Evidence>&,const Binding&)>;
    [[nodiscard]] const Binding& binding()const noexcept{return binding_;}
    [[nodiscard]] bool structurally_live()const noexcept{
        return evidence_->structurally_live()&&!generation_.expired()&&!grant_.expired();
    }
    [[nodiscard]] std::optional<RpPrivateReviewViews> views()const{
        if(!structurally_live())return {};
        const auto v=evidence_->pin().views();
        return structurally_live()?v:std::nullopt;
    }
private:
    friend class RpPrivateSerialClosure;
    friend class RpPrivateWindowsStoppedReview;
    // An external hardware/audition grant must not reuse a transport
    // grant, generation or evidence object as its lifetime authority.
    [[nodiscard]] bool independent_native_grant(const std::weak_ptr<const void>& g)const noexcept{
        const auto distinct=[&](const std::weak_ptr<const void>& other){
            return g.owner_before(other)||other.owner_before(g);
        };
        return !g.expired()&&distinct(grant_)&&distinct(generation_)&&
            distinct(std::weak_ptr<const void>{evidence_});
    }
    RpPrivateReviewTransportInput(std::shared_ptr<const Evidence> evidence,Binding binding,
        std::weak_ptr<const void> generation,std::weak_ptr<const void> grant,Authority authority)
        :evidence_(std::move(evidence)),binding_(std::move(binding)),
         generation_(std::move(generation)),grant_(std::move(grant)),authority_(std::move(authority)){}
    const std::shared_ptr<const Evidence> evidence_;
    const Binding binding_;
    const std::weak_ptr<const void> generation_,grant_;
    const Authority authority_;
};
}
