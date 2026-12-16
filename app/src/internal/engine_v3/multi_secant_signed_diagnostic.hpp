#pragma once
#include "multi_secant_nomination.hpp"

namespace rgsml::app::l3_automatch::engine_v3 {

// Retrospective only. No draft, nomination authority or projected guard pass.
struct SignedSecantDiagnostic final {
    std::array<std::optional<double>,4> negative_linear{},negative_measured{},
        curvature_rms{},nomination_linear{},nomination_signed{},nomination_measured{};
    double linear_total{},signed_total{},measured_total{};
};

[[nodiscard]] inline std::optional<SignedSecantDiagnostic> diagnose_signed_secant(
    const std::vector<ReceiptBindingLedger>& positive,const ReceiptBindingLedger& negative,
    const ReceiptBindingLedger& measured,const MultiSecantNomination& nomination,
    std::size_t axis) {
    const auto n=nomination.fractions.size();
    if(n<2U||n>8U||axis>=n||positive.size()!=n+1U||
       nomination.fractions[axis]>=0.0)return {};
    const auto& anchor=positive.front().ledger.rows;
    if(negative.ledger.rows.size()!=anchor.size()||measured.ledger.rows.size()!=anchor.size())return {};
    for(const auto& l:positive)if(l.ledger.rows.size()!=anchor.size())return {};
    std::array<double,4> mass{},curvature{},negLinear{},negMeasured{},linear{},corrected{},actual{};
    for(std::size_t k=0;k<anchor.size();++k){
        const auto& x=anchor[k];
        const auto same=[&](const BindingResidualRow& y){
            return x.binding_id==y.binding_id&&x.component==y.component&&x.domain==y.domain&&
                x.exact_feature_dependency==y.exact_feature_dependency&&x.support==y.support&&
                x.required_in_k==y.required_in_k&&x.protected_component==y.protected_component&&
                x.corrective==y.corrective&&x.desired_z==y.desired_z&&x.scale==y.scale&&
                x.configured_mass==y.configured_mass;
        };
        for(const auto& l:positive)if(!same(l.ledger.rows[k]))return {};
        const auto& neg=negative.ledger.rows[k];const auto& observed=measured.ledger.rows[k];
        if(!same(neg)||!same(observed))return {};
        if(!x.required_in_k||!x.corrective||x.protected_component)continue;
        const auto d=static_cast<std::size_t>(x.domain);
        if(d>=4U||!x.candidate_z||!x.desired_z||!neg.candidate_z||!observed.candidate_z||
           !std::isfinite(x.scale)||x.scale<=0.0)return {};
        const double w=x.support*x.configured_mass;
        if(!std::isfinite(w)||w<0.0)return {};
        const double z0=*x.candidate_z;
        double prediction=z0;
        for(std::size_t j=0;j<n;++j){
            const auto& p=positive[j+1U].ledger.rows[k];
            const double u=nomination.fractions[j];
            if(!p.candidate_z||!std::isfinite(u)||std::abs(u)>1.0)return {};
            prediction+=u*(*p.candidate_z-z0);
        }
        const double zp=*positive[axis+1U].ledger.rows[k].candidate_z;
        const double zn=*neg.candidate_z;
        const double second=zn+zp-2.0*z0;
        const double signedPrediction=prediction-nomination.fractions[axis]*second;
        const auto loss=[&](double z){return robust_residual_loss((z-*x.desired_z)/x.scale);};
        if(!std::isfinite(prediction)||!std::isfinite(signedPrediction)||!std::isfinite(second))return {};
        mass[d]+=w;curvature[d]+=w*(second/x.scale)*(second/x.scale);
        negLinear[d]+=w*loss(2.0*z0-zp);negMeasured[d]+=w*loss(zn);
        linear[d]+=w*loss(prediction);corrected[d]+=w*loss(signedPrediction);
        actual[d]+=w*loss(*observed.candidate_z);
    }
    SignedSecantDiagnostic out;
    double sumScale=0.0,lin=0.0,cor=0.0,act=0.0;std::size_t domains=0U;
    const auto equal=[](double a,double b){return std::isfinite(a)&&std::isfinite(b)&&
        std::abs(a-b)<=1e-8*(1.0+std::abs(b));};
    for(std::size_t d=0;d<4U;++d){
        const auto& fixed=nomination.fixed_domain_loss[d];
        const auto& pred=nomination.projected_domain_loss[d];
        const auto& measuredLoss=measured.ledger.authoritative_cost.domain_loss[d];
        const auto& negativeLoss=negative.ledger.authoritative_cost.domain_loss[d];
        if(fixed.has_value()!=(mass[d]>0.0)||pred.has_value()!=fixed.has_value()||
           measuredLoss.has_value()!=fixed.has_value()||negativeLoss.has_value()!=fixed.has_value())return {};
        if(!fixed)continue;
        out.negative_linear[d]=negLinear[d]/mass[d];out.negative_measured[d]=negMeasured[d]/mass[d];
        out.curvature_rms[d]=std::sqrt(curvature[d]/mass[d]);
        out.nomination_linear[d]=linear[d]/mass[d];out.nomination_signed[d]=corrected[d]/mass[d];
        out.nomination_measured[d]=actual[d]/mass[d];
        if(!equal(*out.negative_measured[d],*negativeLoss)||!equal(*out.nomination_linear[d],*pred)||
           !equal(*out.nomination_measured[d],*measuredLoss)||!std::isfinite(*out.curvature_rms[d])||
           !std::isfinite(*out.negative_linear[d])||!std::isfinite(*out.nomination_signed[d]))return {};
        const double scale=(std::max)(1.0,*fixed);
        sumScale+=scale;lin+=*out.nomination_linear[d]/scale;cor+=*out.nomination_signed[d]/scale;
        act+=*out.nomination_measured[d]/scale;++domains;
    }
    if(!domains)return {};
    const double count=static_cast<double>(domains);
    out.linear_total=(lin/count)*(sumScale/count);out.signed_total=(cor/count)*(sumScale/count);
    out.measured_total=(act/count)*(sumScale/count);
    if(!equal(out.linear_total,nomination.predicted)||!std::isfinite(out.signed_total)||!std::isfinite(out.measured_total))return {};
    return out;
}
} // namespace rgsml::app::l3_automatch::engine_v3
