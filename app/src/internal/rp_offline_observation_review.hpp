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
    [[nodiscard]] std::size_t channels()const noexcept{return channels_;}
    [[nodiscard]] std::size_t frames()const noexcept{return frames_;}
    [[nodiscard]] std::uint64_t sample_rate_hz()const noexcept{return sampleRateHz_;}
    [[nodiscard]] static std::optional<RpOfflineObservationReview> build(
        const RpRestorationObservation& dc,const std::vector<analysis::DehumH1Observation>& hum,
        const RpRawShapeObservation& shape){
        RpOfflineObservationReview out;
        out.rows_.reserve(capacity);
        if(!out.add_dc(dc)||!out.add_hum(hum)||!out.add_shape(shape))return {};
        return out;
    }
private:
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
        sampleRateHz_=dc.scope().native_format.sample_rate().value();
        if(!sampleRateHz_)return false;
        return true;
    }
    [[nodiscard]] bool add_hum(const std::vector<analysis::DehumH1Observation>& hum){
        if(!channels_||rows_.size()!=channels_||hum.size()!=channels_)return false;
        for(std::size_t ch=0;ch<channels_;++ch){
            const auto& h=hum[ch];
            if(h.absolute_begin!=0U||!h.frame_count||h.frame_count>frames_||h.bins.size()!=2U)return false;
            for(const auto& b:h.bins){
                if(!std::isfinite(b.requested_hz)||!std::isfinite(b.measured_bin_hz)||
                   !std::isfinite(b.one_sided_psd)||b.one_sided_psd<0.)return false;
                rows_.push_back({Group::hum,ch,0U,h.frame_count,b.one_sided_psd,b.requested_hz,b.measured_bin_hz});
            }
        }
        return true;
    }
    [[nodiscard]] bool add_shape(const RpRawShapeObservation& shape){
        if(shape.channels!=channels_||shape.frames!=frames_||rows_.size()!=3U*channels_)return false;
        for(std::size_t ch=0;ch<channels_;++ch){
            const auto& list=shape.channel[ch].equal_runs;
            if(list.count>list.entries.size()||list.total<list.count)return false;
            omitted_[0]+=list.omitted();
            for(std::size_t i=0;i<list.count;++i){
                const auto& item=list.entries[i];
                if(item.begin>=frames_||item.length<2U||item.length>frames_-item.begin||
                   !std::isfinite(item.value)||item.value==0.)return false;
                rows_.push_back({Group::plateau,ch,item.begin,item.length,item.value});
            }
        }
        for(std::size_t ch=0;ch<channels_;++ch){
            const auto& list=shape.channel[ch].curvature_peaks;
            if(list.count>list.entries.size()||list.total<list.count)return false;
            omitted_[1]+=list.omitted();
            for(std::size_t i=0;i<list.count;++i){
                const auto& item=list.entries[i];
                if(item.frame==0U||item.frame>=frames_-1U||!std::isfinite(item.score)||
                   item.score<=0.||item.score>4.)return false;
                rows_.push_back({Group::impulse,ch,item.frame,1U,item.score});
            }
        }
        return rows_.size()<=capacity;
    }
public:
    [[nodiscard]] std::size_t omitted_impulses()const noexcept{return omitted_[1];}
    [[nodiscard]] std::size_t omitted_plateaus()const noexcept{return omitted_[0];}
    [[nodiscard]] bool choose(std::size_t index,Choice choice){
        if(index>=rows_.size()||rows_[index].choice==Choice::dismissed||
           choice==Choice::pending||rows_[index].choice==choice)return false;
        return edit([&](auto& next){next[index]=choice;});
    }
    [[nodiscard]] bool dismiss_group(Group group){
        return edit([&](auto& next){
            for(std::size_t i=0;i<rows_.size();++i)
                if(rows_[i].group==group)next[i]=Choice::dismissed;
        });
    }
    [[nodiscard]] std::size_t count_choice(Choice choice)const noexcept{
        std::size_t count=0;
        for(const auto& row:rows_)if(row.choice==choice)++count;
        return count;
    }
    [[nodiscard]] std::size_t count_group(Group group)const noexcept{
        std::size_t count=0;
        for(const auto& row:rows_)if(row.group==group)++count;
        return count;
    }
    [[nodiscard]] bool can_undo()const noexcept{return cursor_>0U;}
    [[nodiscard]] bool can_redo()const noexcept{return cursor_+1U<history_.size();}
    [[nodiscard]] bool undo()noexcept{
        if(!can_undo())return false;
        --cursor_;apply();return true;
    }
    [[nodiscard]] bool redo()noexcept{
        if(!can_redo())return false;
        ++cursor_;apply();return true;
    }
private:
    using Choices=std::array<Choice,capacity>;
    std::vector<Choices> history_{Choices{}};
    std::size_t cursor_{};
    static constexpr std::size_t history_capacity=32U;
    template<class Change> bool edit(Change change){
        auto next=history_[cursor_];
        change(next);
        if(next==history_[cursor_])return false;
        auto replacement=history_;
        replacement.resize(cursor_+1U);
        replacement.push_back(next);
        if(replacement.size()>history_capacity)replacement.erase(replacement.begin());
        history_.swap(replacement);
        cursor_=history_.size()-1U;
        apply();
        return true;
    }
    void apply()noexcept{
        for(std::size_t i=0;i<rows_.size();++i)rows_[i].choice=history_[cursor_][i];
    }
private:
    std::vector<Row> rows_;
    std::array<std::size_t,2> omitted_{};
    std::size_t channels_{},frames_{};
    std::uint64_t sampleRateHz_{};
};
}
