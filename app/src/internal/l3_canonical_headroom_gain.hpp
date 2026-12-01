#pragma once
#include "l3_canonical_seed_stream.hpp"
#include <cmath>

namespace rgsml::app::l3_automatch::canonical {
// A scheduling hint from the independently measured Fixed peak and
// positive L01 residual. Never a claim that the input gain scales a
// nonlinear output exactly. Leave a small reserve and remeasure all
// candidates against the unchanged independent ceiling.
[[nodiscard]] inline std::optional<std::vector<double>> headroom_gain_fractions(
    double fixed_peak_linear,double ceiling_db_tp,double positive_residual_db,double prior_gain_db) {
    if(!std::isfinite(fixed_peak_linear)||fixed_peak_linear<=0.0||
       !std::isfinite(ceiling_db_tp)||ceiling_db_tp>0.0||
       !std::isfinite(positive_residual_db)||positive_residual_db<=0.0||positive_residual_db>6.0||
       !std::isfinite(prior_gain_db)||prior_gain_db< -6.0||prior_gain_db>6.0)return {};
    constexpr double reserve_db=0.1;
    const auto room=ceiling_db_tp-20.0*std::log10(fixed_peak_linear)-reserve_db;
    const auto correction=(std::min)({positive_residual_db,room,6.0-prior_gain_db});
    std::vector<double> fractions;
    if(!std::isfinite(correction))return {};
    if(correction<=0.0||correction>=positive_residual_db)return fractions;
    fractions.push_back(correction/positive_residual_db);
    fractions.push_back(fractions.front()*0.5);
    return fractions;
}
// Insert after the first legal pure gain request, before joint seeds.
// No change to original requests or to P2, and no new seed if the
// baseline itself has no positive headroom.
[[nodiscard]] inline bool insert_headroom_gain_hypotheses(const Baseline& baseline,
    const m09_frozen::NativeFamilySeedBank& bank,const SeedPermissions& permissions,
    double fixed_peak_linear,double ceiling_db_tp,std::vector<SeedRequest>& order) {
    using L=m09_frozen::LoudnessMode;
    if(order.empty()||order.size()>800U||!baseline.matches(baseline.chain,baseline.bindings)||
       !inspect(baseline.chain,baseline.bindings).usable()||
       std::any_of(order.begin(),order.end(),[](const auto& req){return req.gain_fraction!=1.0;}))return false;
    if(!bank.gain||bank.gain->payload.gain_db()<=0.0)return true;
    const auto& prior=std::get<dsp::GainParameters>(baseline.bindings[0].parameters);
    const auto prior_db=baseline.chain.instances()[0].active()?prior.gain_db():0.0;
    const auto fractions=headroom_gain_fractions(fixed_peak_linear,ceiling_db_tp,bank.gain->payload.gain_db(),prior_db);
    if(!fractions)return false;
    const auto it=std::find_if(order.begin(),order.end(),[&](const auto& req){
        const auto roles=m09_frozen::ordered_abstract_roles(req.family);
        return req.gain_destination==GainDestination::input_gain&&req.family.loudness==L::gain&&roles.size()==1U;
    });
    if(it==order.end()||fractions->empty())return true;
    std::vector<SeedRequest> added;
    for(const auto fraction:*fractions) {
        auto req=*it;req.gain_fraction=fraction;
        if(canonical_seed_family(baseline,bank,req.family,permissions,req.gain_destination,
                                 req.allow_combined_stereo_hypothesis,req.gain_fraction))added.push_back(req);
    }
    if(added.size()>800U-order.size())return false;
    order.insert(it+1,added.begin(),added.end());
    return true;
}
// Separate opt-in experiment: keep every original request and insert one
// joint hypothesis immediately after the first legal fractional pure
// gain. In particular, do not assume Fixed peak predicts the nonlinear
// composite output. All candidates still undergo complete native gates.
[[nodiscard]] inline bool insert_joint_headroom_gain_hypothesis(const Baseline& baseline,
    const m09_frozen::NativeFamilySeedBank& bank,const SeedPermissions& permissions,
    std::vector<SeedRequest>& order) {
    using L=m09_frozen::LoudnessMode;
    if(order.empty()||order.size()>800U)return false;
    const auto pure=std::find_if(order.begin(),order.end(),[&](const auto& req){
        return req.gain_destination==GainDestination::input_gain&&req.family.loudness==L::gain&&
            req.gain_fraction>0.0&&req.gain_fraction<1.0&&
            m09_frozen::ordered_abstract_roles(req.family).size()==1U&&
            canonical_seed_family(baseline,bank,req.family,permissions,
                req.gain_destination,req.allow_combined_stereo_hypothesis,req.gain_fraction).has_value();
    });
    if(pure==order.end())return true; // no measured partial headroom proposal
    if(std::any_of(order.begin(),order.end(),[](const auto& req){
        return req.gain_fraction!=1.0&&m09_frozen::ordered_abstract_roles(req.family).size()!=1U;
    }))return false; // no repeated injection
    const auto fraction=pure->gain_fraction;
    for(const auto& req:order) {
        if(req.gain_destination!=GainDestination::input_gain||req.family.loudness!=L::gain||
           req.gain_fraction!=1.0||m09_frozen::ordered_abstract_roles(req.family).size()<2U)continue;
        auto joint=req;joint.gain_fraction=fraction;
        if(!canonical_seed_family(baseline,bank,joint.family,permissions,
            joint.gain_destination,joint.allow_combined_stereo_hypothesis,joint.gain_fraction))continue;
        if(order.size()==800U)return false;
        order.insert(pure+1,std::move(joint));
        return true;
    }
    return true; // no legal joint proposal, not a fabricated success
}
} // namespace rgsml::app::l3_automatch::canonical
