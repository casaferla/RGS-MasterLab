#pragma once
#include "l3_canonical_idir_policy.hpp"
#include "l3_canonical_attempt_observation.hpp"
#include "l3_canonical_slots.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include <algorithm>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {
struct IDIRAttempt final {
    Slot block;
    m10_frozen::ExactCacheBytes center_identity;
    m10_frozen::ExactCacheBytes trial_identity;
    bool measured{},admissible{},accepted{};
    std::optional<AttemptObservation> observation{};
    std::int64_t elapsed_us{};
    bool gain_coupled{};
    std::uint32_t pass_index{}; // zero based, assigned by the experiment
    bool m20_guided{}; // nonzero native spectral overlap used to order this pair
    bool m20_vector{}; // jointly varied tonal gain coordinates
};
struct IDIRLedger final {
    IDIRStop stop{IDIRStop::invalid_input};
    std::uint32_t passes{};
    std::vector<IDIRAttempt> attempts;
    std::optional<std::uint32_t> eligible_slot_mask;
    std::size_t coupled_blocks_proposed{},coupled_blocks_dispatched{};
    std::size_t joined_blocks{},joined_attempts{},companion_completed{},serial_fallbacks{};
    [[nodiscard]] std::size_t accepted_count()const noexcept {
        return static_cast<std::size_t>(std::count_if(attempts.begin(),attempts.end(),
            [](const auto& a){return a.accepted;}));
    }
    [[nodiscard]] bool reconciled()const {
        if(coupled_blocks_dispatched>coupled_blocks_proposed)return false;
        if(companion_completed>joined_attempts||joined_blocks>joined_attempts/2U||
           (stop!=IDIRStop::cancelled&&joined_attempts>attempts.size()))return false;
        if(eligible_slot_mask&&(*eligible_slot_mask==0U||(*eligible_slot_mask&~127U)))return false;
        if(eligible_slot_mask&&coupled_blocks_proposed&&!( *eligible_slot_mask&1U))return false;
        std::vector<m10_frozen::ExactCacheBytes> seen;
        std::uint32_t previous_pass=0U;
        for(const auto& a:attempts) {
            if(a.pass_index>1U||a.pass_index<previous_pass||
               (passes!=0U&&a.pass_index>=passes))return false;
            previous_pass=a.pass_index;
            const auto slot=slot_index(a.block);
            if(!slot||(eligible_slot_mask&&!( *eligible_slot_mask&(1U<<*slot))))return false;
            if(a.m20_vector&&(!a.m20_guided||a.block!=Slot::peq||a.pass_index!=0U))return false;
            if(a.m20_guided&&(a.gain_coupled||(a.block!=Slot::peq&&a.block!=Slot::dynamic_eq)))return false;
            if((a.gain_coupled&&(a.block==Slot::input_gain||a.block==Slot::p2))||a.elapsed_us<0||a.center_identity.empty()||a.trial_identity.empty()||a.center_identity==a.trial_identity||
               (a.admissible&&!a.measured)||(a.accepted&&!a.admissible)||
               std::find(seen.begin(),seen.end(),a.trial_identity)!=seen.end())return false;
            seen.push_back(a.trial_identity);
        }
        return true;
    }
};
} // namespace rgsml::app::l3_automatch::canonical
