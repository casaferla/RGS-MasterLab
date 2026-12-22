#pragma once
#include "l3_canonical_seed_stream.hpp"
#include "l3_canonical_attempt_observation.hpp"
#include "l3_native_residual_reconcile.hpp"
#include <chrono>

namespace rgsml::app::l3_automatch::canonical {
// Owner-side deterministic reduction shared by serial and batched screening.
// Worker completion order is never a tie-breaking input.
struct SeedScreenEntry final {
    std::size_t stream_index{};
    bool measured{},admissible{};
    std::optional<double> balanced_target;
    std::optional<AttemptObservation> observation{};
    std::int64_t elapsed_us{};
};
struct SeedScreenResult final {
    std::vector<SeedScreenEntry> trials;
    std::optional<std::size_t> winner;
    std::optional<NativeDraftQualification> evidence;
    bool cancelled{},budget_exhausted{};
    std::optional<std::int64_t> first_admissible_us;
    std::optional<std::int64_t> wall_elapsed_us;
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
inline void reduce_seed_observation(SeedScreenResult& out,const CandidateDraft& draft,
    const m10_frozen::TargetCost& fixed,SeedScreenEntry trial,
    std::optional<NativeDraftQualification> evidence,std::int64_t admitted_elapsed_us) {
    if(evidence&&evidence->candidate_identity==draft.candidate_identity&&!evidence->ticket.empty()) {
        trial.measured=evidence->target.valid_measured();
        trial.observation=summarize_attempt(*evidence);
        if(evidence->admissible_diagnostic()&&evidence->target.effective_coverage==fixed.effective_coverage&&
           reconcile_binding_residuals(evidence->residuals,evidence->target)) {
            trial.balanced_target=m10_frozen::balanced_native_target_loss(fixed,evidence->target);
            trial.admissible=trial.balanced_target.has_value();
            if(trial.admissible) {
                if(!out.first_admissible_us)out.first_admissible_us=admitted_elapsed_us;
                const auto best=out.evidence?m10_frozen::balanced_native_target_loss(fixed,out.evidence->target):std::nullopt;
                if(!best||*trial.balanced_target<*best) {
                    out.winner=trial.stream_index;out.evidence=std::move(evidence);
                }
            }
        }
    }
    out.trials.push_back(std::move(trial));
}
} // namespace rgsml::app::l3_automatch::canonical
