#pragma once
#include "rp_private_serial_closure.hpp"
#include <limits>

namespace rgsml::app::internal {
// Development-only decision draft, not a module approval or stage grant.
// A single exact live candidate; no transport, renderer, publish or PCM ownership.
class RpPrivateOfflineDecision final {
public:
    using Chain=RpPrivateSerialClosure;
    using Tap=Chain::DownstreamTap;
    using Evidence=RpPrivateReviewPreflightResult;
    using Family=RpPrivateReviewPin::Family;
    using Choice=dsp::internal::ca_study::Decision;
    struct Snapshot final {
        Family family;
        std::size_t ordinal;
        RpNativePcmDigest predecessor,candidate;
        RpPrivateReviewPreflightReceipt receipt;
        std::uint64_t revision;
        std::optional<Choice> choice;
        bool can_undo,can_redo;
    };
    RpPrivateOfflineDecision(const RpPrivateOfflineDecision&)=delete;
    RpPrivateOfflineDecision& operator=(const RpPrivateOfflineDecision&)=delete;
    [[nodiscard]] static std::unique_ptr<RpPrivateOfflineDecision> capture(Chain& chain,const Tap& tap,
        const std::shared_ptr<const Evidence>& evidence,std::size_t historyCapacity,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||historyCapacity<2||!evidence)return {};
        try{
            const auto owner=chain.review_transport_owner_lifetime();
            if(owner.expired()||!chain.review_preflight_current(tap,evidence,cancel))return {};
            return std::unique_ptr<RpPrivateOfflineDecision>(
                new RpPrivateOfflineDecision(owner,evidence,historyCapacity));
        }catch(...){return {};}
    }
    [[nodiscard]] std::optional<Snapshot> snapshot(Chain& chain,const Tap& tap,
        const std::atomic<bool>* cancel=nullptr){
        if(!on_owner()||busy_||invalid_)return {};
        Guard guard{busy_};
        const auto e=current(chain,tap,cancel);
        if(!e)return {};
        const auto& pin=e->pin();
        return Snapshot{pin.family(),pin.ordinal(),pin.predecessor_digest(),pin.candidate_digest(),
            e->receipt(),revision_,history_[cursor_],cursor_>0,cursor_+1<history_.size()};
    }
    void invalidate()noexcept{if(on_owner())invalid_=true;}
    [[nodiscard]] bool choose(Chain& chain,const Tap& tap,std::uint64_t expected,Choice choice,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!editable(expected,explicitChoice)||!valid_choice(choice)||
           history_[cursor_]==choice||cursor_+1>=capacity_)return false;
        Guard guard{busy_};
        if(!current(chain,tap,cancel))return false;
        try{
            // Preserve the prior history on allocation failure and truncate
            // the redo branch only on successful new explicit choice.
            auto next=history_;
            next.resize(cursor_+1);next.push_back(choice);
            if(invalid_||(cancel&&cancel->load(std::memory_order_acquire)))return false;
            history_.swap(next);++cursor_;++revision_;return true;
        }catch(...){return false;}
    }
    [[nodiscard]] bool undo(Chain& chain,const Tap& tap,std::uint64_t expected,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!editable(expected,explicitChoice)||cursor_==0)return false;
        Guard guard{busy_};
        if(!current(chain,tap,cancel))return false;
        --cursor_;++revision_;return true;
    }
    [[nodiscard]] bool redo(Chain& chain,const Tap& tap,std::uint64_t expected,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!editable(expected,explicitChoice)||cursor_+1>=history_.size())return false;
        Guard guard{busy_};
        if(!current(chain,tap,cancel))return false;
        ++cursor_;++revision_;return true;
    }
private:
    using Weak=std::weak_ptr<const void>;
    const QThread* thread_=QThread::currentThread();
    const Weak owner_;
    const std::weak_ptr<const Evidence> evidence_;
    const std::size_t capacity_;
    std::vector<std::optional<Choice>> history_{std::nullopt};
    std::size_t cursor_=0;
    std::uint64_t revision_=1;
    bool busy_=false,invalid_=false;
    RpPrivateOfflineDecision(Weak owner,const std::shared_ptr<const Evidence>& e,std::size_t capacity)
        :owner_(std::move(owner)),evidence_(e),capacity_(capacity){}
    [[nodiscard]] bool on_owner()const noexcept{return QThread::currentThread()==thread_;}
    [[nodiscard]] static bool same_owner(const Weak& a,const Weak& b)noexcept{
        return !a.expired()&&!b.expired()&&!a.owner_before(b)&&!b.owner_before(a);
    }
    [[nodiscard]] std::shared_ptr<const Evidence> current(Chain& chain,const Tap& tap,
        const std::atomic<bool>* cancel){
        if(!on_owner()||invalid_)return {};
        // An unrelated chain is not allowed to retire this draft.
        if(!same_owner(owner_,chain.review_transport_owner_lifetime()))return {};
        if(cancel&&cancel->load(std::memory_order_acquire))return {};
        const auto evidence=evidence_.lock();
        try{
            if(evidence&&chain.review_preflight_current(tap,evidence,cancel)&&!invalid_&&
               evidence->structurally_live())return evidence;
        }catch(...){}
        invalid_=true;return {};
    }
    [[nodiscard]] bool editable(std::uint64_t expected,bool explicitChoice)const noexcept{
        return on_owner()&&!busy_&&!invalid_&&explicitChoice&&expected==revision_&&
            revision_!=(std::numeric_limits<std::uint64_t>::max)();
    }
    struct Guard final{bool& busy;explicit Guard(bool& b):busy(b){busy=true;}~Guard(){busy=false;}};
    [[nodiscard]] static bool valid_choice(Choice choice)noexcept{
        return choice==Choice::accept||choice==Choice::reject||choice==Choice::defer;
    }
};
}
