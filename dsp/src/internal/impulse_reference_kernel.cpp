#include "impulse_reference_kernel.hpp"
#include "impulse_reference_ls.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace rgsml::dsp::internal {
namespace {
bool stopped(const std::atomic<bool>* flag) noexcept {
    return flag&&flag->load(std::memory_order_acquire);
}
bool valid_rate(double fs) noexcept {
    return fs==44100.0||fs==48000.0||fs==88200.0||
        fs==96000.0||fs==176400.0||fs==192000.0;
}
bool matrix_fits(std::size_t rows,std::size_t cols,std::size_t cap) noexcept {
    return cols>0&&rows<=cap/cols;
}
std::optional<std::vector<double>> fit_domain(
    std::span<const double> x,std::span<const std::uint8_t> mask,
    const ImpulseReferenceParameters& params,const std::atomic<bool>* cancel)
{
    const auto p=static_cast<std::size_t>(params.order);
    if(p>=x.size())return {};
    std::size_t rows=0;
    for(std::size_t j=0;j<x.size()-p;++j){
        if(stopped(cancel))return {};
        bool clean=true;
        for(std::size_t k=0;k<=p;++k)if(mask[j+k]){clean=false;break;}
        if(clean)++rows;
    }
    if(rows<static_cast<std::uint64_t>(params.min_training_rows)||
       rows>(std::numeric_limits<std::size_t>::max)()-p||
       !matrix_fits(rows+p,p,params.matrix_element_cap))return {};
    std::vector<double> matrix((rows+p)*p,0.0),rhs(rows+p,0.0);
    double trace=0.0;
    std::size_t row=0;
    for(std::size_t j=0;j<x.size()-p;++j){
        if(stopped(cancel))return {};
        bool clean=true;
        for(std::size_t k=0;k<=p;++k)if(mask[j+k]){clean=false;break;}
        if(!clean)continue;
        for(std::size_t k=0;k<p;++k){
            const auto v=x[j+k];
            matrix[row*p+k]=v;
            trace+=v*v;
            if(!std::isfinite(trace))return {};
        }
        rhs[row++]=x[j+p];
    }
    const auto lambda=params.ridge_relative*trace/static_cast<double>(p);
    if(!std::isfinite(lambda)||lambda<=0.0)return {};
    const auto root=std::sqrt(lambda);
    for(std::size_t k=0;k<p;++k)matrix[(rows+k)*p+k]=root;
    return impulse_reference_least_squares(matrix,rows+p,p,rhs,params.rcond,
        params.sweep_budget,cancel);
}
}
std::optional<std::vector<std::vector<double>>> impulse_reference_crop(
    std::span<const std::span<const double>> input,double fs,
    std::span<const ImpulseReferenceRecord> records,
    std::span<const ImpulseReferenceDomain> domains,
    std::span<const std::uint8_t> selected,ImpulseReferenceParameters params,
    std::int64_t crop_begin,std::int64_t crop_end,const std::atomic<bool>* cancel)
{
    if(stopped(cancel)||!valid_rate(fs)||(input.size()!=1&&input.size()!=2)||
       input[0].empty()||input[0].size()>static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)())||
       crop_begin<0||crop_end<crop_begin||static_cast<std::uint64_t>(crop_end)>input[0].size()||
       params.order<1||static_cast<std::uint64_t>(params.order)>(std::numeric_limits<std::size_t>::max)()||
       params.min_training_rows<params.order||!std::isfinite(params.ridge_relative)||
       params.ridge_relative<=0.0||!std::isfinite(params.rcond)||
       params.rcond<=0.0||params.rcond>=1.0||params.sweep_budget==0||params.matrix_element_cap==0)return {};
    for(const auto plane:input){
        if(plane.size()!=input[0].size())return {};
        for(std::size_t n=0;n<plane.size();++n){
            if((n%4096U)==0U&&stopped(cancel))return {};
            if(!std::isfinite(plane[n]))return {};
        }
    }
    const auto components=impulse_reference_components(static_cast<std::int64_t>(input[0].size()),
        input.size(),records,domains,selected,params.order,params.min_flank,
        params.max_record,params.max_component,params.singleton_record);
    if(!components)return {};
    try{
        std::vector<std::vector<double>> output;
        for(auto plane:input){
            auto slice=plane.subspan(static_cast<std::size_t>(crop_begin),
                static_cast<std::size_t>(crop_end-crop_begin));
            output.emplace_back(slice.begin(),slice.end());
        }
        const auto p=static_cast<std::size_t>(params.order);
        for(std::size_t first=0;first<components->size();){
            if(stopped(cancel))return {};
            const auto di=(*components)[first].domain;
            const auto& domain=domains[di];
            const auto length=static_cast<std::size_t>(domain.end-domain.begin);
            const auto x=input[domain.channel].subspan(static_cast<std::size_t>(domain.begin),length);
            std::vector<std::uint8_t> mask(length,0);
            for(const auto& r:records){
                if(r.channel!=domain.channel||r.end<=domain.begin||r.begin>=domain.end)continue;
                // Geometry has already proved full containment.
                for(auto n=r.begin;n<r.end;++n)mask[static_cast<std::size_t>(n-domain.begin)]=1;
            }
            const auto fit=fit_domain(x,mask,params,cancel);
            if(!fit)return {};
            std::vector<double> f(p+1,1.0);
            for(std::size_t k=0;k<p;++k)f[k]=-(*fit)[k];
            std::size_t next=first;
            while(next<components->size()&&(*components)[next].domain==di){
                if(stopped(cancel))return {};
                const auto& component=(*components)[next++];
                std::vector<std::size_t> unknown;
                for(auto ri=component.first_record;ri<component.end_record;++ri)
                    for(auto n=records[ri].begin;n<records[ri].end;++n)
                        unknown.push_back(static_cast<std::size_t>(n-domain.begin));
                // All residual rows intersecting at least one unknown.
                // Keep order canonical and include nuisance unknowns.
                std::vector<std::size_t> row_starts;
                for(std::size_t j=0;j<length-p;++j){
                    if(stopped(cancel))return {};
                    const auto it=std::lower_bound(unknown.begin(),unknown.end(),j);
                    if(it!=unknown.end()&&*it-j<=p)row_starts.push_back(j);
                }
                if(row_starts.size()<unknown.size()||
                   !matrix_fits(row_starts.size(),unknown.size(),params.matrix_element_cap))return {};
                const auto cols=unknown.size();
                std::vector<double> matrix(row_starts.size()*cols,0.0),rhs(row_starts.size(),0.0);
                for(std::size_t row=0;row<row_starts.size();++row){
                    const auto j=row_starts[row];
                    double known=0.0;
                    for(std::size_t k=0;k<=p;++k){
                        const auto n=j+k;
                        if(mask[n]){
                            const auto it=std::lower_bound(unknown.begin(),unknown.end(),n);
                            if(it==unknown.end()||*it!=n)return {};
                            matrix[row*cols+static_cast<std::size_t>(it-unknown.begin())]=f[k];
                        }else{
                            known+=f[k]*x[n];
                            if(!std::isfinite(known))return {};
                        }
                    }
                    rhs[row]=-known;
                }
                const auto solved=impulse_reference_least_squares(matrix,row_starts.size(),cols,
                    rhs,params.rcond,params.sweep_budget,cancel);
                if(!solved)return {};
                std::size_t col=0;
                for(auto ri=component.first_record;ri<component.end_record;++ri)
                    for(auto n=records[ri].begin;n<records[ri].end;++n){
                        if(selected[ri]&&n>=crop_begin&&n<crop_end)
                            output[domain.channel][static_cast<std::size_t>(n-crop_begin)]=(*solved)[col];
                        ++col;
                    }
            }
            first=next;
        }
        if(stopped(cancel))return {};
        return output;
    }catch(...){return {};}
}
}
