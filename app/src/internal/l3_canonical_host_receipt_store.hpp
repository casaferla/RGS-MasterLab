#pragma once
#include <algorithm>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>
#include <utility>

namespace rgsml::app::l3_automatch::canonical {
// Per-invocation immutable receipts. This stores measured diagnostic
// evidence, not PCM. Capacity is bounded by the admitted trial budget.
// No strategy can insert receipts: only the host evaluator owns this store.
template<class Evidence>
class HostReceiptStore final {
public:
    using Receipt=std::shared_ptr<const Evidence>;
    explicit HostReceiptStore(std::size_t capacity):capacity_(capacity) {
        receipts_.reserve(capacity);
    }
    HostReceiptStore(const HostReceiptStore&)=delete;
    HostReceiptStore& operator=(const HostReceiptStore&)=delete;

    [[nodiscard]] Receipt retain(Evidence evidence) {
        auto receipt=std::make_shared<const Evidence>(std::move(evidence));
        std::lock_guard lock(mutex_);
        if(receipts_.size()>=capacity_)return {};
        receipts_.push_back(receipt);
        return receipt;
    }
    // Lookup after all workers join. Reject ambiguous identities rather
    // than resolve duplicates by nondeterministic worker completion order.
    template<class Match>
    [[nodiscard]] Receipt find_unique(Match&& match) const {
        std::lock_guard lock(mutex_);
        Receipt found;
        for(const auto& item:receipts_)if(match(*item)) {
            if(found)return {};
            found=item;
        }
        return found;
    }
    void clear() {
        std::lock_guard lock(mutex_);
        receipts_.clear();
    }
    [[nodiscard]] std::size_t size() const {
        std::lock_guard lock(mutex_);
        return receipts_.size();
    }
private:
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::vector<Receipt> receipts_;
};
} // namespace rgsml::app::l3_automatch::canonical
