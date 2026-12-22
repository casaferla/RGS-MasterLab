#pragma once
// Serial optional PCM cache owner. The reservation covers a conservative
// three-PCM envelope (construction + retained snapshot), not a complete
// bound for DSP scratch, metadata, or total process memory. Retain the
// envelope until the snapshot is destroyed; cold execution remains legal.
#include "offline_resource_sample.hpp"
#include "l3_m10_p2_memory_budget.hpp"
#include <new>
namespace rgsml::app::l3_automatch::m10_p2_memory {
class SerialPrefixResource final {
public:
    using Ledger=offline::ResourceLedger;
    SerialPrefixResource(){(void)ledger_.begin(1);}
    [[nodiscard]] std::optional<OwnerReservedPrefixBudget> acquire(
        std::size_t pcm_bytes,const offline::MemoryHeadroom& m,Ledger::Clock::time_point now) {
        if(ticket_||!pcm_bytes||pcm_bytes>budget_from_available_ram(m.available_ram)||
           pcm_bytes>std::numeric_limits<Ledger::Bytes>::max()/3)return {};
        // No new concurrent audio work here; actual playback-health
        // sampling is a separate prerequisite for parallel admission.
        const auto sample=offline::make_resource_sample(m,now,true);
        if(!sample||!ledger_.sample(*sample,now))return {};
        const auto envelope=static_cast<Ledger::Bytes>(pcm_bytes)*3;
        try {
            auto t=ledger_.reserve({envelope,envelope},now);
            if(!t)return {};
            if(!ledger_.materialize(*t,now)){(void)ledger_.abandon(*t);return {};}
            ticket_=std::move(t);
            return OwnerReservedPrefixBudget{pcm_bytes};
        }catch(const std::bad_alloc&){return {};}
    }
    [[nodiscard]] std::optional<OwnerReservedPrefixBudget> acquire_current(std::size_t pcm_bytes) {
        const auto m=offline::current_memory_headroom();
        return m?acquire(pcm_bytes,*m,Ledger::Clock::now()):std::nullopt;
    }
    void release_after_destruction() noexcept {
        if(!ticket_)return;
        if(ledger_.retire(*ticket_)&&ledger_.release_destroyed(*ticket_))ticket_.reset();
    }
    [[nodiscard]] Ledger::Envelope charged()const noexcept{return ledger_.charged();}
private:
    Ledger ledger_;
    std::optional<Ledger::Ticket> ticket_;
};
} // namespace rgsml::app::l3_automatch::m10_p2_memory
