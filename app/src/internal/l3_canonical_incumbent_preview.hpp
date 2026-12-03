#pragma once
#include "l3_canonical_native_qualification.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>

namespace rgsml::app::l3_automatch::canonical {
// A read-only display snapshot, never a candidate/Apply receipt. All five
// coordinates belong to the same admitted graph; missing stays missing.
// The raw percentage can be negative, and can decrease when the actual
// search comparator accepts a better joint graph.
enum class PreviewPhase:std::uint8_t {seed,idir};
struct IncumbentPreviewSnapshot final {
    PreviewPhase phase{PreviewPhase::seed};
    std::array<std::optional<double>,5> percentages{}; // Total,T,D,S,L
    std::uint64_t revision{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
class IncumbentPreview final {
public:
    // Called only by the ordered search coordinator, after reduction or
    // acceptance of an entire same-center block. No companion publishes.
    void publish(const NativeDraftQualification& evidence,
        const m10_frozen::TargetCost& fixed,PreviewPhase phase) noexcept {
        try {
            if(!evidence.admissible_diagnostic())return;
            const auto prior=m10_frozen::balanced_native_target_loss(fixed,fixed);
            const auto candidate=m10_frozen::balanced_native_target_loss(fixed,evidence.target);
            if(!prior||!candidate||!(*candidate<*prior))return;
            const auto global=m08_frozen::report_requested_domains(evidence.proximity.domains);
            using C=m08_frozen::GlobalCompleteness;
            if(global.completeness==C::invalid_evidence||
               global.completeness==C::no_requested_domains)return;
            IncumbentPreviewSnapshot next;
            next.phase=phase;
            for(std::size_t d=0;d<4U;++d) {
                const auto& row=evidence.proximity.domains[d];
                if(row.requested&&row.proximity.comparable()&&std::isfinite(*row.proximity.raw))
                    next.percentages[d+1U]=100.0*(*row.proximity.raw);
            }
            if(global.completeness==C::complete&&global.conditional_comparable_proximity)
                next.percentages[0]=100.0*(*global.conditional_comparable_proximity);
            const std::lock_guard lock{mutex_};
            if(latest_&&latest_->phase==next.phase&&latest_->percentages==next.percentages)return;
            next.revision=latest_?latest_->revision+1U:1U;
            latest_=next;
        }catch(...){/* Display telemetry cannot fail a valid search. */}
    }
    [[nodiscard]] std::optional<IncumbentPreviewSnapshot> snapshot()const {
        const std::lock_guard lock{mutex_};
        return latest_;
    }
private:
    mutable std::mutex mutex_;
    std::optional<IncumbentPreviewSnapshot> latest_;
};
} // namespace rgsml::app::l3_automatch::canonical
