#pragma once
#include <cstdint>
#include "offline_processing_profile.hpp"
namespace rgsml::app::offline {
// Successful result only. Submitted tasks that fail or decline execution
// are not counted as completed companion work.
struct BatchReceipt final {
    std::uint32_t jobs{},submitted{},companion_completed{},inline_completed{};
    [[nodiscard]] bool reconciled()const noexcept {
        return jobs>0&&jobs<=max_offline_lanes&&submitted<jobs&&companion_completed<=submitted&&
            inline_completed<=jobs&&companion_completed+inline_completed==jobs;
    }
};
} // namespace rgsml::app::offline
