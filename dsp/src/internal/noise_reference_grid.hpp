#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace rgsml::dsp::internal {
// NK1/NK2 logical full-tap geometry. No FFT backend admission, profile
// authentication, default frame length, resource allocation or audio action.
class NoiseReferenceGrid final {
public:
    [[nodiscard]] static constexpr std::optional<NoiseReferenceGrid> create(
        std::int64_t tap_frames,std::int64_t window_frames) noexcept
    {
        if(tap_frames<1||window_frames<4||window_frames%4!=0)return {};
        const auto hop=window_frames/4;
        const auto last=(tap_frames-1)/hop;
        // Last canonical frame must have a representable exclusive end.
        if(last*hop>(std::numeric_limits<std::int64_t>::max)()-window_frames)return {};
        return NoiseReferenceGrid{tap_frames,window_frames,hop,last};
    }
    [[nodiscard]] constexpr std::int64_t hop()const noexcept{return hop_;}
    [[nodiscard]] constexpr std::int64_t first_index()const noexcept{return -3;}
    [[nodiscard]] constexpr std::int64_t last_index()const noexcept{return last_;}
    struct Frame final {
        std::int64_t start,end;
        std::int64_t read_begin,read_end;
    };
    [[nodiscard]] constexpr std::optional<Frame> frame(std::int64_t index)const noexcept
    {
        if(index<first_index()||index>last_)return {};
        const auto start=index*hop_;
        const auto end=start+window_;
        return Frame{start,end,std::max(std::int64_t{0},start),std::min(tap_,end)};
    }
    // A reference frame must be fully contained in the explicitly
    // declared support; no edge padding and no automatic selection.
    [[nodiscard]] constexpr bool profile_support_valid(
        std::int64_t begin,std::int64_t end,std::span<const std::int64_t> starts)const noexcept
    {
        if(begin<0||begin>=end||end>tap_||starts.empty())return false;
        auto prev=std::int64_t{-1};
        for(const auto start:starts){
            if(start<begin||start<=prev||start%hop_!=0||start>end||
               window_>end-start)return false;
            prev=start;
        }
        return true;
    }
private:
    constexpr NoiseReferenceGrid(std::int64_t tap,std::int64_t window,
        std::int64_t hop,std::int64_t last)noexcept:tap_(tap),window_(window),hop_(hop),last_(last){}
    std::int64_t tap_,window_,hop_,last_;
};
}
