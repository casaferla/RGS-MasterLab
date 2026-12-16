#pragma once
#include "rp_dehum_ap2_coordinator.hpp"
#include "../playback_transport_view_model.hpp"
#include "../../../dsp/src/internal/autoheal_ca_reference.hpp"

namespace rgsml::app::internal {
// CA2 private non-issuing qualification adapter. Record only a separately
// supplied explicit decision against the exact live AP2 offer. The callback
// must establish module-specific review/intent/policy premises independently.
// Playback, Stop, an AP2 pair or a GUI key never imply a decision.
class RpDehumStageCoordinator;
class RpDehumReviewDecision final {
public:
    using AP2=RpDehumAP2Coordinator;
    using Choice=dsp::internal::ca_study::Decision;
    using Authority=std::function<bool(const AP2::TransportBinding&,Choice)>;
    explicit RpDehumReviewDecision(AP2& ap):ap_(&ap),apLifetime_(ap.transportOwnerLifetime_){}
    RpDehumReviewDecision(const RpDehumReviewDecision&)=delete;
    RpDehumReviewDecision& operator=(const RpDehumReviewDecision&)=delete;
    // One exact review decision per instance; no implicit change of choice.
    [[nodiscard]] bool record(const AP2::Offer& offer,Choice choice,bool explicitChoice,Authority authority){
        if(!owner()||checking_||revoked_||choice_||!explicitChoice||!authority||
           (choice!=Choice::accept&&choice!=Choice::reject&&choice!=Choice::defer))return false;
        Scope scope{checking_};
        try{
            const auto before=pin_retired(offer);
            if(!before||!authority(before->binding(),choice)||revoked_)return false;
            const auto after=pin_retired(offer);
            if(!after||after->lifetime()!=before->lifetime()||revoked_)return false;
            offer_=offer;choice_=choice;authority_=std::move(authority);
            return true;
        }catch(...){return false;}
    }
    void invalidate()noexcept{if(owner())revoked_=true;}
    [[nodiscard]] std::optional<Choice> current(){
        return current_for_stage({});
    }
    // A copy of the exact bound study metadata, not a render/commit ticket.
    // Rejected or deferred review is not an authorized unchanged stage.
    [[nodiscard]] std::optional<AP2::TransportBinding> accepted_binding(){
        if(current()!=Choice::accept||!offer_||checking_||revoked_)return {};
        Scope scope{checking_};
        try{
            const auto pinned=pin_retired(*offer_);
            if(pinned&&!revoked_)return pinned->binding();
        }catch(...){}
        revoked_=true;return {};
    }
private:
    friend class RpDehumStageCoordinator;
    // Liveness is distinct from review authority and the AP2 offer.
    std::shared_ptr<const void> decisionLifetime_=std::make_shared<const int>(0);
    [[nodiscard]] RpProductRawSession* stage_resources()const noexcept{
        return owner()&&!apLifetime_.expired()?&ap_->resources_:nullptr;
    }
    std::weak_ptr<const void> stageClaim_;
    [[nodiscard]] std::shared_ptr<const void> claim_stage(){
        if(!owner()||checking_||revoked_||choice_!=Choice::accept||!stageClaim_.expired())return {};
        auto claim=std::make_shared<const int>(0);
        stageClaim_=claim;return claim;
    }
    struct StageOrigin final {
        AP2::TransportInput pin;
        std::shared_ptr<const RpDehumAP2Request> request;
    };
    [[nodiscard]] std::optional<StageOrigin> stage_origin(const std::shared_ptr<const void>& exclusion={}){
        if(current_for_stage(exclusion)!=Choice::accept||!offer_||checking_||revoked_)return {};
        Scope scope{checking_};
        try{
            const auto pin=pin_retired(*offer_,exclusion);
            if(pin&&ap_->request_&&!revoked_)return StageOrigin{*pin,ap_->request_};
        }catch(...){}
        revoked_=true;return {};
    }
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    AP2* ap_;
    std::weak_ptr<const void> apLifetime_;
    const QThread* owner_=QThread::currentThread();
    std::optional<AP2::Offer> offer_;
    std::optional<Choice> choice_;
    Authority authority_;
    bool checking_{false},revoked_{false};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==owner_;}
    // Only the already-admitted stage coordinator can supply a live
    // downstream readback reservation. record() and public current()
    // continue to require the ordinary retired/unreserved route.
    [[nodiscard]] std::optional<Choice> current_for_stage(const std::shared_ptr<const void>& exclusion){
        if(!owner()||checking_||revoked_||!choice_||!offer_||!authority_)return {};
        if(exclusion&&(choice_!=Choice::accept||stageClaim_.expired()))return {};
        Scope scope{checking_};
        try{
            const auto before=pin_retired(*offer_,exclusion);
            if(before&&authority_(before->binding(),*choice_)&&!revoked_){
                const auto after=pin_retired(*offer_,exclusion);
                if(after&&after->lifetime()==before->lifetime()&&!revoked_)return choice_;
            }
        }catch(...){}
        revoked_=true;return {};
    }
    [[nodiscard]] bool retired(const std::shared_ptr<const void>& exclusion={})const{
        if(!owner()||revoked_||apLifetime_.expired()||!ap_->owner()||
           ap_->selector_.active_target()||ap_->selector_.private_transfer_audition_active()||
           !(exclusion?ap_->fanout_.private_audition_readback_current(exclusion):
               ap_->fanout_.can_install_full_product_guards()))return false;
        auto* playback=ap_->selector_.playback_;
        if(!playback||playback->thread()!=owner_||playback->paired_audition_active())return false;
        // Only a previously accepted stage, via current_for_stage(), may
        // read through the exact downstream exclusion. The ordinary
        // retired route and public decision admission remain unchanged.
        if(exclusion&&playback->downstreamStoppedToken_){
            const auto held=playback->downstreamStoppedExclusion_.lock();
            return held&&!held.owner_before(exclusion)&&!exclusion.owner_before(held)&&
                !playback->sourceDerivedActive_&&!playback->terminalGate_&&
                playback->downstreamStoppedReadback_&&playback->downstreamStoppedReadback_();
        }
        const auto state=playback->playback_snapshot();
        return state&&state.value()->state==core::PlaybackState::NO_SOURCE&&
            !state.value()->duration&&!state.value()->loop&&
            state.value()->audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE&&
            !state.value()->audibleRealization.realizationId;
    }
    [[nodiscard]] std::optional<AP2::TransportInput> pin_retired(const AP2::Offer& offer,
        const std::shared_ptr<const void>& exclusion={})const{
        if(!retired(exclusion))return {};
        const auto pin=ap_->pin_transport_input(offer);
        if(!pin||!pin->binding().review.full||!pin->binding().review.monitoring||!retired(exclusion))return {};
        return pin;
    }
};
}
