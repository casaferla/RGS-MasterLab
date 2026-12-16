#include "engine_v3/gain_residual_step.hpp"
#include <cassert>
#include <limits>
#ifdef NDEBUG
#error V3 residual step witness requires assertions
#endif
namespace v3=rgsml::app::l3_automatch::engine_v3;
int main(){
    const auto a=v3::bounded_gain_residual_step(-14,-18,.25,-1,1);
    assert(a&&a->signed_residual_db==4&&a->delta_db==1);
    const auto b=v3::bounded_gain_residual_step(-18,-14,.25,-1,1);
    assert(b&&b->delta_db==-1);
    const auto c=v3::bounded_gain_residual_step(-14,-18,std::pow(10.,-1.5/20.),-1,2);
    assert(c&&std::abs(c->delta_db-.5)<1e-12);
    assert(!v3::bounded_gain_residual_step(-14,-14,.25,-1,1));
    assert(!v3::bounded_gain_residual_step(-14,-18,0,-1,1));
    assert(!v3::bounded_gain_residual_step(-14,-18,1,-1,1));
    assert(!v3::bounded_gain_residual_step(-14,-18,.25,-1,0));
    assert(!v3::bounded_gain_residual_step(-14,-18,.25,-1,7));
    assert(!v3::bounded_gain_residual_step(std::numeric_limits<double>::quiet_NaN(),-18,.25,-1,1));
}
