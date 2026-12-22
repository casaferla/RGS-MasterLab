#pragma once
// Session-scoped qualification runtime. The coordinator (or serial
// evaluator in analyzer-only mode) binds this object lazily and owns dispatch.
// The extra worker is persistent, never nested or concurrently submitted.
// The ledger charges an estimated transient concurrency envelope only;
// retained result facts and baseline serial allocations need a separate
// production-wide accounting contract before activation.
#include "offline_serial_worker.hpp"
#include "offline_analysis_pair_budget.hpp"
#include <new>

namespace rgsml::app::offline {
class QualificationAnalyzerRuntime final {
public:
    QualificationAnalyzerRuntime()=default;
    QualificationAnalyzerRuntime(const QualificationAnalyzerRuntime&)=delete;
    QualificationAnalyzerRuntime& operator=(const QualificationAnalyzerRuntime&)=delete;
    // Count only completed dedicated analyzer pairs, not candidate pairs.
    [[nodiscard]] std::uint32_t record_analyzer_call() noexcept {
        return owner_&&*owner_==std::this_thread::get_id()?++analyzer_calls_:0U;
    }
    [[nodiscard]] std::uint32_t completed_worker_calls() const noexcept {
        return owner_&&*owner_==std::this_thread::get_id()&&worker_?worker_->worker_calls():0U;
    }
    class Lease final {
    public:
        Lease()=default;
        Lease(const Lease&)=delete;
        Lease& operator=(const Lease&)=delete;
        ~Lease(){if(runtime_&&ticket_)runtime_->release(*ticket_);}
        [[nodiscard]] bool acquire(QualificationAnalyzerRuntime& runtime,
            ResourceLedger::Envelope envelope,ResourceLedger::Sample sample,
            ResourceLedger::Clock::time_point now) {
            if(runtime_)return false;
            auto t=runtime.reserve(envelope,sample,now);
            if(!t)return false;
            runtime_=&runtime;ticket_=std::move(t);return true;
        }
        [[nodiscard]] SerialWorker* executor()const noexcept {
            return runtime_&&ticket_?&*runtime_->worker_:nullptr;
        }
    private:
        QualificationAnalyzerRuntime* runtime_{};
        std::optional<ResourceLedger::Ticket> ticket_;
    };
private:
    [[nodiscard]] std::optional<ResourceLedger::Ticket> reserve(
        ResourceLedger::Envelope envelope,ResourceLedger::Sample sample,
        ResourceLedger::Clock::time_point now) {
        const auto thread=std::this_thread::get_id();
        if(owner_&&*owner_!=thread)return {};
        if(!owner_) {
            try {
                ledger_.emplace();
                if(!ledger_->begin(1))return {};
                worker_.emplace();
                owner_=thread;
            }catch(const std::bad_alloc&){worker_.reset();ledger_.reset();return {};}
            catch(const std::system_error&){worker_.reset();ledger_.reset();return {};}
        }
        if(ledger_->outstanding()!=0||!ledger_->sample(sample,now))return {};
        try {
            auto ticket=ledger_->reserve(envelope,now);
            if(!ticket)return {};
            if(!ledger_->materialize(*ticket,now)){
                (void)ledger_->abandon(*ticket);return {};
            }
            return ticket;
        }catch(const std::bad_alloc&){return {};}
    }
    void release(const ResourceLedger::Ticket& ticket) noexcept {
        // The caller's lease outlives native scratch and joined jobs.
        // This retires the transient admission envelope, not retained
        // facts/PCM. OS samples still reflect resident allocations.
        if(ledger_->retire(ticket))(void)ledger_->release_destroyed(ticket);
    }
    std::uint32_t analyzer_calls_{};
    std::optional<std::thread::id> owner_;
    std::optional<ResourceLedger> ledger_;
    std::optional<SerialWorker> worker_;
};
} // namespace rgsml::app::offline
