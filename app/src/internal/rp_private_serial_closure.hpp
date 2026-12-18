#pragma once
#include <array>
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>
#include "rp_private_serial_plan.hpp"
#include "rp_private_serial_root.hpp"
#include "rp_dehum_stage_coordinator.hpp"
#include "rp_private_impulse_approval.hpp"
#include "rp_private_noise_approval.hpp"
#include "rp_private_declip_approval.hpp"
#include "rp_private_declip_review.hpp"
#include "rp_private_review_state.hpp"
#include "rp_private_review_pin.hpp"
#include "rp_private_review_preflight_request.hpp"
#include "rp_private_review_transport_input.hpp"
#include <QPointer>
#include <functional>
#include <vector>

namespace rgsml::app::internal {
// CA1/CA3 private non-issuing serial closure. No dispatch, automatic
// order, productive policy, history event or publication. All callbacks
// must independently authenticate their exact inputs on the owner thread.
// A closure observation is not the eventual atomic owner transaction.
class RpPrivateSerialClosure final {
public:
    enum class StageDisposition {typed_correction,dehum,explicit_noop};
    using Plan=RpPrivateSerialPlan;
    using Intent=Plan::Intent;
    using Root=RpPrivateSerialRoot;
    using Stage=RpDehumStageCoordinator;
    using Carrier=std::shared_ptr<const render::RenderResult>;
    using RootAuthority=std::function<bool(const Plan&,const Root&)>;
    using StageAuthority=std::function<bool(const Intent&,const Stage::StagePin&)>;
    class PrefixPin final {
    public:
        [[nodiscard]] std::size_t count()const noexcept{return count_;}
        [[nodiscard]] Carrier carrier()const noexcept{return carrier_;}
        [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return digest_;}
        [[nodiscard]] std::shared_ptr<const Plan> plan()const noexcept{return plan_;}
    private:
        friend class RpPrivateSerialClosure;
        PrefixPin(std::shared_ptr<const Plan> plan,std::size_t count,Carrier carrier,
            RpNativePcmDigest digest,const std::shared_ptr<const void>& generation)
            :plan_(std::move(plan)),count_(count),carrier_(std::move(carrier)),
             digest_(digest),generation_(generation){}
        std::shared_ptr<const Plan> plan_;
        std::size_t count_;
        Carrier carrier_;
        RpNativePcmDigest digest_;
        std::weak_ptr<const void> generation_;
    };
    // Immutable downstream read capability. It retains the charged
    // carrier, but cannot issue a stage, lease, or publication. Worker
    // readers must retain this value and the owner must revalidate it
    // before consuming any result. No chain pointer crosses threads.
    class DownstreamTap final {
    public:
        [[nodiscard]] Carrier carrier()const noexcept{return prefix_.carrier();}
        [[nodiscard]] audio::AudioBufferView native_view()const noexcept{return carrier()->view();}
        [[nodiscard]] const RpNativePcmDigest& digest()const noexcept{return prefix_.digest();}
        [[nodiscard]] const Root::Tap::Request& stamp()const noexcept{return stamp_;}
        [[nodiscard]] const Intent& intent()const noexcept{return intent_;}
        [[nodiscard]] std::size_t ordinal()const noexcept{return prefix_.count();}
        [[nodiscard]] bool root_first_stage()const noexcept{return root_first_stage_;}
    private:
        friend class RpPrivateSerialClosure;
        DownstreamTap(PrefixPin prefix,Root::Tap::Request stamp,Intent intent,bool root_first_stage=false)
            :prefix_(std::move(prefix)),stamp_(std::move(stamp)),intent_(std::move(intent)),root_first_stage_(root_first_stage){}
        PrefixPin prefix_;
        Root::Tap::Request stamp_;
        Intent intent_;
        bool root_first_stage_{false};
    };
    [[nodiscard]] static std::unique_ptr<RpPrivateSerialClosure> capture(
        Root::Tap::Selector& selector,SourceSelectionViewModel& source,
        const Root::Tap::Fanout& fanout,std::uint64_t revision,
        std::shared_ptr<const Plan> plan,RootAuthority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!plan||!authority||stopped(cancel))return {};
        try{
            const auto root=Root::capture(selector,source,fanout,revision,cancel);
            if(!root)return {};
            auto chain=std::unique_ptr<RpPrivateSerialClosure>(new RpPrivateSerialClosure(
                selector,source,fanout,*root,std::move(plan),std::move(authority)));
            if(!chain->prefix(cancel))return {};
            return chain;
        }catch(...){return {};}
    }
    RpPrivateSerialClosure(const RpPrivateSerialClosure&)=delete;
    RpPrivateSerialClosure& operator=(const RpPrivateSerialClosure&)=delete;
    void invalidate()noexcept{if(owner()){revoked_=true;retire_reviews();}}
    void discard()noexcept{
        if(!owner())return;
        revoked_=true;
        // During an authority callback do not destroy its callable.
        if(!checking_)retire_reviews();
        else {reviewTransportGeneration_.reset();reviewPreflightGeneration_.reset();declipReviewGeneration_.reset();impulseReview_.generation.reset();noiseReview_.generation.reset();}
        if(!checking_){impulseReview_.reset();noiseReview_.reset();impulseRequest_.reset();impulseAuthority_={};noiseRequest_.reset();noiseAuthority_={};declipRequest_.reset();declipAuthority_={};declipReviewGeneration_.reset();entries_.clear();rootGeneration_.reset();}
    }
    [[nodiscard]] std::optional<PrefixPin> prefix(const std::atomic<bool>* cancel=nullptr){
        if(!owner()||checking_||unrelated_during_transport()||revoked_)return {};
        Scope guard{checking_};
        if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
        return current_prefix_unchecked();
    }
    [[nodiscard]] bool prefix_current(const PrefixPin& pin,const std::atomic<bool>* cancel=nullptr){
        if(!owner()||checking_||unrelated_during_transport()||revoked_||!matches_prefix(pin))return false;
        const auto now=prefix(cancel);
        return now&&matches_prefix(pin);
    }
    // Bind only a changed, nonterminal, exact serial prefix and the
    // next already-admitted intent. Neither a digest nor a same-PCM
    // alternative prefix can substitute for the live generation.
    [[nodiscard]] std::optional<DownstreamTap> capture_downstream_tap(
        const PrefixPin& pin,const Intent& intent,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||pin.count()==0U||
           !matches_prefix(pin)||!next_intent(intent)||pin.carrier()==root_.predecessor()||
           pin.digest()==root_.digest()||!prefix_current(pin,cancel))return {};
        try{
            const auto view=pin.carrier()->view();
            const auto& stamp=root_.stamp();
            if(view.format()!=stamp.native_format||view.absolute_range()!=stamp.source_range||
               !pin.carrier()->runtime_restore_candidate()||!pin.carrier()->signatures().empty())return {};
            const auto actual=rp_native_view_digest(view,cancel);
            if(!actual||*actual!=pin.digest()||stopped(cancel)||!prefix_current(pin,cancel))return {};
            return DownstreamTap{pin,stamp,intent};
        }catch(...){return {};}
    }
    // AH-C2 root typed first stage: bind only the exact live root prefix
    // (count 0, root carrier and digest) and the first admitted intent,
    // and bind the stage resource ledger without a prior Dehum stage.
    // This does not relax downstream taps, which still require a changed
    // non-root prefix. Evidence admission remains the caller's authority.
    [[nodiscard]] std::optional<DownstreamTap> capture_root_tap(
        const PrefixPin& pin,const Intent& intent,RpProductRawSession& resources,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||pin.count()!=0U||
           !entries_.empty()||(stageResources_&&stageResources_!=&resources)||
           !matches_prefix(pin)||!next_intent(intent)||pin.carrier()!=root_.predecessor()||
           pin.digest()!=root_.digest()||!prefix_current(pin,cancel))return {};
        try{
            const auto view=pin.carrier()->view();
            const auto& stamp=root_.stamp();
            // The root predecessor is the ordinary PREPARED carrier, not a
            // private runtime-restore candidate: do not require the
            // downstream candidate marker/signatures here. Exact prefix,
            // carrier, digest, format and range above are the root binding.
            if(view.format()!=stamp.native_format||view.absolute_range()!=stamp.source_range)return {};
            const auto actual=rp_native_view_digest(view,cancel);
            if(!actual||*actual!=pin.digest()||stopped(cancel)||!prefix_current(pin,cancel))return {};
            stageResources_=&resources;
            return DownstreamTap{pin,stamp,intent,true};
        }catch(...){return {};}
    }
    [[nodiscard]] bool downstream_tap_current(const DownstreamTap& tap,
        const std::atomic<bool>* cancel=nullptr)
    {
        return owner()&&!checking_&&!unrelated_during_transport()&&!revoked_&&!stopped(cancel)&&
            root_.same_source(tap.stamp())&&next_intent(tap.intent())&&
            prefix_current(tap.prefix_,cancel);
    }
    // Private second-module input admission. The worker receives only
    // immutable request data and its existing-ledger reservation.
    [[nodiscard]] std::shared_ptr<RpPrivateImpulseRequest> prepare_impulse(
        const DownstreamTap& tap,std::shared_ptr<const RpPrivateImpulseStudy> study,
        RpProductRawSession& resources,std::size_t sampleCap,std::size_t recordCap,
        std::optional<RpProductRawSession::Ledger::Sample> sample,
        RpProductRawSession::Ledger::Clock::time_point now,
        offline::ProcessingProfile profile,RpPrivateImpulseInputAuthority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!study||!authority||
           !sample||!sample->audio_healthy||!offline::valid_profile(profile)||!impulseRequest_.expired()||!noiseRequest_.expired()||!declipRequest_.expired()||
           &resources!=stageResources_||
           !root_.same_source(tap.stamp())||!matches_prefix(tap.prefix_)||
           !next_intent(tap.intent()))return {};
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
            RpPrivateImpulseInput input{plan_,tap.intent(),tap.ordinal(),tap.carrier(),tap.digest(),
                tap.prefix_.generation_,std::move(study),tap.root_first_stage()};
            if(!rp_private_impulse_input_valid(input,sampleCap,recordCap,cancel))return {};
            const auto view=tap.native_view();
            const auto extra=rp_private_impulse_extra_bytes(input);
            if(!extra)return {};
            struct Collect final{
                RpProductRawSession& resources;
                ~Collect(){(void)resources.collect();}
            } collect{resources};
            auto scratch=resources.acquire_stage_scratch(static_cast<std::size_t>(view.frame_count().value()),
                view.format().channel_count(),*extra,sample,now);
            if(!scratch)return {};
            input.study=std::make_shared<const RpPrivateImpulseStudy>(*input.study);
            const auto immutable=std::make_shared<const RpPrivateImpulseInput>(std::move(input));
            const auto fp=offline::FloatingPointContext::capture();
            if(!fp||!rp_private_impulse_input_valid(*immutable,sampleCap,recordCap,cancel)||
               !rp_private_impulse_geometry_valid(*immutable,*scratch,cancel))return {};
            const auto grant=authority(*immutable);
            if(grant.expired()||!validate(cancel)||revoked_||
               !rp_private_impulse_same_grant(grant,authority(*immutable))||
               !matches_prefix(tap.prefix_)||!root_current()||stopped(cancel))return {};
            for(const auto& entry:entries_)if(!entry.structural())return {};
            if(revoked_||grant.expired())return {};
            auto request=std::shared_ptr<RpPrivateImpulseRequest>(new RpPrivateImpulseRequest(
                immutable,std::move(*scratch),sampleCap,recordCap,grant,*fp,profile));
            impulseReview_.reset();
            impulseAuthority_=std::move(authority);
            impulseRequest_=request;
            return request;
        }catch(...){return {};}
    }
    // Append only the worker's typed result for this exact admission,
    // with an independent stage decision bound to the returned carrier.
    [[nodiscard]] std::shared_ptr<RpPrivateReviewRequest<RpPrivateImpulseResult>> prepare_impulse_review(
        const DownstreamTap& tap,const std::shared_ptr<RpPrivateImpulseRequest>& request,
        const std::shared_ptr<const RpPrivateImpulseResult>& result,RpPrivateReviewSpec spec,
        const dsp::internal::ImpulseReviewPremises& premises,
        RpPrivateReviewAuthority<RpPrivateImpulseResult> authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(premises.candidate_ordinal!=0U||dsp::internal::impulse_ir2_review(
            dsp::internal::ImpulseReviewRoute::explicit_intent,premises,cancel)!=
            dsp::internal::ImpulseReviewState::review_required)return {};
        return prepare_native_review(tap,request,result,spec,std::move(authority),
            impulseReview_,impulseRequest_,impulseAuthority_,cancel);
    }
    [[nodiscard]] bool impulse_review_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPair<RpPrivateImpulseResult>>& pair,
        const std::atomic<bool>* cancel=nullptr)
    {
        return native_review_current(tap,pair,impulseReview_,impulseRequest_,impulseAuthority_,cancel);
    }
    [[nodiscard]] bool append_impulse(const DownstreamTap& tap,
        const std::shared_ptr<RpPrivateImpulseRequest>& request,
        const std::shared_ptr<const RpPrivateImpulseResult>& result,
        RpPrivateImpulseStageAuthority authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!request||!result||!authority||
           impulseRequest_.lock()!=request||request->input_!=result->input_||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||
           !root_.same_source(tap.stamp()))return false;
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return false;}
            const auto& input=*request->input_;
            if(input.plan!=plan_||input.ordinal!=entries_.size()||
               !Plan::same_intent(input.intent,tap.intent())||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!rp_private_impulse_same_grant(
                    input.prefix_generation,tap.prefix_.generation_))return false;
            const auto renderAuthority=impulseAuthority_;
            if(!request->grant_current(renderAuthority)){impulseRequest_.reset();impulseAuthority_={};impulseReview_.reset();return false;}
            const auto candidate=result->candidate();
            const auto& stamp=root_.stamp();
            if(!candidate||candidate==input.predecessor||result->digest()==input.digest||
               !candidate->runtime_restore_candidate()||!candidate->signatures().empty()||
               candidate->chain_revision()!=input.predecessor->chain_revision()||
               candidate->view().format()!=stamp.native_format||
               candidate->view().absolute_range()!=stamp.source_range||
               rp_native_view_digest(candidate->view(),cancel)!=std::optional<RpNativePcmDigest>{result->digest()})return false;
            const auto approval=authority(result);
            if(!approval||!rp_private_impulse_approval_valid(*approval,result,cancel))return false;
            const auto stageGrant=approval->grant;
            if(rp_private_impulse_same_grant(stageGrant,request->grant_)||
               rp_private_impulse_same_grant(stageGrant,impulseReview_.grant)||
               (reviewTransportGeneration_&&rp_private_impulse_same_grant(stageGrant,reviewTransportGrant_)))return false;
            const auto live=[request,result,stageGrant,renderAuthority,authority=std::move(authority)](){
                if(!request->grant_current(renderAuthority)||stageGrant.expired())return false;
                const auto decision=authority(result);
                return decision&&rp_private_impulse_same_grant(stageGrant,decision->grant)&&
                    rp_private_impulse_approval_valid(*decision,result)&&request->grant_current(renderAuthority);
            };
            const auto structural=[request,stageGrant](){
                return !request->grant_.expired()&&!request->input_->prefix_generation.expired()&&
                    !stageGrant.expired();
            };
            if(!live()||!validate(cancel)||!structural()||revoked_||stopped(cancel))return false;
            if(!matches_prefix(tap.prefix_)||!root_current())return false;
            entries_.push_back(Entry{input.intent,input.predecessor,candidate,input.digest,result->digest(),
                true,std::make_shared<const int>(0),live,structural,
                ReviewTrace{result,impulseReview_.generation,reviewPreflightGeneration_}});
            impulseReview_.reset();
            reviewTransportGeneration_.reset();
            impulseRequest_.reset();
            impulseAuthority_={};
            return true;
        }catch(...){return false;}
    }
    // Private second-module input admission. The worker receives only
    // immutable request data and its existing-ledger reservation.
    [[nodiscard]] std::shared_ptr<RpPrivateNoiseRequest> prepare_noise(
        const DownstreamTap& tap,std::shared_ptr<const RpPrivateNoiseStudy> study,
        RpProductRawSession& resources,std::size_t sampleCap,std::size_t recordCap,
        std::optional<RpProductRawSession::Ledger::Sample> sample,
        RpProductRawSession::Ledger::Clock::time_point now,
        offline::ProcessingProfile profile,RpPrivateNoiseInputAuthority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!study||!authority||
           !sample||!sample->audio_healthy||!offline::valid_profile(profile)||!noiseRequest_.expired()||!impulseRequest_.expired()||!declipRequest_.expired()||
           &resources!=stageResources_||
           !root_.same_source(tap.stamp())||!matches_prefix(tap.prefix_)||
           !next_intent(tap.intent()))return {};
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
            RpPrivateNoiseInput input{plan_,tap.intent(),tap.ordinal(),tap.carrier(),tap.digest(),
                tap.prefix_.generation_,std::move(study)};
            if(!rp_private_noise_input_valid(input,sampleCap,recordCap,cancel))return {};
            const auto view=tap.native_view();
            const auto extra=rp_private_noise_extra_bytes(input);
            if(!extra)return {};
            struct Collect final{
                RpProductRawSession& resources;
                ~Collect(){(void)resources.collect();}
            } collect{resources};
            auto scratch=resources.acquire_stage_scratch(static_cast<std::size_t>(view.frame_count().value()),
                view.format().channel_count(),*extra,sample,now);
            if(!scratch)return {};
            input.study=std::make_shared<const RpPrivateNoiseStudy>(*input.study);
            const auto immutable=std::make_shared<const RpPrivateNoiseInput>(std::move(input));
            const auto fp=offline::FloatingPointContext::capture();
            if(!fp||!rp_private_noise_input_valid(*immutable,sampleCap,recordCap,cancel))return {};
            const auto grant=authority(*immutable);
            if(grant.expired()||!validate(cancel)||revoked_||
               !rp_private_impulse_same_grant(grant,authority(*immutable))||
               !matches_prefix(tap.prefix_)||!root_current()||stopped(cancel))return {};
            for(const auto& entry:entries_)if(!entry.structural())return {};
            if(revoked_||grant.expired())return {};
            auto request=std::shared_ptr<RpPrivateNoiseRequest>(new RpPrivateNoiseRequest(
                immutable,std::move(*scratch),sampleCap,recordCap,grant,*fp,profile));
            noiseReview_.reset();
            noiseAuthority_=std::move(authority);
            noiseRequest_=request;
            return request;
        }catch(...){return {};}
    }
    // Append only the worker's typed result for this exact admission,
    // with an independent stage decision bound to the returned carrier.
    [[nodiscard]] std::shared_ptr<RpPrivateReviewRequest<RpPrivateNoiseResult>> prepare_noise_review(
        const DownstreamTap& tap,const std::shared_ptr<RpPrivateNoiseRequest>& request,
        const std::shared_ptr<const RpPrivateNoiseResult>& result,RpPrivateReviewSpec spec,
        const dsp::internal::NoiseReviewPremises& premises,
        RpPrivateReviewAuthority<RpPrivateNoiseResult> authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(premises.candidate_ordinal!=0U||dsp::internal::noise_nr2_review(
            dsp::internal::NoiseReviewRoute::explicit_intent,premises,cancel)!=
            dsp::internal::NoiseReviewState::review_required)return {};
        return prepare_native_review(tap,request,result,spec,std::move(authority),
            noiseReview_,noiseRequest_,noiseAuthority_,cancel);
    }
    [[nodiscard]] bool noise_review_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPair<RpPrivateNoiseResult>>& pair,
        const std::atomic<bool>* cancel=nullptr)
    {
        return native_review_current(tap,pair,noiseReview_,noiseRequest_,noiseAuthority_,cancel);
    }
    [[nodiscard]] bool append_noise(const DownstreamTap& tap,
        const std::shared_ptr<RpPrivateNoiseRequest>& request,
        const std::shared_ptr<const RpPrivateNoiseResult>& result,
        RpPrivateNoiseStageAuthority authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!request||!result||!authority||
           noiseRequest_.lock()!=request||request->input_!=result->input_||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||
           !root_.same_source(tap.stamp()))return false;
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return false;}
            const auto& input=*request->input_;
            if(input.plan!=plan_||input.ordinal!=entries_.size()||
               !Plan::same_intent(input.intent,tap.intent())||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!rp_private_impulse_same_grant(
                    input.prefix_generation,tap.prefix_.generation_))return false;
            const auto renderAuthority=noiseAuthority_;
            if(!request->grant_current(renderAuthority)){noiseRequest_.reset();noiseAuthority_={};noiseReview_.reset();return false;}
            const auto candidate=result->candidate();
            const auto& stamp=root_.stamp();
            if(!candidate||candidate==input.predecessor||result->digest()==input.digest||
               !candidate->runtime_restore_candidate()||!candidate->signatures().empty()||
               candidate->chain_revision()!=input.predecessor->chain_revision()||
               candidate->view().format()!=stamp.native_format||
               candidate->view().absolute_range()!=stamp.source_range||
               rp_native_view_digest(candidate->view(),cancel)!=std::optional<RpNativePcmDigest>{result->digest()})return false;
            const auto approval=authority(result);
            if(!approval||!rp_private_noise_approval_valid(*approval,result,cancel))return false;
            const auto stageGrant=approval->grant;
            if(rp_private_impulse_same_grant(stageGrant,request->grant_)||
               rp_private_impulse_same_grant(stageGrant,noiseReview_.grant)||
               (reviewTransportGeneration_&&rp_private_impulse_same_grant(stageGrant,reviewTransportGrant_)))return false;
            const auto live=[request,result,stageGrant,renderAuthority,authority=std::move(authority)](){
                if(!request->grant_current(renderAuthority)||stageGrant.expired())return false;
                const auto decision=authority(result);
                return decision&&rp_private_impulse_same_grant(stageGrant,decision->grant)&&
                    rp_private_noise_approval_valid(*decision,result)&&request->grant_current(renderAuthority);
            };
            const auto structural=[request,stageGrant](){
                return !request->grant_.expired()&&!request->input_->prefix_generation.expired()&&
                    !stageGrant.expired();
            };
            if(!live()||!validate(cancel)||!structural()||revoked_||stopped(cancel))return false;
            if(!matches_prefix(tap.prefix_)||!root_current())return false;
            entries_.push_back(Entry{input.intent,input.predecessor,candidate,input.digest,result->digest(),
                true,std::make_shared<const int>(0),live,structural,
                ReviewTrace{result,noiseReview_.generation,reviewPreflightGeneration_}});
            noiseReview_.reset();
            reviewTransportGeneration_.reset();
            noiseRequest_.reset();
            noiseAuthority_={};
            return true;
        }catch(...){return false;}
    }
    // Private Declip downstream input admission. The worker receives only
    // immutable request data and its existing-ledger reservation.
    [[nodiscard]] std::shared_ptr<RpPrivateDeclipRequest> prepare_declip(
        const DownstreamTap& tap,std::shared_ptr<const RpPrivateDeclipStudy> study,
        RpProductRawSession& resources,std::size_t sampleCap,std::size_t recordCap,
        std::optional<RpProductRawSession::Ledger::Sample> sample,
        RpProductRawSession::Ledger::Clock::time_point now,
        offline::ProcessingProfile profile,RpPrivateDeclipInputAuthority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!study||!authority||
           !sample||!sample->audio_healthy||!offline::valid_profile(profile)||!declipRequest_.expired()||!impulseRequest_.expired()||!noiseRequest_.expired()||
           &resources!=stageResources_||
           !root_.same_source(tap.stamp())||!matches_prefix(tap.prefix_)||
           !next_intent(tap.intent()))return {};
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
            RpPrivateDeclipInput input{plan_,tap.intent(),tap.ordinal(),tap.carrier(),tap.digest(),
                tap.prefix_.generation_,std::move(study)};
            if(!rp_private_declip_input_valid(input,sampleCap,recordCap,cancel))return {};
            const auto view=tap.native_view();
            const auto extra=rp_private_declip_extra_bytes(input);
            if(!extra)return {};
            struct Collect final{
                RpProductRawSession& resources;
                ~Collect(){(void)resources.collect();}
            } collect{resources};
            auto scratch=resources.acquire_stage_scratch(static_cast<std::size_t>(view.frame_count().value()),
                view.format().channel_count(),*extra,sample,now);
            if(!scratch)return {};
            input.study=std::make_shared<const RpPrivateDeclipStudy>(*input.study);
            const auto immutable=std::make_shared<const RpPrivateDeclipInput>(std::move(input));
            const auto fp=offline::FloatingPointContext::capture();
            if(!fp||!rp_private_declip_input_valid(*immutable,sampleCap,recordCap,cancel))return {};
            const auto grant=authority(*immutable);
            if(grant.expired()||!validate(cancel)||revoked_||
               !rp_private_impulse_same_grant(grant,authority(*immutable))||
               !matches_prefix(tap.prefix_)||!root_current()||stopped(cancel))return {};
            for(const auto& entry:entries_)if(!entry.structural())return {};
            if(revoked_||grant.expired())return {};
            auto request=std::shared_ptr<RpPrivateDeclipRequest>(new RpPrivateDeclipRequest(
                immutable,std::move(*scratch),sampleCap,recordCap,grant,*fp,profile));
            declipReviewGeneration_.reset();
            declipReviewAuthority_={};
            declipAuthority_=std::move(authority);
            declipRequest_=request;
            return request;
        }catch(...){return {};}
    }
    // Separate private review admission on the exact pending worker
    // result. A review grant never substitutes for the stage grant.
    [[nodiscard]] std::shared_ptr<RpPrivateDeclipReviewRequest> prepare_declip_review(
        const DownstreamTap& tap,const std::shared_ptr<RpPrivateDeclipRequest>& request,
        const std::shared_ptr<const RpPrivateDeclipResult>& result,RpPrivateDeclipReviewSpec spec,
        RpPrivateDeclipReviewAuthority authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!request||!result||!authority||
           declipRequest_.lock()!=request||request->input_!=result->input_||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||!root_.same_source(tap.stamp())||
           !std::isfinite(spec.common_gain)||spec.common_gain<=0.||spec.common_gain>1.)return {};
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
            const auto& input=result->input();
            if(input.plan!=plan_||input.ordinal!=entries_.size()||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!Plan::same_intent(input.intent,tap.intent())||
               !request->grant_current(declipAuthority_))return {};
            const auto& r=input.study->records[input.study->ordinal];
            const auto n=static_cast<std::size_t>(tap.native_view().frame_count().value());
            const auto channels=tap.native_view().format().channel_count();
            const auto a=static_cast<std::size_t>(r.begin),b=static_cast<std::size_t>(r.end);
            const auto begin=spec.left_context>a?0U:a-spec.left_context;
            const auto end=spec.right_context>n-b?n:b+spec.right_context;
            if(end-begin>spec.projection_cap/(2*channels))return {};
            const auto grant=authority(result,spec);
            if(grant.expired()||rp_private_impulse_same_grant(grant,request->grant_)||
               !validate(cancel)||revoked_||!request->grant_current(declipAuthority_)||
               !rp_private_impulse_same_grant(grant,authority(result,spec))||
               !matches_prefix(tap.prefix_)||!root_current()||stopped(cancel))return {};
            for(const auto& entry:entries_)if(!entry.structural())return {};
            if(revoked_||grant.expired()||request->grant_.expired())return {};
            const auto generation=std::make_shared<const int>(0);
            auto reviewRequest=std::shared_ptr<RpPrivateDeclipReviewRequest>(new RpPrivateDeclipReviewRequest(
                result,spec,begin,end,request->sampleCap_,request->recordCap_,generation,grant,
                request->grant_,request->fp_,request->profile_));
            declipReviewAuthority_=std::move(authority);
            declipReviewGrant_=grant;
            declipReviewGeneration_=generation;
            return reviewRequest;
        }catch(...){return {};}
    }
    [[nodiscard]] bool declip_review_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateDeclipReviewPair>& pair,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!pair||
           !pair->structurally_live()||!declipReviewAuthority_||
           !rp_private_impulse_same_grant(pair->generation_,declipReviewGeneration_)||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||!root_.same_source(tap.stamp()))return false;
        Scope guard{checking_};
        try{
            const auto request=declipRequest_.lock();
            const auto live=[&]{
                return request&&request->input_==pair->result_->input_&&
                    request->grant_current(declipAuthority_)&&pair->structurally_live()&&
                    rp_private_impulse_same_grant(pair->reviewGrant_,declipReviewAuthority_(pair->result_,pair->spec_));
            };
            if(!validate(cancel)||!live()||!validate(cancel)||!live()||
               revoked_||stopped(cancel)||!matches_prefix(tap.prefix_)||!root_current()){
                declipReviewGeneration_.reset();return false;
            }
            for(const auto& entry:entries_)if(!entry.structural()){declipReviewGeneration_.reset();return false;}
            return pair->structurally_live()&&!revoked_;
        }catch(...){declipReviewGeneration_.reset();return false;}
    }
    // Append only the worker's typed result for this exact admission,
    // with an independent stage decision bound to the returned carrier.
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPin> pin_review(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateDeclipReviewPair>& pair,const std::atomic<bool>* cancel=nullptr)
    {
        if(!declip_review_current(tap,pair,cancel))return {};
        return make_review_pin(tap,pair,RpPrivateReviewPin::Family::declip,cancel);
    }
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPin> pin_review(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPair<RpPrivateImpulseResult>>& pair,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!impulse_review_current(tap,pair,cancel))return {};
        const auto mode=pair->result_->input().study->mode();
        const auto family=mode==RpPrivateImpulseMode::declick?RpPrivateReviewPin::Family::declick:
            RpPrivateReviewPin::Family::decrackle;
        return make_review_pin(tap,pair,family,cancel);
    }
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPin> pin_review(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPair<RpPrivateNoiseResult>>& pair,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!noise_review_current(tap,pair,cancel))return {};
        const auto mode=pair->result_->input().study->mode;
        const auto family=mode==RpPrivateNoiseMode::denoise?RpPrivateReviewPin::Family::denoise:
            RpPrivateReviewPin::Family::dehiss;
        return make_review_pin(tap,pair,family,cancel);
    }
    // Revalidate the exact originally pinned pair against the still pending
    // serial slot. No generic callback can replace the typed review owner.
    [[nodiscard]] bool review_pin_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPin>& pin,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!pin||!pin->structurally_live()||
           pin->ordinal_!=tap.ordinal()||!Plan::same_intent(pin->intent_,tap.intent())||
           pin->predecessorDigest_!=tap.digest()||pin->source_.format()!=tap.native_view().format()||
           pin->source_.absolute_range()!=tap.native_view().absolute_range())return false;
        bool current=false;
        if(const auto* clip=std::get_if<RpPrivateReviewPin::ClipPair>(&pin->pair_))
            current=declip_review_current(tap,*clip,cancel);
        else if(const auto* impulse=std::get_if<RpPrivateReviewPin::ImpulsePair>(&pin->pair_))
            current=impulse_review_current(tap,*impulse,cancel);
        else if(const auto* noise=std::get_if<RpPrivateReviewPin::NoisePair>(&pin->pair_))
            current=noise_review_current(tap,*noise,cancel);
        return current&&pin->structurally_live()&&pin->views().has_value()&&!stopped(cancel);
    }
    // Private numerical evidence preparation, not transport admission.
    // Replacing a request retires its previous evidence generation.
    [[nodiscard]] std::shared_ptr<RpPrivateReviewPreflightRequest> prepare_review_preflight(
        const DownstreamTap& tap,const std::shared_ptr<const RpPrivateReviewPin>& pin,
        std::size_t sampleCap,const std::atomic<bool>* cancel=nullptr)
    {
        if(!review_pin_current(tap,pin,cancel))return {};
        try{
            const auto views=pin->views();
            if(!views||!RpPrivateReviewPreflightGeometry::make(*views,sampleCap)||
               !pin->structurally_live()||stopped(cancel)||revoked_)return {};
            const auto generation=std::make_shared<const int>(0);
            auto request=std::shared_ptr<RpPrivateReviewPreflightRequest>(
                new RpPrivateReviewPreflightRequest(pin,sampleCap,generation));
            reviewTransportGeneration_.reset();
            reviewPreflightGeneration_=generation;
            return request;
        }catch(...){return {};}
    }
    [[nodiscard]] bool review_preflight_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPreflightResult>& result,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!result||
           !result->structurally_live()||
           !rp_private_impulse_same_grant(result->generation_,reviewPreflightGeneration_))return false;
        if(!review_pin_current(tap,result->pin_,cancel))return false;
        const auto views=result->pin_->views();
        if(!views||!result->structurally_live()||revoked_||stopped(cancel))return false;
        const auto geometry=RpPrivateReviewPreflightGeometry::make(*views,
            (std::numeric_limits<std::size_t>::max)());
        return geometry&&*geometry==result->receipt_.geometry&&
            rp_private_impulse_same_grant(result->generation_,reviewPreflightGeneration_);
    }
    void retire_review_preflight()noexcept{
        if(owner()){reviewTransportGeneration_.reset();reviewPreflightGeneration_.reset();}
    }
    // Separate stopped-installation admission. Numerical evidence is
    // necessary but is never a transport or consent grant by itself.
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewTransportInput> prepare_review_transport(
        const DownstreamTap& tap,const std::shared_ptr<const RpPrivateReviewPreflightResult>& evidence,
        bool explicitChoice,RpPrivateReviewTransportInput::Authority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||transportChecking_||!reviewTransportExclusion_.expired()||!explicitChoice||!authority||
           !review_preflight_current(tap,evidence,cancel))return {};
        Scope transportGuard{transportChecking_};
        transportRetireRequested_=false;
        try{
            const auto& pin=evidence->pin();
            const RpPrivateReviewTransportInput::Binding binding{tap.stamp(),pin.family(),pin.ordinal(),
                pin.predecessor_digest(),pin.candidate_digest(),evidence->receipt()};
            std::weak_ptr<const void> grant;
            {
                Scope callbackGuard{checking_};
                grant=authority(evidence,binding);
            }
            if(grant.expired()||!review_preflight_current(tap,evidence,cancel)||
               !distinct_review_transport_grant(*evidence,grant))return {};
            {
                Scope callbackGuard{checking_};
                if(!rp_private_impulse_same_grant(grant,authority(evidence,binding)))return {};
            }
            if(!review_preflight_current(tap,evidence,cancel)||grant.expired()||transportRetireRequested_)return {};
            const auto generation=std::make_shared<const int>(0);
            auto input=std::shared_ptr<const RpPrivateReviewTransportInput>(new RpPrivateReviewTransportInput(
                evidence,binding,generation,grant,std::move(authority)));
            reviewTransportGrant_=grant;
            reviewTransportGeneration_=generation;
            return input;
        }catch(...){return {};}
    }
    [[nodiscard]] bool review_transport_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewTransportInput>& input,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||transportChecking_||revoked_||stopped(cancel)||!input||
           !input->structurally_live()||input->binding_.ordinal!=tap.ordinal()||
           input->binding_.predecessor!=tap.digest()||!matches_prefix(tap.prefix_)||
           !root_.same_source(tap.stamp())||
           !rp_private_impulse_same_grant(input->generation_,reviewTransportGeneration_))return false;
        Scope transportGuard{transportChecking_};
        const auto retire=[&]{reviewTransportGeneration_.reset();return false;};
        try{
            if(!review_preflight_current(tap,input->evidence_,cancel))return retire();
            {
                Scope callbackGuard{checking_};
                if(!rp_private_impulse_same_grant(input->grant_,
                    input->authority_(input->evidence_,input->binding_)))return retire();
            }
            if(!review_preflight_current(tap,input->evidence_,cancel)||!input->structurally_live()||
               !rp_private_impulse_same_grant(input->generation_,reviewTransportGeneration_))return retire();
            return true;
        }catch(...){return retire();}
    }
    void retire_review_transport()noexcept{
        if(owner()){
            if(transportChecking_)transportRetireRequested_=true;
            reviewTransportGeneration_.reset();
        }
    }
    // Retiring a superseded installation cannot revoke its replacement.
    void retire_review_transport_if_current(
        const std::shared_ptr<const RpPrivateReviewTransportInput>& input)noexcept
    {
        if(owner()&&input&&rp_private_impulse_same_grant(input->generation_,reviewTransportGeneration_))
            retire_review_transport();
    }
    // Reserve the existing M18 unconsented-audition exclusion at the
    // exact current SOURCE epoch. This is not a productive mutation.
    [[nodiscard]] std::shared_ptr<const void> hold_review_transport_exclusion(
        const DownstreamTap& tap,const std::shared_ptr<const RpPrivateReviewTransportInput>& input)
    {
        if(!review_transport_current(tap,input)||!selector_||selector_->active_target()||
           selector_->private_transfer_audition_active())return {};
        const auto epoch=fanout_.current_owner_snapshot();
        if(!epoch||epoch->epoch!=input->binding_.source.owner_epoch||
           epoch->identity.source_generation!=input->binding_.source.source_generation)return {};
        if(!reviewTransportExclusion_.expired())return {};
        const auto held=fanout_.hold_private_audition(*epoch);
        if(!held)return {};
        reviewTransportExclusion_=*held.value();
        if(!review_transport_current(tap,input)||!selector_||selector_->active_target()||
           selector_->private_transfer_audition_active())return {};
        return *held.value();
    }
    [[nodiscard]] std::weak_ptr<const void> review_transport_owner_lifetime()const noexcept{
        return reviewTransportOwnerLifetime_;
    }
    [[nodiscard]] bool append_declip(const DownstreamTap& tap,
        const std::shared_ptr<RpPrivateDeclipRequest>& request,
        const std::shared_ptr<const RpPrivateDeclipResult>& result,
        RpPrivateDeclipStageAuthority authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!request||!result||!authority||
           declipRequest_.lock()!=request||request->input_!=result->input_||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||
           !root_.same_source(tap.stamp()))return false;
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return false;}
            const auto& input=*request->input_;
            if(input.plan!=plan_||input.ordinal!=entries_.size()||
               !Plan::same_intent(input.intent,tap.intent())||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!rp_private_impulse_same_grant(
                    input.prefix_generation,tap.prefix_.generation_))return false;
            const auto renderAuthority=declipAuthority_;
            if(!request->grant_current(renderAuthority)){declipRequest_.reset();declipAuthority_={};declipReviewGeneration_.reset();return false;}
            const auto candidate=result->candidate();
            const auto& stamp=root_.stamp();
            if(!candidate||candidate==input.predecessor||result->digest()==input.digest||
               !candidate->runtime_restore_candidate()||!candidate->signatures().empty()||
               candidate->chain_revision()!=input.predecessor->chain_revision()||
               candidate->view().format()!=stamp.native_format||
               candidate->view().absolute_range()!=stamp.source_range||
               rp_native_view_digest(candidate->view(),cancel)!=std::optional<RpNativePcmDigest>{result->digest()})return false;
            const auto approval=authority(result);
            if(!approval||!rp_private_declip_approval_valid(*approval,result,cancel))return false;
            const auto stageGrant=approval->grant;
            if(rp_private_impulse_same_grant(stageGrant,request->grant_)||
               (declipReviewGeneration_&&rp_private_impulse_same_grant(stageGrant,declipReviewGrant_))||
               (reviewTransportGeneration_&&rp_private_impulse_same_grant(stageGrant,reviewTransportGrant_)))return false;
            const auto live=[request,result,stageGrant,renderAuthority,authority=std::move(authority)](){
                if(!request->grant_current(renderAuthority)||stageGrant.expired())return false;
                const auto decision=authority(result);
                return decision&&rp_private_impulse_same_grant(stageGrant,decision->grant)&&
                    rp_private_declip_approval_valid(*decision,result)&&request->grant_current(renderAuthority);
            };
            const auto structural=[request,stageGrant](){
                return !request->grant_.expired()&&!request->input_->prefix_generation.expired()&&
                    !stageGrant.expired();
            };
            if(!live()||!validate(cancel)||!structural()||revoked_||stopped(cancel))return false;
            if(!matches_prefix(tap.prefix_)||!root_current())return false;
            entries_.push_back(Entry{input.intent,input.predecessor,candidate,input.digest,result->digest(),
                true,std::make_shared<const int>(0),live,structural,
                ReviewTrace{result,declipReviewGeneration_,reviewPreflightGeneration_}});
            reviewTransportGeneration_.reset();
            declipRequest_.reset();
            declipAuthority_={};
            declipReviewGeneration_.reset();
            declipReviewAuthority_={};
            return true;
        }catch(...){return false;}
    }
    // Existing Dehum GQ/AP2 captures the physical PREPARED root, not a
    // prior staged prefix. Until another native tap adapter is qualified,
    // a Dehum correction can occupy only the first exact plan slot.
    [[nodiscard]] bool append_dehum(const PrefixPin& prefixPin,const Intent& intent,
        Stage& stage,StageAuthority authority,const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||!authority||!entries_.empty()||
           !matches_prefix(prefixPin)||!next_intent(intent)||stopped(cancel))return false;
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return false;}
            const auto lifetime=std::weak_ptr<const void>{stage.ownerLifetime_};
            const auto pin=stage.pin_current_stage();
            if(!pin||lifetime.expired()||!stage_geometry(*pin,prefixPin,cancel))return false;
            const auto live=[this,lifetime,owner=&stage,pin=*pin,intent,authority=std::move(authority)](){
                const auto check=[&]{
                    if(lifetime.expired())return false;
                    const auto exclusion=transportChecking_?reviewTransportExclusion_.lock():nullptr;
                    return exclusion?owner->stage_pin_current_for_downstream(pin,exclusion):
                        owner->stage_pin_current(pin);
                };
                return check()&&authority(intent,pin)&&check();
            };
            const auto structural=[lifetime,owner=&stage,pin=*pin](){
                return !lifetime.expired()&&owner->stage_pin_structurally_live(pin);
            };
            if(!live()||!structural()||!validate(cancel)||!structural()||revoked_)return false;
            const auto& full=*pin->binding().review.full;
            entries_.push_back(Entry{intent,prefixPin.carrier(),pin->carrier(),
                prefixPin.digest(),full.candidate_digest,true, std::make_shared<const int>(0),
                live,structural,{},StageDisposition::dehum});
            stageResources_=&stage.resources_;
            return true;
        }catch(...){return false;}
    }
    // Diagnostic identity of the already independently admitted Dehum
    // entry. No stage pin, audio, grant or authority escapes. Structural
    // observation is not the callback-based complete Project preflight.
    [[nodiscard]] std::weak_ptr<const void> independent_dehum_identity()const{
        if(!owner()||checking_||revoked_||!root_current()||entries_.empty())return {};
        const auto& entry=entries_.front();
        if(entry.disposition!=StageDisposition::dehum||!entry.correction||
           !entry.structural||!entry.structural())return {};
        return entry.generation;
    }
    // Private qualification of an explicit no-op disposition only.
    // The independently supplied evidence owner and callback must bind
    // the exact prior prefix, actual residual and terminal policy. No
    // automatic unchanged on reject, defer, missing work or failure.
    using UnchangedAuthority=std::function<bool(const Intent&,const PrefixPin&,const Intent&)>;
    [[nodiscard]] bool append_authorized_noop(const PrefixPin& prior,const Intent& intent,
        bool explicitTerminalNoop,const Intent& residualEvidence,UnchangedAuthority authority,
        const std::atomic<bool>* cancel=nullptr)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||!explicitTerminalNoop||!residualEvidence||!authority||
           !matches_prefix(prior)||!next_intent(intent)||!impulseRequest_.expired()||!noiseRequest_.expired()||!declipRequest_.expired()||stopped(cancel))return false;
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return false;}
            const auto live=[intent,prior,residualEvidence,authority=std::move(authority)](){
                return authority(intent,prior,residualEvidence);
            };
            // Same PCM owner/digest, but a distinct serial derivation.
            // No subsequent real correction can skip the exact prefix.
            if(!live()||!validate(cancel)||revoked_)return false;
            entries_.push_back(Entry{intent,prior.carrier(),prior.carrier(),prior.digest(),prior.digest(),
                false,std::make_shared<const int>(0),live,[]{return true;},{},StageDisposition::explicit_noop,residualEvidence});
            return true;
        }catch(...){return false;}
    }
    // A retired review is NOT revived. This only tests whether its exact
    // result and generations were recorded by a successful typed append.
    [[nodiscard]] bool appended_review_matches(const PrefixPin& prefixPin,
        const std::shared_ptr<const RpPrivateReviewPreflightResult>& evidence,
        const std::atomic<bool>* cancel=nullptr){
        if(!owner()||checking_||revoked_||stopped(cancel)||!evidence||
           !matches_prefix(prefixPin)||!prefix_current(prefixPin,cancel))return false;
        return recorded_review_matches(evidence)&&!stopped(cancel)&&!revoked_&&matches_prefix(prefixPin)&&root_current();
    }
    [[nodiscard]] std::optional<PrefixPin> complete(const std::atomic<bool>* cancel=nullptr){
        if(!owner()||checking_||unrelated_during_transport()||revoked_||entries_.size()!=plan_->size())return {};
        return prefix(cancel);
    }
    [[nodiscard]] bool complete_current(const PrefixPin& pin,const std::atomic<bool>* cancel=nullptr){
        return owner()&&!checking_&&!unrelated_during_transport()&&!revoked_&&entries_.size()==plan_->size()&&prefix_current(pin,cancel);
    }
    // A fully authorized unchanged-only plan is not a correction or a
    // native replacement. A complete prefix alone never grants publish.
    [[nodiscard]] bool has_complete_correction(const PrefixPin& pin,
        const std::atomic<bool>* cancel=nullptr){
        return complete_current(pin,cancel)&&pin.carrier()!=root_.predecessor()&&
            pin.digest()!=root_.digest();
    }
    [[nodiscard]] core::Status preflight_native(const PrefixPin& pin,
        const std::atomic<bool>* cancel=nullptr){
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!has_complete_correction(pin,cancel)||!selector_||
           !fanout_.can_install_full_product_guards())
            return fail("AH_SERIAL_NATIVE_CLOSURE_STALE_OR_UNCHANGED");
        const auto raw=selector_->raw_source_snapshot();
        const auto prior=root_.predecessor();
        if(!raw||!prior||!pin.carrier())return fail("AH_SERIAL_NATIVE_ROOT_MISSING");
        const auto ready=selector_->preflight_inactive_rp_prepared_candidate(*raw,prior,pin.carrier());
        if(!ready)return ready;
        const auto* playback=selector_->playback_;
        if(!playback||playback->paired_audition_active())return fail("AH_SERIAL_NATIVE_PAIRED_ROUTE");
        const auto sink=playback->playback_snapshot();
        if(!sink||sink.value()->state!=core::PlaybackState::NO_SOURCE||
           sink.value()->duration||sink.value()->loop||
           sink.value()->audibleRealization.phase!=core::AudibleHandoffPhase::UNAVAILABLE||
           sink.value()->audibleRealization.realizationId)
            return fail("AH_SERIAL_NATIVE_SINK_NOT_EMPTY");
        if(!structural_closure_current(pin)||(cancel&&cancel->load(std::memory_order_acquire)))
            return fail("AH_SERIAL_NATIVE_PREFLIGHT_STALE");
        return core::Status::success();
    }
private:
    friend class RpOrdinaryProjectCommit;
    friend class RpPrivateOfflineRoster;
    friend class RpPrivateOfflinePlanPreflight;
    friend class RpPrivateWindowsReviewPreflight;
    friend class RpPrivateWindowsStoppedReview;
    [[nodiscard]] bool structural_closure_current(const PrefixPin& pin)const{
        if(!owner()||checking_||unrelated_during_transport()||revoked_||entries_.size()!=plan_->size()||
           !matches_prefix(pin)||!root_current())return false;
        for(const auto& entry:entries_)if(!entry.structural())return false;
        return !revoked_&&root_current();
    }
    struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}};
    // Weak diagnostic provenance of an independently admitted typed
    // correction. Expired generations remain comparable by control block;
    // retaining this trace does not keep a review or PCM alive.
    [[nodiscard]] static bool recorded_identity(const std::weak_ptr<const void>& a,
        const std::weak_ptr<const void>& b)noexcept{
        const std::weak_ptr<const void> empty;
        // An expired nonempty identity is valid historical provenance,
        // but two default-constructed weak pointers never match.
        return (a.owner_before(empty)||empty.owner_before(a))&&
            !a.owner_before(b)&&!b.owner_before(a);
    }
    // Metadata captured only by the owner from an exact current review.
    // Weak control blocks survive expiry without retaining audio storage.
    struct HistoricalReview final {
        std::size_t ordinal;
        std::weak_ptr<const void> intent,result,pairGeneration,preflightGeneration;
        RpNativePcmDigest predecessor,candidate;
    };
    [[nodiscard]] std::optional<HistoricalReview> historical_review(
        const std::shared_ptr<const RpPrivateReviewPreflightResult>& evidence)const{
        if(!owner()||checking_||revoked_||!evidence||!evidence->structurally_live()||
           !recorded_identity(evidence->generation_,reviewPreflightGeneration_))return {};
        const auto& pin=evidence->pin();
        if(pin.ordinal_!=entries_.size()||!next_intent(pin.intent_))return {};
        return std::visit([&](const auto& pair)->std::optional<HistoricalReview>{
            if(!pair||!pair->result_||pair->generation_.expired())return {};
            return HistoricalReview{pin.ordinal_,pin.intent_,pair->result_,pair->generation_,
                evidence->generation_,pin.predecessorDigest_,pin.candidateDigest_};
        },pin.pair_);
    }
    // Call only after owner/structural closure validation; no policy callback.
    [[nodiscard]] bool recorded_review_matches(const std::shared_ptr<const RpPrivateReviewPreflightResult>& evidence)const{
        if(!evidence)return false;
        const auto& pin=evidence->pin();
        if(pin.ordinal_>=entries_.size())return false;
        const auto& entry=entries_[pin.ordinal_];
        const auto& trace=entry.reviewTrace;
        if(!entry.correction||!Plan::same_intent(entry.intent,pin.intent_)||
           entry.input_digest!=pin.predecessorDigest_||entry.output_digest!=pin.candidateDigest_||
           !recorded_identity(trace.preflightGeneration,evidence->generation_))return false;
        const bool pairMatches=std::visit([&](const auto& pair){
            return pair&&trace.result.lock()==pair->result_&&recorded_identity(trace.result,pair->result_)&&
                recorded_identity(trace.pairGeneration,pair->generation_);
        },pin.pair_);
        return pairMatches;
    }
    // A historical row is evidence of the exact reviewed result, never
    // a live review or grant. Only an independently appended stage can match.
    [[nodiscard]] bool recorded_historical_matches(const HistoricalReview& value)const{
        if(value.ordinal>=entries_.size())return false;
        const auto& entry=entries_[value.ordinal];
        const auto& trace=entry.reviewTrace;
        return entry.correction&&entry.disposition==StageDisposition::typed_correction&&
            recorded_identity(value.intent,entry.intent)&&value.intent.lock()==entry.intent&&
            entry.input_digest==value.predecessor&&entry.output_digest==value.candidate&&
            recorded_identity(trace.result,value.result)&&trace.result.lock()==value.result.lock()&&
            !trace.result.expired()&&recorded_identity(trace.pairGeneration,value.pairGeneration)&&
            recorded_identity(trace.preflightGeneration,value.preflightGeneration);
    }
    struct ReviewTrace final {
        std::weak_ptr<const void> result;
        std::weak_ptr<const void> pairGeneration;
        std::weak_ptr<const void> preflightGeneration;
    };
    struct Entry final {
        Intent intent;
        Carrier predecessor,output;
        RpNativePcmDigest input_digest,output_digest;
        bool correction;
        std::shared_ptr<const void> generation;
        std::function<bool()> live,structural;
        ReviewTrace reviewTrace{};
        StageDisposition disposition=StageDisposition::typed_correction;
        std::weak_ptr<const void> residualIdentity{};
    };
    RpPrivateSerialClosure(Root::Tap::Selector& selector,SourceSelectionViewModel& source,
        const Root::Tap::Fanout& fanout,Root root,std::shared_ptr<const Plan> plan,RootAuthority authority)
        :selector_(&selector),source_(&source),fanout_(fanout),root_(std::move(root)),
         plan_(std::move(plan)),authority_(std::move(authority)){}
    QPointer<Root::Tap::Selector> selector_;
    QPointer<SourceSelectionViewModel> source_;
    const Root::Tap::Fanout& fanout_;
    const Root root_;
    const std::shared_ptr<const Plan> plan_;
    const RootAuthority authority_;
    const QThread* owner_=QThread::currentThread();
    std::shared_ptr<const void> rootGeneration_=std::make_shared<const int>(0);
    std::vector<Entry> entries_;
    std::weak_ptr<RpPrivateImpulseRequest> impulseRequest_;
    std::weak_ptr<RpPrivateNoiseRequest> noiseRequest_;
    std::weak_ptr<RpPrivateDeclipRequest> declipRequest_;
    RpPrivateDeclipInputAuthority declipAuthority_;
    std::shared_ptr<const void> declipReviewGeneration_;
    RpPrivateDeclipReviewAuthority declipReviewAuthority_;
    std::weak_ptr<const void> declipReviewGrant_;
    RpPrivateReviewState<RpPrivateImpulseResult> impulseReview_;
    RpPrivateReviewState<RpPrivateNoiseResult> noiseReview_;
    RpPrivateNoiseInputAuthority noiseAuthority_;
    RpPrivateImpulseInputAuthority impulseAuthority_;
    RpProductRawSession* stageResources_{nullptr};
    std::shared_ptr<const void> reviewPreflightGeneration_;
    std::shared_ptr<const void> reviewTransportGeneration_;
    std::weak_ptr<const void> reviewTransportGrant_,reviewTransportExclusion_;
    const std::shared_ptr<const void> reviewTransportOwnerLifetime_=std::make_shared<const int>(0);
    bool transportChecking_{false},transportRetireRequested_{false};
    bool checking_{false},revoked_{false};
    [[nodiscard]] static bool distinct_review_transport_grant(const RpPrivateReviewPreflightResult& evidence,
        const std::weak_ptr<const void>& grant)noexcept
    {
        return std::visit([&](const auto& pair){
            return pair&&!rp_private_impulse_same_grant(grant,pair->reviewGrant_)&&
                !rp_private_impulse_same_grant(grant,pair->renderGrant_);
        },evidence.pin_->pair_);
    }
    // The native worker observes these weak owner lifetimes without
    // running Qt-owner callbacks or retaining authority after expiry.
    [[nodiscard]] platform::windows::internal::NativePairPrerequisites native_review_prerequisites(
        const RpPrivateReviewTransportInput& input)const noexcept
    {
        using P=platform::windows::internal::NativePairPrerequisites;
        const auto& evidence=*input.evidence_;
        return std::visit([&](const auto& pair){
            if(!pair)return P{};
            P p;
            p.leases[P::chain_owner]=reviewTransportOwnerLifetime_;
            p.leases[P::transport_generation]=input.generation_;
            p.leases[P::transport_grant]=input.grant_;
            p.leases[P::preflight_generation]=evidence.generation_;
            p.leases[P::pair_generation]=pair->generation_;
            p.leases[P::prefix_generation]=pair->result_->input().prefix_generation;
            p.leases[P::render_grant]=pair->renderGrant_;
            p.leases[P::review_grant]=pair->reviewGrant_;
            return p;
        },evidence.pin_->pair_);
    }
    // Only the owner may bind the exact current pair and its full-tap
    // provenance. Creating a read capability cannot approve playback.
    template<class Pair>
    [[nodiscard]] std::shared_ptr<const RpPrivateReviewPin> make_review_pin(const DownstreamTap& tap,
        const std::shared_ptr<const Pair>& pair,RpPrivateReviewPin::Family family,
        const std::atomic<bool>* cancel)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!pair||!pair->structurally_live())return {};
        try{
            const auto& input=pair->result_->input();
            if(input.plan!=plan_||input.ordinal!=tap.ordinal()||
               !Plan::same_intent(input.intent,tap.intent())||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!matches_prefix(tap.prefix_)||!root_current())return {};
            auto pin=std::shared_ptr<const RpPrivateReviewPin>(new RpPrivateReviewPin(
                pair,family,input.ordinal,input.intent,tap.native_view(),input.digest,pair->result_->digest()));
            if(!pin->views()||!pin->structurally_live()||stopped(cancel))return {};
            return pin;
        }catch(...){return {};}
    }
    // Generic owner admission for the two typed families. No generic
    // policy inference: the supplied callback authenticates the exact
    // result and crop under independently established review premises.
    template<class Request,class Result,class RenderAuthority>
    [[nodiscard]] std::shared_ptr<RpPrivateReviewRequest<Result>> prepare_native_review(
        const DownstreamTap& tap,const std::shared_ptr<Request>& request,
        const std::shared_ptr<const Result>& result,RpPrivateReviewSpec spec,
        RpPrivateReviewAuthority<Result> authority,RpPrivateReviewState<Result>& state,
        const std::weak_ptr<Request>& pending,const RenderAuthority& renderAuthority,
        const std::atomic<bool>* cancel)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!request||!result||!authority||
           pending.lock()!=request||request->input_!=result->input_||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||!root_.same_source(tap.stamp())||
           !rp_private_review_scope_valid(result->input(),spec))return {};
        Scope guard{checking_};
        try{
            if(!validate(cancel)){revoked_=true;retire_reviews();return {};}
            const auto& input=result->input();
            if(input.plan!=plan_||input.ordinal!=entries_.size()||input.predecessor!=tap.carrier()||
               input.digest!=tap.digest()||!Plan::same_intent(input.intent,tap.intent())||
               !request->grant_current(renderAuthority))return {};
            const auto grant=authority(result,spec);
            if(grant.expired()||rp_private_impulse_same_grant(grant,request->grant_)||
               !validate(cancel)||revoked_||!request->grant_current(renderAuthority)||
               !rp_private_impulse_same_grant(grant,authority(result,spec))||
               !matches_prefix(tap.prefix_)||!root_current()||stopped(cancel))return {};
            for(const auto& entry:entries_)if(!entry.structural())return {};
            if(revoked_||grant.expired()||request->grant_.expired())return {};
            const auto generation=std::make_shared<const int>(0);
            auto reviewRequest=std::shared_ptr<RpPrivateReviewRequest<Result>>(new RpPrivateReviewRequest<Result>(
                result,spec,request->sampleCap_,generation,grant,request->grant_,request->fp_,request->profile_));
            state.authority=std::move(authority);
            state.grant=grant;
            state.generation=generation;
            return reviewRequest;
        }catch(...){return {};}
    }
    template<class Request,class Result,class RenderAuthority>
    [[nodiscard]] bool native_review_current(const DownstreamTap& tap,
        const std::shared_ptr<const RpPrivateReviewPair<Result>>& pair,
        RpPrivateReviewState<Result>& state,const std::weak_ptr<Request>& pending,
        const RenderAuthority& renderAuthority,const std::atomic<bool>* cancel)
    {
        if(!owner()||checking_||unrelated_during_transport()||revoked_||stopped(cancel)||!pair||
           !pair->structurally_live()||!state.authority||
           !rp_private_impulse_same_grant(pair->generation_,state.generation)||
           !matches_prefix(tap.prefix_)||!next_intent(tap.intent())||!root_.same_source(tap.stamp()))return false;
        Scope guard{checking_};
        try{
            const auto request=pending.lock();
            const auto live=[&]{
                return request&&request->input_==pair->result_->input_&&
                    request->grant_current(renderAuthority)&&pair->structurally_live()&&
                    rp_private_impulse_same_grant(pair->reviewGrant_,state.authority(pair->result_,pair->spec_));
            };
            if(!validate(cancel)||!live()||!validate(cancel)||!live()||
               revoked_||stopped(cancel)||!matches_prefix(tap.prefix_)||!root_current()){
                state.reset();return false;
            }
            for(const auto& entry:entries_)if(!entry.structural()){state.reset();return false;}
            return pair->structurally_live()&&!revoked_;
        }catch(...){state.reset();return false;}
    }
    void retire_reviews() noexcept{
        reviewTransportGeneration_.reset();
        reviewPreflightGeneration_.reset();
        declipReviewGeneration_.reset();
        impulseReview_.generation.reset();
        noiseReview_.generation.reset();
    }
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==owner_;}
    [[nodiscard]] bool unrelated_during_transport()const noexcept{
        return !transportChecking_&&!reviewTransportExclusion_.expired();
    }
    [[nodiscard]] static bool stopped(const std::atomic<bool>* cancel)noexcept{
        return cancel&&cancel->load(std::memory_order_acquire);
    }
    [[nodiscard]] bool root_current()const{
        return owner()&&selector_&&source_&&root_.current(*selector_,*source_,fanout_);
    }
    [[nodiscard]] bool next_intent(const Intent& intent)const noexcept{
        const auto* expected=plan_->at(entries_.size());
        return expected&&Plan::same_intent(*expected,intent);
    }
    [[nodiscard]] PrefixPin current_prefix_unchecked()const{
        if(entries_.empty())return PrefixPin{plan_,0,root_.predecessor(),root_.digest(),rootGeneration_};
        const auto& last=entries_.back();
        return PrefixPin{plan_,entries_.size(),last.output,last.output_digest,last.generation};
    }
    [[nodiscard]] bool matches_prefix(const PrefixPin& pin)const noexcept{
        const auto current=current_prefix_unchecked();
        const auto generation=current.generation_.lock();
        return generation&&pin.generation_.lock()==generation&&pin.plan_==plan_&&
            pin.count_==current.count_&&pin.carrier_==current.carrier_&&pin.digest_==current.digest_;
    }
    [[nodiscard]] bool stage_geometry(const Stage::StagePin& pin,const PrefixPin& prior,
        const std::atomic<bool>* cancel)const{
        const auto candidate=pin.carrier();
        const auto& binding=pin.binding();
        const auto& full=binding.review.full;
        return !stopped(cancel)&&full&&root_.same_source(binding.source)&&
            pin.predecessor()==prior.carrier()&&candidate&&candidate!=prior.carrier()&&
            full->source_digest==prior.digest()&&candidate->runtime_restore_candidate()&&
            candidate->signatures().empty()&&candidate->chain_revision()==prior.carrier()->chain_revision()&&
            dehum_stage_pcm_matches(binding,candidate->view(),cancel)&&!stopped(cancel);
    }
    [[nodiscard]] bool validate(const std::atomic<bool>* cancel){
        try{
            if(revoked_||stopped(cancel)||!rootGeneration_||!root_current()||
               !authority_(*plan_,root_)||revoked_||!root_current()||entries_.size()>plan_->size())return false;
            auto carrier=root_.predecessor();
            auto digest=root_.digest();
            for(std::size_t i=0;i<entries_.size();++i){
                const auto& entry=entries_[i];
                if(revoked_||stopped(cancel)||!Plan::same_intent(entry.intent,*plan_->at(i))||
                   !entry.generation||entry.predecessor!=carrier||entry.input_digest!=digest||
                   !entry.output||!entry.live||!entry.structural||
                   (entry.correction?(entry.output==carrier||entry.output_digest==digest):
                       (entry.output!=carrier||entry.output_digest!=digest))||
                   !entry.live())return false;
                carrier=entry.output;digest=entry.output_digest;
            }
            // A stage callback may have invalidated the separately
            // admitted plan. Recheck that authority before the final
            // non-callback structural/root pass.
            if(revoked_||stopped(cancel)||!root_current()||
               !authority_(*plan_,root_)||revoked_||!root_current())return false;
            for(const auto& entry:entries_)if(!entry.structural())return false;
            return !revoked_&&!stopped(cancel)&&root_current();
        }catch(...){return false;}
    }
};
}
