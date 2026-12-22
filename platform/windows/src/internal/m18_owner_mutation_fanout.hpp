#pragma once
// M18 Product-wide epoch admission fanout, installed through the complete
// Qt Product binder in main.cpp. Revokes user export consent BEFORE a
// permitted SOURCE/Project/MANUAL mutation, and retains physical batch
// exclusivity through nested synchronous controller operations. The
// worker never calls this Qt-owner mutation interface.
#include "m18_product_epoch_ticket.hpp"
#include <rgsml/core/error.hpp>
#include <atomic>
#include <array>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>

namespace rgsml::platform::windows::internal {

class M18OwnerMutationFanout final {
    struct Shared final {
        Shared(std::shared_ptr<M18ProductEpochTicketAuthority> owner,
               std::uint64_t initialEpoch,M18ProductExportIdentity initialId)
            :authority(std::move(owner)),ownerThread(std::this_thread::get_id()),
             epoch(initialEpoch),identity(initialId),lastNonAuditionEpoch(initialEpoch){}
        std::shared_ptr<M18ProductEpochTicketAuthority> authority;
        const std::thread::id ownerThread;
        std::uint64_t epoch;
        M18ProductExportIdentity identity;
        // Display-only M13 provenance: all admitted mutations except the
        // exact audition target switch retire previous numerical evidence.
        std::uint64_t lastNonAuditionEpoch;
        // Bounded owner-thread diagnostic only; never part of admission.
        std::array<char,96> lastOperation{};
        bool admitting{false};
        // Only the synchronous, physical restore transaction below can
        // admit one selector replacement while the outer owner is held.
        bool restoreChildPending{false};
        std::weak_ptr<const void> privateAuditionLease;
        // Owner-thread-only generation of the most recent M17 terminal
        // verification/retention event. A parameter-only MANUAL change
        // may leave chain().revision() unchanged, so the old verified
        // candidate MUST NOT become exportable again on a new epoch.
        std::uint64_t verifiedM17Epoch{0};
        // Only an owner-held Project-open batch may use the approved
        // nested child calls without advancing a second Product epoch.
        std::atomic<bool> projectOpenActive{false};
        std::atomic<bool> sourceCommitActive{false};
        std::atomic<bool> retired{false};
    };
    static void remember_operation(Shared& state,std::string_view op) noexcept {
        state.lastOperation.fill('\0');
        const auto size=std::min(op.size(),state.lastOperation.size()-1U);
        std::copy_n(op.begin(),size,state.lastOperation.begin());
    }
    // The typed token owns BOTH the exclusive physical Product lease and
    // its nested-child-mode lifetime. Destroy lease before dropping mode.
    struct HeldProjectOpen final {
        HeldProjectOpen(std::shared_ptr<Shared> owner,
            std::unique_ptr<M18EpochCommitBarrier::MutationLease> lease)
            :state(std::move(owner)),held(std::move(lease)) {}
        ~HeldProjectOpen(){
            held.reset();
            state->projectOpenActive.store(
                false,std::memory_order_release);
        }
        HeldProjectOpen(const HeldProjectOpen&)=delete;
        HeldProjectOpen& operator=(const HeldProjectOpen&)=delete;
        std::shared_ptr<Shared> state;
        std::unique_ptr<M18EpochCommitBarrier::MutationLease> held;
    };
    struct HeldSourceCommit final {
        HeldSourceCommit(std::shared_ptr<Shared> owner,
            std::unique_ptr<M18EpochCommitBarrier::MutationLease> lease)
            :state(std::move(owner)),held(std::move(lease)) {}
        ~HeldSourceCommit(){
            held.reset();
            state->sourceCommitActive.store(
                false,std::memory_order_release);
        }
        HeldSourceCommit(const HeldSourceCommit&)=delete;
        HeldSourceCommit& operator=(const HeldSourceCommit&)=delete;
        std::shared_ptr<Shared> state;
        std::unique_ptr<M18EpochCommitBarrier::MutationLease> held;
    };
public:
    using StatusAdmission=std::function<core::Status(const char*)>;
    using RateAdmission=std::function<bool()>;
    using ProjectSaveBatch=std::function<
        core::Result<std::shared_ptr<const void>>()>;

    M18OwnerMutationFanout(
        std::shared_ptr<M18ProductEpochTicketAuthority> authority,
        std::uint64_t currentEpoch,M18ProductExportIdentity currentIdentity)
        :shared_(std::make_shared<Shared>(
            std::move(authority),currentEpoch,currentIdentity)){}
    M18OwnerMutationFanout(const M18OwnerMutationFanout&)=delete;
    M18OwnerMutationFanout& operator=(const M18OwnerMutationFanout&)=delete;
    ~M18OwnerMutationFanout() {
        shared_->retired.store(true,std::memory_order_release);
    }

    struct OwnerSnapshot final {
        std::uint64_t epoch;
        M18ProductExportIdentity identity;
    };
    // Diagnostic-only Product-side provenance; never a consent token.
    // Reading the fanout's mutable epoch on a worker would be a data race.
    [[nodiscard]] std::optional<OwnerSnapshot> current_owner_snapshot() const noexcept {
        const auto state=shared_;
        if(!state
           ||std::this_thread::get_id()!=state->ownerThread
           ||state->retired.load(std::memory_order_acquire))
            return std::nullopt;
        return OwnerSnapshot{state->epoch,state->identity};
    }

    // Read-only, weak-lifetime owner epoch probe for synchronous
    // canonical ProjectSession preflight. It cannot grant a write lease.
    [[nodiscard]] std::function<bool(std::uint64_t)> canonical_epoch_probe(bool readbackOnly=false) const {
        return [weak=std::weak_ptr<Shared>{shared_},readbackOnly](std::uint64_t expected) {
            const auto state=weak.lock();
            return state&&expected&&std::this_thread::get_id()==state->ownerThread&&
                !state->retired.load(std::memory_order_acquire)&&!state->admitting&&
                !state->projectOpenActive.load(std::memory_order_acquire)&&
                !state->sourceCommitActive.load(std::memory_order_acquire)&&
                (state->epoch==expected||(readbackOnly&&expected<=state->epoch&&
                    state->lastNonAuditionEpoch<=expected))&&state->authority&&state->identity.valid()&&
                state->authority->can_install_full_product_guards(state->epoch,state->identity);
        };
    }

    [[nodiscard]] std::string_view last_admitted_operation() const noexcept {
        const auto state=shared_;
        if(!state||std::this_thread::get_id()!=state->ownerThread||
           state->retired.load(std::memory_order_acquire))return {};
        return state->lastOperation.data();
    }

    // Evidence of pure audition switches, never an M18 consent token.
    // L3 may separately revalidate exact immutable search dependencies;
    // this predicate alone never authorizes a candidate or export.
    [[nodiscard]] bool only_audition_switches_since(std::uint64_t prior) const noexcept {
        const auto state=shared_;
        return state&&std::this_thread::get_id()==state->ownerThread&&
            !state->retired.load(std::memory_order_acquire)&&!state->admitting&&
            !state->projectOpenActive.load(std::memory_order_acquire)&&
            !state->sourceCommitActive.load(std::memory_order_acquire)&&
            prior!=0&&prior<=state->epoch&&state->lastNonAuditionEpoch<=prior;
    }

    // Product-wide activation is legal only BEFORE consent/ticket minting.
    // The immutable authority/owner thread are checked without changing
    // epoch or touching any controller. No QObjects reach the worker.
    [[nodiscard]] bool can_install_full_product_guards() const noexcept {
        const auto state=shared_;
        return state
            &&std::this_thread::get_id()==state->ownerThread
            &&!state->retired.load(std::memory_order_acquire)
            &&!state->admitting
            &&!state->projectOpenActive.load(std::memory_order_acquire)
            &&!state->sourceCommitActive.load(std::memory_order_acquire)
            &&state->authority &&state->identity.valid()
            &&state->epoch>0
            &&state->authority->can_install_full_product_guards(
                state->epoch,state->identity);
    }

    // Read-only native Product proof that no admitted DSP, SOURCE, Project
    // or terminal mutation happened after the verified M17 stage became
    // ready. An old staged M17 shared_ptr alone cannot establish this.
    [[nodiscard]] bool m17_verified_epoch_current() const noexcept {
        const auto state=shared_;
        return state
            &&std::this_thread::get_id()==state->ownerThread
            &&!state->retired.load(std::memory_order_acquire)
            &&!state->admitting
            &&!state->projectOpenActive.load(std::memory_order_acquire)
            &&!state->sourceCommitActive.load(std::memory_order_acquire)
            &&state->epoch!=0
            &&state->verifiedM17Epoch==state->epoch;
    }

    // Called by the Product owner after a completed/acknowledged Export
    // or a failed worker launch. Retires ONLY this exact consent Ticket,
    // never the verified M17 PCM, SOURCE or Project generation. Refuse
    // release during a worker's physical commit and preserve consent BUSY.
    [[nodiscard]] core::Status withdraw_completed_export_consent(
        const M18ProductEpochTicketAuthority::Ticket& ticket) const
    {
        const auto state=shared_;
        if(!state||std::this_thread::get_id()!=state->ownerThread
           ||state->retired.load(std::memory_order_acquire)
           ||state->admitting
           ||state->projectOpenActive.load(std::memory_order_acquire)
           ||state->sourceCommitActive.load(std::memory_order_acquire)
           ||!state->authority||!state->authority->owns_ticket(ticket)
           ||ticket.epoch()!=state->epoch
           ||ticket.identity()!=state->identity
           ||state->epoch==std::numeric_limits<std::uint64_t>::max())
            return reject("M18_EXPORT_CONSENT_REVOKE_REQUIRES_EXACT_OWNER_TICKET");
        state->admitting=true;
        struct Unwind final {
            bool* active;
            ~Unwind(){*active=false;}
        } unwind{&state->admitting};
        const auto nextEpoch=state->epoch+1;
        // A held worker commit prevents this transition immediately,
        // without blocking the Qt thread or leaking the prior file.
        const auto revoked=state->authority->try_transition(
            state->epoch,nextEpoch,state->identity,false);
        if(!revoked)return revoked;
        // ACK is not a DSP mutation. A genuinely verified, unchanged
        // M17 Master remains eligible for the next separate user consent.
        if(state->verifiedM17Epoch==state->epoch)
            state->verifiedM17Epoch=nextEpoch;
        state->epoch=nextEpoch;
        state->lastNonAuditionEpoch=nextEpoch;
        remember_operation(*state,"acknowledge_delivery");
        return core::Status::success();
    }

    // After an accepted SOURCE/Project/MANUAL mutation, the true rate
    // and chain revision may differ from the earlier terminal stage.
    // Reconcile ONLY these model-derived fields. Never let a caller
    // rewrite SOURCE/Project/Master generation IDs or restore consent.
    // The complete Qt Product binder is responsible for gathering
    // these values from its actual bound controllers.
    [[nodiscard]] core::Status reconcile_current_rate_and_chain(
        OwnerSnapshot expected,
        std::uint64_t currentChainRevision,
        std::uint32_t currentMasterRateHz,
        std::uint64_t currentRateRevision) const
    {
        const auto state=shared_;
        if(!state||std::this_thread::get_id()!=state->ownerThread
           ||state->retired.load(std::memory_order_acquire)
           ||state->admitting
           ||state->projectOpenActive.load(std::memory_order_acquire)
           ||state->sourceCommitActive.load(std::memory_order_acquire)
           ||!state->authority||state->epoch!=expected.epoch
           ||state->identity!=expected.identity
           ||!state->authority->can_install_full_product_guards(
               state->epoch,state->identity)
           ||currentRateRevision==0)
            return reject("M18_RECONCILE_REQUIRES_FRESH_UNCONSENTED_PRODUCT");
        auto updated=state->identity;
        updated.chain_revision=currentChainRevision;
        updated.master_rate_hz=currentMasterRateHz;
        updated.master_rate_revision=currentRateRevision;
        if(!updated.valid())
            return reject("M18_RECONCILE_UNSUPPORTED_MASTER_RATE");
        if(updated==state->identity)return core::Status::success();
        if(state->epoch==std::numeric_limits<std::uint64_t>::max())
            return reject("M18_RECONCILE_EPOCH_EXHAUSTED");
        state->admitting=true;
        struct Unwind final {
            bool* active;
            ~Unwind(){*active=false;}
        } unwind{&state->admitting};
        const auto nextEpoch=state->epoch+1;
        const auto allowed=state->authority->try_transition(
            state->epoch,nextEpoch,updated,false);
        if(!allowed)return allowed;
        state->epoch=nextEpoch;
        state->lastNonAuditionEpoch=nextEpoch;
        remember_operation(*state,"reconcile_rate_and_chain");
        state->identity=updated;
        state->verifiedM17Epoch=0; // A newly reconciled chain/rate needs a new render.
        return core::Status::success();
    }

    // PRIVATE Product-only consent step. This is NOT a UI command and
    // MUST be called only after the COMPLETE binder proves all installed
    // guards and a fresh exact M16-verified M17 stage. The verified identity
    // is not inferred from a filename or the worker. Consent takes one new
    // epoch without changing the already accepted SOURCE/Project/MASTER.
    [[nodiscard]] core::Result<M18ProductEpochTicketAuthority::Ticket>
    capture_after_explicit_verified_consent(
        M18ProductExportIdentity verifiedCurrentIdentity,
        bool confirmedByUser) const
    {
        using R=core::Result<M18ProductEpochTicketAuthority::Ticket>;
        const auto state=shared_;
        if(!state||std::this_thread::get_id()!=state->ownerThread
           ||state->retired.load(std::memory_order_acquire)
           ||state->admitting||!confirmedByUser
           ||state->projectOpenActive.load(std::memory_order_acquire)
           ||state->sourceCommitActive.load(std::memory_order_acquire)
           ||!state->authority||state->epoch==0
           ||state->epoch==std::numeric_limits<std::uint64_t>::max()
           ||!verifiedCurrentIdentity.valid()
           ||verifiedCurrentIdentity!=state->identity
           ||!state->authority->can_install_full_product_guards(
               state->epoch,state->identity))
            return R::failure(core::Error{
                core::ErrorCode::AccessDenied,
                "M18_EXPORT_NEW_USER_CONSENT_REQUIRES_EXACT_CURRENT_PRODUCT"});
        state->admitting=true;
        struct Unwind final {
            bool* active;
            ~Unwind(){*active=false;}
        } unwind{&state->admitting};
        const auto newEpoch=state->epoch+1;
        const auto accepted=state->authority->try_transition(
            state->epoch,newEpoch,verifiedCurrentIdentity,true);
        if(!accepted)return R::failure(*accepted.error());
        if(state->verifiedM17Epoch==state->epoch)
            state->verifiedM17Epoch=newEpoch;
        state->epoch=newEpoch;
        state->lastNonAuditionEpoch=newEpoch;
        remember_operation(*state,"export_consent");
        return state->authority->capture(verifiedCurrentIdentity);
    }

    // Restricted ordinary Restore transaction. The exact captured epoch
    // must still be current BEFORE acquiring the physical writer. The
    // callback may perform one checked "set_prepared" child only; all
    // other mutations, including nested Restore, are refused. No event
    // loop pumping or asynchronous callback; this is not user consent.
    // Once acquired the old M17 verification stays revoked even if the
    // action fails. No SOURCE or Project identity is changed.
    [[nodiscard]] core::Status with_exclusive_restore_commit(
        OwnerSnapshot expected,const std::function<core::Status()>& action) const
    {
        const auto state=shared_;
        if(!action||!state||!can_install_full_product_guards()||
           expected.epoch!=state->epoch||expected.identity!=state->identity||
           state->epoch==(std::numeric_limits<std::uint64_t>::max)()||
           state->identity.master_generation==(std::numeric_limits<std::uint64_t>::max)())
            return reject("M18_RESTORE_COMMIT_REQUIRES_EXACT_OWNER");
        state->admitting=true;
        struct Unwind final {
            Shared& state;
            ~Unwind(){state.restoreChildPending=false;state.admitting=false;}
        } unwind{*state};
        auto next=state->identity;
        ++next.master_generation;
        const auto epoch=state->epoch+1U;
        auto physical=state->authority->try_begin_product_mutation(
            state->epoch,epoch,next,false);
        if(!physical)return core::Status::failure(*physical.error());
        state->identity=next;
        state->epoch=epoch;
        state->lastNonAuditionEpoch=epoch;
        state->verifiedM17Epoch=0;
        remember_operation(*state,"restore_commit");
        state->restoreChildPending=true;
        try{
            const auto result=action();
            if(!result)return result;
            if(state->restoreChildPending)
                return reject("M18_RESTORE_COMMIT_CHILD_NOT_CONSUMED");
            return core::Status::success();
        }catch(...){return reject("M18_RESTORE_COMMIT_ACTION_FAILED");}
    }

    // Read-only private audition reservation; keeps the same canonical
    // epoch while the exact sink is owned. No nested mutation exceptions.
    [[nodiscard]] core::Result<std::shared_ptr<const void>>
    hold_private_audition(OwnerSnapshot expected)const{
        using R=core::Result<std::shared_ptr<const void>>;
        const auto state=shared_;
        if(!state||!can_install_full_product_guards()||
           expected.epoch!=state->epoch||expected.identity!=state->identity)
            return R::failure(core::Error{core::ErrorCode::InvalidState,"M18_AUDITION_EXCLUSION_REFUSED"});
        auto held=state->authority->try_hold_unconsented_audition(expected.epoch,expected.identity);
        if(!held)return R::failure(*held.error());
        try{
            std::shared_ptr<M18EpochCommitBarrier::MutationLease> lease{std::move(*held.value())};
            auto opaque=std::static_pointer_cast<const void>(std::move(lease));
            state->privateAuditionLease=opaque;
            return R::success(std::move(opaque));
        }catch(const std::bad_alloc&){
            return R::failure(core::Error{core::ErrorCode::IoFailure,"M18_AUDITION_EXCLUSION_ALLOCATION_FAILED"});
        }
    }

    // Readback of an already accepted downstream predecessor under the
    // exact current audition lease; not fresh guard installation or
    // consent. Neither a different batch nor an unrelated token works.
    [[nodiscard]] bool private_audition_readback_current(
        const std::shared_ptr<const void>& expected)const noexcept{
        const auto state=shared_;
        if(!state||!expected||std::this_thread::get_id()!=state->ownerThread||
           state->retired.load(std::memory_order_acquire)||state->admitting||
           state->projectOpenActive.load(std::memory_order_acquire)||
           state->sourceCommitActive.load(std::memory_order_acquire)||
           !state->authority||!state->epoch||!state->identity.valid())return false;
        const auto actual=state->privateAuditionLease.lock();
        return actual&&actual.get()==expected.get()&&
            !actual.owner_before(expected)&&!expected.owner_before(actual);
    }

    [[nodiscard]] StatusAdmission status_admission() const {
        return [weak=std::weak_ptr<Shared>{shared_}](
            const char* operation)->core::Status {
            auto state=weak.lock();
            if(!state)return reject("M18_FANOUT_PRODUCT_OWNER_RETIRED");
            if(std::this_thread::get_id()!=state->ownerThread)
                return reject("M18_FANOUT_REQUIRES_PRODUCT_OWNER_THREAD");
            if(!state->authority ||!state->identity.valid()
               ||state->epoch==0)
                return reject("M18_FANOUT_INVALID_PRODUCT_AUTHORITY");
            if(state->retired.load(std::memory_order_acquire))
                return reject("M18_FANOUT_PRODUCT_OWNER_RETIRED");
            if(!operation ||!*operation)
                return reject("M18_FANOUT_OPERATION_REQUIRED");
            if(state->admitting){
                if(state->restoreChildPending&&std::string_view{operation}=="set_prepared"){
                    state->restoreChildPending=false;
                    return core::Status::success();
                }
                return reject("M18_FANOUT_REENTRANT_MUTATION");
            }
            if(state->projectOpenActive.load(std::memory_order_acquire)) {
                // The external Project operation already owns the single
                // exclusive barrier. Do not advance or withdraw a second
                // generation for its carefully enumerated child writes.
                return approved_project_open_child_operation(operation)
                    ?core::Status::success()
                    :reject("M18_PROJECT_OPEN_UNEXPECTED_CHILD_MUTATION");
            }
            if(state->sourceCommitActive.load(std::memory_order_acquire)) {
                // SOURCE replacement publishes rate, prepared/processed
                // and GOLD retirement through synchronous Qt callbacks.
                // Those expected children share ONE physical writer lease.
                return approved_source_child_operation(operation)
                    ?core::Status::success()
                    :reject("M18_SOURCE_UNEXPECTED_CHILD_MUTATION");
            }
            // Direct one-shot SOURCE/Project operations must also retire
            // their own owner identity, not merely the M17 Master stage.
            // Physical SOURCE/Project batches do this once at the outer
            // lease and their nested child operations bypass this path.
            const std::string_view op{operation};
            const bool changesSource=op=="source_selection"
                ||op=="source_committed"||op=="source_committed_same_fs"
                ||op=="source_adopt_probed"||op=="source_cleared";
            const bool changesProject=op=="project_open"
                ||op=="project_save"||op=="project_close";
            if(state->epoch==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.master_generation
                      ==std::numeric_limits<std::uint64_t>::max()
               ||(changesSource&&state->identity.source_generation
                      ==std::numeric_limits<std::uint64_t>::max())
               ||(changesProject&&state->identity.project_generation
                      ==std::numeric_limits<std::uint64_t>::max()))
                return reject("M18_FANOUT_EPOCH_EXHAUSTED");
            state->admitting=true;
            struct Unwind final {
                bool* inProgress;
                ~Unwind(){*inProgress=false;}
            } unwind{&state->admitting};
            auto nextIdentity=state->identity;
            // Every authorized Product write advances the operation epoch.
            // Source, chain, rate, terminal edits withdraw M17 verification.
            // Transport-target and independent Reference selections do NOT
            // change the authenticated SOURCE/PREPARED/MANUAL/MASTER PCM:
            // they may carry a PREVIOUSLY verified identity, never create
            // one. The full Product binder still checks all owners before
            // any Export permission or Master playback installation.
            if(changesSource)++nextIdentity.source_generation;
            if(changesProject)++nextIdentity.project_generation;
            ++nextIdentity.master_generation;
            const auto nextEpoch=state->epoch+1;
            const auto allowed=state->authority->try_transition(
                state->epoch,nextEpoch,nextIdentity,false);
            if(!allowed)return allowed;
            // Evaluate using the PREVIOUS Product epoch, before its
            // monotonic advance. Checking after state->epoch=nextEpoch
            // always reports false and wrongly blocks unchanged M17 PCM.
            // Both the exact MANUAL restore and the final A/B re-arm
            // preserve an ALREADY-current M17 proof. In particular, the
            // Preview Prepared -> Return to Source flow ends with
            // comparison_resume AFTER comparison_suspend + restore_manual.
            // No transport-only step may mint a missing verification.
            const bool preserveVerifiedTransport =
                (op=="restore_manual" || op=="comparison_resume"
                 ||op=="switch_target" ||op=="set_gold"
                 ||op=="clear_gold")
                &&state->verifiedM17Epoch==state->epoch;
            state->identity=nextIdentity;
            state->epoch=nextEpoch;
            if(op!="switch_target")state->lastNonAuditionEpoch=nextEpoch;
            remember_operation(*state,op);
            // M18 still validates the exact staged M17 PCM, SOURCE,
            // current manual revision, rate and ceiling before consent.
            state->verifiedM17Epoch=(op=="renderer_changed"
                ||op=="comparison_suspend"
                ||op=="return_monitor_to_manual"
                ||preserveVerifiedTransport)
                ?nextEpoch:0;
            return core::Status::success();
        };
    }

    // Adapt to the existing MasterOutputRateState bool admission. This
    // grants no separate epoch and is only for true rate/source edits.
    [[nodiscard]] RateAdmission rate_admission() const {
        auto same=status_admission();
        return [same=std::move(same)] {
            return static_cast<bool>(same("master_rate_change"));
        };
    }
    // External SOURCE picker: ONE physical mutation lease spans the
    // entire SOURCE callback cascade. During a nested Project Open, the
    // already-held Project lease is reused without a second epoch.
    [[nodiscard]] ProjectSaveBatch source_commit_batch() const {
        return [weak=std::weak_ptr<Shared>{shared_}]()
            ->core::Result<std::shared_ptr<const void>> {
            using R=core::Result<std::shared_ptr<const void>>;
            auto state=weak.lock();
            if(!state)return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_SOURCE_BATCH_PRODUCT_OWNER_RETIRED"});
            if(std::this_thread::get_id()!=state->ownerThread
               ||state->retired.load(std::memory_order_acquire)
               ||!state->authority||!state->identity.valid()
               ||state->epoch==0||state->admitting)
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SOURCE_BATCH_INVALID_OWNER_OR_REENTRANT"});
            if(state->projectOpenActive.load(std::memory_order_acquire)) {
                // ProjectSession owns the exact exclusive lease until
                // the child SOURCE adoption and its Qt callback return.
                return R::success(
                    std::static_pointer_cast<const void>(state));
            }
            if(state->sourceCommitActive.load(std::memory_order_acquire))
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SOURCE_BATCH_REENTRANT"});
            if(state->epoch==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.master_generation
                      ==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.source_generation
                      ==std::numeric_limits<std::uint64_t>::max())
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SOURCE_BATCH_EPOCH_EXHAUSTED"});
            state->admitting=true;
            struct Unwind final {
                bool* active;
                ~Unwind(){*active=false;}
            } unwind{&state->admitting};
            auto nextIdentity=state->identity;
            // A same-file, same-rate SOURCE re-selection is still a new
            // Product identity. This exact batch revokes once for SOURCE
            // and once for MASTER provenance, with one physical writer.
            ++nextIdentity.source_generation;
            ++nextIdentity.master_generation;
            const auto nextEpoch=state->epoch+1;
            auto physical=state->authority->try_begin_product_mutation(
                state->epoch,nextEpoch,nextIdentity,false);
            if(!physical)return R::failure(*physical.error());
            state->identity=nextIdentity;
            state->epoch=nextEpoch;
            state->lastNonAuditionEpoch=nextEpoch;
            remember_operation(*state,"source_commit_batch");
            state->verifiedM17Epoch=0;
            try {
                auto token=std::make_shared<HeldSourceCommit>(
                    state,std::move(*physical.value()));
                state->sourceCommitActive.store(
                    true,std::memory_order_release);
                return R::success(
                    std::static_pointer_cast<const void>(std::move(token)));
            }catch(const std::bad_alloc&) {
                return R::failure(core::Error{
                    core::ErrorCode::IoFailure,
                    "M18_SOURCE_BATCH_TOKEN_ALLOCATION_FAILED"});
            }
        };
    }

    // Project SaveAs requires a physical exclusive mutation lease from
    // before snapshot capture through file readback and Qt publication.
    // It cannot use a one-shot status callback. Project OPEN remains
    // separately unresolved because it invokes several nested mutators.
    [[nodiscard]] ProjectSaveBatch project_save_batch() const {
        return [weak=std::weak_ptr<Shared>{shared_}]()
            ->core::Result<std::shared_ptr<const void>> {
            using R=core::Result<std::shared_ptr<const void>>;
            auto state=weak.lock();
            if(!state)return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_SAVE_BATCH_PRODUCT_OWNER_RETIRED"});
            if(std::this_thread::get_id()!=state->ownerThread
               ||state->retired.load(std::memory_order_acquire)
               ||!state->authority ||!state->identity.valid()
               ||state->epoch==0 ||state->admitting
               ||state->projectOpenActive.load(std::memory_order_acquire)
               ||state->sourceCommitActive.load(std::memory_order_acquire))
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SAVE_BATCH_WRONG_OWNER_OR_REENTRANT"});
            if(state->epoch==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.master_generation
                      ==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.project_generation
                      ==std::numeric_limits<std::uint64_t>::max())
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_SAVE_BATCH_EPOCH_EXHAUSTED"});
            state->admitting=true;
            struct Unwind final {
                bool* active;
                ~Unwind(){*active=false;}
            } unwind{&state->admitting};
            auto nextIdentity=state->identity;
            // A new Project SaveAs destination changes Project identity
            // even if SOURCE samples and MASTER rate remain identical.
            ++nextIdentity.project_generation;
            ++nextIdentity.master_generation;
            const auto newEpoch=state->epoch+1;
            auto lease=state->authority->try_begin_product_mutation(
                state->epoch,newEpoch,nextIdentity,false);
            if(!lease)return R::failure(*lease.error());
            // Generation/consent change is irreversible even if the
            // subsequent filesystem operation fails: no stale export
            // identity may be resurrected by a failed SaveAs.
            state->epoch=newEpoch;
            state->lastNonAuditionEpoch=newEpoch;
            remember_operation(*state,"project_save_batch");
            state->identity=nextIdentity;
            state->verifiedM17Epoch=0;
            try {
                std::shared_ptr<M18EpochCommitBarrier::MutationLease> held{
                    std::move(*lease.value())};
                return R::success(
                    std::static_pointer_cast<const void>(std::move(held)));
            } catch(const std::bad_alloc&) {
                return R::failure(core::Error{
                    core::ErrorCode::IoFailure,
                    "M18_SAVE_BATCH_LEASE_ALLOCATION_FAILED"});
            }
        };
    }

    // Exclusive Project Open must advance its source/project/master epoch
    // ONCE and retain the physical writer lease across SOURCE, MASTER,
    // GOLD, region, chain restoration and final Project Qt publication.
    // Internal Product callbacks are admitted only by the allowlist above.
    [[nodiscard]] ProjectSaveBatch project_open_batch() const {
        return [weak=std::weak_ptr<Shared>{shared_}]()
            ->core::Result<std::shared_ptr<const void>> {
            using R=core::Result<std::shared_ptr<const void>>;
            auto state=weak.lock();
            if(!state)return R::failure(core::Error{
                core::ErrorCode::InvalidState,
                "M18_OPEN_BATCH_PRODUCT_OWNER_RETIRED"});
            if(std::this_thread::get_id()!=state->ownerThread
               ||state->retired.load(std::memory_order_acquire)
               ||!state->authority||!state->identity.valid()
               ||state->epoch==0||state->admitting
               ||state->projectOpenActive.load(std::memory_order_acquire)
               ||state->sourceCommitActive.load(std::memory_order_acquire))
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_OPEN_BATCH_INVALID_OWNER_OR_NESTED"});
            if(state->epoch==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.master_generation
                      ==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.project_generation
                      ==std::numeric_limits<std::uint64_t>::max()
               ||state->identity.source_generation
                      ==std::numeric_limits<std::uint64_t>::max())
                return R::failure(core::Error{
                    core::ErrorCode::InvalidState,
                    "M18_OPEN_BATCH_EPOCH_EXHAUSTED"});
            state->admitting=true;
            struct Unwind final {
                bool* active;
                ~Unwind(){*active=false;}
            } unwind{&state->admitting};
            auto nextIdentity=state->identity;
            // Even if the project reopens the same path and same SOURCE,
            // its accepted Project/SOURCE owner epoch is new. The nested
            // SOURCE child reuses THIS writer lease and does not advance.
            ++nextIdentity.project_generation;
            ++nextIdentity.source_generation;
            ++nextIdentity.master_generation;
            const auto nextEpoch=state->epoch+1;
            auto physical=state->authority->try_begin_product_mutation(
                state->epoch,nextEpoch,nextIdentity,false);
            if(!physical)return R::failure(*physical.error());
            // An aborted/partial Project may never resurrect the previous
            // M17 export ticket or consent.
            state->epoch=nextEpoch;
            state->lastNonAuditionEpoch=nextEpoch;
            remember_operation(*state,"project_open_batch");
            state->identity=nextIdentity;
            state->verifiedM17Epoch=0;
            try {
                auto token=std::make_shared<HeldProjectOpen>(
                    state,std::move(*physical.value()));
                state->projectOpenActive.store(
                    true,std::memory_order_release);
                return R::success(
                    std::static_pointer_cast<const void>(std::move(token)));
            }catch(const std::bad_alloc&) {
                return R::failure(core::Error{
                    core::ErrorCode::IoFailure,
                    "M18_OPEN_BATCH_TOKEN_ALLOCATION_FAILED"});
            }
        };
    }

private:
    [[nodiscard]] static bool approved_source_child_operation(
        std::string_view operation) noexcept
    {
        // The app's checked SOURCE callback invokes
        // DspChainAdapterModel::resetForNewSource() before publishing the
        // new source. Its Gain/EQ/Compressor/Stereo-M/S defaults and bypass
        // writes MUST be part of this ONE already-held physical SOURCE
        // transaction. Otherwise their Status failures are ignored by
        // several legacy resetForNewSource() methods and the new SOURCE
        // inherits stale DSP parameters from the previous file.
        return operation=="source_committed"
            ||operation=="switch_target"
            ||operation=="set_prepared"
            ||operation=="set_processed"
            ||operation=="clear_gold"
            ||operation=="invalidate_candidate"
            ||operation=="master_rate_change"
            // SOURCE replacement can synchronously trigger the existing
            // M17 coordinator's retirement of the previous terminal
            // session via AuditionSourceSelector::changed. This is a
            // nested child of the already exclusive SOURCE lease.
            ||operation=="cancel"
            ||operation=="failed"
            ||operation=="gain_parameters"
            ||operation=="eq_parameters"
            ||operation=="compressor_parameters"
            ||operation=="stereo_ms_parameters"
            ||operation=="module_bypass";
    }

    [[nodiscard]] static bool approved_project_open_child_operation(
        std::string_view operation) noexcept
    {
        // This list is intentionally narrow. A user edit or an unrelated
        // callback must not be smuggled through the Project batch.
        return operation=="source_adopt_probed"
            ||operation=="source_committed"
            ||operation=="switch_target"
            ||operation=="set_prepared"
            ||operation=="set_processed"
            ||operation=="set_gold"
            ||operation=="clear_gold"
            ||operation=="region_set"
            ||operation=="region_clear"
            ||operation=="loop_toggle"
            ||operation=="invalidate_candidate"
            ||operation=="master_rate_change"
            // Project Open publishes a replacement SOURCE and may retire
            // the preceding M17 session synchronously during Qt signals.
            ||operation=="cancel"
            ||operation=="failed";
    }

    [[nodiscard]] static core::Status reject(const char* message) {
        return core::Status::failure(core::Error{
            core::ErrorCode::InvalidState,message});
    }
    std::shared_ptr<Shared> shared_;
};

} // namespace rgsml::platform::windows::internal
