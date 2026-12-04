#pragma once
#include "offline_batch_executor.hpp"
#include "offline_batch_admission.hpp"
#include "offline_analysis_pair_budget.hpp"

namespace rgsml::app::l3_automatch::canonical {
// Qualification-only bounded multi-lane owner coordinator. The estimate covers
// transient full renders/analysis, not a production-wide retained-memory
// contract. A denied or stale sample never permits a companion.
class SeedBatchRuntime final {
public:
    using Envelope=offline::ResourceLedger::Envelope;
    using Sample=offline::ResourceLedger::Sample;
    using Clock=offline::ResourceLedger::Clock;
    explicit SeedBatchRuntime(Envelope per_lane):per_lane_(per_lane){}
    SeedBatchRuntime(const SeedBatchRuntime&)=delete;
    SeedBatchRuntime& operator=(const SeedBatchRuntime&)=delete;
    [[nodiscard]] bool begin() noexcept {
        if(std::this_thread::get_id()!=owner_||begun_||(!per_lane_.ram&&!per_lane_.commit))return false;
        begun_=ledger_.begin(1U);return begun_;
    }
    [[nodiscard]] std::size_t companion_completed()const noexcept{return companion_completed_;}
    [[nodiscard]] std::size_t serial_fallbacks()const noexcept{return serial_fallbacks_;}
    [[nodiscard]] bool clean()const noexcept{return std::this_thread::get_id()==owner_&&ledger_.outstanding()==0U;}
    [[nodiscard]] bool ready()const noexcept{return clean()&&begun_;}
    // Preliminary quote only. Actual allocation still requires the
    // ledger's fresh atomic reservation. No charge survives a clean batch.
    [[nodiscard]] std::uint32_t quote_width(const std::optional<Sample>& s,
        std::uint32_t cap,Clock::time_point now)const noexcept {
        if(!ready()||!s||!s->audio_healthy||s->at>now||
           now-s->at>offline::ResourceLedger::max_sample_age)return 0U;
        const auto room=[](auto available,auto reserve,auto per)->std::uint64_t{
            if(available<reserve)return 0U;
            return per?(available-reserve)/per:(std::numeric_limits<std::uint64_t>::max)();
        };
        return static_cast<std::uint32_t>((std::min<std::uint64_t>)({cap,
            room(s->available.ram,s->reserve.ram,per_lane_.ram),
            room(s->available.commit,s->reserve.commit,per_lane_.commit)}));
    }
    // Work products must not retain render PCM or native scratch. Caller
    // receives compact numerical observations only after all jobs join.
    template<class F>
    [[nodiscard]] auto execute(std::vector<F>& jobs,const offline::BatchControls& controls,
        std::optional<Sample> sample,Clock::time_point now)
        ->std::vector<std::invoke_result_t<F&>> {
        using R=std::invoke_result_t<F&>;
        if(!ready()||jobs.empty()||jobs.size()>offline::OfflineBatchExecutor::max_lanes)throw std::logic_error("canonical seed batch shape");
        controls.require_not_cancelled();
        if(jobs.size()==1U)return executor_.execute_with_controls(jobs,controls);
        offline::BatchAdmission admission(ledger_);
        const bool reserved=sample&&controls.allows_companion()&&ledger_.sample(*sample,now)&&
            admission.reserve(per_lane_,static_cast<std::uint32_t>(jobs.size()),now);
        const auto run_inline=[&]{
            ++serial_fallbacks_;
            auto single_controls=controls;
            // Each singleton has no companion; retain cancellation and FP.
            std::vector<R> values;values.reserve(jobs.size());
            for(auto& job:jobs) {
                std::vector<std::reference_wrapper<F>> one{std::ref(job)};
                auto value=executor_.execute_with_controls(one,single_controls);
                values.push_back(std::move(value.front()));
            }
            return values;
        };
        if(!reserved)return run_inline();
        if(!admission.materialize(Clock::now())){
            if(!admission.abandon())throw std::logic_error("canonical seed reservation abandon");
            return run_inline();
        }
        const auto release=[&]{
            if(!admission.retire()||!admission.release_destroyed())
                throw std::logic_error("canonical seed reservation release");
        };
        std::vector<R> values;
        offline::BatchReceipt receipt;
        try {
            values=executor_.execute_with_controls(jobs,controls,&receipt);
        }catch(...) {
            // Executor drains before throwing. No candidate is retried.
            release();throw;
        }
        release();
        companion_completed_+=receipt.companion_completed;
        if(!receipt.companion_completed)++serial_fallbacks_;
        return values;
    }
private:
    const std::thread::id owner_=std::this_thread::get_id();
    Envelope per_lane_;
    offline::ResourceLedger ledger_;
    offline::OfflineBatchExecutor executor_;
    std::size_t companion_completed_{},serial_fallbacks_{};
    bool begun_{};
};
} // namespace rgsml::app::l3_automatch::canonical
