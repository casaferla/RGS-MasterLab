#pragma once
#include "rp_private_offline_decision.hpp"

namespace rgsml::app::internal {
// In-memory roster of observed interventions on one physical root.
// Historical rows are not simultaneously valid serial stages. No PCM
// ownership, stage grant, transport, persistence or productive mutation.
class RpPrivateOfflineRoster final {
public:
    using Draft=RpPrivateOfflineDecision;
    using Chain=Draft::Chain;
    using Tap=Draft::Tap;
    using Evidence=Draft::Evidence;
    using Family=Draft::Family;
    using Choice=Draft::Choice;
    using Key=std::uint64_t;
    struct Row final {
        Key key;
        Family family;
        std::size_t ordinal;
        RpNativePcmDigest predecessor,candidate;
        RpPrivateReviewPreflightReceipt receipt;
        std::optional<Choice> choice;
        // Structural retention is diagnostic, not owner-currentness.
        bool generation_retained;
    };
    struct Snapshot final {
        std::uint64_t revision;
        std::vector<Row> rows;
        bool can_undo,can_redo;
    };
    RpPrivateOfflineRoster(const RpPrivateOfflineRoster&)=delete;
    RpPrivateOfflineRoster& operator=(const RpPrivateOfflineRoster&)=delete;
private:
    using Weak=std::weak_ptr<const void>;
    using Decisions=std::vector<std::optional<Choice>>;
    struct Entry final {
        Row row;
        Weak owner;
        std::weak_ptr<const Evidence> evidence;
    };
    const QThread* thread_=QThread::currentThread();
    const QPointer<Chain::Root::Tap::Selector> selector_;
    const QPointer<SourceSelectionViewModel> source_;
    const Chain::Root::Tap::Fanout* const fanout_;
    const Chain::Root::Tap::Request stamp_;
    const std::weak_ptr<const render::RenderResult> rootCarrier_;
    const std::size_t rowCapacity_,historyCapacity_;
    std::vector<Entry> rows_;
    std::vector<Decisions> history_{Decisions{}};
    std::size_t cursor_=0;
    std::uint64_t revision_=1;
    bool busy_=false,invalid_=false;
    RpPrivateOfflineRoster(Chain& chain,std::size_t rows,std::size_t history)
        :selector_(chain.selector_),source_(chain.source_),fanout_(&chain.fanout_),
         stamp_(chain.root_.stamp()),rootCarrier_(chain.root_.predecessor()),
         rowCapacity_(rows),historyCapacity_(history){}
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==thread_;}
    [[nodiscard]] static bool stopped(const std::atomic<bool>* c)noexcept{
        return c&&c->load(std::memory_order_acquire);
    }
    struct Guard final{bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}};
    [[nodiscard]] static bool same(const Weak& a,const Weak& b)noexcept{
        return !a.owner_before(b)&&!b.owner_before(a);
    }
    [[nodiscard]] static bool valid_family(Family f)noexcept{
        return f==Family::declip||f==Family::declick||f==Family::decrackle||
            f==Family::denoise||f==Family::dehiss;
    }
};
}
