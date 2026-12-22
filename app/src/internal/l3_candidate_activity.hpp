#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
namespace rgsml::app::l3_automatch {
inline constexpr std::array<std::string_view,8> candidate_activity_types{
    "rgsml.dsp.gain","rgsml.dsp.parametric-eq","rgsml.dsp.dynamic-eq",
    "rgsml.dsp.transient-shaper","rgsml.dsp.compressor","rgsml.dsp.stereo-ms",
    "rgsml.dsp.streaming-true-peak-limiter","rgsml.dsp.multiband-eq"};
[[nodiscard]] constexpr std::uint32_t candidate_activity_bit(std::string_view type) noexcept {
    for(std::size_t i=0;i<candidate_activity_types.size();++i)
        if(candidate_activity_types[i]==type)return std::uint32_t{1}<<(i==7U?11U:i);
    return 0U;
}
// Domain bits are independent of module bits. M08 domain order is
// Tonal, Dynamics, Stereo, Loudness. The owner samples both together.
inline constexpr std::size_t candidate_domain_shift=7U;
inline constexpr std::uint32_t candidate_domain_mask=0xFU<<candidate_domain_shift;
[[nodiscard]] constexpr std::uint32_t candidate_domain_bit(std::size_t domain) noexcept {
    return domain<4U ? std::uint32_t{1}<<(candidate_domain_shift+domain) : 0U;
}
[[nodiscard]] constexpr std::uint32_t candidate_requested_domains(const std::array<bool,4>& requested) noexcept {
    std::uint32_t bits=0U;
    for(std::size_t i=0;i<requested.size();++i)if(requested[i])bits|=candidate_domain_bit(i);
    return bits;
}
// Display-only side channel, owned by a single search generation.
class CandidateActivity final {
public:
    [[nodiscard]] std::uint32_t mask() const noexcept {
        std::uint32_t out=0U;
        const auto snapshot=counts_.load(std::memory_order_relaxed);
        for(std::size_t i=0;i<bit_count;++i)
            if((snapshot>>(i*counter_width))&counter_mask)out|=std::uint32_t{1}<<i;
        return out;
    }
    class Scope final {
    public:
        Scope(std::shared_ptr<CandidateActivity> owner,std::uint32_t bits) noexcept
            :owner_(std::move(owner)) {
            for(std::size_t i=0;i<bit_count;++i)
                if(bits&(std::uint32_t{1}<<i))increment_|=std::uint64_t{1}<<(i*counter_width);
            if(owner_&&increment_)owner_->counts_.fetch_add(increment_,std::memory_order_relaxed);
        }
        ~Scope() {
            if(owner_&&increment_)owner_->counts_.fetch_sub(increment_,std::memory_order_relaxed);
        }
        Scope(const Scope&)=delete;
        Scope& operator=(const Scope&)=delete;
    private:
        std::shared_ptr<CandidateActivity> owner_;
        std::uint64_t increment_{};
    };
private:
    // At most two candidate lanes plus one global observation scope.
    // Five bits per role allow 31 overlapping scopes; the whole union
    // is published and sampled in one atomic operation, avoiding a
    // domain/DSP mismatch during scope entry or exit.
    static constexpr std::size_t bit_count=candidate_activity_types.size()+4U;
    static constexpr std::size_t counter_width=5U;
    static constexpr std::uint64_t counter_mask=(std::uint64_t{1}<<counter_width)-1U;
    static_assert(bit_count*counter_width<=64U);
    std::atomic<std::uint64_t> counts_{};
};
} // namespace rgsml::app::l3_automatch
