#pragma once
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <algorithm>
#include <stdexcept>

namespace rgsml::app::internal {
// Bounded signed dyadic integer for actual binary64 PCM. 4352 bits
// covers S, Q and endpoint products for uint64_t frames and finite
// binary64 input (including subnormals). No allocation or Boost in app.
// Units are supplied by the caller: 2^-1074 for samples, 2^-2148 for squares.
// Only occupied limbs are visited by multiplication; carry and borrow
// are exact unsigned operations on portable 32/64-bit integers.
class RpDcO2Dyadic final {
public:
    static constexpr unsigned capacity=136;
    static_assert(std::numeric_limits<double>::is_iec559&&
                  std::numeric_limits<double>::digits==53&&sizeof(double)==8);
    [[nodiscard]] static RpDcO2Dyadic units(double value){
        if(!std::isfinite(value))throw std::invalid_argument("O2 nonfinite dyadic");
        const auto bits=std::bit_cast<std::uint64_t>(value);
        const unsigned exponent=static_cast<unsigned>((bits>>52U)&2047U);
        auto mantissa=bits&((std::uint64_t{1}<<52U)-1U);
        if(exponent)mantissa|=std::uint64_t{1}<<52U;
        return shifted(mantissa,exponent?exponent-1U:0U,(bits>>63U)!=0);
    }
    [[nodiscard]] static RpDcO2Dyadic shifted(std::uint64_t value,unsigned shift=0,
        bool negative=false){
        RpDcO2Dyadic out;
        if(!value)return out;
        const unsigned base=shift/32U,rem=shift%32U;
        if(base>=capacity)throw std::overflow_error("O2 dyadic bound");
        const std::uint64_t a=static_cast<std::uint32_t>(value);
        const std::uint64_t b=value>>32U;
        const std::uint64_t low=a<<rem;
        const std::uint64_t high=(b<<rem)+(low>>32U);
        out.put(base,static_cast<std::uint32_t>(low));
        out.put(base+1U,static_cast<std::uint32_t>(high));
        out.put(base+2U,static_cast<std::uint32_t>(high>>32U));
        out.negative_=negative;
        return out;
    }
    [[nodiscard]] bool zero()const noexcept{return high_==0;}
    [[nodiscard]] bool negative()const noexcept{return negative_&&!zero();}
    [[nodiscard]] RpDcO2Dyadic abs()const noexcept{
        auto out=*this;out.negative_=false;return out;
    }
    [[nodiscard]] int compare(const RpDcO2Dyadic& b)const noexcept{
        if(negative()!=b.negative())return negative()?-1:1;
        const auto c=compare_abs(b);
        return negative()?-c:c;
    }
    friend bool operator==(const RpDcO2Dyadic& a,const RpDcO2Dyadic& b)noexcept{return a.compare(b)==0;}
    friend bool operator<(const RpDcO2Dyadic& a,const RpDcO2Dyadic& b)noexcept{return a.compare(b)<0;}
    friend bool operator>(const RpDcO2Dyadic& a,const RpDcO2Dyadic& b)noexcept{return a.compare(b)>0;}
    friend bool operator<=(const RpDcO2Dyadic& a,const RpDcO2Dyadic& b)noexcept{return a.compare(b)<=0;}
    RpDcO2Dyadic& operator+=(const RpDcO2Dyadic& b){
        if(b.zero())return *this;
        if(zero()){*this=b;return *this;}
        if(negative_==b.negative_){add_abs(b);return *this;}
        const auto order=compare_abs(b);
        if(order==0){*this={};return *this;}
        if(order>0){subtract_abs(b);return *this;}
        auto tmp=b;tmp.subtract_abs(*this);*this=tmp;return *this;
    }
    friend RpDcO2Dyadic operator+(RpDcO2Dyadic a,const RpDcO2Dyadic& b){a+=b;return a;}
    friend RpDcO2Dyadic operator-(RpDcO2Dyadic a,RpDcO2Dyadic b){
        if(!b.zero())b.negative_=!b.negative_;
        a+=b;return a;
    }
    friend RpDcO2Dyadic operator*(const RpDcO2Dyadic& a,const RpDcO2Dyadic& b){
        RpDcO2Dyadic out;
        if(a.zero()||b.zero())return out;
        for(unsigned i=a.low_;i<a.high_;++i){
            if(!a.words_[i])continue;
            std::uint64_t carry=0;
            unsigned j=b.low_;
            for(;j<b.high_;++j){
                const unsigned k=i+j;
                if(k>=capacity){
                    if(b.words_[j]||carry)throw std::overflow_error("O2 dyadic product");
                    continue;
                }
                const auto n=std::uint64_t{a.words_[i]}*b.words_[j]+out.words_[k]+carry;
                out.words_[k]=static_cast<std::uint32_t>(n);
                carry=n>>32U;
            }
            unsigned k=i+j;
            while(carry){
                if(k>=capacity)throw std::overflow_error("O2 dyadic carry");
                const auto n=std::uint64_t{out.words_[k]}+carry;
                out.words_[k++]=static_cast<std::uint32_t>(n);carry=n>>32U;
            }
        }
        out.low_=std::min(capacity,a.low_+b.low_);
        out.high_=std::min(capacity,a.high_+b.high_);
        out.negative_=a.negative_!=b.negative_;out.trim();return out;
    }
private:
    void put(unsigned i,std::uint32_t v){
        if(!v)return;
        if(i>=capacity)throw std::overflow_error("O2 dyadic shift");
        words_[i]=v;low_=std::min(low_,i);high_=std::max(high_,i+1U);
    }
    void trim()noexcept{
        while(high_&&words_[high_-1U]==0)--high_;
        if(!high_){low_=capacity;negative_=false;return;}
        while(low_<high_&&words_[low_]==0)++low_;
    }
    [[nodiscard]] int compare_abs(const RpDcO2Dyadic& b)const noexcept{
        if(high_!=b.high_)return high_<b.high_?-1:1;
        const auto low=std::min(low_,b.low_);
        for(unsigned i=high_;i>low;--i){
            if(words_[i-1U]!=b.words_[i-1U])return words_[i-1U]<b.words_[i-1U]?-1:1;
        }
        return 0;
    }
    void add_abs(const RpDcO2Dyadic& b){
        const unsigned begin=std::min(low_,b.low_),end=std::max(high_,b.high_);
        std::uint64_t carry=0;
        for(unsigned i=begin;i<end;++i){
            const auto v=std::uint64_t{words_[i]}+b.words_[i]+carry;
            words_[i]=static_cast<std::uint32_t>(v);carry=v>>32U;
        }
        high_=end;low_=begin;
        if(carry){if(high_==capacity)throw std::overflow_error("O2 dyadic sum");words_[high_++]=1U;}
        trim();
    }
    // Requires |*this|>|b|. 64-bit subtraction avoids signed overflow.
    void subtract_abs(const RpDcO2Dyadic& b)noexcept{
        const unsigned begin=std::min(low_,b.low_);
        std::uint64_t borrow=0;
        for(unsigned i=begin;i<high_;++i){
            const std::uint64_t sub=std::uint64_t{b.words_[i]}+borrow;
            const std::uint64_t orig=words_[i];
            words_[i]=static_cast<std::uint32_t>(orig-sub);
            borrow=orig<sub?1U:0U;
        }
        low_=begin;trim();
    }
    std::array<std::uint32_t,capacity> words_{};
    unsigned low_{capacity},high_{0};
    bool negative_{false};
};
} // namespace rgsml::app::internal
