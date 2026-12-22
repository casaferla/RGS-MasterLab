#pragma once
#include "l3_canonical_mbeq_v2_fit.hpp"
#include "l3_m09_native_dynamic_seed.hpp"
#include <limits>

namespace rgsml::app::l3_automatch::canonical::mbeq_v2 {
// Preserve ordered identities and shape. Strength affects gains only.
[[nodiscard]] inline std::optional<dsp::MultiBandEqParameters> scaled_payload(
    const dsp::MultiBandEqParameters& eq,double factor) {
    if(!std::isfinite(factor)||factor<=0.0||factor>1.0)return {};
    std::vector<dsp::EqBandParameters> bands;
    for(const auto& band:eq.bands()){
        const auto* bell=std::get_if<dsp::BellPayload>(&band.payload());
        if(!bell||band.routing()!=dsp::EqRouting::STEREO)return {};
        auto p=*bell;p.gain_db*=factor;
        const auto next=dsp::EqBandParameters::create(band.band_id(),band.enabled(),
            band.filter_type(),band.routing(),p);
        if(!next)return {};
        bands.push_back(*next.value());
    }
    const auto out=dsp::MultiBandEqParameters::create(std::move(bands));
    return out?std::optional{*out.value()}:std::nullopt;
}
// Diagnostic band-integrated approximation, not an actual D10
// measurement or M11 receipt. The per-frame matrix is immutable.
// A static EQ changes the frame's common energy as well as each band.
struct D10Projection final {
    double strength{},tonal_loss{},tonal_excess{},max_d10_excess{},energy_db{};
    std::size_t protected_count{};
    std::vector<std::pair<std::size_t,double>> protected_values;
};
[[nodiscard]] inline std::optional<D10Projection> project_d10(
    const a::m11_frozen::NativeFixedPopulation& fixed,
    const a::m08_frozen::AmountConfig& amount,
    const Fit& fit,double strength,const std::atomic<bool>* cancellation=nullptr) {
    const auto stopped=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||!fit.payload||!fixed.measured_fixed_spectral_energy||!fixed.measured_fixed_tonal_spectrum||
       !fixed.original_definition_authority||fixed.exact_definition_authority_content.empty()||
       a::m10_frozen::exact_original_native_definition_content(*fixed.original_definition_authority)!=fixed.exact_definition_authority_content)return {};
    const auto& carrier=*fixed.measured_fixed_spectral_energy;
    const auto& source=*fixed.measured_fixed_tonal_spectrum;
    const auto& defs=*fixed.original_definition_authority;
    if(carrier.sample_rate!=source.sample_rate_hz||source.mean_linear_psd.size()<3U)return {};
    const auto guard=a::m11_frozen::bind_native_fixed_to_candidate(fixed,fixed.measured_fixed,amount);
    if(!guard)return {};
    std::size_t offset=0U;
    const a::m08_frozen::AuthenticatedPairSlot* d10=nullptr;
    for(const auto& slot:fixed.measured_fixed){
        if(slot.binding_id=="rgsml.reference-match.binding.dynamics.d10"){d10=&slot;break;}
        offset+=slot.configured.size();
    }
    if(!d10||offset+carrier.grid.size()>guard->size()||
       !a::m09_frozen::native_fixed_spectral_carrier_matches(carrier,*d10))return {};
    const auto common=defs.t02_t06.exact_common;
    const auto floor=defs.t02_t06.exact_accepted_density_floor;
    const auto& grid=defs.t01.authoritative_primary_grid;
    const auto zero=can::predict_m20_tonal(source,common,floor,grid);
    const auto targets=zero?can::tonal_prediction_targets(fixed,amount,*zero):std::nullopt;
    const auto rate=core::SampleRate::create(source.sample_rate_hz);
    if(!zero||!targets||!rate)return {};
    const auto eq=scaled_payload(*fit.payload,strength);
    if(!eq)return {};
    const double fs=static_cast<double>(source.sample_rate_hz);
    const double df=fs/static_cast<double>(2U*(source.mean_linear_psd.size()-1U));
    double upper=common.high_hz;
    for(const auto& b:carrier.grid){
        if(!std::isfinite(b.low_hz)||!std::isfinite(b.high_hz)||b.low_hz<0.0||
           b.high_hz<=b.low_hz||b.high_hz>0.45*fs)return {};
        upper=(std::max)(upper,b.high_hz);
    }
    std::vector<double> hz;
    for(std::size_t k=0;k<source.mean_linear_psd.size();++k){
        const auto f=static_cast<double>(k)*df;
        if(f-df/2.0>=upper)break;
        hz.push_back((std::min)(f,0.45*fs));
    }
    const auto response=dsp::evaluate_multiband_eq_response(*eq,hz,*rate.value());
    if(stopped()||!response||response.value()->size()!=hz.size())return {};
    std::vector<double> delta;
    delta.reserve(hz.size());
    for(const auto& p:*response.value())delta.push_back(p.magnitude_db);
    auto shaped=source;
    for(std::size_t k=0;k<delta.size();++k){
        const auto power=std::pow(10.0,delta[k]/10.0);
        if(!std::isfinite(power)||power<=0.0)return {};
        shaped.mean_linear_psd[k]*=power;
    }
    const auto pred=can::predict_m20_tonal(shaped,common,floor,grid);
    if(!pred)return {};
    const auto loss=can::predictive_tonal_loss(*targets,*pred);
    const auto excess=can::predictive_tonal_max_guard_excess(*targets,*pred);
    if(!loss||!excess||!(pred->common_energy>0.0)||!(zero->common_energy>0.0))return {};
    std::vector<double> multipliers;
    for(const auto& b:carrier.grid){
        const auto before=can::predictive_psd_band_energy(source.mean_linear_psd,fs,df,b.low_hz,b.high_hz);
        const auto after=can::predictive_psd_band_energy(shaped.mean_linear_psd,fs,df,b.low_hz,b.high_hz);
        if(!before||!after)return {};
        // An identically zero band carries no power in this projection.
        if(*before==0.0&&*after==0.0){multipliers.push_back(1.0);continue;}
        if(!(*before>0.0)||!(*after>0.0))return {};
        multipliers.push_back(*after/(*before));
    }
    auto frames=carrier.energy;
    for(auto& row:frames){
        if(stopped()||row.size()!=multipliers.size())return {};
        for(std::size_t j=0;j<row.size();++j)if(row[j]){
            *row[j]*=multipliers[j];
            if(!std::isfinite(*row[j]))return {};
        }
    }
    const auto projected=a::m05m06_real::reduce_native_spectral_d10_d12(
        frames,carrier.grid.size(),true,carrier.active_pcm_frames,carrier.sample_rate,carrier.ordinals);
    if(projected.source_reason!=a::m05m06_real::SpectralNativeReason::ready||
       projected.canonical_band_results.size()!=carrier.grid.size())return {};
    D10Projection out;
    out.strength=strength;out.tonal_loss=*loss;out.tonal_excess=*excess;
    out.energy_db=10.0*std::log10(pred->common_energy/zero->common_energy);
    for(std::size_t j=0;j<carrier.grid.size();++j){
        auto g=(*guard)[offset+j];
        if(!g.required_in_frozen_k||!g.protected_by_m11_mask)continue;
        const auto& v=projected.canonical_band_results[j];
        const auto& p=d10->configured[j];
        if(!v.d10_d11_d12_z[0]||
           v.exact_frame_population_identity!=p.candidate_native.population_identity||
           p.candidate_native.valid_count!=std::optional<std::uint64_t>{v.valid_native_counts[0]})return {};
        g.candidate_z=*v.d10_d11_d12_z[0];
        const auto e=a::m11_frozen::protected_v1_excess(g);
        if(!e)return {};
        // Half-margin reserve is a proposal heuristic; final M11 is
        // evaluated on actual PCM with its unchanged full allowance.
        out.max_d10_excess=(std::max)(out.max_d10_excess,
            (std::max)(0.0,*e-0.5*g.artistic_soft_margin));
        ++out.protected_count;
        out.protected_values.emplace_back(j,g.candidate_z);
    }
    if(!std::isfinite(out.energy_db))return {};
    return out;
}
[[nodiscard]] inline std::optional<D10Projection> select_d10(
    const a::m11_frozen::NativeFixedPopulation& fixed,
    const a::m08_frozen::AmountConfig& amount,const Fit& fit,const std::atomic<bool>* cancellation=nullptr) {
    std::optional<D10Projection> best;
    for(double factor:{1.0,0.8,0.6,0.4,0.2,0.1}){
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        const auto p=project_d10(fixed,amount,fit,factor,cancellation);
        if(!p||p->tonal_excess>1e-9||p->max_d10_excess>1e-9||
           p->tonal_loss+1e-9>=fit.zero_loss)continue;
        if(!best||p->tonal_loss<best->tonal_loss)best=p;
    }
    return best;
}
// The capacity is a hypothesis choice, not a graph count limit. Evaluate
// increasingly expressive fits on the same immutable Fixed. Use the same
// owner IDs across alternatives. Every result remains only a proposal.
struct AdaptiveProposal final {
    Fit fitted;
    D10Projection projected;
    dsp::MultiBandEqParameters parameters;
    double proxy_cost{};
    [[nodiscard]] constexpr bool authorizes_apply()const noexcept{return false;}
};
[[nodiscard]] inline std::optional<AdaptiveProposal> adaptive_proposal(
    const a::m11_frozen::NativeFixedPopulation& fixed,
    const a::m08_frozen::AmountConfig& amount,std::span<const core::Uuid> owner_band_ids,
    const std::atomic<bool>* cancellation=nullptr,std::size_t capacity=32U) {
    if(owner_band_ids.size()!=32U||capacity==0U||capacity>32U)return {};
    const std::set<core::Uuid> unique(owner_band_ids.begin(),owner_band_ids.end());
    if(unique.size()!=owner_band_ids.size()||
       std::any_of(owner_band_ids.begin(),owner_band_ids.end(),[](const auto& id){return id.is_nil();}))return {};
    std::optional<AdaptiveProposal> best;
    std::array<std::size_t,3> caps{(std::min)(6U,static_cast<unsigned>(capacity)),(std::min)(24U,static_cast<unsigned>(capacity)),capacity};
    std::size_t prior=0U;
    for(const auto cap:caps){
        if(cap==prior)continue;
        prior=cap;
        if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
        // Keep every legacy fit; add a wider full-band hypothesis at the
        // largest permitted capacity. Only measured native screening can
        // admit the resulting graph; no protected/stereo/peak gate changes.
        for(const auto geometry:{FitGeometry::legacy_bass_flat,FitGeometry::multiscale}){
            if(geometry==FitGeometry::multiscale&&cap!=capacity)continue;
            const auto candidate=fit(fixed,amount,owner_band_ids.first(cap),cancellation,geometry);
            if(!candidate||!candidate->payload)continue;
            const auto projection=select_d10(fixed,amount,*candidate,cancellation);
            if(!projection)continue;
            const auto scaled=scaled_payload(*candidate->payload,projection->strength);
            if(!scaled)continue;
            // The fit already carries a small gain regularizer. Recompute it
            // on the scaled payload, not the unscaled trial; equal proxy cost
            // retains the fewer active bands, without a new hard score gate.
            double cost=projection->tonal_loss;
            for(const auto& band:scaled->bands()){
                const auto* bell=std::get_if<dsp::BellPayload>(&band.payload());
                if(!bell)return {};
                cost+=0.0001*std::abs(bell->gain_db);
            }
            if(!std::isfinite(cost)||cost>=candidate->zero_loss)continue;
            if(!best||cost<best->proxy_cost||
               (cost==best->proxy_cost&&scaled->bands().size()<best->parameters.bands().size()))
                best=AdaptiveProposal{*candidate,*projection,*scaled,cost};
        }
    }
    if(cancellation&&cancellation->load(std::memory_order_acquire))return {};
    return best;
}
} // namespace rgsml::app::l3_automatch::canonical::mbeq_v2
