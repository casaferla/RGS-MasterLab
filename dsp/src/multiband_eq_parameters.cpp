#include <rgsml/dsp/multiband_eq_parameters.hpp>
#include <rgsml/core/error.hpp>
#include <set>
#include <utility>

namespace rgsml::dsp {
MultiBandEqParameters::MultiBandEqParameters(std::vector<EqBandParameters> bands) noexcept
    : bands_(std::move(bands)) {}

core::Result<MultiBandEqParameters> MultiBandEqParameters::create(
    std::vector<EqBandParameters> bands) {
    using R=core::Result<MultiBandEqParameters>;
    if(bands.empty()||bands.size()>maximum_bands)
        return R::failure(core::Error{core::ErrorCode::OutOfRange,
            "MBEQ requires between 1 and 32 ordered bands.",
            {{"category","INVALID_BAND_COUNT"}}});
    std::set<core::Uuid> ids;
    for(const auto& band:bands){
        if(band.band_id().is_nil()||!ids.insert(band.band_id()).second)
            return R::failure(core::Error{core::ErrorCode::InvalidArgument,
                "MBEQ band IDs must be non-nil and unique.",
                {{"category","INVALID_BAND_ID"}}});
    }
    return R::success(MultiBandEqParameters{std::move(bands)});
}

const std::vector<EqBandParameters>& MultiBandEqParameters::bands() const noexcept {
    return bands_;
}
} // namespace rgsml::dsp
