#pragma once
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace rgsml::dsp::internal {
// DM1 private exact integer contribution reducer. Every finite binary64
// is an integer multiple of 2^-1074. For at most UINT64_MAX samples the
// absolute sum is strictly below 2^(2098+64); 34 limbs suffice.
// Separate unsigned accumulators avoid signed overflow and cancellation
// loss. This is NOT the existing DC correction kernel or a bias provider.
class DcReferenceExactSum final {
public:
    using Magnitude=std::array<std::uint64_t,34>;
    struct SignedUnits final {
        bool negative;
        Magnitude magnitude;
        bool operator==(const SignedUnits&) const = default;
    };
    [[nodiscard]] std::uint64_t count() const noexcept {return count_;}
    [[nodiscard]] bool add(double x,std::uint64_t cap) noexcept
    {
        static_assert(sizeof(double)==sizeof(std::uint64_t)&&
            std::numeric_limits<double>::is_iec559&&std::numeric_limits<double>::digits==53);
        const auto bits=std::bit_cast<std::uint64_t>(x);
        const auto exponent=static_cast<unsigned>((bits>>52)&0x7ffU);
        if(exponent==0x7ffU||count_>=cap)return false;
        auto mantissa=bits&((std::uint64_t{1}<<52)-1);
        if(exponent!=0)mantissa|=std::uint64_t{1}<<52;
        const auto shift=exponent==0?0U:exponent-1U;
        Magnitude contribution{};
        const auto word=shift/64U,offset=shift%64U;
        contribution[word]=mantissa<<offset;
        if(offset!=0)contribution[word+1]=mantissa>>(64U-offset);
        auto& dst=(bits>>63)!=0?negative_:positive_;
        auto next=dst;
        if(!add_magnitude(next,contribution))return false;
        dst=next;++count_;
        return true;
    }
    // Caller establishes disjoint contribution provenance. The accumulator
    // itself cannot authenticate partitions or source/channel/support.
    [[nodiscard]] bool merge(const DcReferenceExactSum& other,std::uint64_t cap) noexcept
    {
        if(count_>cap||other.count_>cap-count_)return false;
        auto pos=positive_,neg=negative_;
        if(!add_magnitude(pos,other.positive_)||!add_magnitude(neg,other.negative_))return false;
        count_+=other.count_;
        positive_=pos;negative_=neg;
        return true;
    }
    [[nodiscard]] SignedUnits sum_units() const noexcept
    {
        const auto order=compare(positive_,negative_);
        if(order==0)return {false,{}};
        const auto& a=order>0?positive_:negative_;
        const auto& b=order>0?negative_:positive_;
        Magnitude out{};
        std::uint64_t borrow=0;
        for(std::size_t i=0;i<out.size();++i){
            const auto v=a[i]-b[i];
            const auto next=v-borrow;
            borrow=(a[i]<b[i]||v<borrow)?1U:0U;
            out[i]=next;
        }
        return {order<0,out};
    }
private:
    static bool add_magnitude(Magnitude& a,const Magnitude& b) noexcept
    {
        std::uint64_t carry=0;
        for(std::size_t i=0;i<a.size();++i){
            const auto v=a[i]+b[i];
            const auto next=v+carry;
            carry=(v<a[i]||next<v)?1U:0U;
            a[i]=next;
        }
        return carry==0;
    }
    static int compare(const Magnitude& a,const Magnitude& b) noexcept
    {
        for(std::size_t i=a.size();i>0;--i)
            if(a[i-1]!=b[i-1])return a[i-1]<b[i-1]?-1:1;
        return 0;
    }
    std::uint64_t count_=0;
    Magnitude positive_{},negative_{};
};
}
