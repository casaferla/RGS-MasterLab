#pragma once
#include "rp_ordinary_project_commit.hpp"
#include <chrono>
#include <future>
#include <thread>

namespace rgsml::app::internal {

// Owner-thread coordinator for the qualified single-DC review path.
// No QML or automatic repair authority. Product must reserve exclusive
// offline admission and provide live transport/terminal/analysis consent.
class RpDcReviewCoordinator final {
public:
    using Candidate=RpDcReviewCandidate;
    using History=ah_insight::ReviewHistory;
    using Projection=ah_insight::Projection;
    using Ledger=offline::ResourceLedger;
    enum class State { idle,running,ready,applied,stale,refused,failed,discarding };
    RpDcReviewCoordinator(ProjectSessionViewModel& project,Candidate::Selector& selector,
        const SourceSelectionViewModel& source,const Candidate::Fanout& fanout,
        RpProductRawSession& resources,Projection& projection,History& history,
        Candidate::ContinuationPtr continuation={})
        :project_(project),selector_(selector),source_(source),fanout_(fanout),
         resources_(resources),projection_(projection),history_(history),
         continuation_(std::move(continuation)) {}
    RpDcReviewCoordinator(const RpDcReviewCoordinator&)=delete;
    RpDcReviewCoordinator& operator=(const RpDcReviewCoordinator&)=delete;
    ~RpDcReviewCoordinator(){
        if(control_)control_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] bool busy()const noexcept{return future_.valid()||committing_;}
    [[nodiscard]] bool has_continuation()const noexcept{return bool(continuation_);}
    [[nodiscard]] bool start(const History::Plan& plan,const Candidate::Receipt* initial,
        core::FrameCount block,bool explicitChoice,bool mayStart,bool transportIdle,
        offline::ProcessingProfile profile,std::optional<Ledger::Sample> sample,
        Ledger::Clock::time_point now)
    {
        if(!owner()||busy()||state_==State::ready)return false;
        clear();
        if(!explicitChoice||!mayStart||!transportIdle||!offline::valid_profile(profile)||
           !sample||!sample->audio_healthy||!history_.owns_projection(projection_)||
           !history_.current()||(continuation_&&initial)||(!continuation_&&!initial)){
            state_=State::refused;return false;
        }
        try {
            // Validate the entire decision before allocating PCM. The
            // actual commit independently revalidates and prepares history.
            if(plan.changes.size()!=1 ||
               plan.sequence==(std::numeric_limits<ah_insight::Id>::max)()){
                state_=State::refused;return false;
            }
            const auto entry=projection_.review_entry(plan.owner,plan.changes.front().instance);
            if(!entry){state_=State::refused;return false;}
            auto event=entry->event;
            event.sequence=plan.sequence+1;
            event.stage=plan.changes.front().retained_after
                ?ah_insight::Stage::review_restore_committed:ah_insight::Stage::review_veto_committed;
            if(!history_.prepare_acknowledgement(plan,{event})){
                state_=State::refused;return false;
            }
            auto captured=continuation_
                ?Candidate::capture_next(*continuation_,selector_,source_,fanout_,projection_,history_,plan,true)
                :Candidate::capture(*initial,selector_,source_,fanout_,projection_,plan,true);
            const auto context=offline::FloatingPointContext::capture();
            if(!captured||!context){state_=State::refused;return false;}
            auto lease=resources_.acquire_dc_repair(captured->allocation_request(),false,sample,now);
            if(!lease){state_=State::refused;return false;}
            candidate_=std::move(captured);
            control_=std::make_shared<std::atomic<bool>>(false);
            future_=std::async(std::launch::async,
                [copy=*candidate_,lease=std::move(lease),control=control_,context,block,profile]() mutable
                ->std::optional<Candidate::Materialization>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active()||control->load(std::memory_order_acquire))return {};
                    auto result=copy.materialize(lease,block,control.get());
                    if(!result||control->load(std::memory_order_acquire))return {};
                    return std::move(*result.value());
                });
            state_=State::running;return true;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){
        if(!owner()||committing_)return;
        if(future_.valid()){
            control_->store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear();(void)resources_.collect();state_=State::idle;
    }
    bool poll(bool ownerAllows,bool transportIdle){
        if(!owner()||committing_)return false;
        const auto previous=state_;
        if(future_.valid()&&(!ownerAllows||!transportIdle)){
            control_->store(true,std::memory_order_release);state_=State::discarding;
        }
        if(future_.valid()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto result=future_.get();
                if(state_==State::discarding){clear();state_=State::idle;}
                else if(!result){clear();state_=State::failed;}
                else if(!candidate_||!candidate_->current(selector_,source_,fanout_,projection_,*result,
                    ownerAllows&&transportIdle)){clear();state_=State::stale;}
                else{completed_=std::move(result);state_=State::ready;}
            }catch(...){clear();state_=State::failed;}
        }else if(state_==State::ready&&!current(ownerAllows,transportIdle)){
            clear();state_=State::stale;
        }
        (void)resources_.collect();
        return previous!=state_;
    }
    [[nodiscard]] bool current(bool ownerAllows,bool transportIdle)const{
        return owner()&&!committing_&&ownerAllows&&transportIdle&&
            state_==State::ready&&candidate_&&completed_&&history_.current()&&
            candidate_->current(selector_,source_,fanout_,projection_,*completed_,true);
    }
    [[nodiscard]] std::optional<Candidate::AuditionPair> audition_pair(
        bool explicitChoice,bool ownerAllows,bool transportIdle)const{
        if(!explicitChoice||!current(ownerAllows,transportIdle))return {};
        return candidate_->audition_pair(selector_,source_,fanout_,projection_,history_,
            *completed_,true,true);
    }
    [[nodiscard]] bool audition_pair_current(const Candidate::AuditionPair& pair,
        bool ownerAllows,bool transportIdle)const{
        return current(ownerAllows,transportIdle)&&candidate_->audition_pair_current(
            selector_,source_,fanout_,projection_,history_,*completed_,pair,true);
    }
    [[nodiscard]] core::Status commit(bool explicitChoice,bool ownerAllows,bool transportIdle){
        const auto fail=[](const char* reason){return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,reason});};
        if(!explicitChoice||!current(ownerAllows,transportIdle))return fail("AH_DC_COORDINATOR_COMMIT_REFUSED");
        struct Scope final{bool& flag;explicit Scope(bool& f):flag(f){flag=true;}~Scope(){flag=false;}}
            scope{committing_};
        try{
            const auto result=RpOrdinaryProjectCommit::commit_dc_review(project_,selector_,source_,fanout_,
                *candidate_,*completed_,projection_,history_,true,&continuation_);
            clear();(void)resources_.collect();
            state_=result?State::applied:State::failed;
            return result;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;
            return fail("AH_DC_COORDINATOR_COMMIT_FAILED");}
    }
private:
    [[nodiscard]] bool owner()const noexcept{
        return QThread::currentThread()==owner_&&project_.thread()==owner_&&
            selector_.thread()==owner_&&source_.thread()==owner_;
    }
    void clear()noexcept{completed_.reset();candidate_.reset();control_.reset();}
    ProjectSessionViewModel& project_;
    Candidate::Selector& selector_;
    const SourceSelectionViewModel& source_;
    const Candidate::Fanout& fanout_;
    RpProductRawSession& resources_;
    Projection& projection_;
    History& history_;
    Candidate::ContinuationPtr continuation_;
    const QThread* owner_=QThread::currentThread();
    State state_{State::idle};
    bool committing_{};
    std::optional<Candidate> candidate_;
    std::optional<Candidate::Materialization> completed_;
    std::shared_ptr<std::atomic<bool>> control_;
    std::future<std::optional<Candidate::Materialization>> future_;
};

} // namespace rgsml::app::internal
