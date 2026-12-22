#pragma once
#include "rp_dc_reopen_job.hpp"
#include "rp_product_raw_session.hpp"
#include "offline_fp_context.hpp"
#include "offline_worker_priority.hpp"
#include <future>
#include <limits>

namespace rgsml::app::internal {
// Native nonpublishing asynchronous reopen preparation. Product owner
// must establish exclusive offline admission and provide live M18 epoch.
// Decode and repair are dependent; no speculative companion or nested pool.
class RpDcReopenCoordinator final {
public:
    using Job=RpDcReopenJob;
    using Recipe=Job::Recipe;
    using Ledger=offline::ResourceLedger;
    using Profile=offline::ProcessingProfile;
    enum class State {idle,running,ready,stale,refused,failed,discarding};
    explicit RpDcReopenCoordinator(RpProductRawSession& resources):resources_(resources){}
    RpDcReopenCoordinator(const RpDcReopenCoordinator&)=delete;
    RpDcReopenCoordinator& operator=(const RpDcReopenCoordinator&)=delete;
    ~RpDcReopenCoordinator(){
        if(cancel_)cancel_->store(true,std::memory_order_release);
        if(future_.valid())future_.wait();
    }
    [[nodiscard]] bool busy()const noexcept{return future_.valid();}
    [[nodiscard]] State state()const noexcept{return state_;}
    [[nodiscard]] std::uint64_t revision()const noexcept{return revision_;}
    [[nodiscard]] bool start(const Job& job,std::uint64_t liveOwnerEpoch,
        std::uint64_t chainRevision,bool mayStart,bool transportIdle,Profile profile,
        std::optional<Ledger::Sample> rawSample,Ledger::Clock::time_point rawNow,
        std::optional<Ledger::Sample> preparedSample,Ledger::Clock::time_point preparedNow,
        std::shared_ptr<const void> archiveOwner={})
    {
        if(!owner()||busy()||state_==State::ready)return false;
        clear();
        if(!liveOwnerEpoch||!mayStart||!transportIdle||!offline::valid_profile(profile)||
           revision_==(std::numeric_limits<std::uint64_t>::max)()){
            state_=State::refused;return false;
        }
        try{
            const auto context=offline::FloatingPointContext::capture();
            if(!context){state_=State::refused;return false;}
            auto pair=resources_.acquire_reopen_pair(job.raw_allocation_request(),
                job.prepared_allocation_request(),rawSample,rawNow,preparedSample,preparedNow);
            if(!pair){state_=State::refused;return false;}
            cancel_=std::make_shared<std::atomic<bool>>(false);
            future_=std::async(std::launch::async,
                [job,pair=std::move(*pair),chainRevision,context,profile,cancel=cancel_]() mutable
                    ->std::optional<Job::Staged>{
                    offline::ScopedWorkerPriority priority(profile);
                    offline::ScopedFloatingPointContext fp(*context);
                    if(!fp.active())return {};
                    auto staged=job.materialize(pair.raw,pair.prepared,chainRevision,cancel.get());
                    if(!staged||cancel->load(std::memory_order_acquire))return {};
                    return std::move(*staged.value());
                });
            archiveOwner_=std::move(archiveOwner);
            epoch_=liveOwnerEpoch;++revision_;state_=State::running;
            return true;
        }catch(...){clear();(void)resources_.collect();state_=State::failed;return false;}
    }
    void discard(){
        if(!owner())return;
        if(busy()){
            cancel_->store(true,std::memory_order_release);
            state_=State::discarding;return;
        }
        clear();(void)resources_.collect();state_=State::idle;
    }
    bool poll(std::uint64_t liveOwnerEpoch,bool transportIdle){
        if(!owner())return false;
        const auto previous=state_;
        const bool stale=liveOwnerEpoch!=epoch_;
        if(busy()&&(stale||!transportIdle)){
            cancel_->store(true,std::memory_order_release);
            state_=State::discarding;
        }
        if(busy()&&future_.wait_for(std::chrono::seconds{0})==std::future_status::ready){
            try{
                auto value=future_.get();
                if(state_==State::discarding){clear();state_=stale?State::stale:State::idle;}
                else if(!value){clear();state_=State::failed;}
                else{staged_=std::move(value);cancel_.reset();state_=State::ready;}
            }catch(...){clear();state_=State::failed;}
        }else if(!busy()&&state_==State::ready&&(stale||!transportIdle)){
            clear();state_=stale?State::stale:State::idle;
        }
        (void)resources_.collect();
        return state_!=previous;
    }
    [[nodiscard]] const Job::Staged* current(std::uint64_t liveOwnerEpoch,std::uint64_t revision,
        core::Uuid sourceId,const core::ResourceReference& resource,std::uint64_t prospectiveEpoch,
        const Recipe& recipe,const std::shared_ptr<const void>& archiveOwner={})const {
        if(!owner()||state_!=State::ready||epoch_!=liveOwnerEpoch||revision_!=revision||!staged_||
           archiveOwner_!=archiveOwner||
           !staged_->matches(sourceId,resource,prospectiveEpoch,recipe))return nullptr;
        return &*staged_;
    }
private:
    RpProductRawSession& resources_;
    const std::thread::id owner_=std::this_thread::get_id();
    std::uint64_t epoch_{},revision_{};
    State state_{State::idle};
    std::shared_ptr<const void> archiveOwner_;
    std::shared_ptr<std::atomic<bool>> cancel_;
    std::optional<Job::Staged> staged_;
    std::future<std::optional<Job::Staged>> future_;
    [[nodiscard]] bool owner()const noexcept{return std::this_thread::get_id()==owner_;}
    void clear()noexcept{staged_.reset();archiveOwner_.reset();cancel_.reset();epoch_=0;}
};
} // namespace rgsml::app::internal
