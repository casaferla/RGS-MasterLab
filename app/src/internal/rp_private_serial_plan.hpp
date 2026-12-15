#pragma once
#include <memory>
#include <optional>
#include <vector>
#include <atomic>
#include <cstddef>
#include <utility>

namespace rgsml::app::internal {
// Non-issuing, in-memory ordered plan for private CA qualification.
// Slot handles are existing caller-owned immutable intent objects, not
// generated module IDs, signatures, persistent keys or authority.
// The owner separately authenticates each exact slot and the plan.
class RpPrivateSerialPlan final {
public:
    using Intent=std::shared_ptr<const void>;
    [[nodiscard]] static std::shared_ptr<const RpPrivateSerialPlan> make(
        std::vector<Intent> ordered,std::size_t cap,const std::atomic<bool>* cancel=nullptr)
    {
        const auto stopped=[cancel]{return cancel&&cancel->load(std::memory_order_acquire);};
        // Empty-plan publication is separately held; do not infer it.
        if(stopped()||!cap||ordered.empty()||ordered.size()>cap)return {};
        for(std::size_t i=0;i<ordered.size();++i){
            if(stopped()||!ordered[i])return {};
            for(std::size_t j=0;j<i;++j){
                if(stopped()||same_intent(ordered[i],ordered[j])||
                   (!ordered[i].owner_before(ordered[j])&&!ordered[j].owner_before(ordered[i])))return {};
            }
        }
        try{
            if(stopped())return {};
            return std::shared_ptr<const RpPrivateSerialPlan>(new RpPrivateSerialPlan(std::move(ordered)));
        }catch(...){return {};}
    }
    [[nodiscard]] std::size_t size()const noexcept{return ordered_.size();}
    [[nodiscard]] const Intent* at(std::size_t ordinal)const noexcept{
        return ordinal<ordered_.size()?&ordered_[ordinal]:nullptr;
    }
    [[nodiscard]] static bool same_intent(const Intent& a,const Intent& b)noexcept{
        return a&&b&&a==b&&!a.owner_before(b)&&!b.owner_before(a);
    }
private:
    explicit RpPrivateSerialPlan(std::vector<Intent> ordered):ordered_(std::move(ordered)){}
    const std::vector<Intent> ordered_;
};
}
