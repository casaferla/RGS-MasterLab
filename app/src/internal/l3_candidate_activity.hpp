#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
namespace rgsml::app::l3_automatch {
inline constexpr std::array<std::string_view,7> candidate_activity_types{
    "rgsml.dsp.gain","rgsml.dsp.parametric-eq","rgsml.dsp.dynamic-eq",
    "rgsml.dsp.transient-shaper","rgsml.dsp.compressor","rgsml.dsp.stereo-ms",
    "rgsml.dsp.streaming-true-peak-limiter"};
[[nodiscard]] constexpr std::uint32_t candidate_activity_bit(std::string_view type) noexcept {
    for(std::size_t i=0;i<candidate_activity_types.size();++i)
        if(candidate_activity_types[i]==type)return std::uint32_t{1}<<i;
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
        for(std::size_t i=0;i<counts_.size();++i)
            if(counts_[i].load(std::memory_order_relaxed))out|=std::uint32_t{1}<<i;
        return out;
    }
    class Scope final {
    public:
        Scope(std::shared_ptr<CandidateActivity> owner,std::uint32_t bits) noexcept
            :owner_(std::move(owner)),bits_(bits) {
            if(owner_)for(std::size_t i=0;i<owner_->counts_.size();++i)
                if(bits_&(std::uint32_t{1}<<i))owner_->counts_[i].fetch_add(1U,std::memory_order_relaxed);
        }
        ~Scope() {
            if(owner_)for(std::size_t i=0;i<owner_->counts_.size();++i)
                if(bits_&(std::uint32_t{1}<<i))owner_->counts_[i].fetch_sub(1U,std::memory_order_relaxed);
        }
        Scope(const Scope&)=delete;
        Scope& operator=(const Scope&)=delete;
    private:
        std::shared_ptr<CandidateActivity> owner_;
        std::uint32_t bits_{};
    };
private:
    std::array<std::atomic<unsigned>,candidate_activity_types.size()+4U> counts_{};
};
} // namespace rgsml::app::l3_automatch
