#pragma once
// M18 preproduction, NO Product/QML/worker integration.
// This Qt-free contract is inert until ALL authoritative Product mutators
// are routed through try_transition BEFORE changing source/project/MASTER.
#include "m18_epoch_commit_barrier.hpp"
#include <rgsml/core/error.hpp>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <mutex>
#include <thread>
#include <utility>

namespace rgsml::platform::windows::internal {

struct M18ProductExportIdentity final {
    std::uint64_t source_generation{0};
    std::uint64_t project_generation{0};
    std::uint64_t master_generation{0};
    // A legitimate initial M11-15 ProcessingChain has revision ZERO.
    // Compare the exact value, but never mistake zero for an absent chain.
    std::uint64_t chain_revision{0};
    std::uint32_t master_rate_hz{0};
    // Optional in the Qt-free standalone ticket contract. Mandatory for
    // the real Product-facing handoff: MasterOutputRateState increments
    // this revision for EVERY SOURCE commit, including same-rate or
    // same-path reselection, and for actual PROJECT MASTER rate edits.
    // Unlike SOURCE Fs, this identifies a specific accepted selection.
    std::uint64_t master_rate_revision{0};

    [[nodiscard]] bool valid() const noexcept {
        const bool rate=master_rate_hz==44100U ||master_rate_hz==48000U
            ||master_rate_hz==88200U ||master_rate_hz==96000U
            ||master_rate_hz==176400U ||master_rate_hz==192000U;
        return source_generation!=0 &&project_generation!=0
            &&master_generation!=0 &&rate;
    }
    friend bool operator==(const M18ProductExportIdentity&,
                           const M18ProductExportIdentity&)=default;
};

// Standalone permission protocol; no captured QObject, QPointer, callback,
// raw AudioBufferView or change to the existing Product M17 orchestration.
// A genuine Product must additionally retain/recheck the exact immutable M17
// owner and source FILE identity and honour EVERY rejected mutation.
class M18ProductEpochTicketAuthority final {
    struct State final {
        State(std::uint64_t initial,M18ProductExportIdentity id)
            :epoch(initial),identity(id),barrier(initial){}
        std::mutex mutex;
        std::uint64_t epoch;
        M18ProductExportIdentity identity;
        bool explicit_consent{false};
        bool owner_alive{true};
        M18EpochCommitBarrier barrier;
    };
    // A held commit must fail its final authorization if the Product owner
    // is retired, even if its worker retained a previously valid ticket.
    class ProductLease final : public M18ExportCommitLease {
    public:
        ProductLease(std::shared_ptr<State> state,std::uint64_t epoch,
                     M18ProductExportIdentity id,
                     std::unique_ptr<M18ExportCommitLease> held) noexcept
            :state_(std::move(state)),epoch_(epoch),identity_(id),
             held_(std::move(held)){}
        [[nodiscard]] core::Status revalidate_current() const override {
            std::lock_guard guard{state_->mutex};
            if(!state_->owner_alive ||!state_->explicit_consent
               ||state_->epoch!=epoch_ ||state_->identity!=identity_)
                return core::Status::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_PRODUCT_AUTHORITY_RETIRED_DURING_COMMIT"});
            return held_->revalidate_current();
        }
    private:
        std::shared_ptr<State> state_;
        std::uint64_t epoch_;
        M18ProductExportIdentity identity_;
        std::unique_ptr<M18ExportCommitLease> held_;
    };
public:
    class Ticket final {
        friend class M18ProductEpochTicketAuthority;
        Ticket(std::shared_ptr<State> state,std::uint64_t epoch,
               M18ProductExportIdentity identity)
            :state_(std::move(state)),epoch_(epoch),identity_(identity){}
    public:
        [[nodiscard]] std::uint64_t epoch() const noexcept {return epoch_;}
        [[nodiscard]] M18ProductExportIdentity identity() const noexcept {
            return identity_;
        }
        // This is a worker-safe lease factory ONLY. The Product has no
        // caller for it yet. Consent cannot be changed during a held commit:
        // transition fails BUSY, leaving the original authority unchanged.
        [[nodiscard]] M18AcquireCommitLease commit_lease_factory() const {
            return [state=state_,epoch=epoch_,id=identity_]()
                ->core::Result<std::unique_ptr<M18ExportCommitLease>> {
                using R=core::Result<std::unique_ptr<M18ExportCommitLease>>;
                std::lock_guard guard{state->mutex};
                if(!state->owner_alive ||!state->explicit_consent
                   ||state->epoch!=epoch
                   ||state->identity!=id ||!id.valid())
                    return R::failure(core::Error{
                        core::ErrorCode::InvalidState,
                        "M18_PRODUCT_TICKET_REVOKED_OR_IDENTITY_CHANGED"});
                // Same lock as every owner transition: no gap between
                // consent/identity validation and commit lease admission.
                auto held=state->barrier.try_acquire(epoch);
                if(!held)return held;
                try {
                    std::unique_ptr<M18ExportCommitLease> wrapper=
                        std::make_unique<ProductLease>(
                            state,epoch,id,std::move(*held.value()));
                    return R::success(std::move(wrapper));
                }catch(const std::bad_alloc&){
                    return R::failure(core::Error{
                        core::ErrorCode::IoFailure,
                        "M18_PRODUCT_TICKET_LEASE_ALLOCATION_FAILED"});
                }
            };
        }
    private:
        std::shared_ptr<State> state_;
        std::uint64_t epoch_;
        M18ProductExportIdentity identity_;
    };

    explicit M18ProductEpochTicketAuthority(
        std::uint64_t initialEpoch,M18ProductExportIdentity initialIdentity)
        :state_(std::make_shared<State>(initialEpoch,initialIdentity)),
         owner_thread_(std::this_thread::get_id()) {}
    ~M18ProductEpochTicketAuthority() {
        // Does not wait for a worker. Any held lease will fail its final
        // pre-publication recheck and must roll back rather than publish.
        std::lock_guard guard{state_->mutex};
        state_->owner_alive=false;
    }
    M18ProductEpochTicketAuthority(const M18ProductEpochTicketAuthority&)=delete;
    M18ProductEpochTicketAuthority& operator=(const M18ProductEpochTicketAuthority&)=delete;

    // Confirm that a Ticket came from THIS Product owner, not an old
    // project with the same monotonic-looking epoch and value identity.
    // This reads immutable shared_ptr ownership only; all mutable ticket
    // admission and retirement still require the owner-thread epoch lock.
    [[nodiscard]] bool owns_ticket(const Ticket& ticket) const noexcept {
        return ticket.state_==state_;
    }

    // Safe activation preflight, not an export grant. Any earlier
    // consent/ticket means installation would be too late to protect
    // the current M17 Master. Require a fresh unconsented Product owner.
    [[nodiscard]] bool can_install_full_product_guards(
        std::uint64_t expectedEpoch,
        M18ProductExportIdentity expectedIdentity) const noexcept {
        if(std::this_thread::get_id()!=owner_thread_)return false;
        std::lock_guard guard{state_->mutex};
        return state_->owner_alive &&expectedEpoch>0
            &&state_->epoch==expectedEpoch
            &&state_->identity==expectedIdentity
            &&expectedIdentity.valid() &&!state_->explicit_consent
            &&!state_->barrier.product_mutation_active();
    }

    // Product-owner-thread only. Call BEFORE ANY real source/project/chain
    // mutation, consent change or M17 candidate retirement. A failed
    // transition MUST leave the actual Product state unchanged.
    // nextEpoch is strictly monotonic; never wrap/reuse prior epoch IDs.
    [[nodiscard]] core::Status try_transition(
        std::uint64_t expectedEpoch,std::uint64_t nextEpoch,
        M18ProductExportIdentity nextIdentity,bool consent) const {
        if(std::this_thread::get_id()!=owner_thread_)
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_EPOCH_TRANSITION_WRONG_OWNER_THREAD"});
        std::lock_guard guard{state_->mutex};
        if(!nextIdentity.valid() ||expectedEpoch==0
           ||state_->epoch!=expectedEpoch ||nextEpoch<=expectedEpoch)
            return core::Status::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_EPOCH_INVALID_TRANSITION"});
        auto advanced=state_->barrier.try_advance_epoch(
            expectedEpoch,nextEpoch);
        if(!advanced)return advanced;
        state_->identity=nextIdentity;
        state_->explicit_consent=consent;
        state_->epoch=nextEpoch;
        return core::Status::success();
    }

    // Product-owner-thread transaction spanning an entire Project-open or
    // other multi-controller mutation. Advances identity/epoch and revokes
    // consent atomically with the exclusive mutation lease. Any worker
    // ticket, even for the NEW epoch, is denied until caller releases it.
    // IMPORTANT: batch completion is NOT proof of a newly verified M17
    // Master. An aborted/partial Project open must NEVER silently reinstate
    // a valid export ticket. Accordingly consent=true is forbidden here;
    // a separately VERIFIED accepted M17 stage and explicit fresh user
    // consent must be established by a later try_transition call.
    // This is not installed by the app; Project must first prove that all
    // downstream controllers share this SAME epoch and batch.
    [[nodiscard]] core::Result<
        std::unique_ptr<M18EpochCommitBarrier::MutationLease>>
    try_begin_product_mutation(
        std::uint64_t expectedEpoch,std::uint64_t nextEpoch,
        M18ProductExportIdentity nextIdentity,bool consent) const {
        using R=core::Result<
            std::unique_ptr<M18EpochCommitBarrier::MutationLease>>;
        if(std::this_thread::get_id()!=owner_thread_)
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_EPOCH_BATCH_WRONG_OWNER_THREAD"});
        std::lock_guard guard{state_->mutex};
        if(!state_->owner_alive ||!nextIdentity.valid() ||consent
           ||expectedEpoch==0 ||state_->epoch!=expectedEpoch
           ||nextEpoch<=expectedEpoch)
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_BATCH_INVALID_EPOCH_OR_IDENTITY"});
        auto held=state_->barrier.try_begin_mutation(
            expectedEpoch,nextEpoch);
        if(!held)return held;
        // No allocations or throwing Qt callbacks inside this boundary.
        state_->identity=nextIdentity;
        state_->explicit_consent=false; // The batch can abort or fail.
        state_->epoch=nextEpoch;
        return held;
    }

    // No change of epoch/identity and no new consent: only temporarily
    // exclude Product mutations and export commits during private A/B.
    [[nodiscard]] core::Result<std::unique_ptr<M18EpochCommitBarrier::MutationLease>>
    try_hold_unconsented_audition(std::uint64_t expectedEpoch,
        M18ProductExportIdentity expectedIdentity)const{
        using R=core::Result<std::unique_ptr<M18EpochCommitBarrier::MutationLease>>;
        if(std::this_thread::get_id()!=owner_thread_)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"M18_AUDITION_WRONG_OWNER"});
        std::lock_guard guard{state_->mutex};
        if(!state_->owner_alive||!expectedEpoch||state_->epoch!=expectedEpoch||
           state_->identity!=expectedIdentity||!expectedIdentity.valid()||state_->explicit_consent)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"M18_AUDITION_OWNER_OR_CONSENT"});
        return state_->barrier.try_hold_current_mutation_exclusion(expectedEpoch);
    }

    // Product-owner-thread admission. Only a separately checked current
    // verified-M17 owner and explicit user choice may supply this identity.
    [[nodiscard]] core::Result<Ticket> capture(
        M18ProductExportIdentity currentIdentity) const {
        using R=core::Result<Ticket>;
        if(std::this_thread::get_id()!=owner_thread_)
            return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_PRODUCT_EPOCH_CAPTURE_WRONG_OWNER_THREAD"});
        std::lock_guard guard{state_->mutex};
        if(!state_->owner_alive ||state_->epoch==0
           ||state_->barrier.product_mutation_active()
           ||!currentIdentity.valid() ||state_->identity!=currentIdentity
           ||!state_->explicit_consent)
            return R::failure(core::Error{
                core::ErrorCode::AccessDenied,
                "M18_PRODUCT_TICKET_EXPLICIT_CURRENT_CONSENT_REQUIRED"});
        return R::success(Ticket{state_,state_->epoch,state_->identity});
    }
private:
    std::shared_ptr<State> state_;
    // Owner-only minting, mutation, consent and capture. Only Ticket's
    // immutable commit-lease factory may cross into a worker thread.
    const std::thread::id owner_thread_;
};
} // namespace rgsml::platform::windows::internal
