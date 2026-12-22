#pragma once
#include <atomic>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace rgsml::dsp::internal {
// QO2 restricted symbolic reference: single fixed common-Q family,
// canonical ordinal=position, all gates independently PASS. Callback
// values are trusted mathematical premises, not authenticated proofs.
// Not wired to actual GQ2, no physical coefficient/state enclosure.
struct DehumQOReferenceBound final {
    double lower;
    bool exact_study_binding,independent_lower_proof,exact_equality_proof;
};
struct DehumQOReferencePruned final {
    std::size_t begin,end,incumbent;
    double lower,incumbent_upper;
    bool exact_equality;
};
struct DehumQOReferenceEvaluated final {
    std::size_t ordinal;
    double upper;
};
struct DehumQOReferenceStudy final {
    std::vector<DehumQOReferenceEvaluated> evaluated;
    std::vector<DehumQOReferencePruned> pruned;
    std::optional<std::size_t> winner;
    std::optional<double> winner_upper;
};
struct DehumQOReferencePremises final {
    bool exact_study_binding,complete,current,fixed_common_q_family,
        independently_all_pass,independent_scoring_evidence;
};
template<class Evaluate,class Lower>
[[nodiscard]] inline std::optional<DehumQOReferenceStudy>
dehum_qo_reference_search(std::size_t count,std::size_t evaluation_cap,
    const DehumQOReferencePremises& premises,Evaluate&& evaluate,Lower&& lower,
    const std::atomic<bool>* cancellation=nullptr)
{
    const auto stopped=[cancellation]{return cancellation&&cancellation->load(std::memory_order_acquire);};
    if(stopped()||evaluation_cap==0||!premises.exact_study_binding||
       !premises.complete||!premises.current||!premises.fixed_common_q_family||
       !premises.independently_all_pass||!premises.independent_scoring_evidence)return {};
    try{
        DehumQOReferenceStudy out;
        std::size_t covered=0;
        const auto visit=[&](auto&& self,std::size_t begin,std::size_t end)->bool{
            if(stopped())return false;
            if(begin==end)return true;
            if(out.winner){
                const std::optional<DehumQOReferenceBound> bound=lower(begin,end);
                if(stopped())return false;
                if(bound){
                    if(!std::isfinite(bound->lower)||!bound->exact_study_binding)return false;
                    if(bound->independent_lower_proof){
                        const auto incumbent=*out.winner;
                        const auto upper=*out.winner_upper;
                        const bool strict=bound->lower>upper;
                        const bool exact_tie=bound->exact_equality_proof&&
                            bound->lower==upper&&begin>incumbent;
                        if(strict||exact_tie){
                            out.pruned.push_back({begin,end,incumbent,bound->lower,upper,exact_tie});
                            covered+=end-begin;return true;
                        }
                    }
                }
            }
            if(out.evaluated.size()>=evaluation_cap)return false;
            const auto pivot=begin+(end-begin)/2;
            const std::optional<double> score=evaluate(pivot);
            if(stopped()||!score||!std::isfinite(*score))return false;
            out.evaluated.push_back({pivot,*score});++covered;
            if(*score<0.&&(!out.winner||*score<*out.winner_upper||
               (*score==*out.winner_upper&&pivot<*out.winner))){
                out.winner=pivot;out.winner_upper=*score;
            }
            return self(self,begin,pivot)&&self(self,pivot+1,end);
        };
        if(!visit(visit,0,count)||stopped()||covered!=count)return {};
        return out;
    }catch(...){return {};}
}
}
