#pragma once
#include "rp_raw_shape_observation.hpp"
#include "rp_restoration_record.hpp"
#include <rgsml/analysis/dehum_h1.hpp>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace rgsml::app::internal {
// Read-only diagnostic evidence, deliberately distinct from typed repair
// candidates in RpPrivateOfflineRoster. Never usable as a native grant.
enum class RpObservationGroup {dc,hum,plateau,impulse,noise,hiss};
enum class RpObservationChoice {pending,reviewed,deferred,dismissed};
struct RpObservationRow final {
    RpObservationGroup group;
    std::size_t channel,begin,length;
    double value,requested_hz{},measured_hz{};
    RpObservationChoice choice=RpObservationChoice::pending;
};
class RpOfflineObservationReview final {
public:
    using Group=RpObservationGroup;
    using Choice=RpObservationChoice;
    using Row=RpObservationRow;
    static constexpr std::size_t capacity=2U*(1U+2U+2U*rp_shape_shortlist_capacity);
    [[nodiscard]] const std::vector<Row>& rows()const noexcept{return rows_;}
private:
    std::vector<Row> rows_;
};
}
