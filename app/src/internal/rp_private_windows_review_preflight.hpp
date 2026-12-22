#pragma once
#include "rp_private_serial_closure.hpp"
#include "../playback_transport_view_model.hpp"
#include <rgsml/platform/windows/windows_audio_playback_service.hpp>
#include <QPointer>
#include <functional>

namespace rgsml::app::internal {
// Synchronous read-only link to the actual Qt-owned Windows worker.
// No PCM installation, endpoint negotiation, GUI binding, PLAY or consent.
class RpPrivateWindowsReviewPreflight final {
public:
    using Chain=RpPrivateSerialClosure;
    using Input=RpPrivateReviewTransportInput;
    using WorkerReadback=platform::windows::InterventionParkedReadback;
    enum class Mode { finite,protected_loop };
    struct Receipt final {
        Input::Binding binding;
        Mode mode;
        WorkerReadback worker;
    };
    using EndpointPlan=platform::windows::InterventionStoppedEndpointPlan;
    // Read-only, owner-bound software observation. Never a physical
    // protection, consent, PCM installation or PLAY receipt.
    struct NativeEndpointReceipt final {
        Receipt parked;
        EndpointPlan endpoint;
        std::weak_ptr<const Input> input_identity{};
        std::weak_ptr<const void> owner_identity{};
        [[nodiscard]] bool current_for(const Chain& chain,const std::shared_ptr<const Input>& input)const noexcept{
            const auto owner=chain.review_transport_owner_lifetime();
            const auto exact=input_identity.lock();
            return exact&&input&&exact==input&&input->structurally_live()&&
                !input_identity.owner_before(input)&&!input.owner_before(input_identity)&&
                !owner_identity.expired()&&!owner.expired()&&
                !owner_identity.owner_before(owner)&&!owner.owner_before(owner_identity);
        }
    };
    [[nodiscard]] static bool exact_receipt(const Receipt& a,const Receipt& b){
        const auto& x=a.binding;const auto& y=b.binding;
        const auto& u=x.source;const auto& v=y.source;
        return a.mode==b.mode&&a.worker==b.worker&&x.family==y.family&&x.ordinal==y.ordinal&&
            x.predecessor==y.predecessor&&x.candidate==y.candidate&&x.receipt==y.receipt&&
            u.resource.same_resource_identity(v.resource)&&u.owner_epoch==v.owner_epoch&&
            u.source_generation==v.source_generation&&u.request_revision==v.request_revision&&
            u.native_format==v.native_format&&u.source_range==v.source_range&&
            u.analysis_range==v.analysis_range&&u.scope_origin==v.scope_origin;
    }
    // Exact observation equality includes weak owner control blocks, not
    // merely matching numerical endpoint descriptions or object addresses.
    [[nodiscard]] static bool exact_native_observation(const NativeEndpointReceipt& a,
        const NativeEndpointReceipt& b){
        const auto inputA=a.input_identity.lock(),inputB=b.input_identity.lock();
        const auto ownerA=a.owner_identity.lock(),ownerB=b.owner_identity.lock();
        return inputA&&inputB&&ownerA&&ownerB&&inputA==inputB&&inputA->structurally_live()&&
            !a.input_identity.owner_before(b.input_identity)&&!b.input_identity.owner_before(a.input_identity)&&
            !a.owner_identity.owner_before(b.owner_identity)&&!b.owner_identity.owner_before(a.owner_identity)&&
            exact_receipt(a.parked,b.parked)&&a.endpoint==b.endpoint;
    }
    [[nodiscard]] static core::Result<Receipt> inspect(Chain& chain,
        const Chain::DownstreamTap& tap,const std::shared_ptr<const Input>& input,
        Mode mode,bool explicitChoice,const std::atomic<bool>* cancel=nullptr)
    {
        if(!chain.owner()||!explicitChoice||!input||
           (mode!=Mode::finite&&mode!=Mode::protected_loop))
            return fail("AH_WINDOWS_REVIEW_PREFLIGHT_ADMISSION_REFUSED");
        try{
            const auto route=capture_route(chain);
            if(!route)return fail("AH_WINDOWS_REVIEW_PREFLIGHT_NO_EXACT_PARKED_OWNER");
            if(!chain.review_transport_current(tap,input,cancel)||!route_current(chain,*route))
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_STALE_INPUT");
            const auto views=input->views();
            if(!views)return fail("AH_WINDOWS_REVIEW_PREFLIGHT_VIEWS_STALE");
            const auto exclusion=chain.hold_review_transport_exclusion(tap,input);
            if(!exclusion||!current(chain,tap,input,*route,exclusion,cancel))
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_EXCLUSION_REFUSED");
            const auto worker=probe(*route,views.value(),input,mode);
            if(!current(chain,tap,input,*route,exclusion,cancel))
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_OWNER_CHANGED");
            if(!worker)return core::Result<Receipt>::failure(*worker.error());
            if(worker.value()->transport!=route->parked)
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_WORKER_ROUTE_CHANGED");
            // Second serialized observation detects any intervening pair
            // installation/retirement even if the worker is empty again.
            const auto after=probe(*route,views.value(),input,mode);
            if(!after||*after.value()!=*worker.value()||
               !current(chain,tap,input,*route,exclusion,cancel))
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_READBACK_CHANGED");
            // No authority callback after the final serialized read.
            const auto final=probe(*route,views.value(),input,mode);
            if(!final||*final.value()!=*after.value()||!route_identity(chain,*route)||
               !input->structurally_live()||!chain.fanout_.private_audition_readback_current(exclusion)||
               (cancel&&cancel->load(std::memory_order_acquire)))
                return fail("AH_WINDOWS_REVIEW_PREFLIGHT_FINAL_READBACK_CHANGED");
            return core::Result<Receipt>::success(Receipt{input->binding(),mode,*final.value()});
        }catch(...){return fail("AH_WINDOWS_REVIEW_PREFLIGHT_EXCEPTION");}
    }
    [[nodiscard]] static core::Result<NativeEndpointReceipt> inspect_native_endpoint(
        Chain& chain,const Chain::DownstreamTap& tap,const std::shared_ptr<const Input>& input,
        Mode mode,bool explicitChoice,const std::atomic<bool>* cancel=nullptr)
    {
        using R=core::Result<NativeEndpointReceipt>;
        const auto refuse=[](const char* why){
            return R::failure(core::Error{core::ErrorCode::InvalidState,why});
        };
        if(!chain.owner()||!explicitChoice||!input||
           (mode!=Mode::finite&&mode!=Mode::protected_loop))
            return refuse("AH_WINDOWS_NATIVE_PROJECT_ADMISSION_REFUSED");
        try{
            const auto route=capture_route(chain);
            if(!route||!chain.review_transport_current(tap,input,cancel)||!route_current(chain,*route))
                return refuse("AH_WINDOWS_NATIVE_PROJECT_OWNER_REFUSED");
            const auto views=input->views();
            if(!views)return refuse("AH_WINDOWS_NATIVE_PROJECT_VIEWS_STALE");
            const auto exclusion=chain.hold_review_transport_exclusion(tap,input);
            if(!exclusion||!current(chain,tap,input,*route,exclusion,cancel))
                return refuse("AH_WINDOWS_NATIVE_PROJECT_EXCLUSION_REFUSED");
            const auto worker=probe(*route,*views,input,mode);
            if(!worker||worker.value()->transport!=route->parked)
                return refuse("AH_WINDOWS_NATIVE_PROJECT_PARKED_CHANGED");
            const auto observe=[&]{
                return route->service->probe_stopped_intervention_endpoint(
                    *worker.value(),views->with_intervention.format(),views->common_gain);
            };
            const auto before=observe();
            if(!current(chain,tap,input,*route,exclusion,cancel))
                return refuse("AH_WINDOWS_NATIVE_PROJECT_OWNER_CHANGED");
            const auto after=observe();
            // The final exact worker readback also detects an intervening
            // install and retirement with otherwise unchanged geometry.
            const auto final=probe(*route,*views,input,mode);
            if(!final||*final.value()!=*worker.value()||!route_identity(chain,*route)||
               !input->structurally_live()||!chain.fanout_.private_audition_readback_current(exclusion)||
               (cancel&&cancel->load(std::memory_order_acquire)))
                return refuse("AH_WINDOWS_NATIVE_PROJECT_FINAL_READBACK_CHANGED");
            if(!before||!after){
                if(!before&&!after&&*before.error()==*after.error())
                    return R::failure(*after.error());
                return refuse("AH_WINDOWS_NATIVE_PROJECT_ENDPOINT_CHANGED");
            }
            if(*before.value()!=*after.value()||after.value()->parked!=*final.value()||
               !after.value()->well_formed()||after.value()->common_gain!=views->common_gain)
                return refuse("AH_WINDOWS_NATIVE_PROJECT_ENDPOINT_CHANGED");
            if(after.value()->qualification_only)
                return refuse("AH_WINDOWS_NATIVE_PROJECT_LABORATORY_ONLY");
            return R::success(NativeEndpointReceipt{
                Receipt{input->binding(),mode,*final.value()},*after.value(),input,
                chain.review_transport_owner_lifetime()});
        }catch(...){return refuse("AH_WINDOWS_NATIVE_PROJECT_EXCEPTION");}
    }
private:
    friend class RpPrivateWindowsStoppedReview;
    using Service=platform::windows::WindowsAudioPlaybackService;
    struct Route final {
        QPointer<AuditionSourceSelector> selector;
        QPointer<PlaybackTransportViewModel> playback;
        Service* service;
        core::PlaybackSnapshot parked;
    };
    [[nodiscard]] static core::Result<Receipt> fail(const char* why){
        return core::Result<Receipt>::failure(core::Error{core::ErrorCode::InvalidState,why});
    }
    [[nodiscard]] static bool parked(const core::PlaybackSnapshot& s)noexcept{
        return s.state==core::PlaybackState::NO_SOURCE&&s.position.value()==0&&
            !s.duration&&!s.loop&&!s.audibleRealization.realizationId&&
            s.audibleRealization.phase==core::AudibleHandoffPhase::UNAVAILABLE;
    }
    [[nodiscard]] static bool service_current(const Route& route)noexcept{
        return route.playback&&route.service&&route.playback->thread()==QThread::currentThread()&&
            route.playback->service_.get()==route.service;
    }
    [[nodiscard]] static bool bind_stopped_readback(const Route& route,
        const std::shared_ptr<const void>& exclusion,std::uint64_t token){
        return bind_private_readback(route,exclusion,token,[route,token]{
            return service_current(route)&&
                bool(route.service->verify_stopped_intervention_owner(token));
        });
    }
    // Only the private adapter may bind a worker liveness check to an
    // exact exclusion. It must not be a policy or permission callback.
    [[nodiscard]] static bool bind_private_readback(const Route& route,
        const std::shared_ptr<const void>& exclusion,std::uint64_t token,
        std::function<bool()> readback){
        if(!service_current(route)||!exclusion||!token||
           route.playback->downstreamStoppedToken_||!readback||!readback())return false;
        route.playback->downstreamStoppedReadback_=std::move(readback);
        route.playback->downstreamStoppedExclusion_=exclusion;
        route.playback->downstreamStoppedToken_=token;
        return true;
    }
    static void unbind_stopped_readback(const Route& route,std::uint64_t token)noexcept{
        if(!service_current(route)||route.playback->downstreamStoppedToken_!=token)return;
        route.playback->downstreamStoppedReadback_={};
        route.playback->downstreamStoppedExclusion_.reset();
        route.playback->downstreamStoppedToken_=0;
    }
    [[nodiscard]] static bool exclusion_current(Chain& chain,const std::shared_ptr<const void>& exclusion)noexcept{
        return chain.owner()&&chain.fanout_.private_audition_readback_current(exclusion);
    }
    [[nodiscard]] static bool route_identity(Chain& chain,const Route& route)noexcept{
        return chain.owner()&&route.selector&&service_current(route)&&
            chain.selector_.data()==route.selector.data()&&
            route.selector->thread()==QThread::currentThread()&&
            route.playback->thread()==QThread::currentThread()&&
            route.selector->playback_==route.playback.data()&&
            !route.selector->active_target()&&!route.selector->private_transfer_audition_active()&&
            !route.playback->sourceDerivedActive_&&!route.playback->terminalGate_&&
            !route.playback->pairGate_&&route.playback->service_.get()==route.service;
    }
    [[nodiscard]] static bool route_current(Chain& chain,const Route& route){
        if(!route_identity(chain,route))return false;
        const auto snapshot=route.service->snapshot();
        return snapshot&&parked(*snapshot.value())&&*snapshot.value()==route.parked&&
            route_identity(chain,route);
    }
    [[nodiscard]] static std::optional<Route> capture_route(Chain& chain){
        if(!chain.owner()||!chain.selector_)return {};
        const auto selector=chain.selector_;
        QPointer<PlaybackTransportViewModel> playback=selector->playback_;
        if(!playback||playback->thread()!=QThread::currentThread())return {};
        auto* service=dynamic_cast<Service*>(playback->service_.get());
        if(!service)return {};
        Route route{selector,playback,service,{}};
        if(!route_identity(chain,route))return {};
        const auto snapshot=service->snapshot();
        if(!snapshot||!parked(*snapshot.value()))return {};
        route.parked=*snapshot.value();
        return route_identity(chain,route)?std::optional<Route>{route}:std::nullopt;
    }
    [[nodiscard]] static bool current(Chain& chain,const Chain::DownstreamTap& tap,
        const std::shared_ptr<const Input>& input,const Route& route,
        const std::shared_ptr<const void>& exclusion,const std::atomic<bool>* cancel)
    {
        return route_current(chain,route)&&chain.fanout_.private_audition_readback_current(exclusion)&&
            chain.review_transport_current(tap,input,cancel)&&
            chain.fanout_.private_audition_readback_current(exclusion)&&route_current(chain,route);
    }
    [[nodiscard]] static core::Result<WorkerReadback> probe(const Route& route,
        const RpPrivateReviewViews& views,const std::shared_ptr<const Input>& input,Mode mode)
    {
        const bool loop=mode==Mode::protected_loop;
        const auto crop=loop?std::optional<core::FrameRange>{input->binding().receipt.geometry.local}:std::nullopt;
        return route.service->preflight_intervention_pair(views.with_intervention,views.without_intervention,
            input,input,crop,core::AlternatingLoopClock::Arm::without_intervention,loop,views.common_gain,loop);
    }
};
}
