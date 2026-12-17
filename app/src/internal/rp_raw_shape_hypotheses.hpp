#pragma once
#include <array>
#include <cstddef>
#include <cmath>

namespace rgsml::app::internal {
// Bounded descriptive shortlist; never an exhaustive defect inventory.
// Callers submit unique observations in native coordinate order.
template<class Item,std::size_t Capacity,class Better>
struct RpShapeShortlist final {
    static_assert(Capacity>0);
    std::array<Item,Capacity> entries{};
    std::size_t count{},total{};
    [[nodiscard]] std::size_t omitted()const noexcept{return total-count;}
    void offer(const Item& item)noexcept{
        ++total;
        const Better better{};
        if(count==Capacity&&!better(item,entries[count-1U]))return;
        auto at=count<Capacity?count++:count-1U;
        while(at>0&&better(item,entries[at-1U])){
            entries[at]=entries[at-1U];--at;
        }
        entries[at]=item;
    }
};
struct RpEqualRunObservation final {
    std::size_t begin{},length{};
    double value{};
};
struct RpEqualRunBetter final {
    bool operator()(const RpEqualRunObservation& a,const RpEqualRunObservation& b)const noexcept{
        if(a.length!=b.length)return a.length>b.length;
        const auto am=std::abs(a.value),bm=std::abs(b.value);
        if(am!=bm)return am>bm;
        return a.begin<b.begin;
    }
};
inline constexpr std::size_t rp_shape_shortlist_capacity=8U;
using RpEqualRunShortlist=RpShapeShortlist<RpEqualRunObservation,rp_shape_shortlist_capacity,RpEqualRunBetter>;
// Submit only complete, maximal equal-valued signed nonzero runs.
// No rail assumption, including for runs below the global peak.
inline void observe_equal_run(RpEqualRunShortlist& list,std::size_t begin,
    std::size_t length,double value)noexcept{
    if(length>=2U&&value!=0.)list.offer({begin,length,value});
}
}
