#pragma once
#include "rp_pcm_phase_admission.hpp"
#include <atomic>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

namespace rgsml::app::internal {

// Destruction notification only. Never call ResourceLedger on a worker or
// audio thread. An owner must retain this marker through actual allocation
// and destruction, not merely through selector publication.
class RpPcmAllocationLease final {
public:
    explicit RpPcmAllocationLease(std::shared_ptr<std::atomic<bool>> done) noexcept
        : done_(std::move(done)) {}
    RpPcmAllocationLease(const RpPcmAllocationLease&)=delete;
    RpPcmAllocationLease& operator=(const RpPcmAllocationLease&)=delete;
    ~RpPcmAllocationLease(){done_->store(true,std::memory_order_release);}
private:
    std::shared_ptr<std::atomic<bool>> done_;
};

using RpPcmLease=std::shared_ptr<const RpPcmAllocationLease>;

// A caller-supplied owner ledger must outlive the tracker and its records.
// The coordinator must collect before tearing down the ledger; dropping a
// tracker is NOT proof that any outstanding PCM has been destroyed.
class RpPcmLifetimeTracker final {
public:
    using Ledger=offline::ResourceLedger;
    explicit RpPcmLifetimeTracker(Ledger& ledger) noexcept
        : ledger_(ledger),owner_(std::this_thread::get_id()){}
    RpPcmLifetimeTracker(const RpPcmLifetimeTracker&)=delete;
    RpPcmLifetimeTracker& operator=(const RpPcmLifetimeTracker&)=delete;

    // Consume a reserved ticket before entering the allocation scope.
    // On failure, abandon only the still-reserved ticket. On success
    // keep the live charge until the last allocation marker is destroyed.
    [[nodiscard]] RpPcmLease adopt(const RpPcmPhaseReservation& reservation,
        Ledger::Clock::time_point now)
    {
        return adopt_ticket(reservation.ticket,now);
    }
    // Same lifetime mechanism for explicitly reserved non-PCM diagnostic
    // scratch. Ticket must originate from this exact owner ledger.
    [[nodiscard]] RpPcmLease adopt_ticket(Ledger::Ticket ticket,Ledger::Clock::time_point now)
    {
        if(std::this_thread::get_id()!=owner_)return {};
        try {
            auto done=std::make_shared<std::atomic<bool>>(false);
            auto lease=std::make_shared<const RpPcmAllocationLease>(done);
            records_.push_back(Record{ticket,std::move(done),false});
            if(!ledger_.materialize(ticket,now)){
                records_.pop_back();
                (void)ledger_.abandon(ticket);
                return {};
            }
            return lease;
        }catch(...){
            (void)ledger_.abandon(ticket);
            return {};
        }
    }

    // Only the owner writes the ledger. A worker may release the last
    // shared PCM owner; its notification is consumed at the next owner
    // collection. No timeout, weak_ptr expiry or selector reset is used
    // as a substitute for completed destruction.
    [[nodiscard]] std::size_t collect() noexcept {
        if(std::this_thread::get_id()!=owner_)return 0;
        std::size_t released=0;
        auto it=records_.begin();
        while(it!=records_.end()){
            if(!it->done->load(std::memory_order_acquire)){++it;continue;}
            if(!it->retired)it->retired=ledger_.retire(it->ticket);
            if(!it->retired||!ledger_.release_destroyed(it->ticket)){++it;continue;}
            it=records_.erase(it);
            ++released;
        }
        return released;
    }
private:
    struct Record {
        Ledger::Ticket ticket;
        std::shared_ptr<const std::atomic<bool>> done;
        bool retired;
    };
    Ledger& ledger_;
    const std::thread::id owner_;
    std::vector<Record> records_;
};

// Payload is destroyed BEFORE lease, by C++ reverse member destruction.
// An aliasing shared_ptr preserves the original typed immutable PCM API.
// Multiple buffers may share a phase lease; the last real owner releases
// it. Caller must keep the original lease through all temporary allocations
// and ensure no PCM escapes without its associated marker.
template<class T>
[[nodiscard]] std::shared_ptr<const T> attach_rp_pcm_lease(T&& value,
    const RpPcmLease& lease)
{
    if(!lease)return {};
    struct Holder final {
        RpPcmLease allocation;
        T payload;
        Holder(const RpPcmLease& l,T&& v):allocation(l),payload(std::move(v)){}
    };
    auto held=std::make_shared<const Holder>(lease,std::move(value));
    return std::shared_ptr<const T>{held,&held->payload};
}

} // namespace rgsml::app::internal
