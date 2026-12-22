#pragma once
#include "offline_processing_profile.hpp"
#include <atomic>
#include <initializer_list>

namespace rgsml::app::offline {
// Application-owned live request. A profile is a preference, not a lane
// grant. The worker may snapshot it at the next safe batch boundary;
// changing it never mutates Project, DSP, numerical policy or active jobs.
class ProcessingProfileRequest final {
public:
    explicit ProcessingProfileRequest(ProcessingProfile initial=ProcessingProfile::automatic) noexcept
        :requested_(valid_profile(initial)?initial:ProcessingProfile::automatic){}
    ProcessingProfileRequest(const ProcessingProfileRequest&)=delete;
    ProcessingProfileRequest& operator=(const ProcessingProfileRequest&)=delete;
    [[nodiscard]] ProcessingProfile requested()const noexcept {
        return requested_.load(std::memory_order_acquire);
    }
    [[nodiscard]] bool restore(ProcessingProfile value)noexcept {
        if(!valid_profile(value))return false;
        requested_.store(value,std::memory_order_release);return true;
    }
    [[nodiscard]] bool toggle(ProcessingProfile pressed)noexcept {
        if(!valid_profile(pressed)||pressed==ProcessingProfile::automatic)return false;
        auto before=requested();
        while(!requested_.compare_exchange_weak(before,toggle_profile(before,pressed),
                std::memory_order_acq_rel,std::memory_order_acquire)){}
        return true;
    }
private:
    std::atomic<ProcessingProfile> requested_;
};
[[nodiscard]] constexpr std::string_view profile_storage_key(ProcessingProfile value)noexcept {
    switch(value){
    case ProcessingProfile::automatic:return "auto";
    case ProcessingProfile::background:return "background";
    case ProcessingProfile::balanced:return "balanced";
    case ProcessingProfile::high_performance:return "high-performance";
    }
    return {};
}
[[nodiscard]] constexpr std::optional<ProcessingProfile> profile_from_storage(std::string_view value)noexcept {
    for(const auto profile:{ProcessingProfile::automatic,ProcessingProfile::background,
            ProcessingProfile::balanced,ProcessingProfile::high_performance})
        if(profile_storage_key(profile)==value)return profile;
    return {};
}
} // namespace rgsml::app::offline
