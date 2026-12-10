#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp {

// H10 D1-D3 geometric research helper only. Index positions are local
// to this input span, NEVER persistent IDs or selection authorization.
// The caller must separately authenticate full carrier, tap, coverage,
// bounds, provenance, detector and currentness before executable use.
enum class DeclipH10Polarity {positive,negative};
struct DeclipH10Region final {
    std::size_t channel;
    std::int64_t begin,end;
    DeclipH10Polarity polarity;
};

struct DeclipH10Context final {
    std::int64_t dependency_begin,dependency_end;
    std::int64_t left_begin,right_end;
};

class DeclipH10GeometryIndex final {
public:
    [[nodiscard]] static std::optional<DeclipH10GeometryIndex> build(
        std::int64_t frames,std::size_t channels,std::span<const DeclipH10Region> records)
    {
        if(frames<=0||channels<1||channels>2)return {};
        DeclipH10GeometryIndex result{frames,channels};
        for(const auto& r:records){
            if(r.channel>=channels||r.begin<0||r.begin>=r.end||r.end>frames||
               (r.polarity!=DeclipH10Polarity::positive&&r.polarity!=DeclipH10Polarity::negative))return {};
            result.regions_.push_back(r);
        }
        // Derived copy: never mutate diagnostic carrier or merge regions.
        std::sort(result.regions_.begin(),result.regions_.end(),[](const auto& a,const auto& b){
            return a.channel!=b.channel?a.channel<b.channel:a.begin<b.begin;
        });
        for(std::size_t i=1;i<result.regions_.size();++i){
            const auto& a=result.regions_[i-1];
            const auto& b=result.regions_[i];
            if(a.channel==b.channel&&a.end>b.begin)return {};
        }
        return result;
    }

    [[nodiscard]] const std::vector<DeclipH10Region>& regions()const noexcept{return regions_;}

    // Test-only ordinal into the derived immutable geometry. The adjacent
    // disjoint same-channel regions are sufficient to truncate contiguous
    // flanks; other-channel regions never block. No reads or writes of PCM.
    [[nodiscard]] std::optional<DeclipH10Context> context(
        std::size_t ordinal,std::int64_t cap)const noexcept
    {
        if(ordinal>=regions_.size()||cap<0)return {};
        const auto& r=regions_[ordinal];
        const auto begin=r.begin-std::min(r.begin,cap);
        const auto end=r.end+std::min(frames_-r.end,cap);
        auto left=begin,right=end;
        if(ordinal>0&&regions_[ordinal-1].channel==r.channel)
            left=std::max(left,regions_[ordinal-1].end);
        if(ordinal+1<regions_.size()&&regions_[ordinal+1].channel==r.channel)
            right=std::min(right,regions_[ordinal+1].begin);
        return DeclipH10Context{begin,end,left,right};
    }
private:
    explicit DeclipH10GeometryIndex(std::int64_t frames,std::size_t) noexcept:frames_(frames){}
    std::int64_t frames_;
    std::vector<DeclipH10Region> regions_;
};
} // namespace rgsml::dsp
