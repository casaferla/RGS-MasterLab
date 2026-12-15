#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace rgsml::dsp::internal::ca_study {
// CA1--CA3 v0.23: deliberately symbolic reference for non-issuing
// private tests. Tags denote independently established exact equality,
// NOT new resource identities, wire values, hashes, signatures or policy.
// No module dispatch, worker pool, owner transaction or publication.
using Tag=std::uint64_t;
struct Root final {
    Tag resource,revision,native_pcm,geometry,owner,epoch,request,plan;
    bool operator==(const Root&)const=default;
};
struct Stage final {
    Tag instance,module,parameters,scope,coverage,profile,policy;
    bool operator==(const Stage&)const=default;
};
struct Binding final {
    Root root;
    Stage stage;
    std::size_t ordinal;
    Tag predecessor; // exact upstream derivation, not merely PCM hash
    Tag input;
    bool operator==(const Binding&)const=default;
};
struct Plan final {Root root;std::vector<Stage> stages;};
inline bool stopped(const std::atomic<bool>* c)noexcept{
    return c&&c->load(std::memory_order_acquire);
}
inline bool valid(const Root& r)noexcept{
    return r.resource&&r.revision&&r.native_pcm&&r.geometry&&r.owner&&r.epoch&&r.request&&r.plan;
}
inline bool valid(const Stage& s)noexcept{
    return s.instance&&s.module&&s.parameters&&s.scope&&s.coverage&&s.profile&&s.policy;
}
[[nodiscard]] inline bool valid_plan(const Plan& p,std::size_t cap,const std::atomic<bool>* c=nullptr)noexcept{
    if(stopped(c)||!cap||!valid(p.root)||p.stages.size()>cap)return false;
    for(std::size_t i=0;i<p.stages.size();++i){
        if(stopped(c)||!valid(p.stages[i]))return false;
        for(std::size_t j=0;j<i;++j){
            if(stopped(c)||p.stages[i].instance==p.stages[j].instance)return false;
        }
    }
    return !stopped(c);
}
// Prefix comparison only: conservative suffix invalidation. An explicit
// plan/root change invalidates all common-bound receipts; no cache reuse
// authorization is inferred even if the PCM is equal.
[[nodiscard]] inline std::optional<std::size_t> first_invalidated(
    const Plan& before,const Plan& now,std::size_t cap,const std::atomic<bool>* c=nullptr)noexcept{
    if(!valid_plan(before,cap,c)||!valid_plan(now,cap,c))return {};
    if(before.root!=now.root)return 0;
    const auto n=std::min(before.stages.size(),now.stages.size());
    std::size_t i=0;
    while(i<n&&before.stages[i]==now.stages[i]){if(stopped(c))return {};++i;}
    if(stopped(c))return {};
    return i; // common prefix length, not permission to reuse
}
// CA2 study categories only, not public enums or actual permission.
enum class Gate {fail,unknown,pass};
enum class Risk {unknown,low,bounded,unacceptable};
enum class Classification {no_candidate,abstention,review_required,automatic_healing};
struct ClassInput final {
    bool candidate;
    Gate eligibility,guards,verification;
    Risk risk;
    bool positive_evidence,automatic_authority,review_authority;
};
[[nodiscard]] inline Classification classify(const ClassInput& p)noexcept{
    using C=Classification;
    if(!p.candidate)return C::no_candidate;
    if(p.eligibility!=Gate::pass||p.guards!=Gate::pass||p.verification!=Gate::pass||
       (p.risk!=Risk::low&&p.risk!=Risk::bounded))return C::abstention;
    if(p.risk==Risk::low&&p.positive_evidence&&p.automatic_authority)return C::automatic_healing;
    return p.review_authority?C::review_required:C::abstention;
}
enum class Decision {accept,reject,defer};
struct Consent final {
    Binding binding;
    Tag candidate;
    Decision decision;
};
struct ReviewEvidence final {
    Binding binding;
    Tag candidate;
    bool actual_render_verified,render_authorized,review_authorized;
    bool pair_verified,same_absolute_geometry,common_gain_verified;
};
[[nodiscard]] inline bool exact_accept(const Binding& expected,Tag candidate,
    const ReviewEvidence& a,const Consent& consent)noexcept{
    return candidate&&a.binding==expected&&a.candidate==candidate&&
        a.actual_render_verified&&a.render_authorized&&a.review_authorized&&
        a.pair_verified&&a.same_absolute_geometry&&a.common_gain_verified&&
        consent.binding==expected&&consent.candidate==candidate&&consent.decision==Decision::accept;
}
} // namespace rgsml::dsp::internal::ca_study
