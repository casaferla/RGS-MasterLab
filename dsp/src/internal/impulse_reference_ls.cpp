#include "impulse_reference_ls.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace rgsml::dsp::internal {
namespace {
bool stopped(const std::atomic<bool>* flag) noexcept {
    return flag&&flag->load(std::memory_order_acquire);
}
bool all_finite(std::span<const double> values) noexcept {
    return std::all_of(values.begin(),values.end(),[](double x){return std::isfinite(x);});
}
}
std::optional<std::vector<double>> impulse_reference_least_squares(
    std::span<const double> matrix,std::size_t rows,std::size_t cols,
    std::span<const double> rhs,double rcond,std::size_t budget,
    const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||cols==0||rows<cols||budget==0||
       rows>(std::numeric_limits<std::size_t>::max)()/cols||
       matrix.size()!=rows*cols||rhs.size()!=rows||
       !std::isfinite(rcond)||rcond<=0.0||rcond>=1.0||
       !all_finite(matrix)||!all_finite(rhs))return {};
    try{
        std::vector<double> b(matrix.begin(),matrix.end()),v(cols*cols,0.0);
        for(std::size_t j=0;j<cols;++j)v[j*cols+j]=1.0;
        // Numerical convergence criterion only, distinct from the explicit
        // singular-value rank cutoff. Its adequacy needs independent tests.
        constexpr double tol=8.0*std::numeric_limits<double>::epsilon();
        bool converged=false;
        for(std::size_t sweep=0;sweep<budget;++sweep){
            bool rotated=false;
            for(std::size_t p=0;p<cols;++p)for(std::size_t q=p+1;q<cols;++q){
                if(stopped(cancel))return {};
                double alpha=0.0,beta=0.0,gamma=0.0;
                for(std::size_t i=0;i<rows;++i){
                    const double a=b[i*cols+p],z=b[i*cols+q];
                    alpha+=a*a;beta+=z*z;gamma+=a*z;
                }
                if(!std::isfinite(alpha)||!std::isfinite(beta)||!std::isfinite(gamma))return {};
                if(alpha==0.0||beta==0.0)continue;
                const double scale=std::sqrt(alpha)*std::sqrt(beta);
                if(!std::isfinite(scale))return {};
                if(std::abs(gamma)<=tol*scale)continue;
                // Stable rotation angle without a squared large quotient.
                const double diff=beta-alpha;
                const double twice=2.0*gamma;
                if(!std::isfinite(diff)||!std::isfinite(twice))return {};
                const double hyp=std::hypot(diff,twice);
                if(!std::isfinite(hyp)||hyp==0.0)return {};
                const double tangent=diff==0.0?std::copysign(1.0,gamma):
                    twice/(diff+std::copysign(hyp,diff));
                if(!std::isfinite(tangent)||tangent==0.0)return {};
                const double cosine=1.0/std::hypot(1.0,tangent),sine=tangent*cosine;
                for(std::size_t i=0;i<rows;++i){
                    const double a=b[i*cols+p],z=b[i*cols+q];
                    b[i*cols+p]=cosine*a-sine*z;b[i*cols+q]=sine*a+cosine*z;
                }
                for(std::size_t i=0;i<cols;++i){
                    const double a=v[i*cols+p],z=v[i*cols+q];
                    v[i*cols+p]=cosine*a-sine*z;v[i*cols+q]=sine*a+cosine*z;
                }
                rotated=true;
            }
            if(!rotated){converged=true;break;}
        }
        if(!converged||!all_finite(b)||!all_finite(v))return {};
        std::vector<double> sigma(cols,0.0),projection(cols,0.0);
        for(std::size_t j=0;j<cols;++j){
            if(stopped(cancel))return {};
            double norm=0.0;
            for(std::size_t i=0;i<rows;++i)norm=std::hypot(norm,b[i*cols+j]);
            if(!std::isfinite(norm)||norm==0.0)return {};
            sigma[j]=norm;
        }
        const double largest=*std::max_element(sigma.begin(),sigma.end());
        for(std::size_t j=0;j<cols;++j){
            if(!(sigma[j]/largest>rcond))return {};
            double dot=0.0;
            for(std::size_t i=0;i<rows;++i)dot+=(b[i*cols+j]/sigma[j])*rhs[i];
            projection[j]=dot/sigma[j];
            if(!std::isfinite(projection[j]))return {};
        }
        std::vector<double> result(cols,0.0);
        for(std::size_t i=0;i<cols;++i){
            for(std::size_t j=0;j<cols;++j)result[i]+=v[i*cols+j]*projection[j];
            if(!std::isfinite(result[i]))return {};
        }
        if(stopped(cancel))return {};
        return result;
    }catch(...){return {};}
}
}
