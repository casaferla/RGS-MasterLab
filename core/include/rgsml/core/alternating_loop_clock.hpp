#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>

namespace rgsml::core {

// Fixed-loop, output-frame-domain schedule for a future paired PCM source.
// Both arms must have independently verified identical output geometry.
// No playback ownership, QTimer, transport mutation or real-time allocation.
// A seek, loop edit, mode change or new queue epoch requires a fresh schedule.
class AlternatingLoopClock final {
public:
    using Frame=std::uint64_t;
    enum class Arm { without_intervention, with_intervention };
    struct Block {
        Frame first;
        Frame count;
        Frame traversal;
        Arm arm;
    };
    [[nodiscard]] static std::optional<AlternatingLoopClock> create(
        Frame begin,Frame end,Frame first,Arm initial,bool automatic) noexcept {
        if(begin>=end||first<begin||first>=end||
           (initial!=Arm::without_intervention&&initial!=Arm::with_intervention))
            return {};
        return AlternatingLoopClock{begin,end,first,initial,automatic,true};
    }
    // Finite manual traversal. The same consumed-watermark arithmetic
    // is reused, but the end is EOF, not an implicit full-track loop.
    [[nodiscard]] static std::optional<AlternatingLoopClock> create_linear(
        Frame begin,Frame end,Frame first,Arm arm) noexcept {
        if(begin>=end||first<begin||first>=end||
           (arm!=Arm::without_intervention&&arm!=Arm::with_intervention))return {};
        return AlternatingLoopClock{begin,end,first,arm,false,false};
    }
    // elapsed is the generated timeline cursor relative to this queue epoch,
    // NOT a SOURCE cursor, wall clock or GUI poll count. Never cross a wrap.
    [[nodiscard]] std::optional<Block> block(Frame elapsed,Frame maximum)const noexcept {
        if(!maximum)return {};
        const auto initialRemaining=end_-first_;
        Frame position,traversal;
        if(elapsed<initialRemaining){position=first_+elapsed;traversal=0;}
        else {
            if(!wrap_)return {};
            const auto length=end_-begin_;
            const auto after=elapsed-initialRemaining;
            position=begin_+after%length;
            traversal=1+after/length;
        }
        const auto arm=automatic_&&(traversal%2)!=0
            ?(initial_==Arm::with_intervention?Arm::without_intervention:Arm::with_intervention)
            :initial_;
        return Block{position,std::min(maximum,end_-position),traversal,arm};
    }
    // Display the LAST consumed frame, not the next queued arm. Caller must
    // prove the exact queue epoch, watermark and absence of an unproven gap.
    // Zero consumed frames is not yet evidence that either arm is audible.
    [[nodiscard]] std::optional<Arm> last_consumed_arm(
        Frame consumed,Frame generated,bool proven)const noexcept {
        if(!proven||consumed==0||consumed>generated)return {};
        const auto value=block(consumed-1,1);
        return value?std::optional<Arm>{value->arm}:std::nullopt;
    }
private:
    AlternatingLoopClock(Frame begin,Frame end,Frame first,Arm initial,bool automatic,bool wrap) noexcept
        :begin_(begin),end_(end),first_(first),initial_(initial),automatic_(automatic),wrap_(wrap){}
    Frame begin_,end_,first_;
    Arm initial_;
    bool automatic_,wrap_;
};

} // namespace rgsml::core
