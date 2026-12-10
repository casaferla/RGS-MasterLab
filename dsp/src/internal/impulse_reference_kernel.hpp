#pragma once
#include "impulse_reference_geometry.hpp"
#include <atomic>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal {
// Explicit study configuration; no defaults, IDs, detector or permissions.
// matrix_element_cap bounds each dense matrix, not a ledger reservation.
struct ImpulseReferenceParameters final {
    std::int64_t order,min_training_rows,min_flank,max_record,max_component;
    double ridge_relative,rcond;
    std::size_t sweep_budget,matrix_element_cap;
    bool singleton_record;
};
[[nodiscard]] std::optional<std::vector<std::vector<double>>> impulse_reference_crop(
    std::span<const std::span<const double>> input,double fs,
    std::span<const ImpulseReferenceRecord> records,
    std::span<const ImpulseReferenceDomain> domains,
    std::span<const std::uint8_t> selected,ImpulseReferenceParameters params,
    std::int64_t crop_begin,std::int64_t crop_end,
    const std::atomic<bool>* cancellation=nullptr);
}
