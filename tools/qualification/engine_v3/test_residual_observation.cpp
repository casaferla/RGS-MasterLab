#include "engine_v3/residual_observation.hpp"
#include <cassert>
#ifdef NDEBUG
#error V3 residual tests require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;
Fingerprint id(std::uint8_t v){Fingerprint f{};f[0]=v;return f;}
int main(){
    const PredictionContext ctx{id(1),id(2),id(3),id(4),id(5),id(6),48000U,1024U,2U,1U,3U};
    const FeatureKey feature{1U,2U,Quantity::decibels};
    Prediction p{ctx,id(7),id(8),prediction_contract_version,
        {feature,Support::approximate_local_model,Refusal::none,2.0,ErrorRadius{0.5,RadiusKind::empirical_radius,id(9)}}};
    LocalMeasurement m{ctx,id(7),id(10),id(11),feature,2.25};
    assert(p.valid()&&m.valid());
    const auto r=local_residual(p,m);
    assert(r&&r->signed_error==0.25&&r->absolute_error==0.25&&r->within_radius==true);
    ResidualAccumulator acc({id(12),id(8),id(3),id(13),feature,48000U,2U,Support::approximate_local_model});
    assert(acc.add(p,m,id(13)));
    m.value=1.0;m.output_pcm=id(14);m.measurement_receipt=id(15);
    assert(acc.add(p,m,id(13)));
    p.cell.radius.reset();m.value=2.0;m.output_pcm=id(16);m.measurement_receipt=id(17);
    assert(acc.add(p,m,id(13)));
    const auto s=acc.summary();
    assert(s.observations==3U&&s.radius_observations==2U&&s.radius_hits==1U);
    assert(std::abs(s.mean_absolute_error-1.25/3.0)<1e-14);
    assert(std::abs(s.mean_signed_error+0.25)<1e-14&&s.maximum_absolute_error==1.0);
    assert(!acc.add(p,m,id(99)));
    m.context.stage_input_pcm=id(99);assert(!acc.add(p,m,id(13)));
    m.context=ctx;m.candidate_graph=id(99);assert(!acc.add(p,m,id(13)));
    m.candidate_graph=id(7);m.feature.component=99U;assert(!acc.add(p,m,id(13)));
    m.feature=feature;m.output_pcm={};assert(!acc.add(p,m,id(13)));
    assert(acc.summary().observations==3U&&!acc.authorizes_apply());
}
