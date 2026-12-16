#include "engine_v3/finite_window_prediction.hpp"
#include <cassert>
#include <limits>
#include <vector>
#ifdef NDEBUG
#error V3 window witnesses require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;
int main(){
    constexpr std::size_t n=256U;
    std::vector<double> l(n),r(n),delayed(n),zeros(n);
    const WindowBin grid{48000U,n,7U,AnalysisWindow::rectangular};
    for(std::size_t i=0;i<n;++i){
        const auto phase=2.0*std::numbers::pi_v<double>*7.0*static_cast<double>(i)/static_cast<double>(n);
        l[i]=0.5*std::cos(phase);r[i]=0.25*std::sin(phase);
    }
    const auto x=window_phasor(grid,l,r);assert(x);
    assert(std::abs(x->left-Complex{0.25,0.0})<1e-13);
    assert(std::abs(x->right-Complex{0.0,-0.125})<1e-13);
    const auto p=predict_window_bin(grid,Transfer2{},*x);assert(p);
    const auto res=window_residual(*p,grid,*x);assert(res);
    assert(std::abs(res->actual_total-res->predicted_total)<1e-13);
    assert(p->support==Support::approximate_local_model);
    // Exact one-sample delay, but a finite window truncates the impulse.
    std::fill(l.begin(),l.end(),0.0);l.back()=1.0;
    const auto impulse=window_phasor(grid,l,zeros);assert(impulse);
    const auto h=routed_transfer(SpectralRoute::stereo,std::polar(1.0,
        -2.0*std::numbers::pi_v<double>*7.0/static_cast<double>(n)));assert(h);
    const auto q=predict_window_bin(grid,*h,*impulse);assert(q);
    const auto measured=window_phasor(grid,delayed,zeros);assert(measured);
    const auto residual=window_residual(*q,grid,*measured);assert(residual);
    assert(residual->predicted_total>0.0&&residual->actual_total==0.0);
    auto wrong=grid;wrong.window=AnalysisWindow::periodic_hann;
    assert(!window_residual(*q,wrong,*measured));
    l[0]=std::numeric_limits<double>::quiet_NaN();
    assert(!window_phasor(grid,l,r));
    assert(!window_phasor(grid,std::span<const double>(l).first(16U),r));
}
