#include "automatch_view_model.hpp"
#include "internal/l3_automatch_measured_ui_reporting.hpp"
#include "internal/l3_canonical_product_ui_projection.hpp"
#include "internal/l3_canonical_product_ui_admission.hpp"
#include "playback_transport_view_model.hpp"
#include <QUuid>
#include <QStringList>
#include <QThread>
#include <QGuiApplication>
#include <QClipboard>
#include <QScopedValueRollback>
#include <cmath>
#include <algorithm>
#include <limits>

namespace rgsml::app {
namespace a=l3_automatch;
namespace can=a::canonical;
namespace {
core::Uuid new_uuid() {
    const auto parsed=core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString());
    return parsed?*parsed.value():core::Uuid{};
}
}
AutoMatchViewModel::AutoMatchViewModel(Action::Controllers product,const Action::Fanout& fanout,
    AuditionSourceSelector& selector,const GoldSelectionViewModel& gold,QObject* parent,bool direct_ordinary_product,bool product_parallel_default,
    EngineComposition engine_composition,std::shared_ptr<offline::ProcessingProfilePreference> profile_preference)
    :QObject(parent),product_(product),fanout_(fanout),selector_(selector),gold_(gold),
     action_(product,fanout,selector,gold),
     canonicalAction_(std::make_unique<can::CleanProductAction>(product,fanout,selector,gold)),
     direct_ordinary_product_(direct_ordinary_product),product_parallel_default_(product_parallel_default),
     engine_composition_(engine_composition),
     profile_preference_(profile_preference?std::move(profile_preference):std::make_shared<offline::ProcessingProfilePreference>())
{
    timer_.setInterval(100);
    connect(&timer_,&QTimer::timeout,this,&AutoMatchViewModel::refresh);
    connect(&product_.upstream.source,&SourceSelectionViewModel::sourceChanged,
        this,[this] {
            if(transfer_busy()||transfer_ready())discardTransfer();
            refresh();
        },Qt::QueuedConnection);
    connect(&gold_,&GoldSelectionViewModel::changed,this,&AutoMatchViewModel::refresh,Qt::QueuedConnection);
    connect(&selector_,&AuditionSourceSelector::changed,this,&AutoMatchViewModel::refresh,Qt::QueuedConnection);
    connect(&product_.upstream.project,&ProjectSessionViewModel::changed,
        this,&AutoMatchViewModel::refresh,Qt::QueuedConnection);
    connect(&product_.upstream.project,&ProjectSessionViewModel::autoMatchAmountsRestored,this,[this]{
        // Mark the boundary synchronously; do not poll or publish from inside
        // openProject's signal emission. A direct observer must not adopt a
        // review belonging to the project that has just been replaced.
        retirePreviousProject_=true;
        historyEvidence_={};
        previousGlobalMatch_.clear();
        previousMatchPrepared_.reset();
        QTimer::singleShot(0,this,&AutoMatchViewModel::refresh);
    });
}
AutoMatchViewModel::~AutoMatchViewModel()
{
    offline_playback_->publish(false);
    if(transfer_cancel_)transfer_cancel_->store(true,std::memory_order_release);
    if(selector_.private_transfer_audition_active())(void)selector_.end_private_transfer_audition();
}
void AutoMatchViewModel::enable_canonical_product_preview() noexcept {
    if(owner()&&!busy()&&!can_adopt())productRouteMode_=a::ProductRouteMode::canonical_preview;
}
void AutoMatchViewModel::enable_canonical_product_default() noexcept {
    if(owner()&&!busy()&&!can_adopt())productRouteMode_=a::ProductRouteMode::canonical_default;
}
void AutoMatchViewModel::bind_offline_transport(PlaybackTransportViewModel& transport) {
    if(!owner()||transport.thread()!=thread()||offline_transport_)return;
    offline_transport_=&transport;
    connect(&transport,&PlaybackTransportViewModel::playbackChanged,this,
        [this]{
            const auto prior=direct_transport_stopped_;
            refresh_offline_playback();
            // Position-only clock notifications must not invalidate five
            // measured readouts or repeatedly reconstruct the ordinary graph.
            if(direct_ordinary_product_&&prior!=direct_transport_stopped_)emit changed();
        });
    connect(&transport,&QObject::destroyed,this,[this]{
        offline_playback_->publish(false);
        const auto prior=direct_transport_stopped_;
        direct_transport_stopped_=false;
        if((direct_ordinary_product_&&prior)||endpoint_direct_mode())emit changed();
    });
    refresh_offline_playback();
    if(processing_profiles_available())emit changed();
}
bool AutoMatchViewModel::native_am_par_requested()const noexcept {
#if defined(_WIN32) && defined(_M_X64)
    bool explicitMode=false;
    const auto requested=qEnvironmentVariableIntValue("RGSML_AM_PAR_IDLE_QUALIFICATION",&explicitMode);
    return offline_transport_&&(explicitMode?requested==1:product_parallel_default_);
#else
    return false;
#endif
}
bool AutoMatchViewModel::processing_profiles_available()const noexcept {
    return endpoint_direct_mode()&&native_am_par_requested();
}
QString AutoMatchViewModel::processing_profile_key()const {
    return profile_preference_->key();
}
bool AutoMatchViewModel::toggleProcessingProfile(const QString& key) {
    if(!owner()||refreshing_||!processing_profiles_available())return false;
    if(!profile_preference_->toggle(key))return false;
    emit changed();
    return true;
}
bool AutoMatchViewModel::engine_menu_available()const noexcept {
    return direct_ordinary_product_&&engine_composition_==EngineComposition::v2_product;
}
bool AutoMatchViewModel::engine_menu_editable()const {
    return owner()&&engine_menu_available()&&!retirePreviousProject_&&
        !busy()&&!adoption_pending()&&!transfer_ready();
}
QString AutoMatchViewModel::engine_choice()const {
    if(!engine_choice_.isEmpty())return engine_choice_;
    const auto env=qEnvironmentVariable("RGSML_L3_EXPERIMENTAL_ENGINE").trimmed();
    return env.isEmpty()?QStringLiteral("V2"):env;
}
bool AutoMatchViewModel::selectEngine(const QString& name) {
    if(refreshing_||!engine_menu_editable()||
       (name!=QStringLiteral("V1")&&name!=QStringLiteral("V2")&&name!=QStringLiteral("V2.1")&&
        name!=QStringLiteral("V3")&&name!=QStringLiteral("V2.1+V3")))return false;
    engine_choice_=name;
    emit changed();
    return true;
}
QString AutoMatchViewModel::engine_result_text()const {
    if(!owner()||retirePreviousProject_||!canonical_selected())return {};
    const auto* diagnostic=canonicalAction_->diagnostic_for_qualification();
    if(!diagnostic)return {};
    if(diagnostic->experimental_fallback) {
        const auto requested=can::registered_engine(diagnostic->experimental_fallback->engine);
        return requested?QStringLiteral("%1 → V2 (%2)").arg(QString::fromLatin1(requested->name.data()),
            diagnostic->search?QStringLiteral("fallback"):QStringLiteral("fallback attempted")):QString{};
    }
    if(!diagnostic->search)return {};
    const auto actual=can::registered_engine(diagnostic->search->experiment.engine);
    return actual?QString::fromLatin1(actual->name.data()):QString{};
}
void AutoMatchViewModel::refresh_offline_playback() {
    if(!owner())return;
    if(!offline_transport_){
        direct_transport_stopped_=false;
        offline_playback_->publish(false);return;
    }
    const auto snapshot=offline_transport_->playback_snapshot();
    direct_transport_stopped_=snapshot&&snapshot.value()->state==core::PlaybackState::STOPPED;
    offline_playback_->publish(offline::transport_idle_for_concurrency(snapshot));
}
bool AutoMatchViewModel::transfer_busy()const{return owner()&&transfer_worker_.valid();}
bool AutoMatchViewModel::transfer_ready()const{return owner()&&static_cast<bool>(transfer_candidate_);}
bool AutoMatchViewModel::can_begin_transfer()const
{
    if(rp_diagnostic_active())return false;
    return owner()&&!retirePreviousProject_&&!busy()&&!can_adopt()&&!transfer_ready()&&
        product_.upstream.project.private_m12_match_state()==ProjectSessionViewModel::M12CurrentMatchState::active;
}
QString AutoMatchViewModel::transfer_text()const{return owner()&&!retirePreviousProject_?transfer_text_:QString{};}
bool AutoMatchViewModel::beginTransfer(const QString& instanceId)
{
    if(!owner()||refreshing_||!can_begin_transfer())return false;
    auto id=core::Uuid::parse(instanceId.toStdString());
    if(!id)return false;
    auto capture=product_.upstream.project.capture_private_manual_match_transfer(*id.value());
    if(!capture){
        transfer_text_=QString::fromStdString(capture.error()->message());emit changed();return false;
    }
    try {
        auto cancel=std::make_shared<std::atomic<bool>>(false);
        auto frozen=*capture.value();
        auto task=std::async(std::launch::async,[frozen,cancel]{
            return a::ManualMatchTransferAudition::create(frozen,
                *core::FrameCount::create(4096).value(),cancel.get());
        });
        transfer_cancel_=std::move(cancel);
        transfer_worker_=std::move(task);
        transfer_reference_revision_=gold_.selection_revision();
        transfer_text_=QStringLiteral("Rendering transfer candidate…");
        timer_.start();emit changed();return true;
    }catch(...) {
        transfer_text_=QStringLiteral("Transfer render could not start.");emit changed();return false;
    }
}
bool AutoMatchViewModel::transfer_listening()const
{return owner()&&selector_.private_transfer_audition_active();}
bool AutoMatchViewModel::listenTransfer()
{
    if(rp_diagnostic_active())return false;
    if(!owner()||refreshing_||retirePreviousProject_||!transfer_ready()||busy()||transfer_listening())return false;
    const auto candidate=transfer_candidate_;
    const auto& capture=candidate->capture();
    if(gold_.selection_revision()!=transfer_reference_revision_||
       !product_.upstream.project.private_manual_match_transfer_still_current(capture)){
        discardTransfer();return false;
    }
    if(selector_.active_target()!=AuditionTarget::PREPARED) {
        const auto selected=selector_.switch_to(AuditionTarget::PREPARED);
        if(!selected){transfer_text_=QString::fromStdString(selected.error()->message());emit changed();return false;}
    }
    if(!product_.upstream.project.private_manual_match_transfer_still_current(capture)){
        discardTransfer();return false;
    }
    const auto pcm=std::shared_ptr<const render::RenderResult>(candidate,&candidate->rendered());
    const auto result=selector_.begin_private_transfer_audition(pcm,capture.native.exact_prior_owner->exact_prepared_owner);
    transfer_text_=result?QStringLiteral("Listening to transfer candidate / NOT VERIFIED"):
        QString::fromStdString(result.error()->message());
    emit changed();return static_cast<bool>(result);
}
bool AutoMatchViewModel::stopTransferListening()
{
    if(!owner()||refreshing_)return false;
    return stop_transfer_listening_impl();
}
bool AutoMatchViewModel::stop_transfer_listening_impl()
{
    if(!owner())return false;
    const auto result=selector_.end_private_transfer_audition();
    transfer_text_=result?QStringLiteral("Candidate ready. SOURCE audition restored."):
        QString::fromStdString(result.error()->message());
    if(!refreshing_)emit changed();
    return static_cast<bool>(result);
}
void AutoMatchViewModel::discardTransfer()
{
    if(!owner()||publishing_||refreshing_)return;
    discard_transfer_impl();
}
void AutoMatchViewModel::discard_transfer_impl()
{
    if(transfer_listening()&&!stop_transfer_listening_impl())return;
    if(transfer_cancel_)transfer_cancel_->store(true,std::memory_order_release);
    transfer_candidate_.reset();
    transfer_text_=QStringLiteral("Transfer discarded.");
    if(!refreshing_)emit changed();
}
bool AutoMatchViewModel::applyTransfer()
{
    if(rp_diagnostic_active())return false;
    if(!owner()||refreshing_||retirePreviousProject_||!transfer_ready()||busy()||can_adopt())return false;
    if(transfer_listening()&&!stopTransferListening())return false;
    if(gold_.selection_revision()!=transfer_reference_revision_){discardTransfer();return false;}
    publishing_=true;
    const auto candidate=transfer_candidate_;
    const auto& capture=candidate->capture();
    const a::ManualMatchTransferConfirmation confirmation{capture.product_epoch,capture.project.identity.sha256};
    const auto result=product_.upstream.project.apply_private_manual_match_transfer(candidate,confirmation);
    publishing_=false;
    transfer_candidate_.reset();
    if(!result)transfer_text_=QString::fromStdString(result.error()->message());
    else {
        transfer_text_=QStringLiteral("Transfer applied / not verified.");
        (void)action_.retire_after_history_transition();
    }
    refresh();return static_cast<bool>(result);
}
void AutoMatchViewModel::poll_transfer()
{
    using namespace std::chrono_literals;
    if((transfer_busy()||transfer_ready())&&
       gold_.selection_revision()!=transfer_reference_revision_) {
        if(transfer_cancel_)transfer_cancel_->store(true,std::memory_order_release);
        if(transfer_listening()&&!stop_transfer_listening_impl())return;
        transfer_candidate_.reset();
        transfer_text_=QStringLiteral("Transfer expired: reference changed.");
    }
    if(transfer_candidate_&&!product_.upstream.project.private_manual_match_transfer_owner_current(
        transfer_candidate_->capture())) {
        if(transfer_listening()&&!stop_transfer_listening_impl())return;
        transfer_candidate_.reset();
        transfer_text_=QStringLiteral("Transfer expired: project changed.");
    }
    if(transfer_worker_.valid()&&transfer_worker_.wait_for(0ms)==std::future_status::ready) {
        try {
            auto done=transfer_worker_.get();
            if(transfer_cancel_&&transfer_cancel_->load(std::memory_order_acquire))
                transfer_text_=QStringLiteral("Transfer discarded.");
            else if(!done)transfer_text_=QString::fromStdString(done.error()->message());
            else if(!product_.upstream.project.private_manual_match_transfer_still_current(done.value()->capture()))
                transfer_text_=QStringLiteral("Transfer expired: project changed.");
            else {
                transfer_candidate_=std::make_shared<const a::ManualMatchTransferAudition>(std::move(*done.value()));
                const auto& graph=transfer_candidate_->capture().native;
                const auto node=graph.manual_after.proposed_manual_chain.find_instance(graph.manual_instance);
                const auto type=node&&node.value()->get().module_type_id()=="rgsml.dsp.dynamic-eq"
                    ?QStringLiteral("Dynamic EQ"):QStringLiteral("Transient Shaper");
                transfer_text_=QStringLiteral("%1 candidate rendered. Apply to move it into MANUAL; processing order changes and fresh verification is required.").arg(type);
            }
        }catch(...) {transfer_text_=QStringLiteral("Transfer render failed.");}
        transfer_cancel_.reset();
    }
}
bool AutoMatchViewModel::owner()const{return QThread::currentThread()==thread();}
bool AutoMatchViewModel::busy()const{return owner()&&(publishing_||action_.busy()||canonicalAction_->busy()||transfer_busy());}
bool AutoMatchViewModel::can_start()const {
    if(rp_diagnostic_active())return false;
    return owner()&&!retirePreviousProject_&&!busy()&&!transfer_ready()&&product_.upstream.source.has_source()&&gold_.has_gold()&&
        selector_.prepared_available()&&
        product_.upstream.project.private_m12_audition_publication()!=
            ProjectSessionViewModel::M12AuditionPublication::pending&&
        product_.upstream.project.private_m12_match_state()!=
            ProjectSessionViewModel::M12CurrentMatchState::manual_transfer&&
        (!direct_ordinary_product_||
            product_.upstream.project.private_canonical_clean_route_available(true));
}
QString AutoMatchViewModel::direct_admission_text()const {
    // Readiness guidance is not a search outcome or a new admission gate.
    if(!owner()||!direct_ordinary_product_||retirePreviousProject_||busy()||
       can_adopt()||transfer_ready())return {};
    using S=ProjectSessionViewModel::M12CurrentMatchState;
    const auto& project=product_.upstream.project;
    const auto state=project.private_m12_match_state();
    if(state==S::active||state==S::suspended||state==S::stale)
        return QStringLiteral("Historical linked match: use explicit legacy Amount recovery.");
    if(state==S::manual_transfer)
        return QStringLiteral("Manual transfer is not verified for direct AutoMatch.");
    if(!product_.upstream.source.has_source()||!selector_.prepared_available())
        return QStringLiteral("Load SOURCE audio.");
    if(!gold_.has_gold())return QStringLiteral("Load REFERENCE audio.");
    if(project.private_m12_audition_publication()==ProjectSessionViewModel::M12AuditionPublication::pending)
        return QStringLiteral("Waiting for current PROCESSED measurement / preview.");
    if(!offline_transport_)return QStringLiteral("Playback transport unavailable.");
    const auto transport=offline_transport_->playback_snapshot();
    if(!transport)return QStringLiteral("Playback transport unavailable.");
    if(transport.value()->state!=core::PlaybackState::STOPPED)
        return QStringLiteral("Stop playback to start AutoMatch.");
    if(!project.private_canonical_clean_route_available(true))
        return QStringLiteral("Current ordinary graph is not admitted for AutoMatch.");
    return {};
}
bool AutoMatchViewModel::can_adopt()const {
    return !rp_diagnostic_active()&&adoption_pending();
}
bool AutoMatchViewModel::adoption_pending()const {
    return owner()&&!retirePreviousProject_&&!busy()&&(canonical_selected()?can::ProductUiProjection{*canonicalAction_}.can_adopt():action_.can_adopt());
}
bool AutoMatchViewModel::can_cancel()const {
    if(!owner()||publishing_)return false;
    if(canonical_selected())return canonicalAction_->restored_history().busy()||
        can::ProductUiProjection{*canonicalAction_}.can_cancel();
    return action_.phase()==Action::Phase::searching||action_.can_adopt()||action_.phase()==Action::Phase::verifying;
}
bool AutoMatchViewModel::can_change_canonical_history(bool redo)const {
    if(rp_diagnostic_active())return false;
    if(!owner()||retirePreviousProject_||busy()||transfer_ready()||can_adopt()||!canonical_selected()||
       product_.upstream.project.private_m12_audition_publication()==
           ProjectSessionViewModel::M12AuditionPublication::pending)return false;
    const auto now=fanout_.current_owner_snapshot();
    return now&&product_.upstream.project.can_change_private_canonical_history(redo,now->epoch);
}
bool AutoMatchViewModel::can_undo()const {
    if(rp_diagnostic_active())return false;
    if(canonical_selected())return can_change_canonical_history(false);
    return owner()&&!retirePreviousProject_&&!busy()&&!transfer_ready()&&!can_adopt()&&
        (product_.upstream.project.can_undo_private_transferred_manual_edit()||
         product_.upstream.project.can_undo_private_manual_match_transfer()||
         product_.upstream.project.can_undo_private_m12_materialization());
}
bool AutoMatchViewModel::can_redo()const {
    if(rp_diagnostic_active())return false;
    if(canonical_selected())return can_change_canonical_history(true);
    return owner()&&!retirePreviousProject_&&!busy()&&!transfer_ready()&&!can_adopt()&&
        (product_.upstream.project.can_redo_private_transferred_manual_edit()||
         product_.upstream.project.can_redo_private_manual_match_transfer()||
         product_.upstream.project.can_redo_private_m12_materialization());
}
bool AutoMatchViewModel::can_resume()const {
    if(rp_diagnostic_active())return false;
    return owner()&&!retirePreviousProject_&&!canonical_selected()&&!busy()&&!transfer_ready()&&!can_adopt()&&
        product_.upstream.project.can_resume_private_m12_suspension();
}
QString AutoMatchViewModel::current_match_text()const {
    if(!owner())return {};
    using S=ProjectSessionViewModel::M12CurrentMatchState;
    if(product_.upstream.project.private_m12_match_state()==S::none&&
       (canonical_selected()||productRouteMode_!=a::ProductRouteMode::legacy_research))
        return QStringLiteral("Ordinary DSP chain");
    switch(product_.upstream.project.private_m12_match_state()) {
    case S::none:return QStringLiteral("No linked match");
    case S::active:return QStringLiteral("Linked match");
    case S::suspended:return QStringLiteral("Linked match suspended");
    case S::stale:return QStringLiteral("Linked match unavailable / stale");
    case S::manual_transfer:return QStringLiteral("Manual transfer / not verified");
    }
    return {};
}
QString AutoMatchViewModel::error_text()const {
    if(!owner()||retirePreviousProject_)return {};
    if(!error_.isEmpty())return error_;
    return QString::fromStdString(canonical_selected()?canonicalAction_->error():action_.error());
}
QString AutoMatchViewModel::review_text()const {
    if(!owner()||retirePreviousProject_)return {};
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.review_text();
    if(!action_.can_adopt()||!action_.review_diff())return {};
    using C=a::m12_frozen::ReviewNodeChange;
    QStringList lines;
    for(const auto& row:action_.review_diff()->nodes) {
        QString operation;
        switch(row.change) {
        case C::add:operation=QStringLiteral("Add");break;
        case C::remove:operation=QStringLiteral("Remove");break;
        case C::update:operation=QStringLiteral("Update");break;
        case C::retain:operation=QStringLiteral("Retain");break;
        case C::suspend:operation=QStringLiteral("Suspend");break;
        case C::resume:operation=QStringLiteral("Resume");break;
        }
        auto type=QString::fromStdString(row.type);
        if(type.startsWith(QStringLiteral("rgsml.dsp.")))type.remove(0,10);
        type.replace(QLatin1Char('-'),QLatin1Char(' '));
        lines.push_back(operation+QStringLiteral(": ")+type);
    }
    return lines.isEmpty()?QStringLiteral("No linked DSP changes"):lines.join(QLatin1Char('\n'));
}
QString AutoMatchViewModel::review_metrics_text()const {
    if(!owner()||retirePreviousProject_)return {};
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.review_metrics_text();
    const auto metrics=action_.review_metrics();
    if(!metrics)return {};
    const auto peak=metrics->exact_m16_linear_peak==0.0?QStringLiteral("-inf"):
        QString::number(20.0*std::log10(metrics->exact_m16_linear_peak),'f',2);
    const auto elapsed=static_cast<double>(metrics->original_ms+metrics->fixed_ms+
        metrics->seed_ms+metrics->search_ms)/1000.0;
    auto text=QStringLiteral("Full-output TP: %1 dBTP / limit %2\nTrials: %3 | %4 s")
        .arg(peak).arg(metrics->independent_ceiling_db_tp,0,'f',2)
        .arg(metrics->attempted).arg(elapsed,0,'f',1);
    if(metrics->first_admissible_ms)
        text+=QStringLiteral("\nFirst admissible: %1 s")
            .arg(static_cast<double>(*metrics->first_admissible_ms)/1000.0,0,'f',1);
    if(metrics->first_admissible_ms)
        text+=QStringLiteral(" | %1 complete, %2 failed, %3 cached")
            .arg(metrics->completed).arg(metrics->failed).arg(metrics->cache_hits);
    if(action_.result()&&action_.result()->result.performance.product_recovery_v2)
        text+=QStringLiteral("\nRecovery v2 · feasibility-first search");
    else if(action_.result()&&action_.result()->result.performance.recovery_admitted)
        text+=QStringLiteral("\nRecovered admissible seed · bounded search");
#if defined(_WIN32) && defined(_M_X64)
    if(action_.result()&&qEnvironmentVariableIntValue("RGSML_AM_PAR_IDLE_QUALIFICATION")==1) {
        const auto& perf=action_.result()->result.performance;
        text+=QStringLiteral("\nAM-PAR test: %1 paired trials / %2 total")
            .arg(perf.candidate_pair_attempts).arg(perf.attempted);
    }
#endif
    return text;
}
QString AutoMatchViewModel::failure_diagnostics_text()const {
    if(!owner()||retirePreviousProject_)return {};
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.failure_diagnostics_text();
    if(!owner()||action_.phase()!=Action::Phase::failed||!action_.result())
        return {};
    const auto& completed=*action_.result();
    const auto& worker=completed.result;
    using S=a::m09_frozen::NativeProductSearchStatus;
    using F=a::m10_frozen::NativeFixedSearchStatus;
    using R=a::m10_frozen::RefinementBatchReason;
    QString search;
    switch(worker.search.status) {
    case S::unavailable:search=QStringLiteral("unavailable");break;
    case S::no_correction_required:search=QStringLiteral("no correction required");break;
    case S::measured_candidate:search=QStringLiteral("measured candidate");break;
    case S::no_measured_candidate:search=QStringLiteral("no measured candidate");break;
    case S::cancelled:search=QStringLiteral("cancelled");break;
    case S::measured_none_candidate:search=QStringLiteral("empty candidate");break;
    }
    QString fixed;
    switch(worker.search.fixed_gate.status) {
    case F::unavailable:fixed=QStringLiteral("unavailable");break;
    case F::no_correction_required:fixed=QStringLiteral("no correction required");break;
    case F::correction_required:fixed=QStringLiteral("correction required");break;
    case F::targets_met_but_safety_unavailable_or_failed:
        fixed=QStringLiteral("safety unavailable/failed");break;
    }
    QString text=QStringLiteral("Fixed: %1 | Search: %2").arg(fixed,search);
    if(worker.search.refinement) {
        const auto& batch=*worker.search.refinement;
        QString reason;
        switch(batch.reason) {
        case R::complete:reason=QStringLiteral("complete");break;
        case R::budget_exhausted:reason=QStringLiteral("budget exhausted");break;
        case R::cancelled:reason=QStringLiteral("cancelled");break;
        case R::invalid_inventory:reason=QStringLiteral("invalid inventory");break;
        case R::no_complete_seed_or_stale_source:
            reason=QStringLiteral("no complete seed / stale source");break;
        case R::seed_attempt_budget_exceeded:
            reason=QStringLiteral("seed attempt budget exhausted");break;
        case R::invalid_seed_trial:reason=QStringLiteral("invalid seed trial");break;
        case R::invalid_evaluation:reason=QStringLiteral("invalid evaluation");break;
        }
        text+=QStringLiteral("\nRefinement: %1 | attempts: %2")
            .arg(reason).arg(batch.total_attempted);
    } else {
        text+=QStringLiteral("\nRefinement: not reached");
    }
    const auto& perf=worker.performance;
    if(perf.product_recovery_v2)text+=QStringLiteral("\nSearch policy: Recovery v2 / feasibility-first");
    text+=QStringLiteral("\nCandidate evaluations: %1 admitted, %2 rejected/failed, %3 cache hits")
        .arg(perf.completed).arg(perf.failed).arg(perf.cache_hits);
    text+=QStringLiteral("\nPreflight rejected: %1 | budget refusals: %2")
        .arg(perf.evaluator_preflight_rejections).arg(perf.budget_refusals);
    text+=QStringLiteral("\nOwned P2: %1 attempted, %2 complete, %3 cached")
        .arg(worker.owned_p2_counts.attempted).arg(worker.owned_p2_counts.complete)
        .arg(worker.owned_p2_counts.cache_hits);
    static constexpr const char* reasons[]={"measured","stale/unattested","render/analysis","triple authority","M07 incomplete","M08/M11 rejected"};
    for(std::size_t i=0;i<perf.native_cost_reasons.size();++i) {
        if(!perf.native_cost_reasons[i])continue;
        text+=QStringLiteral("\n%1: %2").arg(QString::fromLatin1(reasons[i])).arg(perf.native_cost_reasons[i]);
        if(!perf.first_native_failure_details[i].empty())
            text+=QStringLiteral(" (%1)").arg(QString::fromStdString(perf.first_native_failure_details[i]));
    }
    text+=QStringLiteral("\nRecovery: %1 attempts, %2 admitted")
        .arg(perf.recovery_attempted).arg(perf.recovery_admitted);
    const auto elapsed=completed.original_pair_ms+worker.timing.fixed_ms+
        worker.timing.seed_ms+worker.timing.search_ms;
    text+=QStringLiteral("\nMeasured phases: %1 s (original %2 / fixed %3 / seed %4 / search %5)")
        .arg(static_cast<double>(elapsed)/1000.0,0,'f',1)
        .arg(static_cast<double>(completed.original_pair_ms)/1000.0,0,'f',1)
        .arg(static_cast<double>(worker.timing.fixed_ms)/1000.0,0,'f',1)
        .arg(static_cast<double>(worker.timing.seed_ms)/1000.0,0,'f',1)
        .arg(static_cast<double>(worker.timing.search_ms)/1000.0,0,'f',1);
    return text;
}
bool AutoMatchViewModel::copyFailureDiagnostics()const {
    if(!owner()||retirePreviousProject_||!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))return false;
    if(canonical_selected()){
        const auto report=failure_diagnostics_text();
        auto* clipboard=QGuiApplication::clipboard();
        if(!clipboard||report.isEmpty())return false;
        clipboard->setText(report);return true;
    }
    if(!owner()||action_.phase()!=Action::Phase::failed||!action_.result())return false;
    auto* clipboard=QGuiApplication::clipboard();
    if(!clipboard)return false;
    QString report=failure_diagnostics_text();
    report+=QStringLiteral("\nNative reason codes: 0 measured, 1 stale, 2 render/analysis, 3 authority, 4 M07, 5 M08/M11\n");
    for(const auto& line:action_.result()->result.performance.native_trial_diagnostics)
        report+=QString::fromStdString(line)+QLatin1Char('\n');
    clipboard->setText(report);
    return true;
}
bool AutoMatchViewModel::can_copy_verification_diagnostics()const {
    if(!owner()||retirePreviousProject_)return false;
    if(canonical_selected())return canonicalAction_->numerical_evidence()!=nullptr;
    return owner()&&action_.current_numerical_evidence()&&action_.result()&&
        !product_.upstream.project.private_current_linked_pcm_sha256(
            selector_.processed_realization_snapshot()).isEmpty();
}
QString AutoMatchViewModel::verification_diagnostics_text()const {
    if(!can_copy_verification_diagnostics())return {};
    const auto processed=selector_.processed_realization_snapshot();
    if(canonical_selected()){
        const auto* evidence=canonicalAction_->numerical_evidence();
        const auto* diagnostic=canonicalAction_->diagnostic_for_qualification();
        if(!processed||!evidence||!diagnostic||(!diagnostic->search&&!diagnostic->recovered))return {};
        const auto view=processed->view();
        QString report=QStringLiteral("RGS MasterLab AutoMatch canonical numerical evidence (not formal qualification)\n");
        report+=QStringLiteral("PROCESSED native PCM SHA256: %1\n").arg(QString::fromStdString(evidence->pcm_sha256));
        report+=QStringLiteral("PCM binary64 native endian, channel-major; rate=%1 Hz; channels=%2; frames=%3\n")
            .arg(view.format().sample_rate().value()).arg(view.format().channel_count()).arg(view.frame_count().value());
        report+=QStringLiteral("Elapsed search: %1\n").arg(elapsed_time_text());
        report+=can::search_ledger_text(*diagnostic)+QLatin1Char('\n');
        const auto appendExperimental=[&](const can::SearchExperiment::ExperimentalBudget& b){
            report+=QStringLiteral("Experimental axes (admitted/attempted/planned/full): %1/%2/%3/%4\n")
                .arg(static_cast<qulonglong>(b.v3_axes_admitted)).arg(static_cast<qulonglong>(b.v3_axes_attempted))
                .arg(static_cast<qulonglong>(b.v3_axes_planned)).arg(static_cast<qulonglong>(b.v3_axes_inventory));
            report+=QStringLiteral("Experimental refinement: V3 probes %1 + nomination %2 / %3; V2.1 %4 / %5; total cap %6\n")
                .arg(static_cast<qulonglong>(b.v3_probes)).arg(static_cast<qulonglong>(b.v3_nomination))
                .arg(static_cast<qulonglong>(b.v3_cap)).arg(static_cast<qulonglong>(b.v21_attempts))
                .arg(static_cast<qulonglong>(b.v21_cap)).arg(static_cast<qulonglong>(b.refinement_cap));
            report+=QStringLiteral("Nomination projections %1/%2; measured Pareto %3/%4; global reference feasibility not established\n")
                .arg(static_cast<qulonglong>(b.nomination_projections)).arg(static_cast<qulonglong>(b.nomination_projection_cap))
                .arg(static_cast<qulonglong>(b.pareto.frontier.size())).arg(static_cast<qulonglong>(b.pareto.observed));
        };
        if(diagnostic->experimental_fallback_budget)appendExperimental(*diagnostic->experimental_fallback_budget);
        else if(diagnostic->search&&diagnostic->search->experiment.search.experimental_budget)
            appendExperimental(*diagnostic->search->experiment.search.experimental_budget);
        // Identify the launch mode separately from actual companion work:
        // a requested AM-PAR run can legitimately fall back to serial.
#if defined(_WIN32) && defined(_M_X64)
        const bool amParRequested=native_am_par_requested();
#else
        const bool amParRequested=false;
#endif
        if(diagnostic->search){
            const auto companions=diagnostic->search->experiment.search.companion_seed_completions;
            report+=QStringLiteral("AM-PAR launch requested: %1; seed execution: %2\n")
                .arg(amParRequested?QStringLiteral("yes"):QStringLiteral("no"))
                .arg(companions>0U?QStringLiteral("companion used"):QStringLiteral("serial only"));
        }else report+=QStringLiteral("Engine: retained legacy winner, ordinary topology replay\n");
        const auto* amount=canonicalAction_->measured_amount();
        if(!amount)return {};
        const auto domains=can::ProductUiProjection{*canonicalAction_}.achieved_match();
        static constexpr const char* names[]={"Total","Tonal","Dynamics","Stereo","Loudness"};
        for(qsizetype i=0;i<domains.size()&&i<5;++i){
            const auto row=domains[i].toMap();
            report+=QStringLiteral("%1: requested %2%, target %3%, achieved %4\n")
                .arg(QString::fromLatin1(names[i]))
                .arg(row.value(QStringLiteral("requested")).toDouble(),0,'f',2)
                .arg(row.value(QStringLiteral("target")).toDouble(),0,'f',2)
                .arg(row.value(QStringLiteral("available")).toBool()?
                    QString::number(row.value(QStringLiteral("achieved")).toDouble(),'f',2)+QStringLiteral("%"):
                    QStringLiteral("unavailable"));
        }
        // Machine-readable values for repeatable comparisons; never derive
        // Fixed or actual values from the user's target or rounded GUI labels.
        const auto rawScores=[](const QVariantList& rows){
            QStringList out;
            for(const auto& item:rows){
                const auto row=item.toMap();
                out.append(row.value(QStringLiteral("available")).toBool()?
                    QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17):QStringLiteral("unavailable"));
            }
            return out.join(QLatin1Char(','));
        };
        report+=QStringLiteral("Actual scores [Total,Tonal,Dynamics,Stereo,Loudness]: %1\n").arg(rawScores(domains));
        if(diagnostic->fixed_proximity){
            const auto fixedRows=a::measured_ui_reporting(*amount,*diagnostic->fixed_proximity);
            if(fixedRows.size()==5)report+=QStringLiteral("Fixed scores [Total,Tonal,Dynamics,Stereo,Loudness]: %1\n").arg(rawScores(fixedRows));
        }
        // Scoped objective scores above are not the global four-domain
        // result. Both populations below are independently measured.
        const a::m08_frozen::AmountConfig display{1.0,{1.0,1.0,1.0,1.0},0U};
        const auto globalActual=a::measured_ui_reporting(display,evidence->global_reporting);
        if(globalActual.size()==5)
            report+=QStringLiteral("Global actual scores [Total,Tonal,Dynamics,Stereo,Loudness]: %1\n").arg(rawScores(globalActual));
        if(diagnostic->fixed_global_proximity){
            const auto globalFixed=a::measured_ui_reporting(display,*diagnostic->fixed_global_proximity);
            if(globalFixed.size()==5)
                report+=QStringLiteral("Global Fixed scores [Total,Tonal,Dynamics,Stereo,Loudness]: %1\n").arg(rawScores(globalFixed));
        }
        report+=QStringLiteral("M13 originals: %1 ms; actual PROCESSED analysis: %2 ms; original companion: %3; overlap %4 us\n")
            .arg(static_cast<qlonglong>(evidence->original_pair_ms))
            .arg(static_cast<qlonglong>(evidence->actual_measurement_ms))
            .arg(evidence->original_pair_dedicated?QStringLiteral("yes"):QStringLiteral("no"))
            .arg(static_cast<qlonglong>(evidence->original_pair_overlap_us));
        report+=QStringLiteral("Actual M16 linear peak: %1\n").arg(evidence->full_m16_peak,0,'g',17);
        report+=QStringLiteral("Actual M16 peak: %1 dBTP\n")
            .arg(evidence->full_m16_peak>0.0?QString::number(20.0*std::log10(evidence->full_m16_peak),'f',3):QStringLiteral("-inf"));
        report+=QStringLiteral("Canonical actual numerical: 27 bindings, proximity, M16, protected and stereo PASS\n");
        return report;
    }
    const auto digest=product_.upstream.project.private_current_linked_pcm_sha256(processed);
    if(!processed||digest.isEmpty())return {};
    const auto view=processed->view();
    const auto& perf=action_.result()->result.performance;
    QString report=QStringLiteral("RGS MasterLab AutoMatch numerical evidence (not formal qualification)\n");
    report+=QStringLiteral("PROCESSED native PCM SHA256: %1\n").arg(digest);
    report+=QStringLiteral("PCM binary64 native endian, channel-major; rate=%1 Hz; channels=%2; frames=%3\n")
        .arg(view.format().sample_rate().value()).arg(view.format().channel_count()).arg(view.frame_count().value());
    report+=QStringLiteral("Elapsed search: %1\nTrials: %2; complete=%3; failed=%4; cached=%5\n")
        .arg(elapsed_time_text()).arg(perf.attempted).arg(perf.completed).arg(perf.failed).arg(perf.cache_hits);
    report+=QStringLiteral("Paired trials: %1; candidate pairs=%2; shared companion dispatches=%3\n")
        .arg(perf.candidate_pair_attempts).arg(perf.candidate_pairs).arg(perf.shared_companion_dispatches);
    report+=QStringLiteral("M13: NUMERICAL CHECK PASSED\n");
    return report;
}
bool AutoMatchViewModel::copyVerificationDiagnostics()const {
    if(!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))return false;
    const auto report=verification_diagnostics_text();
    if(report.isEmpty())return false;
    auto* clipboard=QGuiApplication::clipboard();
    if(!clipboard)return false;
    clipboard->setText(report);
    return true;
}
bool AutoMatchViewModel::history_context_current()const {
    if(!owner()||retirePreviousProject_||!canonical_selected()||!historyEvidence_.active||
       publishing_||action_.busy()||transfer_busy()||can_adopt()||transfer_ready()||
       (canonicalAction_->busy()&&!canonicalAction_->restored_history().busy()))return false;
    const auto prepared=historyEvidence_.prepared.lock();
    if(!prepared||selector_.prepared_realization_snapshot()!=prepared||
       gold_.selection_revision()!=historyEvidence_.referenceRevision)return false;
    const auto& project=product_.upstream.project;
    // Rendering a history transition does not turn its archive into current evidence.
    if(project.private_m12_audition_publication()==ProjectSessionViewModel::M12AuditionPublication::pending)
        return true;
    const auto now=fanout_.current_owner_snapshot();
    return now&&(project.can_change_private_canonical_history(false,now->epoch)||
        project.can_change_private_canonical_history(true,now->epoch));
}
AutoMatchViewModel::HistoryEvidence AutoMatchViewModel::capture_history_evidence()const {
    HistoryEvidence next;
    next.prepared=selector_.prepared_realization_snapshot();
    next.referenceRevision=gold_.selection_revision();
    next.active=!next.prepared.expired();
    if(!next.active)return next;
    if(const auto report=verification_diagnostics_text();!report.isEmpty()){
        next.verification=QStringLiteral("HISTORICAL AUTOMATCH VERIFICATION — NOT CURRENT PCM\n"
            "Previously measured result before Undo/Redo; no current verification or Apply authority.\n\n")+report;
        next.global=global_actual_match();
    }
    if(const auto* diagnostic=canonicalAction_->diagnostic_for_qualification()){
        const auto ledger=can::search_ledger_text(*diagnostic);
        if(!ledger.isEmpty())next.diagnostics=QStringLiteral("HISTORICAL AUTOMATCH SEARCH DIAGNOSTICS — NOT CURRENT PCM\n"
            "Search ledger retained from before Undo/Redo; no current verification or Apply authority.\n\n")+ledger;
    }
    return next;
}
bool AutoMatchViewModel::history_evidence_available()const {return history_context_current();}
bool AutoMatchViewModel::can_copy_history_verification()const {
    return history_context_current()&&!historyEvidence_.verification.isEmpty();
}
bool AutoMatchViewModel::can_copy_history_diagnostics()const {
    return history_context_current()&&!historyEvidence_.diagnostics.isEmpty();
}
QString AutoMatchViewModel::history_verification_text()const {
    return can_copy_history_verification()?historyEvidence_.verification:QString{};
}
QString AutoMatchViewModel::history_diagnostics_text()const {
    return can_copy_history_diagnostics()?historyEvidence_.diagnostics:QString{};
}
QVariantList AutoMatchViewModel::history_global_match()const {
    return history_context_current()?historyEvidence_.global:QVariantList{};
}
QString AutoMatchViewModel::history_status_text()const {
    if(!history_context_current())return {};
    if(product_.upstream.project.private_m12_audition_publication()==
        ProjectSessionViewModel::M12AuditionPublication::pending)
        return QStringLiteral("History restored: rendering current DSP chain");
    using Phase=can::RestoredProductObservationController::Phase;
    const auto& restored=canonicalAction_->restored_history();
    if(restored.observation())
        return QStringLiteral("History restored: current PCM measured (not M13 verified)");
    if(restored.phase()==Phase::measuring)
        return QStringLiteral("History restored: independently measuring current PCM");
    if(restored.phase()==Phase::cancelled)
        return QStringLiteral("History restored: current measurement cancelled");
    if(restored.phase()==Phase::unavailable)
        return QStringLiteral("History restored: current PCM measurement unavailable");
    return QStringLiteral("History restored: current match not remeasured");
}
QVariantList AutoMatchViewModel::restored_global_match()const {
    if(!history_context_current())return {};
    const auto* observation=canonicalAction_->restored_history().observation();
    if(!observation)return {};
    const a::m08_frozen::AmountConfig display{1.0,{1.0,1.0,1.0,1.0},0U};
    return a::measured_ui_reporting(display,observation->reporting);
}
bool AutoMatchViewModel::can_copy_restored_measurement()const {
    return history_context_current()&&canonicalAction_->restored_history().observation();
}
QString AutoMatchViewModel::restored_measurement_text()const {
    if(!can_copy_restored_measurement())return {};
    const auto* observation=canonicalAction_->restored_history().observation();
    if(!observation)return {};
    QString report=QStringLiteral("RGS MasterLab AutoMatch — RESTORED CURRENT PCM MEASUREMENT\n"
        "Independent descriptive measurement; not M13 verification, Apply or release authority.\n");
    report+=QStringLiteral("PROCESSED native PCM SHA256: %1\n").arg(QString::fromStdString(observation->pcm_sha256));
    report+=QStringLiteral("Realization: %1; publication epoch: %2\n")
        .arg(static_cast<qulonglong>(observation->realization.value))
        .arg(static_cast<qulonglong>(observation->publication_epoch));
    const auto rows=restored_global_match();
    static constexpr const char* names[]={"Total","Tonal","Dynamics","Stereo","Loudness"};
    for(qsizetype i=0;i<rows.size()&&i<5;++i){
        const auto row=rows[i].toMap();
        report+=QStringLiteral("%1: %2\n").arg(QString::fromLatin1(names[i]))
            .arg(row.value(QStringLiteral("available")).toBool()?
                QString::number(row.value(QStringLiteral("achieved")).toDouble(),'g',17)+QStringLiteral("%"):
                QStringLiteral("unavailable"));
    }
    return report;
}
bool AutoMatchViewModel::copyRestoredMeasurement()const {
    if(!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))return false;
    const auto text=restored_measurement_text();
    auto* clipboard=QGuiApplication::clipboard();
    if(text.isEmpty()||!clipboard)return false;
    clipboard->setText(text);return true;
}
bool AutoMatchViewModel::copyHistoryVerification()const {
    if(!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))return false;
    const auto text=history_verification_text();
    auto* clipboard=QGuiApplication::clipboard();
    if(text.isEmpty()||!clipboard)return false;
    clipboard->setText(text);return true;
}
bool AutoMatchViewModel::copyHistoryDiagnostics()const {
    if(!qobject_cast<QGuiApplication*>(QCoreApplication::instance()))return false;
    const auto text=history_diagnostics_text();
    auto* clipboard=QGuiApplication::clipboard();
    if(text.isEmpty()||!clipboard)return false;
    clipboard->setText(text);return true;
}
QString AutoMatchViewModel::elapsed_time_text()const {
    if(!owner()||retirePreviousProject_||!search_clock_.isValid())return {};
    const auto elapsed=search_clock_running_
        ? search_clock_.elapsed() : finished_search_ms_;
    if(elapsed<0)return {};
    const auto minutes=elapsed/60000;
    const auto seconds=(elapsed/1000)%60;
    const auto tenths=(elapsed%1000)/100;
    return QStringLiteral("%1:%2.%3")
        .arg(minutes).arg(seconds,2,10,QLatin1Char('0')).arg(tenths);
}
QString AutoMatchViewModel::verification_note()const {
    if(!owner()||retirePreviousProject_)return {};
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.verification_note();
    if(!owner()||product_.upstream.project.private_m12_match_state()==
       ProjectSessionViewModel::M12CurrentMatchState::manual_transfer||!action_.verification_result())return {};
    const auto& assessment=action_.verification_result()->assessment();
    if(assessment.native_numerical_evidence_passed())
        return QStringLiteral("Numerical evidence passed; formal qualification not granted.");
    if(assessment.canonical_reasons.empty())return QStringLiteral("Verification incomplete.");
    return QString::fromStdString(assessment.canonical_reasons.front().code);
}
QString AutoMatchViewModel::status_text()const {
    if(!owner())return QStringLiteral("UNAVAILABLE");
    if(retirePreviousProject_)return QStringLiteral("PROJECT CHANGED / RESETTING");
    if(transfer_busy())return QStringLiteral("RENDERING TRANSFER");
    if(transfer_ready())return QStringLiteral("TRANSFER READY");
    if(product_.upstream.project.private_m12_match_state()==ProjectSessionViewModel::M12CurrentMatchState::manual_transfer)
        return QStringLiteral("MANUAL TRANSFER / NOT VERIFIED");
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.status_text();
    using P=Action::Phase;
    switch(action_.phase()) {
    case P::idle:return QStringLiteral("READY");
    case P::searching:return QStringLiteral("SEARCHING");
    case P::cancelling:return QStringLiteral("CANCELLING");
    case P::candidate_ready:return action_.replacing()
        ?QStringLiteral("REPLACEMENT READY"):QStringLiteral("CANDIDATE READY");
    case P::no_correction:return QStringLiteral("NO CORRECTION REQUIRED");
    case P::no_correction_prior_retained:return QStringLiteral("NO CORRECTION / REVIEW REMOVAL");
    case P::no_correction_cleared:return QStringLiteral("NO CORRECTION / MANUAL");
    case P::zero_amount_prior_retained:return QStringLiteral("AMOUNT ZERO / REVIEW SUSPENSION");
    case P::match_suspended:return QStringLiteral("MATCH SUSPENDED");
    case P::kept_current:return QStringLiteral("KEEP CURRENT");
    case P::cancelled:return QStringLiteral("CANCELLED");
    case P::stale:return QStringLiteral("INPUT CHANGED");
    case P::failed:return QStringLiteral("SEARCH FAILED");
    case P::materialized:return QStringLiteral("APPLIED");
    case P::verifying:return QStringLiteral("CHECKING RESULT");
    case P::numerical_pass:return QStringLiteral("NUMERICAL CHECK PASSED");
    case P::verification_incomplete:return QStringLiteral("CHECK INCOMPLETE");
    }
    return {};
}
bool AutoMatchViewModel::startProduct(double total,double tonal,double dynamics,double stereo,
    double loudness)
{
    // Never read this from the M17 Export TP Limiter or the solver-owned
    // streaming limiter. The final independent M16 check remains active.
    constexpr double independentProductM16CeilingDbTp=0.0;
    if(!owner()||refreshing_||!can_start()||can_adopt())return false;
    if(direct_ordinary_product_){
        error_=QStringLiteral("Use the direct Joint or domain AutoMatch buttons.");
        emit changed();return false;
    }
    auto& project=product_.upstream.project;
    const auto route=a::select_product_search_route(productRouteMode_,project.private_m12_match_state(),
        project.private_canonical_clean_route_available());
    if(route==a::ProductSearchRoute::refused){
        error_=QStringLiteral("AutoMatch requires a compatible ordinary chain and stopped transport; incompatible historical projects are not automatically migrated.");
        emit changed();return false;
    }
    return start_impl(total,tonal,dynamics,stereo,loudness,independentProductM16CeilingDbTp,
        route==a::ProductSearchRoute::canonical);
}
bool AutoMatchViewModel::startJoint()
{
    if(!owner()||refreshing_||!can_start()||can_adopt())return false;
    // Direct endpoints are ordinary-owner experiments only. Never let a
    // process-local UI flag select the persistent legacy REF_LINKED route.
    if(!direct_ordinary_product_&&qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")!=1){
        error_=QStringLiteral("Direct AutoMatch requires the experimental ordinary recovery route.");
        emit changed();return false;
    }
    return start_impl(1.0,1.0,1.0,1.0,1.0,0.0,true,true);
}
bool AutoMatchViewModel::can_balance()const
{
    // An authenticated current measurement, not an available Undo action,
    // is the prerequisite for Balance. Undo is a separate transaction.
    // The final changed() signal exposes a coherent snapshot for bindings,
    // but remains inside the non-reentrant refresh transaction.
    if(!owner()||(refreshing_&&!refresh_snapshot_ready_)||!can_start()||can_adopt()||!direct_ordinary_product_)return false;
    auto rows=global_actual_match();
    if(rows.size()!=5)rows=global_unchanged_match();
    if(rows.size()!=5)rows=restored_global_match();
    if(rows.size()!=5)return false;
    for(const auto& item:rows){
        const auto row=item.toMap();
        if(!row.value(QStringLiteral("available")).toBool()||
           !std::isfinite(row.value(QStringLiteral("achieved")).toDouble()))return false;
    }
    return true;
}
bool AutoMatchViewModel::startBalance()
{
    if(!owner()||refreshing_||!can_balance())return false;
    return start_impl(1.0,1.0,1.0,1.0,1.0,0.0,true,true,true);
}
bool AutoMatchViewModel::startDomain(int domain)
{
    // Stable domain indices: 0 Tonal, 1 Dynamics, 2 Stereo, 3 Loudness.
    // Reject invalid indices before acquisition or Amount revision.
    if(!owner()||refreshing_||domain<0||domain>=4||!can_start()||can_adopt())return false;
    if(!direct_ordinary_product_&&qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")!=1){
        error_=QStringLiteral("Direct AutoMatch requires the experimental ordinary recovery route.");
        emit changed();return false;
    }
    std::array<double,4> values{};
    values[static_cast<std::size_t>(domain)]=1.0;
    return start_impl(1.0,values[0],values[1],values[2],values[3],0.0,true,true);
}
bool AutoMatchViewModel::start(double total,double tonal,double dynamics,double stereo,
    double loudness,double ceiling)
{
    return start_impl(total,tonal,dynamics,stereo,loudness,ceiling,false);
}
bool AutoMatchViewModel::start_canonical_for_qualification(double total,double tonal,double dynamics,double stereo,
    double loudness,double ceiling)
{
    return start_impl(total,tonal,dynamics,stereo,loudness,ceiling,true);
}
bool AutoMatchViewModel::start_impl(double total,double tonal,double dynamics,double stereo,
    double loudness,double ceiling,bool canonical,bool direct_endpoint,bool balance_selection)
{
    if(!owner()||refreshing_||!can_start()||can_adopt())return false;
    // The composition, not the caller, owns the route. Native research
    // entry points must not bypass direct Product admission either.
    if(direct_ordinary_product_&&(!direct_endpoint||!canonical)){
        error_=QStringLiteral("Use the direct Joint or domain AutoMatch buttons.");
        emit changed();return false;
    }
    error_.clear();
    const std::array<double,4> values{tonal,dynamics,stereo,loudness};
    const auto valid=[](double v){return std::isfinite(v)&&v>=0.0&&v<=1.0;};
    if(!valid(total)||!std::all_of(values.begin(),values.end(),valid)||
       !std::isfinite(ceiling)||ceiling< -12.0||ceiling>0.0||
       amount_revision_==std::numeric_limits<std::uint64_t>::max()) {
        error_=QStringLiteral("Invalid AutoMatch settings.");emit changed();return false;
    }
    const std::array<bool,4> requested{tonal>0.0,dynamics>0.0,stereo>0.0,loudness>0.0};
    const a::m08_frozen::AmountConfig amount{total,values,amount_revision_+1U};
    bool effectivePositive=false,effectiveUnderflow=false;
    for(std::size_t d=0;d<requested.size();++d){
        const auto effective=a::m08_frozen::effective_amount(amount,d);
        effectivePositive=effectivePositive||(requested[d]&&effective.rounded>0.0);
        effectiveUnderflow=effectiveUnderflow||(requested[d]&&effective.positive_underflow_to_zero);
    }
    if(canonical&&effectiveUnderflow){
        error_=QStringLiteral("Positive AutoMatch amount underflow; ordinary chain unchanged.");emit changed();return false;
    }
    if(canonical&&!effectivePositive){
        error_=QStringLiteral("No positive effective AutoMatch amount; ordinary chain unchanged.");emit changed();return false;
    }
    if(canonical&&!product_.upstream.project.private_canonical_clean_route_available(direct_endpoint&&direct_ordinary_product_)){
        error_=QStringLiteral("Canonical AutoMatch requires a compatible ordinary project, stopped transport and no legacy linked owner.");
        emit changed();return false;
    }
    const auto block=core::FrameCount::create(4096);
    if(!block)return false;
    // Capture only an available measured current result, never a search preview or historical archive.
    const bool priorApplied=canonical&&direct_endpoint&&can_change_canonical_history(false);
    auto priorGlobal=priorApplied ? global_actual_match() : QVariantList{};
    if(priorApplied&&priorGlobal.size()!=5)
        priorGlobal=global_unchanged_match();
    if(priorApplied&&priorGlobal.size()!=5)
        priorGlobal=restored_global_match();
    const auto priorPrepared=selector_.prepared_realization_snapshot();
    const auto priorReference=gold_.selection_revision();
    ++amount_revision_;
    auto operation=a::begin_native_qt_product_session_on_owner(product_.upstream.project,
        product_,fanout_,selector_,gold_,amount,requested,ceiling,*block.value(),
        new_uuid(),new_uuid(),new_uuid(),!canonical);
    if(!operation) {
        error_=QString::fromStdString(operation.error()->message());emit changed();return false;
    }
    refresh_offline_playback();
    operation.value()->policy.playback_admission=offline_playback_;
    activity_snapshot_=0U;
    requested_domain_bits_=total>0.0?a::candidate_requested_domains(requested):0U;
    candidate_activity_=std::make_shared<a::CandidateActivity>();
    operation.value()->policy.candidate_activity=candidate_activity_;
    // The application composition admits native AM-PAR by default;
    // an explicit serial qualification launcher still overrides it.
#if defined(_WIN32) && defined(_M_X64)
    if(native_am_par_requested()) {
        operation.value()->policy.qualify_independent_original_pair=true;
        operation.value()->policy.qualify_independent_analyzers=true;
        operation.value()->policy.qualify_independent_candidate_pairs=true;
        if(canonical&&direct_endpoint&&processing_profiles_available())
            operation.value()->policy.processing_profile=profile_preference_->request();
    }
#endif
    if(canonical){
        const bool legacyRecovery=(direct_endpoint&&direct_ordinary_product_)||
            qEnvironmentVariableIntValue("RGSML_L3_LEGACY_ORDINARY_RECOVERY")==1;
        if(!can::clean_ui_admitted(*operation.value(),legacyRecovery)){
            error_=QStringLiteral("Canonical AutoMatch is not admitted for this project or amount.");emit changed();return false;
        }
        auto research=can::clean_ui_search_policy(operation.value()->policy);
        auto permissions=can::clean_ui_permissions(legacyRecovery);
        if(direct_endpoint)permissions=can::direct_endpoint_permissions(permissions,requested);
        // Qualification-only switch. Keep the recovered historical
        // route intact; existing-instance searches require the explicit
        // direct-endpoint opt-in and never silently fall back to REF_LINKED.
        const bool mixedOrdinary=direct_endpoint&&legacyRecovery&&
            (direct_ordinary_product_||qEnvironmentVariableIntValue("RGSML_L3_MIXED_ORDINARY_SEARCH")==1);
        const bool existingInstance=mixedOrdinary||(direct_endpoint&&legacyRecovery&&
            qEnvironmentVariableIntValue("RGSML_L3_EXISTING_INSTANCE_SEARCH")==1);
        if(existingInstance){
            const auto admitted=can::clean_ui_existing_instance_policy(operation.value()->policy,mixedOrdinary);
            if(!admitted){
                error_=QStringLiteral("Existing-instance AutoMatch policy is unavailable.");
                emit changed();return false;
            }
            research=*admitted;
        }else if(legacyRecovery){
            research.recover_legacy_ordinary=true;
        }
        // V1 uses the existing bounded mixed-ordinary search policy above,
        // not V2 seed generation or its larger work budget.
        const bool selectedV1=engine_menu_available()&&engine_choice_==QStringLiteral("V1");
        if(selectedV1){
            const auto v1=can::resolve_engine("V1",1U,can::EngineScope::qualification);
            if(!v1||!direct_endpoint||!mixedOrdinary){
                error_=QStringLiteral("V1 requires the ordinary direct endpoint.");emit changed();return false;
            }
            research.engine=*v1;
        }else if(engine_composition_!=EngineComposition::v1){
            if(!direct_ordinary_product_||!direct_endpoint||!mixedOrdinary){
                error_=QStringLiteral("V2 requires the ordinary direct endpoint.");
                emit changed();return false;
            }
            const auto experimentalEngine=engine_choice_.isEmpty()?
                qEnvironmentVariable("RGSML_L3_EXPERIMENTAL_ENGINE").trimmed():
                (engine_choice_==QStringLiteral("V2")?QString{}:engine_choice_);
            const bool experimental=experimentalEngine==QStringLiteral("V2.1")||
                experimentalEngine==QStringLiteral("V3")||
                experimentalEngine==QStringLiteral("V2.1+V3");
            if(!experimentalEngine.isEmpty()&&!experimental){
                error_=QStringLiteral("Unknown experimental AutoMatch engine.");
                emit changed();return false;
            }
            const auto scope=experimental?can::EngineScope::qualification:
                engine_composition_==EngineComposition::v2_product?can::EngineScope::product:
                can::EngineScope::qualification;
            const auto engine=can::resolve_engine(
                experimental?experimentalEngine.toStdString():std::string{"V2"},1U,scope);
            if(!engine){error_=QStringLiteral("V2 engine unavailable.");emit changed();return false;}
            research.engine=*engine;
            research.allow_experimental_v2_fallback=experimental&&engine_menu_available()&&!engine_choice_.isEmpty();
            research.budget=can::v2_seed_budget();
            research.budget.refinement.max_attempts=12U;
            research.budget.refinement.coordinate_pair_blocks=true;
            research.budget.refinement.balanced_residual_priority=true;
            permissions.allow_existing_activation=true;
            permissions.allow_existing_band_addition=true;
            qInfo("Sequential native qualification dispatch: engine=%s scope=%s mask=%u cap=%u seeds=%u",
                experimental?experimentalEngine.toUtf8().constData():"V2",
                scope==can::EngineScope::product?"product":"qualification",
                static_cast<unsigned>(a::candidate_requested_domains(requested)>>a::candidate_domain_shift),
                research.budget.total_attempts,research.budget.seed_attempts);
        }
        if(balance_selection){
            if(!mixedOrdinary){error_=QStringLiteral("Balance requires ordinary direct AutoMatch.");emit changed();return false;}
            research.balance_selection=true;
            research.allow_experimental_v2_fallback=false;
            qInfo("AutoMatch Balance: measured four-domain compromise, current chain incumbent");
        }
        if(!canonicalAction_->begin(std::move(*operation.value()),research,permissions,[]{return new_uuid();})){
            error_=QStringLiteral("Canonical AutoMatch search could not start.");emit changed();return false;
        }
    }else if(!action_.begin(std::move(*operation.value()),[] {return new_uuid();})) {
        error_=QStringLiteral("AutoMatch search could not start.");emit changed();return false;
    }
    historyEvidence_={};
    previousGlobalMatch_=priorGlobal.size()==5 ? std::move(priorGlobal) : QVariantList{};
    previousMatchPrepared_=priorPrepared;
    previousMatchReferenceRevision_=priorReference;
    canonicalSelected_=canonical;
    search_clock_.start();
    finished_search_ms_=-1;
    search_clock_running_=true;
    timer_.start();emit changed();return true;
}
void AutoMatchViewModel::cancel() {
    if(!owner()||refreshing_||!can_cancel())return;
    if(canonical_selected())canonicalAction_->cancel();else action_.cancel();
    previousGlobalMatch_.clear();
    previousMatchPrepared_.reset();
    refresh();
}
bool AutoMatchViewModel::adopt() {
    if(!owner()||refreshing_||!can_adopt())return false;
    publishing_=true;
    if(canonical_selected()){
        const auto accepted=canonicalAction_->adopt_for_qualification(true);
        publishing_=false;
        if(accepted)timer_.start();
        else error_=QString::fromStdString(canonicalAction_->error());
        refresh();return accepted;
    }
    const auto accepted=action_.adopt();
    publishing_=false;
    if(!accepted) {
        error_=action_.error().empty()?QStringLiteral("The candidate is no longer applicable."):
            QString::fromStdString(action_.error());
        refresh();return false;
    }
    // The worker derives hard safety from the actual fresh native
    // execution, exact graph and raw stereo predicates; QML grants no PASS.
    if(action_.phase()==Action::Phase::no_correction_cleared||
       action_.phase()==Action::Phase::match_suspended) {refresh();return true;}
    const auto checking=action_.begin_verification(a::m13_frozen::MandatoryHardPredicate::unavailable,true);
    if(checking)timer_.start();
    refresh();return true;
}
bool AutoMatchViewModel::change_canonical_history(bool redo) {
    if(!can_change_canonical_history(redo))return false;
    const auto now=fanout_.current_owner_snapshot();
    if(!now)return false;
    // Snapshot while the prior action still owns its exact numerical evidence.
    // On a redo of the same retired action keep the existing historical report.
    auto retained=history_context_current()?historyEvidence_:capture_history_evidence();
    auto measurementSource=canonicalAction_->history_measurement_source();
    const auto priorProcessed=selector_.processed_realization_snapshot();
    const auto priorRealization=selector_.processed_realization_id();
    publishing_=true;
    auto& project=product_.upstream.project;
    const auto result=project.change_private_canonical_history_for_qualification(redo,now->epoch);
    if(!result){
        publishing_=false;error_=QString::fromStdString(result.error()->message());refresh();return false;
    }
    historyEvidence_=std::move(retained);
    previousGlobalMatch_.clear();
    previousMatchPrepared_.reset();
    // A successful explicit history transition supersedes the last search.
    // Retire its numerical evidence before polling, not as an external stale input.
    // Keep canonical selection and the project's independent history authority.
    (void)canonicalAction_->retire_after_project_open();
    // The ordinary graph is already changed. Reconciliation failure must
    // not imply that Undo/Redo was rolled back or restore obsolete evidence.
    const auto reconciled=internal::M18ProductCompleteBinding::reconcile_after_product_mutation(product_,fanout_);
    if(reconciled){
        project.request_private_m12_audition_refresh();
        canonicalAction_->begin_history_observation(redo,std::move(measurementSource),priorProcessed,priorRealization);
        error_.clear();
    }else error_=QString::fromStdString(reconciled.error()->message());
    publishing_=false;
    refresh();return true;
}
bool AutoMatchViewModel::undo() {
    if(!owner()||refreshing_||!can_undo())return false;
    if(canonical_selected())return change_canonical_history(false);
    publishing_=true;
    auto& project=product_.upstream.project;
    const bool transferEdit=project.can_undo_private_transferred_manual_edit();
    const bool transfer=!transferEdit&&project.can_undo_private_manual_match_transfer();
    const auto result=transferEdit?project.undo_private_transferred_manual_edit():
        transfer?project.undo_private_manual_match_transfer():project.undo_private_m12_materialization();
    publishing_=false;
    if(!result)error_=QString::fromStdString(result.error()->message());
    else {
        if(!transferEdit&&!transfer)project.request_private_m12_audition_refresh();
        error_.clear();(void)action_.retire_after_history_transition();
    }
    refresh();return static_cast<bool>(result);
}
bool AutoMatchViewModel::redo() {
    if(!owner()||refreshing_||!can_redo())return false;
    if(canonical_selected())return change_canonical_history(true);
    publishing_=true;
    auto& project=product_.upstream.project;
    const bool transferEdit=project.can_redo_private_transferred_manual_edit();
    const bool transfer=!transferEdit&&project.can_redo_private_manual_match_transfer();
    const auto result=transferEdit?project.redo_private_transferred_manual_edit():
        transfer?project.redo_private_manual_match_transfer():project.redo_private_m12_materialization();
    publishing_=false;
    if(!result)error_=QString::fromStdString(result.error()->message());
    else {
        if(!transferEdit&&!transfer)project.request_private_m12_audition_refresh();
        error_.clear();(void)action_.retire_after_history_transition();
    }
    refresh();return static_cast<bool>(result);
}
bool AutoMatchViewModel::resume() {
    if(!owner()||refreshing_||!can_resume())return false;
    publishing_=true;
    const auto result=product_.upstream.project.resume_private_m12_suspension();
    publishing_=false;
    if(!result)error_=QString::fromStdString(result.error()->message());
    else {
        product_.upstream.project.request_private_m12_audition_refresh();
        error_.clear();(void)action_.retire_after_history_transition();
    }
    refresh();return static_cast<bool>(result);
}
QVariantList AutoMatchViewModel::achieved_match()const
{
    // Measured independent M13 reporting only. No estimate from J,
    // no substitution of predicted, missing or stale values by zero.
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready())return {};
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.achieved_match();
    if(action_.phase()!=Action::Phase::numerical_pass)return {};
    const auto* amount=action_.verified_amount();
    const auto* verification=action_.verification_result();
    if(!amount||!verification||!verification->assessment().native_numerical_evidence_passed())return {};
    return a::measured_ui_reporting(*amount,verification->verified_reporting());
}
QVariantList AutoMatchViewModel::global_actual_match()const {
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready()||!canonical_selected())return {};
    const auto* actual=canonicalAction_->numerical_evidence();
    if(!actual||!actual->passes())return {};
    const a::m08_frozen::AmountConfig display{1.0,{1.0,1.0,1.0,1.0},0U};
    return a::measured_ui_reporting(display,actual->global_reporting);
}
QVariantList AutoMatchViewModel::previous_global_match()const {
    if(!owner()||retirePreviousProject_||busy()||previousGlobalMatch_.size()!=5)return {};
    // Candidate Ready compares the fresh review against the prior measured PCM;
    // after Apply only independent actual numerical evidence can display it.
    if((can_adopt()?global_review_match():global_actual_match()).size()!=5)return {};
    const auto prepared=previousMatchPrepared_.lock();
    if(!prepared||selector_.prepared_realization_snapshot()!=prepared||
       gold_.selection_revision()!=previousMatchReferenceRevision_)return {};
    return previousGlobalMatch_;
}
QVariantList AutoMatchViewModel::global_unchanged_match()const {
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready()||!canonical_selected())return {};
    const auto* fixed=canonicalAction_->global_unchanged_reporting();
    if(!fixed)return {};
    const a::m08_frozen::AmountConfig display{1.0,{1.0,1.0,1.0,1.0},0U};
    return a::measured_ui_reporting(display,*fixed);
}
QVariantList AutoMatchViewModel::global_review_match()const {
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready()||!canonical_selected())return {};
    const a::m08_frozen::AmountConfig display{1.0,{1.0,1.0,1.0,1.0},0U};
    return a::measured_ui_reporting(display,canonicalAction_->global_review_reporting());
}
QVariantList AutoMatchViewModel::search_preview_match()const {
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready()||!canonical_selected())return {};
    const auto snapshot=canonicalAction_->search_preview();
    if(!snapshot)return {};
    QVariantList result;
    for(const auto& pct:snapshot->percentages){
        QVariantMap row{
            {QStringLiteral("available"),pct.has_value()},
            {QStringLiteral("revision"),QVariant::fromValue(static_cast<qulonglong>(snapshot->revision))},
            {QStringLiteral("phase"),snapshot->phase==can::PreviewPhase::seed?
                QStringLiteral("seed"):QStringLiteral("idir")}};
        if(pct)row.insert(QStringLiteral("rawPercentage"),*pct);
        result.append(row);
    }
    return result;
}
QVariantList AutoMatchViewModel::review_preview_match()const {
    if(!owner()||retirePreviousProject_||transfer_busy()||transfer_ready()||!canonical_selected())return {};
    const auto* amount=canonicalAction_->review_preview_amount();
    const auto* reporting=canonicalAction_->review_preview_reporting();
    return amount&&reporting?a::measured_ui_reporting(*amount,*reporting):QVariantList{};
}
QStringList AutoMatchViewModel::evaluating_dsp_types()const {
    QStringList out;
    if(!owner()||retirePreviousProject_||!candidate_activity_)return out;
    const auto searching=canonical_selected()?canonicalAction_->phase()==can::CleanProductAction::Phase::searching:
        action_.phase()==Action::Phase::searching;
    if(!searching)return out;
    const auto mask=activity_snapshot_;
    for(std::size_t i=0;i<a::candidate_activity_types.size();++i) {
        const auto type=a::candidate_activity_types[i];
        if(!(mask&a::candidate_activity_bit(type)))continue;
        out.append(QString::fromLatin1(type.data(),static_cast<qsizetype>(type.size())));
    }
    return out;
}
bool AutoMatchViewModel::breathing_active()const {
    if(!owner()||retirePreviousProject_)return false;
    if(canonical_selected())return can::ProductUiProjection{*canonicalAction_}.breathing_active();
    return action_.phase()==Action::Phase::searching||action_.phase()==Action::Phase::verifying;
}
int AutoMatchViewModel::evaluating_domain_mask()const {
    if(!breathing_active())return 0;
    const auto verifying=canonical_selected()?canonicalAction_->phase()==can::CleanProductAction::Phase::verifying:
        action_.phase()==Action::Phase::verifying;
    const auto bits=verifying?requested_domain_bits_:
        (activity_snapshot_&requested_domain_bits_);
    return static_cast<int>((bits&a::candidate_domain_mask)>>a::candidate_domain_shift);
}
void AutoMatchViewModel::refresh() {
    if(!owner()||publishing_||refreshing_)return;
    const QScopedValueRollback<bool> refreshGuard(refreshing_,true);
    refresh_offline_playback();
    if(retirePreviousProject_){
        // No result from the prior project may advance to review, Apply
        // readback or verification while replacement is being retired.
        action_.cancel();
        canonicalAction_->cancel();
        if(transfer_busy()||transfer_ready())discard_transfer_impl();
    }
    action_.poll();
    canonicalAction_->poll();
    if(retirePreviousProject_&&!action_.busy()&&!canonicalAction_->busy()&&!transfer_busy()&&!transfer_ready()){
        if(action_.can_adopt())action_.cancel();
        if(canonicalAction_->review())canonicalAction_->cancel();
        if(action_.retire_after_history_transition()&&canonicalAction_->retire_after_project_open()){
            canonicalSelected_=false;retirePreviousProject_=false;error_.clear();transfer_text_.clear();
            search_clock_running_=false;finished_search_ms_=-1;search_clock_.invalidate();
            candidate_activity_.reset();activity_snapshot_=0U;requested_domain_bits_=0U;
        }
    }
    const auto searching=canonical_selected()?canonicalAction_->phase()==can::CleanProductAction::Phase::searching:
        action_.phase()==Action::Phase::searching;
    const auto cancelling=canonical_selected()?canonicalAction_->phase()==can::CleanProductAction::Phase::cancelling:
        action_.phase()==Action::Phase::cancelling;
    activity_snapshot_=searching&&candidate_activity_?candidate_activity_->mask():0U;
    poll_transfer();
    // Never resurrect an archive after a different owner or reference, or
    // after ordinary edits invalidate the native history journal.
    if(historyEvidence_.active&&!history_context_current())historyEvidence_={};
    // Freeze search wall time on the first terminal/search-review phase.
    // M13 verification may run later and must not inflate search duration.
    if(search_clock_running_&&!searching&&!cancelling) {
        finished_search_ms_=search_clock_.elapsed();
        search_clock_running_=false;
    }
    if(!action_.busy()&&!canonicalAction_->busy()&&!transfer_busy()&&!retirePreviousProject_)timer_.stop();
    else if(!timer_.isActive())timer_.start();
    // Readiness bindings may inspect the finalized state synchronously.
    // Keep the command/poll guard alive until every direct observer returns.
    const QScopedValueRollback<bool> snapshotGuard(refresh_snapshot_ready_,true);
    emit changed();
}
} // namespace rgsml::app
