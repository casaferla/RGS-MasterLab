#pragma once
// Nonpublishing single-use native measurement receipt. Only the actual
// native renderer can construct it. Borrowed job must remain immutable
// and alive until retirement. No cache, scoring or attempt authority.
#include "l3_m10_p2_full_native_evidence.hpp"
#include "l3_m10_native_scope_key.hpp"
#include "offline_serial_worker.hpp"
#include <memory>
namespace rgsml::app::l3_automatch::m10_frozen {
class NativeTrialMeasurementReceipt final {
public:
    using Result=core::Result<M10P2FullNativeEvidence>;
    NativeTrialMeasurementReceipt(const NativeTrialMeasurementReceipt&)=delete;
    NativeTrialMeasurementReceipt& operator=(const NativeTrialMeasurementReceipt&)=delete;
    [[nodiscard]] static std::unique_ptr<NativeTrialMeasurementReceipt> execute(
        const M10P2RealNativeProductJob& job,ProductNativeOnePassSpec spec,
        const M10P2ExactPrefix* pre_p2=nullptr,
        const std::atomic<bool>* cancellation=nullptr,
        const M10ExactFixedPrefix* fixed=nullptr)
    {
        auto scope=exact_native_analysis_scope_content(spec);
        if(!scope)return {};
        const bool retain=spec.retain_native_spectral_energy;
        auto measured=measure_m10_p2_full_native_once(job,std::move(spec),
            pre_p2,cancellation,fixed);
        return std::unique_ptr<NativeTrialMeasurementReceipt>(
            new NativeTrialMeasurementReceipt(job,std::move(*scope),retain,std::move(measured)));
    }
    [[nodiscard]] std::optional<Result> take_for(
        const M10P2RealNativeProductJob& job,const ProductNativeOnePassSpec& spec)
    {
        if(&job!=job_||!measured_||retain_!=spec.retain_native_spectral_energy||
           exact_native_analysis_scope_content(spec)!=std::optional<ExactCacheBytes>{scope_})return {};
        if(*measured_&&!job.result_has_expected_scope(measured_->value()->native.actual.rendered))
            return {};
        auto result=std::move(measured_);
        measured_.reset();
        return result;
    }
private:
    NativeTrialMeasurementReceipt(const M10P2RealNativeProductJob& job,ExactCacheBytes scope,
        bool retain,Result measured)
        :job_(&job),scope_(std::move(scope)),retain_(retain),measured_(std::move(measured)){}
    const M10P2RealNativeProductJob* job_;
    ExactCacheBytes scope_;
    bool retain_{};
    std::optional<Result> measured_;
};
// First distinct-candidate qualification seam. No cache lookup, budget
// claim, prefix mutation, scoring or publication runs on either lane.
// The caller must reserve both attempts and resource lifetimes before
// any future Product integration. Qualification fixtures only today.
struct JoinedNativeTrialPair final {
    std::unique_ptr<NativeTrialMeasurementReceipt> first,second;
    std::int64_t overlap_us{};
    bool dedicated{};
    NativeOnePassTiming first_timing,second_timing;
    std::int64_t first_elapsed_us{},second_elapsed_us{};
};
[[nodiscard]] inline std::optional<JoinedNativeTrialPair>
measure_distinct_native_trial_pair_for_qualification(
    offline::SerialWorker& executor,
    const M10P2RealNativeProductJob& first,const M10P2RealNativeProductJob& second,
    ProductNativeOnePassSpec first_spec,ProductNativeOnePassSpec second_spec,
    const std::atomic<bool>* cancellation=nullptr)
{
    if(&first==&second||first.ticket_identity().empty()||second.ticket_identity().empty()||
       first.ticket_identity()==second.ticket_identity()||
       !first.same_fixed_baseline_as(second)||
       first.execution_registry_snapshot()!=second.execution_registry_snapshot()||
       first.fixed_only()||second.fixed_only()||
       first_spec.qualify_independent_analyzers||second_spec.qualify_independent_analyzers||
       first_spec.serial_timing||second_spec.serial_timing||
       (cancellation&&cancellation->load(std::memory_order_acquire)))return {};
    const auto first_graph=first.exact_execution_graph_content();
    const auto second_graph=second.exact_execution_graph_content();
    const auto first_scope=exact_native_analysis_scope_content(first_spec);
    const auto second_scope=exact_native_analysis_scope_content(second_spec);
    if(!first_graph||!second_graph||*first_graph==*second_graph||
       !first_scope||!second_scope||*first_scope!=*second_scope||
       first_spec.retain_native_spectral_energy!=second_spec.retain_native_spectral_energy)return {};
    using Clock=std::chrono::steady_clock;
    Clock::time_point a0,a1,b0,b1;
    NativeOnePassTiming first_timing,second_timing;
    first_spec.serial_timing=&first_timing;
    second_spec.serial_timing=&second_timing;
    const auto prior=executor.worker_calls();
    auto measured=executor.execute_independent_pair([&]{
        a0=Clock::now();
        auto r=NativeTrialMeasurementReceipt::execute(first,std::move(first_spec),nullptr,cancellation);
        a1=Clock::now();return r;
    },[&]{
        b0=Clock::now();
        auto r=NativeTrialMeasurementReceipt::execute(second,std::move(second_spec),nullptr,cancellation);
        b1=Clock::now();return r;
    });
    // After dispatch do not permit a retry as if no work occurred.
    if(!measured.first||!measured.second)throw std::logic_error("L3_M10_MISSING_JOINED_RECEIPT");
    const auto overlap=std::min(a1,b1)-std::max(a0,b0);
    return JoinedNativeTrialPair{std::move(measured.first),std::move(measured.second),
        std::max<std::int64_t>(0,std::chrono::duration_cast<std::chrono::microseconds>(overlap).count()),
        executor.worker_calls()>prior,std::move(first_timing),std::move(second_timing),
        std::chrono::duration_cast<std::chrono::microseconds>(a1-a0).count(),
        std::chrono::duration_cast<std::chrono::microseconds>(b1-b0).count()};
}
} // namespace rgsml::app::l3_automatch::m10_frozen
