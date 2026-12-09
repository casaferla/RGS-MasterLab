#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace rgsml::app::internal {
// Bounded actual changed-frame coverage, not the requested repair scope.
// A long fragmented repair may exceed capacity. In that case the prefix
// is explicitly incomplete: presentation must not paint missing runs.
struct RpChangedRun final {
    std::int64_t begin{},end{}; // half-open native SOURCE frames
    friend bool operator==(const RpChangedRun&,const RpChangedRun&)=default;
};
class RpChangedCoverage final {
public:
    static constexpr std::size_t capacity=128;
    void append_changed(std::int64_t frame) noexcept {
        if(frame<0||frame==(std::numeric_limits<std::int64_t>::max)()||
           (count_&&frame<=last_)){
            complete_=false;return;
        }
        last_=frame;++count_;
        if(!complete_)return;
        if(size_&&runs_[size_-1].end==frame){
            runs_[size_-1].end=frame+1;return;
        }
        if(size_==capacity){complete_=false;return;}
        runs_[size_++]={frame,frame+1};
    }
    [[nodiscard]] std::uint64_t count()const noexcept{return count_;}
    [[nodiscard]] bool complete()const noexcept{return complete_;}
    [[nodiscard]] std::span<const RpChangedRun> runs()const noexcept {
        return {runs_.data(),size_};
    }
private:
    std::array<RpChangedRun,capacity> runs_{};
    std::size_t size_{};
    std::int64_t last_{};
    std::uint64_t count_{};
    bool complete_{true};
};
} // namespace rgsml::app::internal
