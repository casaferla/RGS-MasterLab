#pragma once
#include <array>
#include <cstddef>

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
}
