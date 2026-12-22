#pragma once
#include "offline_resource_ledger.hpp"
#include <new>
namespace rgsml::app::offline {
// An owner-side grant is not a second resource ledger. Results may retain
// PCM after jobs join, so release must be an explicit lifetime assertion.
// Destruction does NOT silently release a live ticket.
class BatchAdmission final {
public:
    explicit BatchAdmission(ResourceLedger& ledger) noexcept:ledger_(ledger){}
    BatchAdmission(const BatchAdmission&)=delete;
    BatchAdmission& operator=(const BatchAdmission&)=delete;
    [[nodiscard]] bool reserve(ResourceLedger::Envelope per_lane,std::uint32_t lanes,
        ResourceLedger::Clock::time_point now) {
        if(ticket_)return false;
        try{ticket_=ledger_.reserve_lanes(per_lane,lanes,now);}
        catch(const std::bad_alloc&){return false;}
        if(!ticket_)return false;
        lanes_=lanes;state_=ResourceLedger::State::reserved;return true;
    }
    [[nodiscard]] bool materialize(ResourceLedger::Clock::time_point now) noexcept {
        if(!ticket_||state_!=ResourceLedger::State::reserved||
            !ledger_.materialize(*ticket_,now))return false;
        state_=ResourceLedger::State::live;return true;
    }
    [[nodiscard]] bool abandon() noexcept {
        if(!ticket_||state_!=ResourceLedger::State::reserved||!ledger_.abandon(*ticket_))return false;
        clear();return true;
    }
    [[nodiscard]] bool retire() noexcept {
        if(!ticket_||state_!=ResourceLedger::State::live||!ledger_.retire(*ticket_))return false;
        state_=ResourceLedger::State::retiring;return true;
    }
    [[nodiscard]] bool release_destroyed() noexcept {
        if(!ticket_||state_!=ResourceLedger::State::retiring||!ledger_.release_destroyed(*ticket_))return false;
        clear();return true;
    }
    [[nodiscard]] std::uint32_t lanes() const noexcept {return lanes_;}
private:
    void clear() noexcept {ticket_.reset();lanes_=0;}
    ResourceLedger& ledger_;
    std::optional<ResourceLedger::Ticket> ticket_;
    ResourceLedger::State state_{ResourceLedger::State::reserved};
    std::uint32_t lanes_{};
};
} // namespace rgsml::app::offline
