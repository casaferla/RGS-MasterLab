#pragma once
// AM-PAR multi-lane infrastructure qualification only.
// Caller supplies independent, already-admitted jobs in canonical order.
// This executor does not authorize speculative solver work, reserve memory,
// or publish results. The owner participates as lane zero. No nested dispatch.
#include "offline_serial_worker.hpp"
#include "offline_batch_controls.hpp"
#include "offline_batch_receipt.hpp"
#include "offline_worker_priority.hpp"
#include "offline_processing_profile.hpp"
#include <array>
#include <exception>
#include <vector>

namespace rgsml::app::offline {
class OfflineBatchExecutor final {
public:
    static constexpr std::size_t max_lanes=max_offline_lanes;
    OfflineBatchExecutor()=default;
    OfflineBatchExecutor(const OfflineBatchExecutor&)=delete;
    OfflineBatchExecutor& operator=(const OfflineBatchExecutor&)=delete;

    template<class F>
    [[nodiscard]] auto execute(std::vector<F>& jobs)
        ->std::vector<std::invoke_result_t<F&>> {
        return execute_with_controls(jobs,BatchControls{});
    }
    template<class F>
    [[nodiscard]] auto execute_with_controls(std::vector<F>& jobs,const BatchControls& controls,BatchReceipt* receipt=nullptr)
        ->std::vector<std::invoke_result_t<F&>> {
        using R=std::invoke_result_t<F&>;
        static_assert(!std::is_void_v<R>&&!std::is_reference_v<R>);
        if(std::this_thread::get_id()!=owner_||running_)
            throw std::logic_error("offline batch owner or nested dispatch");
        if(receipt)*receipt={};
        if(jobs.empty()||jobs.size()>max_lanes)
            throw std::invalid_argument("offline batch lane count");
        controls.require_not_cancelled();
        BatchReceipt observed{static_cast<std::uint32_t>(jobs.size()),0,0,0};
        struct Active final {
            bool& running;
            explicit Active(bool& value):running(value){running=true;}
            ~Active(){running=false;}
        } active(running_);
        // Allocate result capacity before starting any jobs.
        std::vector<R> ordered;
        ordered.reserve(jobs.size());
        std::array<std::optional<R>,max_lanes> values;
        std::array<std::optional<std::future<std::optional<R>>>,max_lanes> pending;
        const auto drain=[&]{
            for(auto& f:pending)if(f&&f->valid())f->wait();
        };
        const auto context=FloatingPointContext::capture();
        try {
            // Each companion owns a distinct callable and a distinct slot.
            // If dispatch cannot start, that slot is evaluated inline once.
            for(std::size_t i=1;i<jobs.size()&&context;++i){
                controls.require_not_cancelled();
                if(!controls.allows_companion())break;
                auto* worker=companion(i-1);
                if(!worker||!worker->start())continue;
                controls.require_not_cancelled();
                if(!controls.allows_companion())break;
                auto* job=&jobs[i];
                pending[i]=worker->template try_submit<R>(
                    [job,context,&controls]()->std::optional<R>{
                        controls.require_not_cancelled();
                        if(!controls.allows_companion())return {};
                        ScopedWorkerPriority priority(controls.worker_profile);
                        ScopedFloatingPointContext guard(*context);
                        if(!guard.active())return {};
                        return std::optional<R>{std::in_place,std::invoke(*job)};
                    });
                if(pending[i])++observed.submitted;
            }
            // All admitted companions may now run. Observe exceptions in
            // canonical slot order and never retry an invoked callable.
            controls.require_not_cancelled();
            if(!controls.allows_companion())drain();
            std::exception_ptr first_failure;
            for(std::size_t i=0;i<jobs.size();++i){
                try {
                    if(pending[i]){
                        auto result=pending[i]->get();
                        if(result){
                            values[i].emplace(std::move(*result));
                            ++workers_[i-1]->worker_calls_;
                            ++observed.companion_completed;
                            continue;
                        }
                    }
                    controls.require_not_cancelled();
                    // If playback became active, let all previously
                    // dispatched companions finish before new inline work.
                    if(!controls.allows_companion())drain();
                    // No invocation took place on the companion.
                    if(i!=0&&workers_[i-1])++workers_[i-1]->inline_calls_;
                    // A preceding owner job might have changed its FP mode.
                    // Restore the captured mode for each inline slot as well.
                    if(context){
                        ScopedFloatingPointContext guard(*context);
                        if(!guard.active())throw std::runtime_error("offline batch FP context");
                        values[i].emplace(std::invoke(jobs[i]));
                    }else values[i].emplace(std::invoke(jobs[i]));
                    ++observed.inline_completed;
                }catch(...){if(!first_failure)first_failure=std::current_exception();}
            }
            if(first_failure)std::rethrow_exception(first_failure);
            controls.require_not_cancelled();
            for(std::size_t i=0;i<jobs.size();++i)
                ordered.emplace_back(std::move(*values[i]));
            controls.require_not_cancelled();
            if(!observed.reconciled())throw std::logic_error("offline batch receipt mismatch");
            if(receipt)*receipt=observed;
            return ordered;
        }catch(...){
            // A packaged_task future does not join on destruction. Explicit
            // drain is required before returning to the caller's snapshots.
            drain();
            throw;
        }
    }
private:
    [[nodiscard]] SerialWorker* companion(std::size_t i) {
        auto& worker=workers_[i];
        if(!worker){
            try{worker=std::make_unique<SerialWorker>();}
            catch(const std::bad_alloc&){return nullptr;}
            catch(const std::system_error&){return nullptr;}
        }
        return worker.get();
    }
    const std::thread::id owner_=std::this_thread::get_id();
    bool running_{};
    std::array<std::unique_ptr<SerialWorker>,max_lanes-1> workers_;
};
} // namespace rgsml::app::offline
