// Fast Qt-free exercise of the actual Product policy headers. This is
// independent budget arithmetic/selection evidence, not a render result.
#include "l3_canonical_search_budget.hpp"
#include "l3_canonical_balance_policy.hpp"
#include <iostream>

using namespace rgsml::app::l3_automatch::canonical;

int main() {
    unsigned cases=0;
    for(unsigned total=3;total<=32;++total)
        for(unsigned seeds=1;seeds<=32;++seeds)
            for(unsigned complement=0;complement<=3;++complement)
                for(unsigned repair=0;repair<=2;++repair){
                    SearchBudget budget;
                    budget.total_attempts=total;
                    budget.seed_attempts=seeds;
                    budget.complement_attempts=complement;
                    budget.mbeq_repair_attempts=repair;
                    const bool expect=seeds<32U&&seeds+complement+repair+2U<total;
                    const auto next=v2_mbeq_extra_seed_budget(budget);
                    if(static_cast<bool>(next)!=expect)return 1;
                    if(next&&(next->total_attempts!=total||next->seed_attempts!=seeds+1U||
                       next->reserved_fresh_attempts!=1U||next->complement_attempts!=complement||
                       next->mbeq_repair_attempts!=repair||!valid_search_budget(*next)))return 2;
                    ++cases;
                }
    const BalanceRank tied{{0.,0.,0.,0.},{1.,1.,1.,1.},0.,{0.,0.,0.,0.}};
    const std::array<bool,4> all{true,true,true,true},partial{true,false,true,false},none{};
    if(balance_focus(tied,all)!=all||balance_focus(tied,partial)!=partial||balance_focus(tied,none)!=none)
        return 3;
    std::cout<<"L3_V2_POLICY_PROBE_PASS budgets="<<cases<<" balance=3\n";
}
