#pragma once
#include "rp_dehum_stage_preflight.hpp"

namespace rgsml::app::internal {
// Non-issuing private worker input. Its constructor is accessible only
// to the owner-side coordinator after separate review/stage admission.
// Actual render and memory allocation happen under the existing lease.
class RpDehumStageRequest final {
public:
    using Binding=RpDehumAP2Coordinator::TransportBinding;
    [[nodiscard]] const Binding& binding()const noexcept{return pin_.binding();}
    [[nodiscard]] bool same_origin(const RpDehumAP2Coordinator::TransportInput& pin,
        const std::shared_ptr<const RpDehumAP2Request>& request)const noexcept{
        return pin_.lifetime()==pin.lifetime()&&request_==request;
    }
    [[nodiscard]] std::shared_ptr<const audio::AudioBuffer> build(
        RpProductRawSession::StageScratch scratch,std::size_t sampleCap,
        const std::atomic<bool>* cancel)const
    {
        const auto& full=binding().review.full;
        if(!request_||!full||(cancel&&cancel->load(std::memory_order_acquire)))return {};
        auto pcm=request_->rematerialize_stage(scratch,*full,sampleCap,cancel);
        if(!pcm||!dehum_stage_pcm_matches(binding(),pcm->view(),cancel))return {};
        return pcm;
    }
private:
    friend class RpDehumStageCoordinator;
    RpDehumStageRequest(RpDehumAP2Coordinator::TransportInput pin,
        std::shared_ptr<const RpDehumAP2Request> request)
        :pin_(std::move(pin)),request_(std::move(request)){}
    RpDehumAP2Coordinator::TransportInput pin_;
    std::shared_ptr<const RpDehumAP2Request> request_;
};
}
