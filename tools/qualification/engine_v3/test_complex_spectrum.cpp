#include "engine_v3/complex_spectral_prediction.hpp"
#include <cassert>
#include <limits>
#ifdef NDEBUG
#error V3 spectral tests require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;

bool near(Complex a,Complex b){
    return std::abs(a-b)<=2e-13*(1.0+std::max(std::abs(a),std::abs(b)));
}
CrossSpectrum measure(std::span<const ComplexStereo> x){
    CrossSpectrum c;
    for(const auto& v:x){
        c.left_power+=std::norm(v.left);
        c.right_power+=std::norm(v.right);
        c.lr+=v.left*std::conj(v.right);
    }
    const auto n=static_cast<double>(x.size());
    return {c.left_power/n,c.right_power/n,c.lr/n};
}
int main(){
    const std::array<ComplexStereo,3> x{{{{0.25,0.6},{-0.1,0.4}},
        {{0.2,-0.3},{0.5,-0.6}},{{-0.4,0.1},{0.3,0.5}}}};
    const auto c=measure(x);
    assert(std::abs(c.lr.imag())>0.01);
    const Complex h1{1.2,0.5},h2{0.6,-0.4};
    const auto a=routed_transfer(SpectralRoute::left,h1);
    const auto b=routed_transfer(SpectralRoute::side,h2);
    assert(a&&b);
    const auto h=compose(*b,*a),reverse=compose(*a,*b);
    assert(h&&reverse&&!near(h->lr,reverse->lr));
    std::array<ComplexStereo,3> y{};
    for(std::size_t i=0;i<x.size();++i){
        const auto l=h1*x[i].left,r=x[i].right;
        const auto m=(l+r)/std::sqrt(2.0),s=(l-r)/std::sqrt(2.0);
        y[i]={(m+h2*s)/std::sqrt(2.0),(m-h2*s)/std::sqrt(2.0)};
        const auto p=apply_transfer(*h,x[i]);assert(p);
        assert(near(p->left,y[i].left)&&near(p->right,y[i].right));
    }
    const auto expected=measure(y);
    const auto p=propagate_spectrum(*h,c);
    assert(p&&near(p->left_power,expected.left_power)&&
        near(p->right_power,expected.right_power)&&near(p->lr,expected.lr));
    for(auto route:{SpectralRoute::stereo,SpectralRoute::left,SpectralRoute::right,
                    SpectralRoute::mid,SpectralRoute::side}){
        const auto t=routed_transfer(route,h1);assert(t);
        const auto v=propagate_spectrum(*t,c);assert(v);
        std::array<ComplexStereo,3> z{};
        for(std::size_t i=0;i<x.size();++i){
            auto s=apply_transfer(*t,x[i]);assert(s);z[i]=*s;
        }
        const auto e=measure(z);
        assert(near(v->left_power,e.left_power)&&near(v->right_power,e.right_power)&&near(v->lr,e.lr));
    }
    const auto mute=ms_transfer({2.0,0.0},{});assert(mute);
    const auto mono=propagate_spectrum(*mute,c);assert(mono);
    assert(near(mono->left_power,mono->right_power)&&near(mono->lr,mono->left_power));
    const auto silence=propagate_spectrum(*h,{0.0,0.0,{}});assert(silence&&silence->left_power==0.0);
    const auto rankone=propagate_spectrum(*h,{1.0,1.0,{0.0,1.0}});assert(rankone);
    assert(!factor_spectrum({1.0,1.0,{1.01,0.0}}));
    assert(factor_spectrum({1.0,1.0,{1.0+psd_roundoff/2.0,0.0}}));
    assert(!factor_spectrum({0.0,1.0,{1e-10,0.0}}));
    assert(!factor_spectrum({-1.0,1.0,{}}));
    assert(!factor_spectrum({1.0,std::numeric_limits<double>::infinity(),{}}));
    assert(!routed_transfer(static_cast<SpectralRoute>(255U),h1));
    assert(!routed_transfer(SpectralRoute::stereo,{std::numeric_limits<double>::quiet_NaN(),0.0}));
    assert(!spectral_authorizes_apply());
}
