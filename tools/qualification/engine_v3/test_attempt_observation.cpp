#include "engine_v3/host_attempt_reconciliation.hpp"
#include <cassert>
#ifdef NDEBUG
#error V3 attempt observation requires active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;
Fingerprint id(unsigned v){Fingerprint f{};f[0]=static_cast<std::uint8_t>(v);return f;}
int main(){
    using A=AttemptState;using F=FreshState;
    const std::vector<AttemptObservation> rows{
        {0,A::not_available,{},{},id(1)},
        {1,A::duplicate,id(2),{},id(1)},
        {2,A::budget_excluded,id(3),{},id(1)},
        {3,A::ready_not_issued,id(4),{},id(1)},
        {4,A::issued_no_measurement,id(5),{},id(1)},
        {5,A::measured_rejected,id(6),id(7),id(1)},
        {6,A::admitted_nonwinner,id(8),id(9),{}},
        {7,A::selected,id(10),id(11),{}}
    };
    const FreshObservation f{F::verified,id(10),id(12),id(13),{}};
    const auto s=summarize_attempts(rows,4U,4U,f);
    assert(s&&s->issued==4U&&s->measured==3U&&s->admitted==2U&&s->fresh==F::verified);
    for(auto count:s->counts)assert(count==1U);
    assert(!summarize_attempts(rows,3U,4U,f));
    assert(!summarize_attempts(rows,4U,3U,f));
    auto bad=rows;bad[7].ordinal=6U;assert(!summarize_attempts(bad,4U,4U,f));
    bad=rows;bad[5].receipt={};assert(!summarize_attempts(bad,4U,4U,f));
    bad=rows;bad[6].state=A::selected;assert(!summarize_attempts(bad,4U,4U,f));
    auto fresh=f;fresh.receipt=id(11);assert(!summarize_attempts(rows,4U,4U,fresh));
    fresh=f;fresh.candidate=id(8);assert(!summarize_attempts(rows,4U,4U,fresh));
    fresh={F::failed,id(10),{},{},id(1)};assert(summarize_attempts(rows,4U,4U,fresh));
    assert(summarize_attempts(rows,4U,4U,{}));
    namespace host=rgsml::app::l3_automatch::canonical;
    host::EngineRunSummary summary{{},host::EngineTerminal::verified_candidate,5U,1U,4U,2U,1U,false};
    assert(summary.reconciled());
    assert(reconcile_host_attempts(summary,rows,f));
    auto mismatch=summary;mismatch.receipts=1U;
    assert(!reconcile_host_attempts(mismatch,rows,f));
    mismatch=summary;mismatch.fresh_attempts=0U;
    assert(!reconcile_host_attempts(mismatch,rows,f));
    mismatch=summary;mismatch.terminal=host::EngineTerminal::fresh_rejected;
    assert(!reconcile_host_attempts(mismatch,rows,f));
    assert(reconcile_host_attempts(mismatch,rows,fresh));
    mismatch.terminal=host::EngineTerminal::cancelled;
    assert(!reconcile_host_attempts(mismatch,rows,f));
    assert(reconcile_host_attempts(mismatch,rows,fresh));
}
