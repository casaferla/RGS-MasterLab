#pragma once
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace rgsml::dsp::internal {
// GH1 bounded exact positive rational reference domain. No implicit
// conversion from binary64 and no policy/default frequency.
struct DehumReferenceFrequency final {
    std::uint64_t numerator,denominator;
    bool operator==(const DehumReferenceFrequency&) const = default;
};
struct DehumReferenceFrequencyBand final {
    DehumReferenceFrequency low,high;
    bool operator==(const DehumReferenceFrequencyBand&) const = default;
};
[[nodiscard]] inline bool dehum_frequency_valid(DehumReferenceFrequency a) noexcept
{
    return a.numerator!=0&&a.denominator!=0;
}
[[nodiscard]] inline DehumReferenceFrequency dehum_frequency_reduce(DehumReferenceFrequency a) noexcept
{
    const auto g=std::gcd(a.numerator,a.denominator);
    if(g!=0){a.numerator/=g;a.denominator/=g;}
    return a;
}
// Exact comparison via continued fractions; no overflowing cross-product.
[[nodiscard]] inline int dehum_frequency_compare(DehumReferenceFrequency a,DehumReferenceFrequency b) noexcept
{
    if(!dehum_frequency_valid(a)||!dehum_frequency_valid(b))return 0;
    int sign=1;
    for(;;){
        const auto qa=a.numerator/a.denominator,qb=b.numerator/b.denominator;
        if(qa!=qb)return qa<qb?-sign:sign;
        const auto ra=a.numerator%a.denominator,rb=b.numerator%b.denominator;
        if(ra==0||rb==0){
            if(ra==rb)return 0;
            return ra==0?-sign:sign;
        }
        a={a.denominator,ra};
        b={b.denominator,rb};
        sign=-sign;
    }
}
[[nodiscard]] inline std::optional<DehumReferenceFrequency>
dehum_frequency_divide(DehumReferenceFrequency a,std::uint64_t k) noexcept
{
    if(!dehum_frequency_valid(a)||k==0)return {};
    a=dehum_frequency_reduce(a);
    const auto g=std::gcd(a.numerator,k);
    a.numerator/=g;k/=g;
    if(k>(std::numeric_limits<std::uint64_t>::max)()/a.denominator)return {};
    a.denominator*=k;
    return a;
}
[[nodiscard]] inline bool dehum_frequency_band_valid(
    DehumReferenceFrequencyBand b,DehumReferenceFrequency nyquist) noexcept
{
    return dehum_frequency_valid(b.low)&&dehum_frequency_valid(b.high)&&
        dehum_frequency_valid(nyquist)&&dehum_frequency_compare(b.low,b.high)<=0&&
        dehum_frequency_compare(b.high,nyquist)<0;
}
struct DehumReferenceHarmonicIntersection final {
    // Successful evaluation with no compatible interval is not a diagnosis.
    std::optional<DehumReferenceFrequencyBand> compatible;
};
[[nodiscard]] inline std::optional<DehumReferenceHarmonicIntersection>
dehum_reference_harmonic_intersection(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::span<const std::uint64_t> assignment,
    DehumReferenceFrequencyBand fundamental,DehumReferenceFrequency nyquist) noexcept
{
    if(bands.empty()||bands.size()!=assignment.size()||
       !dehum_frequency_band_valid(fundamental,nyquist))return {};
    // Validate every input before considering any incompatible interval.
    for(std::size_t i=0;i<bands.size();++i){
        if(!dehum_frequency_band_valid(bands[i],nyquist)||assignment[i]==0)return {};
        if(i!=0&&(assignment[i]<=assignment[i-1]||
            dehum_frequency_compare(bands[i-1].high,bands[i].low)>=0))return {};
    }
    fundamental.low=dehum_frequency_reduce(fundamental.low);
    fundamental.high=dehum_frequency_reduce(fundamental.high);
    for(std::size_t i=0;i<bands.size();++i){
        const auto lo=dehum_frequency_divide(bands[i].low,assignment[i]);
        const auto hi=dehum_frequency_divide(bands[i].high,assignment[i]);
        if(!lo||!hi)return {};
        if(dehum_frequency_compare(*lo,fundamental.low)>0)fundamental.low=*lo;
        if(dehum_frequency_compare(*hi,fundamental.high)<0)fundamental.high=*hi;
    }
    if(dehum_frequency_compare(fundamental.low,fundamental.high)>0)
        return DehumReferenceHarmonicIntersection{};
    return DehumReferenceHarmonicIntersection{fundamental};
}

// GH2 pre-count of every assignment, including incompatible ones.
// B>K gives zero, but B itself is bounded by the declared cap.
[[nodiscard]] inline std::optional<std::size_t> dehum_reference_assignment_count(
    std::size_t n,std::size_t b,std::size_t cap) noexcept
{
    if(b==0||cap==0||b>cap)return {};
    if(b>n)return std::size_t{0};
    const auto k=std::min(b,n-b);
    std::size_t count=1;
    for(std::size_t i=1;i<=k;++i){
        auto numerator=n-k+i;
        auto denominator=i;
        auto g=std::gcd(numerator,denominator);
        numerator/=g;denominator/=g;
        g=std::gcd(count,denominator);
        const auto reduced=count/g;
        denominator/=g;
        if(denominator!=1||reduced>cap/numerator)return {};
        count=reduced*numerator;
    }
    return count;
}
struct DehumReferenceHarmonicHypothesis final {
    std::size_t assignment_ordinal;
    std::vector<std::uint64_t> indices;
    DehumReferenceFrequencyBand interval;
    bool operator==(const DehumReferenceHarmonicHypothesis&) const = default;
};
struct DehumReferenceHarmonicSearch final {
    std::size_t assignment_count;
    std::vector<DehumReferenceHarmonicHypothesis> compatible;
};
[[nodiscard]] inline std::optional<DehumReferenceHarmonicSearch>
dehum_reference_harmonic_hypotheses(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::span<const std::uint64_t> allowed_indices,
    DehumReferenceFrequencyBand fundamental,DehumReferenceFrequency nyquist,
    std::size_t assignment_cap,const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped()||!dehum_frequency_band_valid(fundamental,nyquist))return {};
    const auto count=dehum_reference_assignment_count(allowed_indices.size(),bands.size(),assignment_cap);
    if(!count)return {};
    for(std::size_t i=0;i<bands.size();++i){
        if(stopped()||!dehum_frequency_band_valid(bands[i],nyquist)||
           (i!=0&&dehum_frequency_compare(bands[i-1].high,bands[i].low)>=0))return {};
    }
    for(std::size_t i=0;i<allowed_indices.size();++i){
        if(stopped()||allowed_indices[i]==0||
           (i!=0&&allowed_indices[i]<=allowed_indices[i-1]))return {};
    }
    try{
        DehumReferenceHarmonicSearch out{*count,{}};
        if(*count==0){if(stopped())return {};return out;}
        std::vector<std::size_t> positions(bands.size());
        std::iota(positions.begin(),positions.end(),std::size_t{0});
        std::vector<std::uint64_t> assignment(bands.size());
        for(std::size_t ordinal=0;ordinal<*count;++ordinal){
            if(stopped())return {};
            for(std::size_t i=0;i<positions.size();++i)assignment[i]=allowed_indices[positions[i]];
            const auto hit=dehum_reference_harmonic_intersection(bands,assignment,fundamental,nyquist);
            if(!hit)return {};
            if(hit->compatible)out.compatible.push_back({ordinal,assignment,*hit->compatible});
            if(ordinal+1==*count)break;
            bool advanced=false;
            for(std::size_t i=positions.size();i>0;--i){
                const auto p=i-1;
                const auto last=allowed_indices.size()-(positions.size()-p);
                if(positions[p]<last){
                    ++positions[p];
                    for(std::size_t j=p+1;j<positions.size();++j)positions[j]=positions[j-1]+1;
                    advanced=true;
                    break;
                }
            }
            if(!advanced)return {};
        }
        if(stopped())return {};
        return out;
    }catch(...){return {};}
}

// GH1 exact bounded rational helpers. A nonrepresentable intermediate
// withholds the whole request; never substitute a rounded grid point.
[[nodiscard]] inline std::optional<DehumReferenceFrequency>
dehum_frequency_multiply(DehumReferenceFrequency a,std::uint64_t k) noexcept
{
    if(!dehum_frequency_valid(a)||k==0)return {};
    a=dehum_frequency_reduce(a);
    const auto g=std::gcd(a.denominator,k);
    a.denominator/=g;k/=g;
    if(k>(std::numeric_limits<std::uint64_t>::max)()/a.numerator)return {};
    a.numerator*=k;
    return a;
}
[[nodiscard]] inline std::optional<DehumReferenceFrequency>
dehum_frequency_add(DehumReferenceFrequency a,DehumReferenceFrequency b) noexcept
{
    if(!dehum_frequency_valid(a)||!dehum_frequency_valid(b))return {};
    a=dehum_frequency_reduce(a);b=dehum_frequency_reduce(b);
    const auto g=std::gcd(a.denominator,b.denominator);
    const auto am=b.denominator/g,bm=a.denominator/g;
    constexpr auto max=(std::numeric_limits<std::uint64_t>::max)();
    if(a.numerator>max/am||b.numerator>max/bm)return {};
    const auto an=a.numerator*am,bn=b.numerator*bm;
    if(an>max-bn)return {};
    auto n=an+bn;
    const auto reduce=std::gcd(n,g);
    n/=reduce;
    const auto den=a.denominator/reduce;
    if(den>max/am)return {};
    return dehum_frequency_reduce({n,den*am});
}
[[nodiscard]] inline std::optional<std::vector<DehumReferenceFrequency>>
dehum_reference_frequency_grid(DehumReferenceFrequencyBand band,
    std::uint64_t divisions,std::size_t node_cap,const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped()||divisions==0||node_cap==0||!dehum_frequency_valid(band.low)||
       !dehum_frequency_valid(band.high)||dehum_frequency_compare(band.low,band.high)>0)return {};
    const auto low=dehum_frequency_reduce(band.low),high=dehum_frequency_reduce(band.high);
    try{
        if(low==high)return std::vector<DehumReferenceFrequency>{low};
        if(divisions>=node_cap)return {};
        std::vector<DehumReferenceFrequency> result;
        result.reserve(static_cast<std::size_t>(divisions)+1);
        result.push_back(low);
        for(std::uint64_t j=1;j<divisions;++j){
            if(stopped())return {};
            // Exact convex combination ((m-j)L+jU)/m.
            // Reduce weights before multiplying numerators.
            const auto term=[](DehumReferenceFrequency x,std::uint64_t k,std::uint64_t m)
                ->std::optional<DehumReferenceFrequency>{
                auto g=std::gcd(k,m);k/=g;m/=g;
                x=dehum_frequency_reduce(x);
                g=std::gcd(x.numerator,m);x.numerator/=g;m/=g;
                g=std::gcd(x.denominator,k);x.denominator/=g;k/=g;
                constexpr auto max=(std::numeric_limits<std::uint64_t>::max)();
                if(x.numerator>max/k||x.denominator>max/m)return {};
                return DehumReferenceFrequency{x.numerator*k,x.denominator*m};
            };
            const auto a=term(low,divisions-j,divisions),b=term(high,j,divisions);
            if(!a||!b)return {};
            const auto point=dehum_frequency_add(*a,*b);
            if(!point||dehum_frequency_compare(result.back(),*point)>=0||
               dehum_frequency_compare(*point,high)>=0)return {};
            result.push_back(*point);
        }
        if(stopped())return {};
        result.push_back(high);
        return result;
    }catch(...){return {};}
}

// GH1 technical filter envelope, distinct from observed bands.
[[nodiscard]] inline std::optional<DehumReferenceFrequencyBand>
dehum_reference_technical_frequency_band(std::uint64_t fs) noexcept
{
    switch(fs){
        case 44100:case 48000:case 88200:case 96000:case 176400:case 192000:break;
        default:return {};
    }
    const auto bound=dehum_frequency_reduce({fs*9,20});
    const DehumReferenceFrequency ceiling{20000,1};
    return DehumReferenceFrequencyBand{{20,1},
        dehum_frequency_compare(bound,ceiling)<0?bound:ceiling};
}
[[nodiscard]] inline std::optional<std::vector<std::vector<DehumReferenceFrequency>>>
dehum_reference_independent_grids(
    std::span<const DehumReferenceFrequencyBand> bands,std::uint64_t fs,
    std::uint64_t divisions,std::size_t grid_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    const auto technical=dehum_reference_technical_frequency_band(fs);
    if(stopped()||!technical||bands.empty()||divisions==0||grid_cap==0||
       bands.size()>grid_cap)return {};
    const DehumReferenceFrequency nyquist{fs,2};
    for(std::size_t i=0;i<bands.size();++i)
        if(stopped()||!dehum_frequency_band_valid(bands[i],nyquist)||
           (i!=0&&dehum_frequency_compare(bands[i-1].high,bands[i].low)>=0))return {};
    try{
        std::vector<std::vector<DehumReferenceFrequency>> result;
        result.reserve(bands.size());
        std::size_t used=0;
        for(auto band:bands){
            if(stopped())return {};
            if(dehum_frequency_compare(band.low,technical->low)<0)band.low=technical->low;
            if(dehum_frequency_compare(band.high,technical->high)>0)band.high=technical->high;
            if(dehum_frequency_compare(band.low,band.high)>0){result.emplace_back();continue;}
            if(used==grid_cap)return {};
            auto nodes=dehum_reference_frequency_grid(band,divisions,grid_cap-used,cancellation);
            if(!nodes)return {};
            used+=nodes->size();
            result.push_back(std::move(*nodes));
        }
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}
// For one explicit harmonic hypothesis/grid point, retain line positions
// even when a centre lies outside the technical envelope. No snapping.
[[nodiscard]] inline std::optional<std::vector<std::optional<DehumReferenceFrequency>>>
dehum_reference_harmonic_centres(
    std::span<const std::uint64_t> assignment,DehumReferenceFrequency f0,
    std::uint64_t fs,const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    const auto technical=dehum_reference_technical_frequency_band(fs);
    if(stopped()||!technical||assignment.empty()||!dehum_frequency_valid(f0)||
       dehum_frequency_compare(f0,{fs,2})>=0)return {};
    for(std::size_t i=0;i<assignment.size();++i)
        if(stopped()||assignment[i]==0||(i!=0&&assignment[i]<=assignment[i-1]))return {};
    try{
        std::vector<std::optional<DehumReferenceFrequency>> result;
        result.reserve(assignment.size());
        for(const auto k:assignment){
            if(stopped())return {};
            const auto centre=dehum_frequency_multiply(f0,k);
            if(!centre)return {};
            if(dehum_frequency_compare(*centre,technical->low)<0||
               dehum_frequency_compare(*centre,technical->high)>0)result.push_back(std::nullopt);
            else result.push_back(centre);
        }
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}

// Exact nearest-even conversion of the bounded positive rational domain.
// Build binary64 bits using integer quotient/remainder, not two rounded
// integer-to-double conversions followed by division. No FP mode reliance.
[[nodiscard]] inline std::optional<double>
dehum_reference_frequency_binary64(DehumReferenceFrequency a) noexcept
{
    static_assert(sizeof(double)==sizeof(std::uint64_t)&&
        std::numeric_limits<double>::is_iec559&&std::numeric_limits<double>::digits==53);
    if(!dehum_frequency_valid(a))return {};
    const auto q=a.numerator/a.denominator;
    auto r=a.numerator%a.denominator;
    const auto fraction_bit=[&]()->std::uint64_t{
        // Compute 2*r modulo denominator without overflowing uint64.
        if(r>=a.denominator-r){r-=a.denominator-r;return 1;}
        r+=r;return 0;
    };
    int exponent=0;
    std::uint64_t significand=1;
    bool guard=false,sticky=false;
    if(q!=0){
        exponent=static_cast<int>(std::bit_width(q))-1;
        const auto next_bit=[&](int position)->std::uint64_t{
            return position>=0?(q>>static_cast<unsigned>(position))&1U:fraction_bit();
        };
        for(int i=1;i<=52;++i)significand=(significand<<1)|next_bit(exponent-i);
        const int guard_pos=exponent-53;
        guard=next_bit(guard_pos)!=0;
        sticky=r!=0;
        if(guard_pos>0){
            const auto mask=(std::uint64_t{1}<<static_cast<unsigned>(guard_pos))-1;
            sticky=sticky||(q&mask)!=0;
        }
    }else{
        do{--exponent;}while(fraction_bit()==0);
        for(int i=0;i<52;++i)significand=(significand<<1)|fraction_bit();
        guard=fraction_bit()!=0;
        sticky=r!=0;
    }
    if(guard&&(sticky||(significand&1U)!=0))++significand;
    if(significand==(std::uint64_t{1}<<53)){significand>>=1;++exponent;}
    constexpr auto mask=(std::uint64_t{1}<<52)-1;
    const auto bits=(static_cast<std::uint64_t>(exponent+1023)<<52)|(significand&mask);
    return std::bit_cast<double>(bits);
}

// One explicit hypothesis's available frequency choices. Reject conversion
// collisions inside a line or between ordered original lines; never dedup.
[[nodiscard]] inline std::optional<std::vector<std::vector<double>>>
dehum_reference_binary64_centres(
    std::span<const std::vector<DehumReferenceFrequency>> lines,std::uint64_t fs,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    const auto technical=dehum_reference_technical_frequency_band(fs);
    if(stopped()||!technical||lines.empty())return {};
    const auto low=dehum_reference_frequency_binary64(technical->low);
    const auto high=dehum_reference_frequency_binary64(technical->high);
    if(!low||!high)return {};
    try{
        std::vector<std::vector<double>> result;
        result.reserve(lines.size());
        std::optional<double> previous;
        for(const auto& line:lines){
            if(stopped())return {};
            result.emplace_back();
            auto& out=result.back();
            out.reserve(line.size());
            for(const auto centre:line){
                if(stopped()||!dehum_frequency_valid(centre)||
                   dehum_frequency_compare(centre,technical->low)<0||
                   dehum_frequency_compare(centre,technical->high)>0)return {};
                const auto value=dehum_reference_frequency_binary64(centre);
                if(!value||*value<*low||*value>*high||(previous&&*value<=*previous))return {};
                out.push_back(*value);
                previous=*value;
            }
        }
        if(stopped())return {};
        return result;
    }catch(...){return {};}
}

// GH1 complete bounded harmonic grid expansion. Preserve the ordinal of
// each original assignment, even when some earlier assignments were
// incompatible, and the index of the exact fundamental grid point.
struct DehumReferenceHarmonicGridNode final {
    std::size_t assignment_ordinal,grid_ordinal;
    std::vector<std::uint64_t> assignment;
    DehumReferenceFrequency fundamental;
    std::vector<std::vector<DehumReferenceFrequency>> lines;
};
struct DehumReferenceHarmonicGridSearch final {
    std::size_t assignment_count,grid_count;
    std::vector<DehumReferenceHarmonicGridNode> nodes;
};
[[nodiscard]] inline std::optional<DehumReferenceHarmonicGridSearch>
dehum_reference_harmonic_grids(
    std::span<const DehumReferenceFrequencyBand> bands,
    std::span<const std::uint64_t> allowed_indices,
    DehumReferenceFrequencyBand fundamental,std::uint64_t fs,
    std::uint64_t divisions,std::size_t assignment_cap,std::size_t grid_cap,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{
        return cancellation&&cancellation->load(std::memory_order_acquire);
    };
    if(stopped()||!dehum_reference_technical_frequency_band(fs)||
       divisions==0||grid_cap==0)return {};
    const auto hypotheses=dehum_reference_harmonic_hypotheses(bands,allowed_indices,
        fundamental,{fs,2},assignment_cap,cancellation);
    if(!hypotheses)return {};
    // Count ALL compatible fundamental nodes before allocating the grid.
    std::size_t count=0;
    for(const auto& hypothesis:hypotheses->compatible){
        if(stopped())return {};
        const auto singleton=hypothesis.interval.low==hypothesis.interval.high;
        if(!singleton&&divisions>=grid_cap-count)return {};
        const auto n=singleton?std::size_t{1}:static_cast<std::size_t>(divisions)+1;
        if(n>grid_cap-count)return {};
        count+=n;
    }
    try{
        DehumReferenceHarmonicGridSearch result{hypotheses->assignment_count,count,{}};
        result.nodes.reserve(count);
        for(const auto& hypothesis:hypotheses->compatible){
            if(stopped())return {};
            const auto grid=dehum_reference_frequency_grid(hypothesis.interval,divisions,
                grid_cap-result.nodes.size(),cancellation);
            if(!grid)return {};
            for(std::size_t j=0;j<grid->size();++j){
                if(stopped())return {};
                const auto centre=dehum_reference_harmonic_centres(
                    hypothesis.indices,(*grid)[j],fs,cancellation);
                if(!centre)return {};
                DehumReferenceHarmonicGridNode node{hypothesis.assignment_ordinal,j,
                    hypothesis.indices,(*grid)[j],{}};
                node.lines.reserve(centre->size());
                for(const auto& value:*centre){
                    node.lines.emplace_back();
                    if(value)node.lines.back().push_back(*value);
                }
                result.nodes.push_back(std::move(node));
            }
        }
        if(stopped()||result.nodes.size()!=count)return {};
        return result;
    }catch(...){return {};}
}
}
