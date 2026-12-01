#pragma once
#include "l3_canonical_idir_policy.hpp"
#include "l3_canonical_slots.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
struct IDIRAttempt final {
    Slot block;
    m10_frozen::ExactCacheBytes center_identity;
    m10_frozen::ExactCacheBytes trial_identity;
    bool measured{},admissible{},accepted{};
};
struct IDIRLedger final {
    IDIRStop stop{IDIRStop::invalid_input};
    std::uint32_t passes{};
    std::vector<IDIRAttempt> attempts;
    [[nodiscard]] std::size_t accepted_count()const noexcept {
        return static_cast<std::size_t>(std::count_if(attempts.begin(),attempts.end(),
            [](const auto& a){return a.accepted;}));
    }
    [[nodiscard]] bool reconciled()const noexcept {
        return std::all_of(attempts.begin(),attempts.end(),[](const auto& a){
            return !a.center_identity.empty()&&!a.trial_identity.empty()&&
                a.center_identity!=a.trial_identity&&(!a.admissible||a.measured)&&
                (!a.accepted||a.admissible);
        });
    }
};
} // namespace rgsml::app::l3_automatch::canonical
