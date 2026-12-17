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
    [[nodiscard]] bool add_dc(const RpRestorationObservation& dc){
        const auto count=dc.scope().native_format.channel_count();
        const auto n=dc.scope().source_range.end().value();
        if(count<1U||count>2U||n<=0||dc.scope().region!=dc.scope().source_range||
           dc.scope().source_range.begin().value()!=0||!rows_.empty())return false;
        for(std::size_t ch=0;ch<count;++ch){
            const auto v=dc.dc_mean_fs()[ch];
            if(!v||!std::isfinite(*v))return false;
            rows_.push_back({Group::dc,ch,0U,static_cast<std::size_t>(n),*v});
        }
        channels_=count;frames_=static_cast<std::size_t>(n);
        return true;
    }
private:
    std::vector<Row> rows_;
    std::size_t channels_{},frames_{};
};
}
