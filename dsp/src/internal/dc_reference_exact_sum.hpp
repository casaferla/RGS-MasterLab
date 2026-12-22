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
    // Exact K/n in units of 2^-1074, then a single nearest-even rounding.
    // No floating operations, division intermediates or rounding-mode
    // dependence. A nonzero negative underflow preserves its sign.
    [[nodiscard]] std::optional<double> mean_binary64() const noexcept
    {
        if(count_==0)return {};
        const auto signed_sum=sum_units();
        const auto& magnitude=signed_sum.magnitude;
        constexpr auto sign_mask=std::uint64_t{1}<<63;
        constexpr auto fraction_mask=(std::uint64_t{1}<<52)-1;
        const auto sign=signed_sum.negative?sign_mask:std::uint64_t{0};
        const auto bit=[](const Magnitude& x,std::size_t i){
            return (x[i/64U]>>(i%64U))&std::uint64_t{1};
        };
        Magnitude quotient{};
        std::uint64_t remainder=0;
        // Exact unsigned division by count; avoid overflow in 2*r+b.
        for(std::size_t i=magnitude.size()*64U;i>0;--i){
            const auto pos=i-1;
            const auto incoming=bit(magnitude,pos);
            bool quotient_bit_set=false;
            if(remainder>=count_-remainder){
                remainder-=count_-remainder;
                remainder+=incoming;
                quotient_bit_set=true;
            }else{
                remainder+=remainder;
                remainder+=incoming;
                if(remainder==count_){remainder=0;quotient_bit_set=true;}
            }
            if(quotient_bit_set)quotient[pos/64U]|=std::uint64_t{1}<<(pos%64U);
        }
        std::size_t width=0;
        for(std::size_t i=quotient.size();i>0;--i)
            if(quotient[i-1]!=0){
                width=(i-1)*64U+static_cast<std::size_t>(std::bit_width(quotient[i-1]));
                break;
            }
        const auto round_fraction=[&](std::uint64_t significand){
            const auto complement=count_-remainder;
            return remainder>complement||(remainder==complement&&(significand&1U)!=0);
        };
        if(width<=52){
            auto units=quotient[0];
            if(round_fraction(units))++units;
            // 2^52 units is exactly minimum normal, same encoding.
            return std::bit_cast<double>(sign|units);
        }
        auto top=width-1;
        const auto shift=top-52;
        std::uint64_t significand=0;
        for(std::size_t i=0;i<53;++i)
            significand=(significand<<1)|bit(quotient,top-i);
        bool round_up=false;
        if(shift==0)round_up=round_fraction(significand);
        else if(bit(quotient,shift-1)!=0){
            bool sticky=remainder!=0;
            for(std::size_t i=0;i<shift-1&&!sticky;++i)sticky=bit(quotient,i)!=0;
            round_up=sticky||(significand&1U)!=0;
        }
        if(round_up)++significand;
        if(significand==(std::uint64_t{1}<<53)){significand>>=1;++top;}
        const auto exponent=top-51;
        if(exponent>=2047)return {}; // impossible for a valid finite mean
        return std::bit_cast<double>(sign|(static_cast<std::uint64_t>(exponent)<<52)|(significand&fraction_mask));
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
