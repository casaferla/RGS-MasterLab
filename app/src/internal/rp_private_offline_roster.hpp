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
        // Presentation events must be bound to this roster, not just its revision.
        std::weak_ptr<const void> identity;
    };
    RpPrivateOfflineRoster(const RpPrivateOfflineRoster&)=delete;
    RpPrivateOfflineRoster& operator=(const RpPrivateOfflineRoster&)=delete;
    [[nodiscard]] static std::unique_ptr<RpPrivateOfflineRoster> capture(Chain& chain,
        std::size_t rowCapacity,std::size_t historyCapacity,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!rowCapacity||historyCapacity<2||stopped(cancel))return {};
        try{
            if(!chain.prefix(cancel))return {};
            auto result=std::unique_ptr<RpPrivateOfflineRoster>(
                new RpPrivateOfflineRoster(chain,rowCapacity,historyCapacity));
            return result->scope(chain,cancel)?std::move(result):nullptr;
        }catch(...){return {};}
    }
    void invalidate()noexcept{if(owner())invalid_=true;}
    [[nodiscard]] std::optional<Snapshot> snapshot(Chain& chain,const std::atomic<bool>* cancel=nullptr){
        if(!owner()||busy_||invalid_)return {};
        Guard guard{busy_};
        try{
            if(!scope(chain,cancel))return {};
            Snapshot out{revision_,{},cursor_>0,cursor_+1<history_.size(),identity_};
            out.rows.reserve(rows_.size());
            for(std::size_t i=0;i<rows_.size();++i){
                auto row=rows_[i].row;
                const auto e=rows_[i].evidence.lock();
                row.generation_retained=!rows_[i].owner.expired()&&e&&e->structurally_live();
                row.choice=history_[cursor_][i];out.rows.push_back(std::move(row));
            }
            return !invalid_&&!stopped(cancel)?std::optional<Snapshot>{std::move(out)}:std::nullopt;
        }catch(...){return {};}
    }
    [[nodiscard]] std::optional<Key> observe(Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& e,std::uint64_t rev,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||!e||rows_.size()>=rowCapacity_)return {};
        Guard guard{busy_};
        try{
            if(!scope(chain,cancel)||!chain.review_preflight_current(tap,e,cancel)||!scope(chain,cancel))return {};
            for(const auto& row:rows_)if(exact(row,chain,e))return {};
            const auto provenance=chain.historical_review(e);
            if(!provenance)return {};
            const auto& pin=e->pin();
            const auto key=static_cast<Key>(rows_.size()+1);
            auto nextRows=rows_;auto nextHistory=history_;
            nextRows.push_back(Entry{Row{key,pin.family(),pin.ordinal(),pin.predecessor_digest(),
                pin.candidate_digest(),e->receipt(),{},false},chain.review_transport_owner_lifetime(),e,*provenance});
            // Existing Undo/Redo actions never change a subsequently
            // observed candidate; every old history frame gets pending.
            for(auto& frame:nextHistory)frame.push_back(std::nullopt);
            if(!scope(chain,cancel)||!e->structurally_live())return {};
            rows_.swap(nextRows);history_.swap(nextHistory);++revision_;return key;
        }catch(...){return {};}
    }
    // Only the exact live candidate can supply an individual choice.
    // The returned choice remains a draft, never module approval.
    [[nodiscard]] bool choose(Chain& chain,const Tap& tap,const std::shared_ptr<const Evidence>& e,
        Key key,std::uint64_t rev,Choice choice,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||(choice!=Choice::accept&&choice!=Choice::reject&&choice!=Choice::defer))return false;
        Guard guard{busy_};
        try{
            const auto i=index(key);
            if(!i||!scope(chain,cancel)||!exact(rows_[*i],chain,e)||
               !chain.review_preflight_current(tap,e,cancel)||!scope(chain,cancel))return false;
            auto next=history_[cursor_];next[*i]=choice;
            return e->structurally_live()&&save(std::move(next),chain,cancel);
        }catch(...){return false;}
    }
    [[nodiscard]] std::optional<Choice> current_choice(Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& e,Key key,const std::atomic<bool>* cancel=nullptr){
        if(!owner()||busy_||invalid_)return {};
        Guard guard{busy_};
        try{
            const auto i=index(key);
            if(i&&scope(chain,cancel)&&exact(rows_[*i],chain,e)&&
               chain.review_preflight_current(tap,e,cancel)&&scope(chain,cancel)&&e->structurally_live())
                return history_[cursor_][*i];
        }catch(...){}
        return {};
    }
    // Distinguish an exact live pending observation from a stale or absent
    // row. No review pin or PCM escapes; a returned row is diagnostic only.
    [[nodiscard]] std::optional<Row> current_observation(Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& e,Key key,std::uint64_t rev,
        const std::atomic<bool>* cancel=nullptr){
        if(!owner()||busy_||invalid_||rev!=revision_)return {};
        Guard guard{busy_};
        try{
            const auto i=index(key);
            if(!i||!scope(chain,cancel)||!exact(rows_[*i],chain,e)||
               !chain.review_preflight_current(tap,e,cancel)||!scope(chain,cancel)||
               !e->structurally_live()||rev!=revision_)return {};
            auto result=rows_[*i].row;
            result.generation_retained=true;
            result.choice=history_[cursor_][*i];
            return result;
        }catch(...){return {};}
    }
    // Resolve only the current native slot, from weak observation evidence.
    // No tap or PCM is retained by the GUI; choose revalidates the exact
    // evidence and revision after the native prefix/intent checks.
    [[nodiscard]] bool choose_current(Chain& chain,Key key,std::uint64_t rev,
        Choice choice,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||(choice!=Choice::accept&&choice!=Choice::defer))return false;
        try{
            const auto i=index(key);
            if(!i||!scope(chain,cancel))return false;
            const auto e=rows_[*i].evidence.lock();
            if(!exact(rows_[*i],chain,e)||!e->structurally_live())return false;
            const auto prefix=chain.prefix(cancel);
            if(!prefix||prefix->count()!=e->pin().ordinal()||!prefix->plan())return false;
            const auto* intent=prefix->plan()->at(prefix->count());
            if(!intent)return false;
            const auto tap=chain.capture_downstream_tap(*prefix,*intent,cancel);
            return tap&&choose(chain,*tap,e,key,rev,choice,explicitChoice,cancel);
        }catch(...){return false;}
    }
    // Explicit dismissals operate on this observed roster, including
    // historical alternatives. They cannot skip a serial plan slot.
    [[nodiscard]] bool reject_row(Chain& chain,Key key,std::uint64_t rev,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice))return false;
        Guard guard{busy_};
        try{
            const auto i=index(key);
            if(!i||!scope(chain,cancel))return false;
            auto next=history_[cursor_];next[*i]=Choice::reject;
            return save(std::move(next),chain,cancel);
        }catch(...){return false;}
    }
    [[nodiscard]] bool reject_family(Chain& chain,Family family,std::uint64_t rev,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||!valid_family(family))return false;
        Guard guard{busy_};
        try{
            if(!scope(chain,cancel))return false;
            auto next=history_[cursor_];
            for(std::size_t i=0;i<rows_.size();++i)
                if(rows_[i].row.family==family)next[i]=Choice::reject;
            return save(std::move(next),chain,cancel);
        }catch(...){return false;}
    }
    [[nodiscard]] bool undo(Chain& chain,std::uint64_t rev,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||cursor_==0)return false;
        Guard guard{busy_};
        if(!scope(chain,cancel))return false;
        --cursor_;++revision_;return true;
    }
    [[nodiscard]] bool redo(Chain& chain,std::uint64_t rev,bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!editable(rev,explicitChoice)||cursor_+1>=history_.size())return false;
        Guard guard{busy_};
        if(!scope(chain,cancel))return false;
        ++cursor_;++revision_;return true;
    }
private:
    friend class RpPrivateOfflinePlanPreflight;
    using Weak=std::weak_ptr<const void>;
    using Decisions=std::vector<std::optional<Choice>>;
    struct Entry final {
        Row row;
        Weak owner;
        std::weak_ptr<const Evidence> evidence;
        Chain::HistoricalReview provenance;
    };
    const QThread* thread_=QThread::currentThread();
    const QPointer<Chain::Root::Tap::Selector> selector_;
    const QPointer<SourceSelectionViewModel> source_;
    const Chain::Root::Tap::Fanout* const fanout_;
    const Chain::Root::Tap::Request stamp_;
    const std::weak_ptr<const render::RenderResult> rootCarrier_;
    const std::size_t rowCapacity_,historyCapacity_;
    const std::shared_ptr<const void> identity_=std::make_shared<const int>(0);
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
    [[nodiscard]] bool scope(Chain& chain,const std::atomic<bool>* cancel){
        if(!owner()||invalid_||stopped(cancel)||!chain.owner())return false;
        // Wrong project/epoch is not permission to mutate the roster.
        if(!selector_||!source_||chain.selector_!=selector_||chain.source_!=source_||
           &chain.fanout_!=fanout_||!chain.root_.same_source(stamp_)||
           !same(rootCarrier_,chain.root_.predecessor()))return false;
        if(!chain.root_current()||rootCarrier_.expired()){invalid_=true;return false;}
        return !invalid_&&!stopped(cancel);
    }
    [[nodiscard]] bool editable(std::uint64_t rev,bool explicitChoice)const noexcept{
        return owner()&&!busy_&&!invalid_&&explicitChoice&&rev==revision_&&
            revision_!=(std::numeric_limits<std::uint64_t>::max)();
    }
    [[nodiscard]] std::optional<std::size_t> index(Key key)const noexcept{
        if(!key||key>rows_.size())return {};
        return static_cast<std::size_t>(key-1);
    }
    [[nodiscard]] bool exact(const Entry& row,Chain& chain,const std::shared_ptr<const Evidence>& e)const noexcept{
        return e&&!row.owner.expired()&&same(row.owner,chain.review_transport_owner_lifetime())&&
            row.evidence.lock()==e&&same(row.evidence,e);
    }
    [[nodiscard]] bool save(Decisions next,Chain& chain,const std::atomic<bool>* cancel){
        if(next==history_[cursor_]||cursor_+1>=historyCapacity_)return false;
        auto frames=history_;frames.resize(cursor_+1);frames.push_back(std::move(next));
        if(!scope(chain,cancel))return false;
        history_.swap(frames);++cursor_;++revision_;return true;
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
