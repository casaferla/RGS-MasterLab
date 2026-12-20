#pragma once
#include "rp_raw_shape_observation.hpp"
#include "rp_restoration_record.hpp"
#include <rgsml/analysis/dehum_h1.hpp>
#include <array>
#include <utility>
#include <cstdint>
#include <limits>
#include <vector>

namespace rgsml::app::internal {
// Read-only diagnostic evidence, deliberately distinct from typed repair
// candidates in RpPrivateOfflineRoster. Never usable as a native grant.
enum class RpObservationGroup {dc,hum,plateau,impulse,noise,hiss,crackle};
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
    using HumWindow=std::vector<analysis::DehumH1Observation>;
    [[nodiscard]] const std::vector<HumWindow>& hum_windows()const noexcept{return humWindows_;}
    static constexpr std::size_t capacity=2U*(1U+2U+2U*rp_shape_shortlist_capacity+9U);
    [[nodiscard]] bool complete()const noexcept{return complete_;}
    [[nodiscard]] const std::vector<Row>& rows()const noexcept{return rows_;}
    [[nodiscard]] std::size_t channels()const noexcept{return channels_;}
    [[nodiscard]] std::size_t frames()const noexcept{return frames_;}
    [[nodiscard]] std::uint64_t sample_rate_hz()const noexcept{return sampleRateHz_;}
    [[nodiscard]] static std::optional<RpOfflineObservationReview> build(
        const RpRestorationObservation& dc,const std::vector<analysis::DehumH1Observation>& hum,
        const RpRawShapeObservation& shape,std::vector<HumWindow> laterHum={}){
        RpOfflineObservationReview out;
        out.rows_.reserve(capacity);
        if(!out.add_dc(dc)||!out.add_hum(hum)||!out.add_hum_windows(hum,std::move(laterHum))||
           !out.add_shape(shape))return {};
        out.complete_=true;
        return out;
    }
    // Partial read-only projection of completed RAW observations. It
    // cannot authorize decisions or a repair while H1 is being measured.
    [[nodiscard]] static std::optional<RpOfflineObservationReview> build_raw(
        const RpRestorationObservation& dc,const RpRawShapeObservation& shape,
        const HumWindow* firstMeasured=nullptr){
        RpOfflineObservationReview out;
        out.rows_.reserve(capacity);
        if(!out.add_dc(dc)||!out.add_shape(shape))return {};
        if(firstMeasured&&!out.add_partial_hum(*firstMeasured))return {};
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
    // Partial readback only: first completed window may be in the middle
    // of the track. Preserve its exact native coordinates; no review/export.
    [[nodiscard]] bool add_partial_hum(const HumWindow& hum){
        if(!channels_||hum.size()!=channels_||hum.empty())return false;
        const auto begin=hum.front().absolute_begin,support=hum.front().frame_count;
        if(!support||begin>frames_||support>frames_-begin)return false;
        for(std::size_t ch=0;ch<channels_;++ch){
            const auto& h=hum[ch];
            if(h.absolute_begin!=begin||h.frame_count!=support||
               h.sample_rate_hz!=static_cast<double>(sampleRateHz_)||
               !std::isfinite(h.bin_spacing_hz)||h.bin_spacing_hz<=0.||h.bins.size()!=2U)return false;
            for(const auto& b:h.bins){
                if(!std::isfinite(b.requested_hz)||!std::isfinite(b.measured_bin_hz)||
                   !std::isfinite(b.one_sided_psd)||b.one_sided_psd<0.)return false;
                rows_.push_back({Group::hum,ch,begin,support,b.one_sided_psd,b.requested_hz,b.measured_bin_hz});
            }
        }
        humWindows_.push_back(hum);
        return rows_.size()<=capacity;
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
    [[nodiscard]] bool add_hum_windows(const HumWindow& initial,std::vector<HumWindow> later){
        if(later.size()>2U||initial.size()!=channels_||initial.empty())return false;
        const auto support=initial.front().frame_count;
        std::size_t next=0;
        const auto valid=[&](const HumWindow& w){
            if(w.size()!=channels_||w.empty())return false;
            const auto begin=w.front().absolute_begin;
            if(begin<next||begin>frames_||support>frames_-begin)return false;
            for(std::size_t ch=0;ch<channels_;++ch){
                const auto& h=w[ch];
                if(h.absolute_begin!=begin||h.frame_count!=support||
                   h.sample_rate_hz!=static_cast<double>(sampleRateHz_)||
                   !std::isfinite(h.bin_spacing_hz)||h.bin_spacing_hz<=0.||h.bins.size()!=2U)return false;
                for(std::size_t bin=0;bin<2U;++bin){
                    const auto& value=h.bins[bin];
                    const auto& ref=initial[ch].bins[bin];
                    if(value.requested_hz!=ref.requested_hz||value.measured_bin_hz!=ref.measured_bin_hz||
                       !std::isfinite(value.one_sided_psd)||value.one_sided_psd<0.)return false;
                }
            }
            next=begin+support;return true;
        };
        if(!valid(initial))return false;
        humWindows_.reserve(1U+later.size());
        humWindows_.push_back(initial);
        for(auto& w:later){
            if(!valid(w))return false;
            humWindows_.push_back(std::move(w));
        }
        return true;
    }
    [[nodiscard]] bool add_shape(const RpRawShapeObservation& shape){
        if(shape.channels!=channels_||shape.frames!=frames_||(rows_.size()!=channels_&&rows_.size()!=3U*channels_))return false;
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
        for(std::size_t ch=0;ch<channels_;++ch){
            for(const auto& w:shape.channel[ch].spectral){
                if(!w.length)continue;
                if(w.begin>=frames_||w.length>frames_-w.begin)return false;
                const auto add=[&](Group group,const std::optional<double>& v){
                    if(!v)return true;
                    if(!std::isfinite(*v)||*v<0.||*v>1.)return false;
                    rows_.push_back({group,ch,w.begin,w.length,*v});
                    return true;
                };
                if(!add(Group::noise,w.flatness)||!add(Group::hiss,w.high_fraction)||!add(Group::crackle,w.curvature_outlier_density))return false;
            }
        }
        return rows_.size()<=capacity;
    }
public:
    [[nodiscard]] std::size_t omitted_impulses()const noexcept{return omitted_[1];}
    [[nodiscard]] std::size_t omitted_plateaus()const noexcept{return omitted_[0];}
    [[nodiscard]] bool choose(std::size_t index,Choice choice){
        if(!complete_||index>=rows_.size()||rows_[index].choice==Choice::dismissed||
           choice==Choice::pending||rows_[index].choice==choice)return false;
        return edit([&](auto& next){next[index]=choice;});
    }
    [[nodiscard]] bool dismiss_group(Group group){
        if(!complete_)return false;
        return edit([&](auto& next){
            for(std::size_t i=0;i<rows_.size();++i)
                if(rows_[i].group==group)next[i]=Choice::dismissed;
        });
    }
    // Restoring is a new revision-bound review decision, not a repair or PCM mutation.
    [[nodiscard]] bool restore(std::size_t index){
        if(!complete_||index>=rows_.size()||rows_[index].choice!=Choice::dismissed)return false;
        return edit([&](auto& next){next[index]=Choice::pending;});
    }
    [[nodiscard]] bool restore_all(){
        if(!complete_)return false;
        return edit([&](auto& next){for(std::size_t i=0;i<rows_.size();++i)
            if(next[i]==Choice::dismissed)next[i]=Choice::pending;});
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
    bool complete_{};
    std::vector<Row> rows_;
    std::vector<HumWindow> humWindows_;
    std::array<std::size_t,2> omitted_{};
    std::size_t channels_{},frames_{};
    std::uint64_t sampleRateHz_{};
};
}
