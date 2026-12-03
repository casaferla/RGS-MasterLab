#pragma once
#include <atomic>
#include <cstddef>

namespace rgsml::app::l3_automatch::canonical {
// One invocation-scoped host counter. Failed native qualifications consume
// a slot as well. The independent final replay is reserved separately.
// Parallel callers share this atomic cap, not separate engine budgets.
class HostTrialBudget final {
public:
    explicit HostTrialBudget(std::size_t limit) noexcept:limit_(limit){}
    HostTrialBudget(const HostTrialBudget&)=delete;
    HostTrialBudget& operator=(const HostTrialBudget&)=delete;
    [[nodiscard]] bool try_claim() noexcept {
        auto count=issued_.load(std::memory_order_relaxed);
        while(count<limit_) {
            if(issued_.compare_exchange_weak(count,count+1U,std::memory_order_relaxed))return true;
        }
        denied_.store(true,std::memory_order_relaxed);
        return false;
    }
    [[nodiscard]] std::size_t issued()const noexcept{return issued_.load(std::memory_order_relaxed);}
    [[nodiscard]] bool denied()const noexcept{return denied_.load(std::memory_order_relaxed);}
private:
    const std::size_t limit_;
    std::atomic<std::size_t> issued_{0U};
    std::atomic<bool> denied_{false};
};
} // namespace rgsml::app::l3_automatch::canonical
