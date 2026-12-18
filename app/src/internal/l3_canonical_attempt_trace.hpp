#pragma once
#include "l3_canonical_engine_registry.hpp"
#include "l3_m10_exact_native_graph_content.hpp"
#include "l3_m09_abstract_family_enumeration.hpp"
#include <rgsml/core/sha256.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace rgsml::app::l3_automatch::canonical {

enum class AttemptTraceStage : std::uint8_t {
    generation, schedule, claim, permission, evaluation, render_enter,
    render_complete, qualification, receipt, admission, ranking, fresh
};
enum class AttemptTraceValue : std::uint8_t { unknown, rejected, observed };
enum class AttemptTraceReason : std::uint8_t {
    none, unknown, bank_unavailable, anchor_unavailable, duplicate, cap_excluded,
    budget_denied, permission_denied, job_recreate, render_failed,
    native_target_cost, producer_rejected,
    receipt_refused, peak_failed, protected_failed, stereo_failed,
    target_unavailable, coverage_mismatch, residual_mismatch, nonwinner,
    selected, fresh_rejected, cancelled
};

struct AttemptTraceContext final {
    std::string generation,fixed_ticket;
    m10_frozen::ExactCacheBytes fixed_graph,definition_authority;
    double amount_global{},ceiling{};
    std::array<double,4> amount_domains{};
    std::array<bool,4> requested{};
    std::uint64_t amount_revision{};
    std::uint32_t sample_rate{};
    bool truncated{};
};

struct AttemptTraceEvent final {
    std::uint64_t invocation{}, execution{};
    std::size_t plan_ordinal{(std::numeric_limits<std::size_t>::max)()};
    EngineSelection engine{};
    AttemptTraceStage stage{AttemptTraceStage::generation};
    AttemptTraceValue value{AttemptTraceValue::unknown};
    AttemptTraceReason reason{AttemptTraceReason::unknown};
    m10_frozen::ExactCacheBytes parent_identity{}, candidate_identity{};
    // Producer request only; it is not an inventory of the resulting graph.
    std::optional<m09_frozen::AbstractFamilyChoice> request_family;
    std::string candidate_fingerprint,raw_reason;
    // An issued evaluation can still fail before budget claim or render.
    bool execution_issued{},identity_truncated{},reason_truncated{};
};

class HostAttemptTrace final {
public:
    static constexpr std::size_t max_identity_bytes=4096U;
    static constexpr std::size_t max_reason_bytes=256U;
    static constexpr std::size_t max_events=2048U;
    static constexpr std::size_t no_plan=(std::numeric_limits<std::size_t>::max)();

    explicit HostAttemptTrace(std::size_t event_limit)
        : event_limit_((std::min)(event_limit,max_events)) {
        events_.reserve(event_limit_);
    }

    void begin_invocation(EngineSelection engine,
                          const m10_frozen::ExactCacheBytes& parent_identity,
                          AttemptTraceContext context={}) {
        static std::atomic<std::uint64_t> next{1U};
        std::lock_guard lock(mutex_);
        invocation_=next.fetch_add(1U,std::memory_order_relaxed);
        engine_=engine;
        parent_identity_=parent_identity;
        identity_truncated_=parent_identity_.size()>max_identity_bytes;
        if(identity_truncated_)parent_identity_.clear();
        context_=std::move(context);
        context_.truncated=false;
        if(context_.fixed_graph.size()>max_identity_bytes){
            context_.fixed_graph.clear();context_.truncated=true;
        }
        if(context_.definition_authority.size()>max_identity_bytes){
            context_.definition_authority.clear();context_.truncated=true;
        }
        for(auto* value:{&context_.generation,&context_.fixed_ticket})
            if(value->size()>max_reason_bytes){
                value->resize(max_reason_bytes);context_.truncated=true;
            }
        events_.clear();
        next_execution_=0U;
        truncated_=false;
    }

    [[nodiscard]] std::uint64_t begin_attempt(
        const m10_frozen::ExactCacheBytes& candidate_identity,
        std::size_t plan_ordinal=no_plan,
        std::optional<m09_frozen::AbstractFamilyChoice> family={}) {
        std::lock_guard lock(mutex_);
        const auto execution=next_execution_++;
        if(events_.size()>=event_limit_){truncated_=true;return execution;}
        AttemptTraceEvent event;
        event.invocation=invocation_;
        event.execution=execution;
        event.plan_ordinal=plan_ordinal;
        event.engine=engine_;
        event.stage=AttemptTraceStage::generation;
        event.value=AttemptTraceValue::observed;
        event.reason=AttemptTraceReason::none;
        event.execution_issued=true;
        event.request_family=family;
        event.parent_identity=parent_identity_;
        event.candidate_identity=candidate_identity;
        event.candidate_fingerprint=identity_fingerprint(candidate_identity);
        event.identity_truncated=identity_truncated_||candidate_identity.size()>max_identity_bytes;
        if(candidate_identity.size()>max_identity_bytes)event.candidate_identity.clear();
        append(std::move(event));
        return execution;
    }

    void record(std::uint64_t execution,AttemptTraceStage stage,AttemptTraceValue value,
                AttemptTraceReason reason=AttemptTraceReason::none,
                std::string raw_reason={}) {
        std::lock_guard lock(mutex_);
        if(events_.size()>=event_limit_){truncated_=true;return;}
        const auto attempt=std::find_if(events_.rbegin(),events_.rend(),[&](const auto& event){
            return event.execution==execution;
        });
        if(attempt==events_.rend()){truncated_=true;return;}
        AttemptTraceEvent event=*attempt;
        event.stage=stage;
        event.value=value;
        event.reason=reason;
        event.reason_truncated=false;
        event.raw_reason=std::move(raw_reason);
        if(event.raw_reason.size()>max_reason_bytes){
            event.raw_reason.resize(max_reason_bytes);
            event.reason_truncated=true;
        }
        append(std::move(event));
    }

    void set_plan_ordinal(std::uint64_t execution,std::size_t plan_ordinal) noexcept {
        std::lock_guard lock(mutex_);
        for(auto& event:events_)if(event.execution==execution)
            event.plan_ordinal=plan_ordinal;
    }

    void set_plan_ordinal(const m10_frozen::ExactCacheBytes& candidate_identity,
                          std::size_t plan_ordinal) noexcept {
        std::lock_guard lock(mutex_);
        const auto fingerprint=identity_fingerprint(candidate_identity);
        for(auto& event:events_)if(event.candidate_fingerprint==fingerprint)
            event.plan_ordinal=plan_ordinal;
    }

    [[nodiscard]] std::optional<std::uint64_t> latest_execution(
        const m10_frozen::ExactCacheBytes& candidate_identity) const {
        std::lock_guard lock(mutex_);
        const auto fingerprint=identity_fingerprint(candidate_identity);
        for(auto it=events_.rbegin();it!=events_.rend();++it)
            if(it->execution_issued&&it->stage==AttemptTraceStage::generation&&
               it->candidate_fingerprint==fingerprint)return it->execution;
        return {};
    }

    void record_unissued(const m10_frozen::ExactCacheBytes& candidate_identity,
                         std::size_t plan_ordinal,std::string raw_reason,
                         AttemptTraceStage stage=AttemptTraceStage::schedule,
                         AttemptTraceValue value=AttemptTraceValue::unknown,
                         AttemptTraceReason reason=AttemptTraceReason::unknown,
                         std::optional<m09_frozen::AbstractFamilyChoice> family={}) {
        std::lock_guard lock(mutex_);
        const auto execution=next_execution_++;
        if(events_.size()>=event_limit_){truncated_=true;return;}
        AttemptTraceEvent event;
        event.invocation=invocation_;
        event.execution=execution;
        event.plan_ordinal=plan_ordinal;
        event.engine=engine_;
        event.stage=stage;
        event.value=value;
        event.reason=reason;
        event.request_family=family;
        event.parent_identity=parent_identity_;
        event.candidate_identity=candidate_identity;
        if(!candidate_identity.empty())event.candidate_fingerprint=identity_fingerprint(candidate_identity);
        event.identity_truncated=identity_truncated_||candidate_identity.size()>max_identity_bytes;
        if(candidate_identity.size()>max_identity_bytes)event.candidate_identity.clear();
        if(raw_reason.size()>max_reason_bytes){
            raw_reason.resize(max_reason_bytes);
            event.reason_truncated=true;
        }
        event.raw_reason=std::move(raw_reason);
        append(std::move(event));
    }

    [[nodiscard]] std::vector<AttemptTraceEvent> snapshot() const {
        std::lock_guard lock(mutex_);
        auto out=events_;
        std::stable_sort(out.begin(),out.end(),[](const auto& a,const auto& b){
            const bool a_known=a.plan_ordinal!=no_plan;
            const bool b_known=b.plan_ordinal!=no_plan;
            if(a_known!=b_known)return a_known;
            if(a_known&&a.plan_ordinal!=b.plan_ordinal)return a.plan_ordinal<b.plan_ordinal;
            if(a.candidate_identity!=b.candidate_identity)
                return a.candidate_identity<b.candidate_identity;
            if(a.execution!=b.execution)return a.execution<b.execution;
            return a.stage<b.stage;
        });
        return out;
    }

    [[nodiscard]] bool truncated() const {
        std::lock_guard lock(mutex_);
        return truncated_;
    }
    [[nodiscard]] bool ordering_complete() const {
        std::lock_guard lock(mutex_);
        return !truncated_&&std::all_of(events_.begin(),events_.end(),[](const auto& event){
            return event.plan_ordinal!=no_plan;
        });
    }
    [[nodiscard]] bool context_truncated() const {
        std::lock_guard lock(mutex_);
        return context_.truncated;
    }
    [[nodiscard]] std::uint64_t invocation() const {
        std::lock_guard lock(mutex_);
        return invocation_;
    }
    [[nodiscard]] AttemptTraceContext invocation_context() const {
        std::lock_guard lock(mutex_);
        return context_;
    }

private:
    [[nodiscard]] static std::string identity_fingerprint(
        const m10_frozen::ExactCacheBytes& identity) {
        return core::sha256_hex(std::as_bytes(std::span{identity}));
    }

    void append(AttemptTraceEvent event) {
        if(events_.size()>=event_limit_){truncated_=true;return;}
        events_.push_back(std::move(event));
    }
    const std::size_t event_limit_;
    std::vector<AttemptTraceEvent> events_;
    mutable std::mutex mutex_;
    std::uint64_t invocation_{},next_execution_{};
    EngineSelection engine_{};
    m10_frozen::ExactCacheBytes parent_identity_;
    bool identity_truncated_{},truncated_{};
    AttemptTraceContext context_{};
};

} // namespace rgsml::app::l3_automatch::canonical
