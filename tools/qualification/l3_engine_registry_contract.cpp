#include "l3_canonical_engine_registry.hpp"
#include "l3_canonical_host_trial_budget.hpp"
#include "l3_canonical_host_receipt_store.hpp"
#include "l3_canonical_engine_run_summary.hpp"
#include <string>
#include <type_traits>
#include <cassert>
#include <optional>
#include <thread>
#include <vector>

using namespace rgsml::app::l3_automatch::canonical;

static_assert(registered_engine(EngineSelection{})->name=="V1");
static_assert(resolve_engine("V1",1U).has_value());
static_assert(resolve_engine("V2",1U).has_value());
static_assert(resolve_engine("V2",1U)->scope==EngineScope::product);
static_assert(resolve_engine("V2",1U,EngineScope::qualification)->scope==EngineScope::qualification);
static_assert(!resolve_engine("V2",2U).has_value());
static_assert(!resolve_engine("V1",2U).has_value());
static_assert(!resolve_engine("",1U).has_value());
static_assert(!registered_engine({static_cast<EngineId>(255U),1U}).has_value());

int main() {
    unsigned calls=0U;
    auto work=[&]() -> std::optional<int> { ++calls; return 42; };
    const auto selected=resolve_engine("V1",1U);
    assert(selected);
    assert(dispatch_registered_engine(*selected,work)==42);
    assert(calls==1U);
    assert(!dispatch_registered_engine({EngineId::v1,2U},work));
    assert(!dispatch_registered_engine({static_cast<EngineId>(2U),1U},work));
    assert(calls==1U);
    auto no_candidate=[&]() -> std::optional<int> { ++calls; return {}; };
    assert(!dispatch_registered_engine(*selected,no_candidate));
    assert(calls==2U); // no implicit retry or fallback
    assert(dispatch_registered_engine(EngineSelection{},work)==42); // explicit next-call V1
    assert(calls==3U);
    assert(!resolve_engine("QualificationProbe",1U));
    const auto probe=resolve_engine("QualificationProbe",1U,EngineScope::qualification);
    assert(probe&&probe->id==EngineId::qualification_probe);
    assert(!dispatch_registered_engine(*probe,work));
    auto other=[&]() -> std::optional<int> { ++calls; return 7; };
    assert(dispatch_registered_engine(*probe,work,other)==7);
    assert(dispatch_registered_engine(EngineSelection{},work,other)==42);
    assert(calls==5U);
    assert(!resolve_engine("QualificationSeed",1U));
    const auto seed=resolve_engine("QualificationSeed",1U,EngineScope::qualification);
    assert(seed&&seed->id==EngineId::qualification_seed);
    assert(!dispatch_registered_engine(*seed,work));
    assert(!dispatch_registered_engine(*seed,work,other));
    auto offer=[&]() -> std::optional<int> { ++calls; return 13; };
    assert(dispatch_registered_engine(*seed,work,other,offer)==13);
    assert(dispatch_registered_engine(*probe,work,other,offer)==7);
    assert(dispatch_registered_engine(EngineSelection{},work,other,offer)==42);
    assert(calls==8U);
    const auto v2=resolve_engine("V2",1U);
    const auto v2Research=resolve_engine("V2",1U,EngineScope::qualification);
    assert(v2&&v2Research);
    assert(!dispatch_registered_engine(*v2,work));
    assert(!dispatch_registered_engine(*v2,work,other,offer));
    auto v2Work=[&]() -> std::optional<int> { ++calls; return 22; };
    assert(dispatch_registered_engine(*v2,work,other,offer,v2Work)==22);
    assert(dispatch_registered_engine(*v2Research,work,other,offer,v2Work)==22);
    assert(calls==10U);
    HostTrialBudget budget(7U);
    std::atomic<unsigned> admitted{0U};
    std::vector<std::thread> workers;
    for(unsigned i=0U;i<8U;++i)workers.emplace_back([&]{
        for(unsigned j=0U;j<8U;++j)if(budget.try_claim())++admitted;
    });
    for(auto& worker:workers)worker.join();
    assert(admitted==7U&&budget.issued()==7U&&budget.denied());
    HostTrialBudget zero(0U);
    assert(!zero.try_claim()&&zero.issued()==0U&&zero.denied());
    struct Evidence final { unsigned ticket; std::string score; };
    HostReceiptStore<Evidence> receipts(3U);
    const auto first=receipts.retain({1U,"measured"});
    static_assert(std::is_const_v<std::remove_reference_t<decltype(*first)>>);
    assert(first&&first->score=="measured");
    auto strategy_copy=*first;strategy_copy.score="forged";
    assert(receipts.find_unique([](const auto& r){return r.ticket==1U;})->score=="measured");
    assert(!receipts.find_unique([](const auto& r){return r.ticket==9U;}));
    assert(receipts.retain({1U,"duplicate"}));
    assert(!receipts.find_unique([](const auto& r){return r.ticket==1U;}));
    assert(receipts.retain({2U,"other"}));
    assert(!receipts.retain({3U,"over-capacity"}));
    assert(receipts.size()==3U);
    HostReceiptStore<unsigned> concurrent_receipts(7U);
    admitted=0U;workers.clear();
    for(unsigned i=0U;i<8U;++i)workers.emplace_back([&,i]{
        for(unsigned j=0U;j<8U;++j)
            if(concurrent_receipts.retain(i*8U+j))++admitted;
    });
    for(auto& worker:workers)worker.join();
    assert(admitted==7U&&concurrent_receipts.size()==7U);
    EngineRunSummary verified{EngineSelection{},EngineTerminal::verified_candidate,5U,1U,3U,2U,1U,false};
    assert(verified.reconciled()&&!verified.authorizes_apply());
    assert(std::string_view(engine_terminal_name(verified.terminal))=="verified_candidate");
    auto malformed=verified;malformed.evaluations=5U;
    assert(!malformed.reconciled());
    malformed=verified;malformed.fresh_attempts=0U;
    assert(!malformed.reconciled());
    malformed=verified;malformed.receipts=4U;
    assert(!malformed.reconciled());
    EngineRunSummary negative{EngineSelection{},EngineTerminal::no_admissible_candidate,5U,1U,4U,0U,0U,false};
    assert(negative.reconciled()&&!negative.authorizes_apply());
    negative.terminal=EngineTerminal::fresh_rejected;
    assert(!negative.reconciled());
}
