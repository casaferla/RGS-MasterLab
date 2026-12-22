#pragma once
#include "noise_reference_kernel.hpp"
#include "noise_reference_grid.hpp"
#include "dehum_reference_impact.hpp"
#include "declip_context_reference.hpp"

namespace rgsml::dsp::internal {
// NB1 v0.36. Explicit finite observation bank, fixed N, no quietness
// extraction or automatic selection. Adjacent supports remain distinct.
// Caps count profiles, repeated frame contributions and output bins;
// they are not scratch leases, transform work or runtime guarantees.
struct NoiseBankSupport final {std::int64_t begin,end;};
struct NoiseBankBudget final {std::size_t profiles,contributions,bins;};
struct NoiseBankCoordinate final {
    std::size_t support_ordinal;
    std::int64_t start;
    std::size_t run_length;
    bool operator==(const NoiseBankCoordinate&)const=default;
};
struct NoiseBankPlan final {
    NoiseBankBudget counts{};
    std::vector<NoiseBankCoordinate> coordinates;
};
namespace noise_bank_detail {
[[nodiscard]] inline bool stopped(const std::atomic<bool>* c)noexcept{
    return c&&c->load(std::memory_order_acquire);
}
[[nodiscard]] inline bool valid_rate(double fs)noexcept{
    return fs==44100.||fs==48000.||fs==88200.||fs==96000.||fs==176400.||fs==192000.;
}
struct RunGeometry final {std::int64_t first;std::size_t count;};
[[nodiscard]] inline RunGeometry geometry(NoiseBankSupport s,std::int64_t window,
    std::int64_t hop)noexcept{
    if(s.end-s.begin<window)return {0,0};
    const auto remainder=s.begin%hop;
    const auto offset=remainder?hop-remainder:0;
    // Check available room before addition (including near INT64_MAX).
    if(offset>s.end-s.begin-window)return {0,0};
    const auto first=s.begin+offset;
    return {first,static_cast<std::size_t>((s.end-window-first)/hop)+1};
}
[[nodiscard]] inline bool add_count(std::size_t& total,std::size_t n,
    std::size_t multiplier,std::size_t cap)noexcept{
    if(total>cap||!multiplier||n>(cap-total)/multiplier)return false;
    total+=n*multiplier;
    return true;
}
}
[[nodiscard]] inline std::optional<NoiseBankPlan> noise_nb1_plan(
    std::int64_t frames,std::int64_t window,std::span<const NoiseBankSupport> supports,
    std::span<const std::size_t> lengths,NoiseBankBudget caps,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace noise_bank_detail;
    const auto grid=NoiseReferenceGrid::create(frames,window);
    if(!grid||stopped(cancellation)||supports.empty()||lengths.empty()||
       !caps.profiles||!caps.contributions||!caps.bins)return {};
    for(std::size_t j=0;j<supports.size();++j){
        if(stopped(cancellation)||supports[j].begin<0||supports[j].end<=supports[j].begin||
           supports[j].end>frames||(j&&supports[j-1].end>supports[j].begin))return {};
    }
    for(std::size_t j=0;j<lengths.size();++j)
        if(stopped(cancellation)||!lengths[j]||(j&&lengths[j-1]>=lengths[j]))return {};
    NoiseBankPlan out{};
    const auto bins=static_cast<std::size_t>(window/2)+1;
    const auto hop=grid->hop();
    // Complete aggregate pre-count before allocating any coordinate.
    for(const auto support:supports){
        const auto g=geometry(support,window,hop);
        for(const auto length:lengths){
            if(stopped(cancellation))return {};
            if(length>g.count)break;
            const auto q=g.count-length+1;
            if(!add_count(out.counts.profiles,q,1,caps.profiles)||
               !add_count(out.counts.contributions,q,length,caps.contributions)||
               !add_count(out.counts.bins,q,bins,caps.bins))return {};
        }
    }
    try{
        out.coordinates.reserve(out.counts.profiles);
        for(std::size_t s=0;s<supports.size();++s){
            const auto g=geometry(supports[s],window,hop);
            for(std::size_t j=0;j<g.count;++j){
                if(stopped(cancellation))return {};
                if(lengths.front()>g.count-j)break;
                const auto start=g.first+static_cast<std::int64_t>(j)*hop;
                for(const auto length:lengths){
                    if(stopped(cancellation))return {};
                    if(length>g.count-j)break;
                    out.coordinates.push_back({s,start,length});
                }
            }
        }
        if(stopped(cancellation)||out.coordinates.size()!=out.counts.profiles)return {};
        return out;
    }catch(...){return {};}
}
struct NoiseBankResult final {
    NoiseBankPlan plan;
    std::vector<std::vector<double>> profiles;
    double native_rate{};
    std::int64_t window{},frames{};
    std::size_t channels{};
};
// Existing NK2 estimator is reused exactly, including its canonical
// floating reduction. No partial bank on numerical failure/cancellation.
// Full native tap validation also occurs for a valid empty bank.
[[nodiscard]] inline std::optional<NoiseBankResult> noise_nb1_reference(
    std::span<const std::span<const double>> input,double fs,std::int64_t window,
    std::span<const NoiseBankSupport> supports,std::span<const std::size_t> lengths,
    NoiseBankBudget caps,std::int64_t window_cap,std::size_t tap_sample_cap,
    const std::atomic<bool>* cancellation=nullptr){
    using namespace noise_bank_detail;
    if(stopped(cancellation)||!valid_rate(fs)||(input.size()!=1&&input.size()!=2)||
       window>window_cap||input.front().empty()||
       input.front().size()>tap_sample_cap/input.size()||
       input.front().size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)()))return {};
    for(const auto plane:input){
        if(plane.size()!=input.front().size())return {};
        for(const auto sample:plane){
            if(stopped(cancellation)||((std::bit_cast<std::uint64_t>(sample)>>52)&0x7ffU)==0x7ffU)return {};
        }
    }
    auto plan=noise_nb1_plan(static_cast<std::int64_t>(input.front().size()),window,
        supports,lengths,caps,cancellation);
    if(!plan)return {};
    try{
        NoiseBankResult out{std::move(*plan),{},fs,window,static_cast<std::int64_t>(input.front().size()),input.size()};
        out.profiles.reserve(out.plan.coordinates.size());
        for(const auto& coordinate:out.plan.coordinates){
            if(stopped(cancellation))return {};
            std::vector<std::int64_t> starts;
            starts.reserve(coordinate.run_length);
            for(std::size_t j=0;j<coordinate.run_length;++j){
                if(stopped(cancellation))return {};
                starts.push_back(coordinate.start+static_cast<std::int64_t>(j)*(window/4));
            }
            const auto support=supports[coordinate.support_ordinal];
            auto p=noise_reference_profile(input,fs,window,support.begin,support.end,
                starts,window_cap,cancellation);
            if(!p)return {};
            out.profiles.push_back(std::move(*p));
        }
        if(stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}

// NB2 v0.36. Exact conditional raw squared FFT energy interval.
// L/U/B independently justified, including numerical uncertainty.
// No evidence => no interval, not a zero-noise finding.
struct NoiseNormPremise final {double lower,upper,contamination;};
struct NoiseEnergyInterval final {
    dehum_impact_exact_detail::Energy lower,upper; // units 2^-2148
};
[[nodiscard]] inline std::optional<NoiseEnergyInterval> noise_nb2_energy_reference(
    NoiseNormPremise p,bool independently_justified)noexcept{
    using namespace declip_context_detail;
    namespace impact=dehum_impact_exact_detail;
    if(!independently_justified)return {};
    const auto l=sum(p.lower),u=sum(p.upper),b=sum(p.contamination);
    if(!l||!u||!b||l->negative||u->negative||b->negative||compare(*l,*u)>0)return {};
    const auto lower=add(*l,negate(*b)),upper=add(*u,*b);
    if(!lower||!upper)return {};
    const auto square=[](const Units& x,impact::Energy& out){
        impact::Units a{};
        for(std::size_t j=0;j<x.magnitude.size();++j){
            a[2*j]=static_cast<std::uint32_t>(x.magnitude[j]);
            a[2*j+1]=static_cast<std::uint32_t>(x.magnitude[j]>>32);
        }
        return impact::add_product(out,a,a);
    };
    NoiseEnergyInterval out{};
    if(!lower->negative&&!square(*lower,out.lower))return {};
    if(!square(*upper,out.upper))return {};
    return out;
}
// An explicit per-bin enclosure on one fixed NK grid. Missing or
// rejected independent evidence in any bin withholds the entire result.
// No nominal profile substitution, transfer or coefficient selection.
[[nodiscard]] inline std::optional<std::vector<NoiseEnergyInterval>>
noise_nb2_profile_reference(std::int64_t window,
    std::span<const NoiseNormPremise> premises,std::span<const std::uint8_t> justified,
    std::size_t bin_cap,const std::atomic<bool>* cancellation=nullptr){
    if(noise_bank_detail::stopped(cancellation)||window<4||window%4||
       premises.size()!=static_cast<std::uint64_t>(window/2)+1||
       premises.size()!=justified.size()||premises.size()>bin_cap)return {};
    try{
        std::vector<NoiseEnergyInterval> out;
        out.reserve(premises.size());
        for(std::size_t j=0;j<premises.size();++j){
            if(noise_bank_detail::stopped(cancellation)||justified[j]!=1U)return {};
            auto interval=noise_nb2_energy_reference(premises[j],true);
            if(!interval)return {};
            out.push_back(std::move(*interval));
        }
        if(noise_bank_detail::stopped(cancellation))return {};
        return out;
    }catch(...){return {};}
}
} // namespace rgsml::dsp::internal
