#include "declip_burg_reference.hpp"
#include "declip_checked_rn.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace rgsml::dsp::internal {
namespace {
bool stopped(const std::atomic<bool>* flag) noexcept {
    return flag&&flag->load(std::memory_order_acquire);
}
bool finite_samples(std::span<const double> values) noexcept {
    return std::all_of(values.begin(),values.end(),[](double x){return std::isfinite(x);});
}
struct Checked final {
    bool ok=true;
    double get(std::optional<double> value) noexcept {
        if(!value){ok=false;return 0.0;}
        return *value;
    }
    double add(double a,double b) noexcept {return ok?get(declip_checked_add(a,b)):0.0;}
    double sub(double a,double b) noexcept {return ok?get(declip_checked_sub(a,b)):0.0;}
    double mul(double a,double b) noexcept {return ok?get(declip_checked_mul(a,b)):0.0;}
    double div(double a,double b) noexcept {return ok?get(declip_checked_div(a,b)):0.0;}
};
void local_failure(DeclipBurgLocalFailure* out,DeclipBurgLocalFailure value,
    const std::atomic<bool>* cancel) noexcept {
    if(out&&!stopped(cancel)&&declip_reference_rn_environment())*out=value;
}
bool valid_limit(double limit) noexcept {
    return std::isfinite(limit)&&limit>0.0&&limit<=1.0;
}
}
std::optional<DeclipBurgReference> declip_burg_centered_reference(
    std::span<const double> centered,std::size_t p,double lambda,
    double limit,const std::atomic<bool>* cancel,DeclipBurgLocalFailure* failure)
{
    if(failure)*failure=DeclipBurgLocalFailure::none;
    if(stopped(cancel)||!declip_reference_rn_environment()||p==0||p>=centered.size()||
       !std::isfinite(lambda)||lambda<0.0||!valid_limit(limit)||!finite_samples(centered))return {};
    try{
        std::vector<double> forward(centered.begin(),centered.end()),backward=forward;
        DeclipBurgReference result{0.0,lambda,{1.0},{}};
        result.reflections.reserve(p);
        Checked rn;
        for(std::size_t m=1;m<=p;++m){
            if(stopped(cancel))return {};
            const auto pairs=forward.size()-1;
            double cross=0.0,energy=0.0;
            for(std::size_t q=0;q<pairs;++q){
                if(stopped(cancel))return {};
                const double f=forward[q+1],b=backward[q];
                const auto fb=rn.mul(f,b);
                cross=rn.add(cross,fb);
                const auto ff=rn.mul(f,f);
                const auto bb=rn.mul(b,b);
                const auto pair_energy=rn.add(ff,bb);
                energy=rn.add(energy,pair_energy);
                if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            }
            const auto numerator=rn.mul(-2.0,cross);
            const auto denominator=rn.add(energy,lambda);
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            if(denominator<=0.0){local_failure(failure,DeclipBurgLocalFailure::denominator,cancel);return {};}
            const auto k=rn.div(numerator,denominator);
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            if(std::abs(k)>=limit){local_failure(failure,DeclipBurgLocalFailure::reflection,cancel);return {};}
            std::vector<double> next_f(pairs),next_b(pairs),next_a(m+1,0.0);
            next_a[0]=1.0;next_a[m]=k;
            for(std::size_t i=1;i<m;++i){
                const auto term=rn.mul(k,result.coefficients[m-i]);
                next_a[i]=rn.add(result.coefficients[i],term);
                if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            }
            for(std::size_t q=0;q<pairs;++q){
                if(stopped(cancel))return {};
                const auto kb=rn.mul(k,backward[q]);
                const auto kf=rn.mul(k,forward[q+1]);
                next_f[q]=rn.add(forward[q+1],kb);
                next_b[q]=rn.add(backward[q],kf);
                if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            }
            forward=std::move(next_f);backward=std::move(next_b);
            result.coefficients=std::move(next_a);
            result.reflections.push_back(k);
        }
        if(stopped(cancel))return {};
        return result;
    }catch(...){return {};}
}
std::optional<DeclipBurgReference> declip_burg_side_reference(
    std::span<const double> chronological,std::size_t p,std::size_t ratio,
    double ridge,double floor,double limit,bool reverse_for_fit,
    const std::atomic<bool>* cancel,DeclipBurgLocalFailure* failure)
{
    if(failure)*failure=DeclipBurgLocalFailure::none;
    if(stopped(cancel)||!declip_reference_rn_environment()||
       p==0||p>=chronological.size()||ratio==0||ratio>chronological.size()/p||
       !std::isfinite(ridge)||ridge<0.0||!std::isfinite(floor)||floor<0.0||
       !valid_limit(limit)||!finite_samples(chronological))return {};
    try{
        Checked rn;
        double sum=0.0;
        for(const auto x:chronological){
            if(stopped(cancel))return {};
            sum=rn.add(sum,x);
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
        }
        const auto n=static_cast<double>(chronological.size());
        const auto mean=rn.div(sum,n);
        std::vector<double> centered;
        centered.reserve(chronological.size());
        for(const auto x:chronological){
            if(stopped(cancel))return {};
            centered.push_back(rn.sub(x,mean));
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
        }
        if(reverse_for_fit)std::reverse(centered.begin(),centered.end());
        double squares=0.0;
        for(const auto x:centered){
            const auto square=rn.mul(x,x);
            squares=rn.add(squares,square);
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
        }
        const auto ms=rn.div(squares,n);
        if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
        if(ms<floor){local_failure(failure,DeclipBurgLocalFailure::energy_floor,cancel);return {};}
        const auto scaled=rn.mul(ridge,n);
        const auto lambda=rn.mul(scaled,std::max(ms,floor));
        if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
        auto result=declip_burg_centered_reference(centered,p,lambda,limit,cancel,failure);
        if(result)result->mean=mean;
        return result;
    }catch(...){return {};}
}
std::optional<std::vector<double>> declip_burg_predict_reference(
    std::span<const double> context,const DeclipBurgReference& model,
    std::size_t length,const std::atomic<bool>* cancel,DeclipBurgLocalFailure* failure)
{
    if(failure)*failure=DeclipBurgLocalFailure::none;
    if(stopped(cancel)||!declip_reference_rn_environment()||length==0||
       model.coefficients.size()<2||model.coefficients[0]!=1.0||
       !std::isfinite(model.mean)||!finite_samples(model.coefficients)||!finite_samples(context))return {};
    const auto p=model.coefficients.size()-1;
    if(context.size()<p||length>(std::numeric_limits<std::size_t>::max)()-p)return {};
    try{
        Checked rn;
        std::vector<double> history(context.end()-static_cast<std::ptrdiff_t>(p),context.end());
        history.reserve(p+length);
        std::vector<double> prediction;prediction.reserve(length);
        for(std::size_t j=0;j<length;++j){
            if(stopped(cancel))return {};
            double acc=0.0;
            for(std::size_t k=1;k<=p;++k){
                const auto centered=rn.sub(history[history.size()-k],model.mean);
                const auto term=rn.mul(model.coefficients[k],centered);
                acc=rn.add(acc,term);
                if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            }
            const auto value=rn.sub(model.mean,acc);
            if(!rn.ok){local_failure(failure,DeclipBurgLocalFailure::arithmetic,cancel);return {};}
            history.push_back(value);prediction.push_back(value);
        }
        if(stopped(cancel))return {};
        return prediction;
    }catch(...){return {};}
}

namespace {
struct RawMoments final { double peak,mean_square; };
std::optional<RawMoments> raw_moments(std::span<const double> a,
    std::span<const double> b,const std::atomic<bool>* cancel) noexcept {
    if(a.empty()||b.size()>(std::numeric_limits<std::size_t>::max)()-a.size())return {};
    const auto count=a.size()+b.size();
    // Reject unrepresentable count rather than changing the approved divisor.
    if constexpr(std::numeric_limits<std::size_t>::digits>53)
        if(count>9007199254740992ULL)return {};
    Checked rn;
    double peak=0.0,squares=0.0;
    for(const auto part:{a,b}){
        for(const auto x:part){
            if(stopped(cancel)||!std::isfinite(x))return {};
            peak=std::max(peak,std::abs(x));
            const auto term=rn.mul(x,x);
            squares=rn.add(squares,term);
            if(!rn.ok)return {};
        }
    }
    const auto mean=rn.div(squares,static_cast<double>(count));
    if(!rn.ok||stopped(cancel))return {};
    return RawMoments{peak,mean};
}
std::optional<DeclipRawGuardReference> raw_guard(
    std::span<const double> a,std::span<const double> b,std::span<const double> prediction,
    double peak_ratio,double energy_ratio,const std::atomic<bool>* cancel) noexcept {
    if(stopped(cancel)||!declip_reference_rn_environment()||
       !std::isfinite(peak_ratio)||peak_ratio<0.0||
       !std::isfinite(energy_ratio)||energy_ratio<0.0)return {};
    const auto context=raw_moments(a,b,cancel);
    const auto pred=raw_moments(prediction,{},cancel);
    if(!context||!pred)return {};
    Checked rn;
    const auto peak_bound=rn.mul(peak_ratio,context->peak);
    const auto energy_bound=rn.mul(energy_ratio,context->mean_square);
    if(!rn.ok||stopped(cancel))return {};
    return DeclipRawGuardReference{context->peak,context->mean_square,pred->peak,
        pred->mean_square,peak_bound,energy_bound,pred->peak<=peak_bound,
        pred->mean_square<=energy_bound};
}
}
std::optional<DeclipRawGuardReference> declip_lpc_raw_guard_reference(
    std::span<const double> actual,std::span<const double> prediction,
    double peak_ratio,double energy_ratio,const std::atomic<bool>* cancel) {
    return raw_guard(actual,{},prediction,peak_ratio,energy_ratio,cancel);
}
std::optional<DeclipRawGuardReference> declip_hermite_raw_guard_reference(
    std::span<const double> left,std::span<const double> right,std::span<const double> prediction,
    double peak_ratio,double energy_ratio,const std::atomic<bool>* cancel) {
    if(left.empty()||right.empty())return {};
    return raw_guard(left,right,prediction,peak_ratio,energy_ratio,cancel);
}

std::optional<std::vector<double>> declip_hermite_prediction_reference(
    std::span<const double> left,std::span<const double> right,std::size_t length,
    const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!declip_reference_rn_environment()||left.empty()||right.empty()||
       length==0||length==(std::numeric_limits<std::size_t>::max)()||
       !finite_samples(left)||!finite_samples(right))return {};
    const auto distance=length+1;
    if constexpr(std::numeric_limits<std::size_t>::digits>53)
        if(distance>9007199254740992ULL)return {};
    const double D=static_cast<double>(distance);
    Checked rn;
    const auto x0=left.back(),x1=right.front();
    double m0=0.0,m1=0.0;
    if(left.size()>=3){
        const auto a=rn.mul(3.0,x0);
        const auto b=rn.mul(4.0,left[left.size()-2]);
        const auto c=rn.sub(a,b);
        const auto e=rn.add(c,left[left.size()-3]);
        m0=rn.div(e,2.0);
    }else if(left.size()==2)m0=rn.sub(x0,left.front());
    if(right.size()>=3){
        const auto a=rn.mul(-3.0,x1);
        const auto b=rn.mul(4.0,right[1]);
        const auto c=rn.add(a,b);
        const auto e=rn.sub(c,right[2]);
        m1=rn.div(e,2.0);
    }else if(right.size()==2)m1=rn.sub(right[1],x1);
    if(!rn.ok)return {};
    try{
        std::vector<double> out;
        out.reserve(length);
        for(std::size_t j=0;j<length;++j){
            if(stopped(cancel))return {};
            const auto t=rn.div(static_cast<double>(j+1),D);
            const auto t2=rn.mul(t,t);
            const auto t3=rn.mul(t2,t);
            const auto two3=rn.mul(2.0,t3);
            const auto three2=rn.mul(3.0,t2);
            const auto h00=rn.add(rn.sub(two3,three2),1.0);
            const auto h10=rn.add(rn.sub(t3,rn.mul(2.0,t2)),t);
            const auto h01=rn.add(rn.mul(-2.0,t3),three2);
            const auto h11=rn.sub(t3,t2);
            double sum=0.0;
            sum=rn.add(sum,rn.mul(h00,x0));
            sum=rn.add(sum,rn.mul(rn.mul(h10,D),m0));
            sum=rn.add(sum,rn.mul(h01,x1));
            sum=rn.add(sum,rn.mul(rn.mul(h11,D),m1));
            if(!rn.ok)return {};
            out.push_back(sum);
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}

std::optional<std::vector<double>> declip_fusion_reference(
    std::span<const double> forward,std::span<const double> backward,
    DeclipCos64Reference cos64,const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!declip_reference_rn_environment()||!cos64||forward.empty()||
       forward.size()!=backward.size()||forward.size()==(std::numeric_limits<std::size_t>::max)()||
       !finite_samples(forward)||!finite_samples(backward))return {};
    const auto distance=forward.size()+1;
    if constexpr(std::numeric_limits<std::size_t>::digits>53)
        if(distance>9007199254740992ULL)return {};
    constexpr double pi64=0x1.921fb54442d18p+1;
    try{
        Checked rn;
        std::vector<double> out;
        out.reserve(forward.size());
        for(std::size_t j=0;j<forward.size();++j){
            if(stopped(cancel))return {};
            const auto u=rn.div(static_cast<double>(j+1),static_cast<double>(distance));
            const auto theta=rn.mul(pi64,u);
            if(!rn.ok)return {};
            const auto cosine=cos64(theta);
            if(!cosine||!std::isfinite(*cosine)||*cosine < -1.0||*cosine > 1.0||
               !declip_reference_rn_environment()||stopped(cancel))return {};
            const auto wf=rn.mul(0.5,rn.add(1.0,*cosine));
            const auto wb=rn.sub(1.0,wf);
            const auto f=rn.mul(wf,forward[j]);
            const auto b=rn.mul(wb,backward[backward.size()-1-j]);
            const auto sample=rn.add(f,b);
            if(!rn.ok)return {};
            out.push_back(sample);
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}
std::optional<std::vector<double>> declip_positive_amount_reference(
    std::span<const double> original,std::span<const double> repair,double amount,
    const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!declip_reference_rn_environment()||original.empty()||
       original.size()!=repair.size()||!std::isfinite(amount)||amount<=0.0||
       amount>100.0||!finite_samples(original)||!finite_samples(repair))return {};
    try{
        Checked rn;
        const auto a=rn.div(amount,100.0);
        const auto complement=rn.sub(1.0,a);
        if(!rn.ok||a<=0.0)return {};
        std::vector<double> out;
        out.reserve(original.size());
        for(std::size_t j=0;j<original.size();++j){
            if(stopped(cancel))return {};
            const auto o=rn.mul(complement,original[j]);
            const auto r=rn.mul(a,repair[j]);
            const auto sample=rn.add(o,r);
            if(!rn.ok)return {};
            out.push_back(sample);
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}

std::optional<std::vector<double>> declip_crop_staged_region_reference(
    std::span<const double> input,DeclipReferenceInterval region,
    std::span<const double> staged,DeclipReferenceInterval scope,
    DeclipReferenceInterval window,const std::atomic<bool>* cancel)
{
    const auto contained=[n=input.size()](DeclipReferenceInterval range){
        return range.start<=range.end&&range.end<=n;
    };
    if(stopped(cancel)||!contained(region)||!contained(scope)||!contained(window)||
       region.start==region.end||staged.size()!=region.end-region.start)return {};
    // Validate whole explicit mathematical input, not merely the crop.
    for(const auto x:input)if(stopped(cancel)||!std::isfinite(x))return {};
    for(const auto x:staged)if(stopped(cancel)||!std::isfinite(x))return {};
    const auto first=std::max({region.start,scope.start,window.start});
    const auto last=std::min({region.end,scope.end,window.end});
    try{
        std::vector<double> out;
        out.reserve(window.end-window.start);
        for(std::size_t n=window.start;n<window.end;++n){
            if(stopped(cancel))return {};
            // Exact copy, no arithmetic outside the staged intersection.
            out.push_back(n>=first&&n<last?staged[n-region.start]:input[n]);
        }
        if(stopped(cancel))return {};
        return out;
    }catch(...){return {};}
}

std::optional<DeclipHermiteStageReference> declip_hermite_stage_reference(
    std::span<const double> left,std::span<const double> right,std::size_t length,
    double peak_ratio,double energy_ratio,const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!declip_reference_rn_environment()||length==0||
       !std::isfinite(peak_ratio)||peak_ratio<0.0||
       !std::isfinite(energy_ratio)||energy_ratio<0.0||
       !finite_samples(left)||!finite_samples(right))return {};
    DeclipHermiteStageReference result;
    if(left.empty()||right.empty()){
        if(stopped(cancel))return {};
        result.missing_endpoint=true;
        return result;
    }
    auto prediction=declip_hermite_prediction_reference(left,right,length,cancel);
    if(stopped(cancel))return {};
    if(!prediction)return result; // no claim of a specific failure cause
    result.prediction_evaluated=true;
    result.guard=declip_hermite_raw_guard_reference(left,right,*prediction,peak_ratio,energy_ratio,cancel);
    if(stopped(cancel))return {};
    if(result.guard&&result.guard->peak_pass&&result.guard->energy_pass)
        result.safe_prediction=std::move(prediction);
    return result;
}
}
