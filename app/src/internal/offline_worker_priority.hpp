#pragma once
#include "offline_processing_profile.hpp"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace rgsml::app::offline {
// Only use inside a dedicated offline worker. Never change process class,
// GUI owner, device or audio thread priority. No priority change on AUTO
// until an explicit effective profile is supplied by the coordinator.
class ScopedWorkerPriority final {
public:
    explicit ScopedWorkerPriority(ProcessingProfile effective) noexcept {
#if defined(_WIN32)
        int desired=THREAD_PRIORITY_NORMAL;
        switch(effective){
        case ProcessingProfile::background: desired=THREAD_PRIORITY_BELOW_NORMAL;break;
        case ProcessingProfile::balanced:break;
        case ProcessingProfile::high_performance:desired=THREAD_PRIORITY_ABOVE_NORMAL;break;
        default:return;
        }
        old_=GetThreadPriority(GetCurrentThread());
        if(old_==THREAD_PRIORITY_ERROR_RETURN)return;
        active_=SetThreadPriority(GetCurrentThread(),desired)!=0;
#else
        (void)effective;
#endif
    }
    ~ScopedWorkerPriority(){
#if defined(_WIN32)
        if(active_)(void)SetThreadPriority(GetCurrentThread(),old_);
#endif
    }
    ScopedWorkerPriority(const ScopedWorkerPriority&)=delete;
    ScopedWorkerPriority& operator=(const ScopedWorkerPriority&)=delete;
    [[nodiscard]] bool active()const noexcept{return active_;}
private:
#if defined(_WIN32)
    int old_{THREAD_PRIORITY_ERROR_RETURN};
#endif
    bool active_{};
};
} // namespace rgsml::app::offline
