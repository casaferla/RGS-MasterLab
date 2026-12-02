#pragma once
#include "l3_canonical_diverse_joint_schedule.hpp"
#include "l3_canonical_headroom_gain.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Keep standalone domain probes, then reserve room for the specific
// DEQ+TS hypothesis. No compressor or extra module is required.
// Gain fractions are derived from measured Fixed headroom and the
// native L01 residual, never copied from a particular song.
[[nodiscard]] inline bool insert_dynamics_pair_hypotheses(
    const Baseline& baseline,const m09_frozen::NativeFamilySeedBank& bank,
    const DomainSeedRequests& requests,const SeedPermissions& permissions,
    std::optional<double> fixed_peak,double ceiling,std::vector<SeedRequest>& order) {
    namespace m=m09_frozen;
    if(order.empty()||order.size()>800U)return false;
    if(bank.spectral.empty()||!bank.spectral.front().canonical_expansion_payload)return true;
    SeedRequest pair;
    pair.family.spectral_dynamic_eq_prefix=1U;
    // Prefer a balanced attack/sustain hypothesis if independently available.
    auto micro_requests=requests[1];
    std::stable_partition(micro_requests.begin(),micro_requests.end(),[](const auto& req){
        return req.family.micro==m::MicroMode::balanced;
    });
    for(const auto& req:micro_requests) {
        if(req.family.micro==m::MicroMode::none)continue;
        auto candidate=pair;candidate.family.micro=req.family.micro;
        if(canonical_seed_family(baseline,bank,candidate.family,permissions)) {
            pair=candidate;break;
        }
    }
    if(pair.family.micro==m::MicroMode::none)return true;
    std::vector<SeedRequest> added{pair};
    if(fixed_peak&&bank.gain&&!requests[3].empty()&&bank.gain->payload.gain_db()>0.0) {
        const auto& prior=std::get<dsp::GainParameters>(baseline.bindings[0].parameters);
        const double current=baseline.chain.instances()[0].active()?prior.gain_db():0.0;
        const double residual=bank.gain->payload.gain_db();
        const auto fractions=headroom_gain_fractions(*fixed_peak,ceiling,residual,current);
        if(!fractions)return false;
        // An empty fractional schedule can mean either no headroom or
        // full residual fits. Distinguish those two physical cases.
        const double room=ceiling-20.0*std::log10(*fixed_peak)-0.1;
        std::vector<double> probes=*fractions;
        if(probes.empty()&&room>=residual&&current+residual<=6.0)probes={1.0,0.5};
        // Fixed peak is not an upper bound after nonlinear DEQ/TS.
        // A modest additional hypothesis may be safe even when the
        // Fixed-only scalar reserve is exhausted; native M16 decides.
        const double exploratory=(std::min)({residual,1.5,6.0-current});
        if(exploratory>0.0&&(probes.empty()||probes.front()*residual<exploratory)) {
            probes={exploratory/residual,exploratory/(2.0*residual)};
        }
        for(double fraction:probes) {
            auto joint=pair;joint.family.loudness=m::LoudnessMode::gain;joint.gain_fraction=fraction;
            if(canonical_seed_family(baseline,bank,joint.family,permissions,joint.gain_destination,false,fraction))
                added.push_back(joint);
        }
    }
    if(added.size()>800U-order.size())return false;
    const auto first_round=static_cast<std::size_t>(std::count_if(requests.begin(),requests.end(),
        [](const auto& items){return !items.empty();}));
    if(first_round>order.size())return false;
    order.insert(order.begin()+static_cast<std::ptrdiff_t>(first_round),added.begin(),added.end());
    return true;
}
} // namespace rgsml::app::l3_automatch::canonical
