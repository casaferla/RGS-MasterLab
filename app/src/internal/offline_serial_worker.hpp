#pragma once
#include "offline_fp_context.hpp"
#include <condition_variable>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

namespace rgsml::app::offline {
// Owner-only synchronous executor; all references remain valid until
// execute returns. Destructor drains and joins before owner snapshots die.
class SerialWorker final {
public:
    SerialWorker()=default;
    SerialWorker(const SerialWorker&)=delete;
    SerialWorker& operator=(const SerialWorker&)=delete;
    ~SerialWorker() {
        if(thread_.joinable()){
            {std::lock_guard lock(mutex_);stop_=true;}
            ready_.notify_one();thread_.join();
        }
    }
    template<class F>
    [[nodiscard]] auto execute(F&& f)->std::invoke_result_t<F&> {
        using R=std::invoke_result_t<F&>;
        static_assert(!std::is_void_v<R>&&!std::is_reference_v<R>);
        if(std::this_thread::get_id()!=owner_)throw std::logic_error("offline executor owner mismatch");
        const auto context=FloatingPointContext::capture();
        if(!context||!start()){++inline_calls_;return std::invoke(f);}
        // Task creation failures occur before submission. Do not retry
        // a callable after it has run or thrown on the worker.
        auto task=std::make_shared<std::packaged_task<std::optional<R>()>>(
            [&f,context]()->std::optional<R>{
                ScopedFloatingPointContext guard(*context);
                if(!guard.active())return {};
                return std::optional<R>{std::in_place,std::invoke(f)};
            });
        auto result=task->get_future();
        {
            std::lock_guard lock(mutex_);
            pending_=[task]{(*task)();};
        }
        ready_.notify_one();
        auto value=result.get();
        if(!value){++inline_calls_;return std::invoke(f);}
        ++worker_calls_;
        return std::move(*value);
    }
    // Qualification-only pair: caller executes left, persistent worker
    // executes right. Always wait for the right task even if left throws.
    // Return in canonical left/right order; no nested submission.
    template<class Left,class Right>
    [[nodiscard]] auto execute_independent_pair(Left&& left,Right&& right)
        ->std::pair<std::invoke_result_t<Left&>,std::invoke_result_t<Right&>> {
        using L=std::invoke_result_t<Left&>;
        using R=std::invoke_result_t<Right&>;
        static_assert(!std::is_void_v<L>&&!std::is_reference_v<L>&&
                      !std::is_void_v<R>&&!std::is_reference_v<R>);
        if(std::this_thread::get_id()!=owner_)throw std::logic_error("offline executor owner mismatch");
        const auto context=FloatingPointContext::capture();
        if(!context||!start()){
            ++inline_calls_;auto l=std::invoke(left);
            return {std::move(l),std::invoke(right)};
        }
        auto task=std::make_shared<std::packaged_task<std::optional<R>()>>(
            [&right,context]()->std::optional<R>{
                ScopedFloatingPointContext guard(*context);
                if(!guard.active())return {};
                return std::optional<R>{std::in_place,std::invoke(right)};
            });
        auto result=task->get_future();
        {
            std::lock_guard lock(mutex_);
            pending_=[task]{(*task)();};
        }
        ready_.notify_one();
        std::optional<L> l;
        try {l.emplace(std::invoke(left));}
        catch(...){result.wait();throw;}
        auto r=result.get();
        if(!r){++inline_calls_;return {std::move(*l),std::invoke(right)};}
        ++worker_calls_;
        return {std::move(*l),std::move(*r)};
    }
    [[nodiscard]] std::uint32_t worker_calls()const noexcept{return worker_calls_;}
    [[nodiscard]] std::uint32_t inline_calls()const noexcept{return inline_calls_;}
private:
    [[nodiscard]] bool start() {
        if(thread_.joinable())return true;
        if(start_failed_)return false;
        try {thread_=std::thread([this]{loop();});return true;}
        catch(const std::system_error&){start_failed_=true;return false;}
    }
    void loop() {
        for(;;) {
            std::function<void()> task;
            {
                std::unique_lock lock(mutex_);
                ready_.wait(lock,[this]{return stop_||static_cast<bool>(pending_);});
                if(stop_&&!pending_)return;
                task=std::move(pending_);
                pending_={};
            }
            task();
        }
    }
    const std::thread::id owner_=std::this_thread::get_id();
    std::mutex mutex_;
    std::condition_variable ready_;
    std::function<void()> pending_;
    std::thread thread_;
    bool stop_{},start_failed_{};
    std::uint32_t worker_calls_{},inline_calls_{};
};
} // namespace rgsml::app::offline
