#pragma once
// AH-03 off-UI diagnostic job boundary. Diagnostic computation runs on a
// dedicated worker thread with cooperative cancellation; publication is
// rejected when generation/instance/revision no longer match. No DSP,
// transport, project mutation or repair authority is exposed.
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "ah_math_insight_presentation.hpp"

namespace rgsml::app::ah_insight {

class DiagnosticJobRunner final {
public:
    using Compute = std::function<std::optional<InsightSnapshot>(const std::atomic<bool>*)>;
    using Publish = std::function<void(Id generation, Id run, std::optional<InsightSnapshot>)>;
    DiagnosticJobRunner() = default;
    ~DiagnosticJobRunner() { cancel_and_join(); }
    DiagnosticJobRunner(const DiagnosticJobRunner&) = delete;
    DiagnosticJobRunner& operator=(const DiagnosticJobRunner&) = delete;

    // Starts at most one heavy job; a new start cancels and joins the prior
    // worker before allocating its private copy and running off the UI thread.
    [[nodiscard]] bool start(Id generation, Id run, Compute compute, Publish publish) {
        if (generation == 0 || run == 0 || !compute) return false;
        cancel_and_join();
        auto cancellation = std::make_shared<std::atomic<bool>>(false);
        token_ = cancellation;
        generation_ = generation;
        run_ = run;
        worker_ = std::thread([cancellation = std::move(cancellation),
            generation = generation, run = run, compute = std::move(compute),
            publish = std::move(publish)]() {
            auto result = compute(cancellation.get());
            if (cancellation->load(std::memory_order_acquire)) result.reset();
            if (publish) publish(generation, run, std::move(result));
        });
        return true;
    }

    void cancel() {
        if (token_) token_->store(true, std::memory_order_release);
    }
    void cancel_and_join() {
        cancel();
        if (worker_.joinable()) worker_.join();
        token_.reset();
    }
    [[nodiscard]] bool running() const noexcept { return worker_.joinable(); }
    [[nodiscard]] std::shared_ptr<std::atomic<bool>> cancellation_token() const {
        return token_;
    }
private:
    std::shared_ptr<std::atomic<bool>> token_;
    Id generation_{};
    Id run_{};
    std::thread worker_;
};

} // namespace rgsml::app::ah_insight
