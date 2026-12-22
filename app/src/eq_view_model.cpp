#include "eq_view_model.hpp"

#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/multiband_eq_defaults.hpp>
#include <rgsml/dsp/parametric_eq_response.hpp>

#include <QUuid>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>

namespace rgsml::app {
namespace {

constexpr double kMinFreq = 20.0;
constexpr double kMaxFreqCap = 20000.0;
constexpr double kMinGain = -18.0;
constexpr double kMaxGain = 18.0;
constexpr double kMinQ = 0.10;
constexpr double kMaxQ = 12.0;
constexpr double kMinSlope = 0.10;
constexpr double kMaxSlope = 1.0;
constexpr std::size_t kResponseGridPoints = 512;

[[nodiscard]] QString filter_to_string(dsp::EqFilterType type)
{
    switch (type) {
    case dsp::EqFilterType::BELL: return QStringLiteral("BELL");
    case dsp::EqFilterType::NOTCH: return QStringLiteral("NOTCH");
    case dsp::EqFilterType::LOW_SHELF: return QStringLiteral("LOW_SHELF");
    case dsp::EqFilterType::HIGH_SHELF: return QStringLiteral("HIGH_SHELF");
    case dsp::EqFilterType::HIGH_PASS: return QStringLiteral("HIGH_PASS");
    case dsp::EqFilterType::LOW_PASS: return QStringLiteral("LOW_PASS");
    }
    return QStringLiteral("BELL");
}

[[nodiscard]] std::optional<dsp::EqFilterType> string_to_filter(const QString& str)
{
    if (str == QStringLiteral("BELL")) return dsp::EqFilterType::BELL;
    if (str == QStringLiteral("NOTCH")) return dsp::EqFilterType::NOTCH;
    if (str == QStringLiteral("LOW_SHELF")) return dsp::EqFilterType::LOW_SHELF;
    if (str == QStringLiteral("HIGH_SHELF")) return dsp::EqFilterType::HIGH_SHELF;
    if (str == QStringLiteral("HIGH_PASS")) return dsp::EqFilterType::HIGH_PASS;
    if (str == QStringLiteral("LOW_PASS")) return dsp::EqFilterType::LOW_PASS;
    return std::nullopt;
}

[[nodiscard]] QString routing_to_string(dsp::EqRouting routing)
{
    switch (routing) {
    case dsp::EqRouting::STEREO: return QStringLiteral("STEREO");
    case dsp::EqRouting::MID: return QStringLiteral("MID");
    case dsp::EqRouting::SIDE: return QStringLiteral("SIDE");
    case dsp::EqRouting::LEFT: return QStringLiteral("LEFT");
    case dsp::EqRouting::RIGHT: return QStringLiteral("RIGHT");
    }
    return QStringLiteral("STEREO");
}

[[nodiscard]] std::optional<dsp::EqRouting> string_to_routing(const QString& str)
{
    if (str == QStringLiteral("STEREO")) return dsp::EqRouting::STEREO;
    if (str == QStringLiteral("MID")) return dsp::EqRouting::MID;
    if (str == QStringLiteral("SIDE")) return dsp::EqRouting::SIDE;
    if (str == QStringLiteral("LEFT")) return dsp::EqRouting::LEFT;
    if (str == QStringLiteral("RIGHT")) return dsp::EqRouting::RIGHT;
    return std::nullopt;
}

[[nodiscard]] bool is_canonical_flat(const std::vector<dsp::EqBandParameters>& bands)
{
    if (bands.size() != 1U) {
        return false;
    }
    const auto& band = bands[0];
    if (!band.enabled() || band.filter_type() != dsp::EqFilterType::BELL || band.routing() != dsp::EqRouting::STEREO) {
        return false;
    }
    bool isFlat = false;
    std::visit(
        [&isFlat](const auto& payload) {
            using T = std::decay_t<decltype(payload)>;
            if constexpr (std::is_same_v<T, dsp::BellPayload>) {
                if (payload.frequency_hz == 1000.0 && payload.gain_db == 0.0 && payload.q == 0.707) {
                    isFlat = true;
                }
            }
        },
        band.payload());
    return isFlat;
}

[[nodiscard]] EqViewModel::DraftBand band_to_draft(const dsp::EqBandParameters& band)
{
    EqViewModel::DraftBand draft;
    draft.band_id = band.band_id();
    draft.enabled = band.enabled();
    draft.filter_type = band.filter_type();
    draft.routing = band.routing();

    std::visit(
        [&draft](const auto& payload) {
            using T = std::decay_t<decltype(payload)>;
            if constexpr (std::is_same_v<T, dsp::BellPayload>) {
                draft.frequency_hz = payload.frequency_hz;
                draft.gain_db = payload.gain_db;
                draft.q = payload.q;
            } else if constexpr (std::is_same_v<T, dsp::NotchPayload>) {
                draft.frequency_hz = payload.frequency_hz;
                draft.q = payload.q;
            } else if constexpr (std::is_same_v<T, dsp::ShelfPayload>) {
                draft.frequency_hz = payload.frequency_hz;
                draft.gain_db = payload.gain_db;
                draft.shelf_slope = payload.shelf_slope;
            } else if constexpr (std::is_same_v<T, dsp::PassPayload>) {
                draft.frequency_hz = payload.frequency_hz;
                draft.slope_db_per_octave = payload.slope_db_per_octave;
            }
        },
        band.payload());

    draft.frequency_text = QString::number(draft.frequency_hz);
    draft.gain_text = (std::trunc(draft.gain_db) == draft.gain_db ? QString::number(draft.gain_db, 'f', 1) : QString::number(draft.gain_db));
    draft.q_text = QString::number(draft.q);
    draft.shelf_slope_text = QString::number(draft.shelf_slope);

    return draft;
}

}  // namespace

EqViewModel::EqViewModel(
    MasteringChainState* chainState,
    MasteringPreviewController* previewController,
    IdGenerator idGenerator,
    QObject* parent,
    std::optional<dsp::ModuleInstanceId> targetInstance)
    : QObject(parent)
    , externalChainState_(chainState)
    , externalPreviewController_(previewController)
    , idGenerator_(std::move(idGenerator))
    , targetInstance_(targetInstance)
{
    if (!idGenerator_) {
        idGenerator_ = [] {
            const auto str = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
            return *core::Uuid::parse(str).value();
        };
    }

    if (!externalChainState_) {
        auto registry = dsp::ModuleRegistry::create_dsp_package_v1();
        const auto chain_id = *core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value();
        const auto gain_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value()).value();
        const auto eq_id = *dsp::ModuleInstanceId::from_uuid(*core::Uuid::parse(QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString()).value()).value();
        auto defaultState = MasteringChainState::create_default(*registry.value(), chain_id, gain_id, eq_id);
        ownedChainState_ = std::make_unique<MasteringChainState>(std::move(*defaultState.value()));
    }

    if (!externalPreviewController_) {
        ownedPreviewController_ = std::make_unique<MasteringPreviewController>(&active_chain_state());
    } else if (!targetInstance_ && externalChainState_ && !externalPreviewController_->preview_generation()) {
        externalPreviewController_->set_chain_state(externalChainState_);
    }

    // Capture the typed editor identity once. A retired MBEQ editor must
    // never fall back to the primary PEQ or adopt a different DSP type.
    multiband_ = targetInstance_ &&
        active_chain_state().parameters_for_instance<dsp::MultiBandEqParameters>(*targetInstance_) != nullptr;
    connect(&active_preview_controller(), &MasteringPreviewController::changed, this, &EqViewModel::changed);

    const auto* authBands = authoritative_bands();
    if (authBands && !authBands->empty()) {
        committedBands_ = *authBands;
        selectedIndex_ = 0;
        draftBand_ = band_to_draft(committedBands_[0]);
    } else {
        const auto firstBandId = idGenerator_();
        draftBand_ = make_default_band(firstBandId);
        auto firstBandParam = make_band_parameters(draftBand_, kMaxFreqCap);
        Q_ASSERT(firstBandParam.has_value());
        committedBands_.push_back(*firstBandParam);

        auto paramsRes = make_eq_payload(committedBands_);
        Q_ASSERT(paramsRes);
        if(!targetInstance_)static_cast<void>(write_eq(*paramsRes.value()));
    }

    update_response_grid();
    update_validation_state();
}

EqViewModel::EqViewModel(
    PreparedSnapshotProvider snapshotProvider,
    ProcessedRealizationPublisher publisher,
    IdGenerator idGenerator,
    QObject* parent)
    : EqViewModel(nullptr, nullptr, std::move(idGenerator), parent)
{
    ownedPreviewController_->set_snapshot_provider(std::move(snapshotProvider));
    ownedPreviewController_->set_publisher(std::move(publisher));
    update_response_grid();
}

MasteringChainState& EqViewModel::active_chain_state() const noexcept
{
    return externalChainState_ ? *externalChainState_ : *ownedChainState_;
}

MasteringPreviewController& EqViewModel::active_preview_controller() const noexcept
{
    return externalPreviewController_ ? *externalPreviewController_ : *ownedPreviewController_;
}

void EqViewModel::set_preview_executor(PreviewExecutor executor)
{
    active_preview_controller().set_preview_executor(std::move(executor));
}

int EqViewModel::band_count() const noexcept
{
    return static_cast<int>(committedBands_.size());
}

int EqViewModel::selected_index() const noexcept
{
    return static_cast<int>(selectedIndex_);
}

QString EqViewModel::selected_band_id() const
{
    return QString::fromStdString(draftBand_.band_id.to_string());
}

bool EqViewModel::enabled() const noexcept
{
    return draftBand_.enabled;
}

QString EqViewModel::filter_label() const
{
    return filter_to_string(draftBand_.filter_type);
}

QString EqViewModel::routing_label() const
{
    return routing_to_string(draftBand_.routing);
}

double EqViewModel::frequency() const noexcept
{
    return draftBand_.frequency_hz;
}

double EqViewModel::gain() const noexcept
{
    return draftBand_.gain_db;
}

double EqViewModel::q() const noexcept
{
    return draftBand_.q;
}

double EqViewModel::shelf_slope() const noexcept
{
    return draftBand_.shelf_slope;
}

QString EqViewModel::frequency_text() const
{
    return draftBand_.frequency_text;
}

QString EqViewModel::gain_text() const
{
    return draftBand_.gain_text;
}

QString EqViewModel::q_text() const
{
    // Keep typed raw text (including invalid syntax) while editing. All
    // programmatic displays use fixed width without altering stored Q.
    return draftBand_.q_text_is_user_input ? draftBand_.q_text : QString::number(draftBand_.q, 'f', 3);
}

QString EqViewModel::shelf_slope_text() const
{
    return draftBand_.shelf_slope_text;
}

int EqViewModel::slope_db_per_oct() const noexcept
{
    return static_cast<int>(draftBand_.slope_db_per_octave);
}

bool EqViewModel::gain_applicable() const noexcept
{
    return draftBand_.filter_type == dsp::EqFilterType::BELL
        || draftBand_.filter_type == dsp::EqFilterType::LOW_SHELF
        || draftBand_.filter_type == dsp::EqFilterType::HIGH_SHELF;
}

bool EqViewModel::q_applicable() const noexcept
{
    return draftBand_.filter_type == dsp::EqFilterType::BELL
        || draftBand_.filter_type == dsp::EqFilterType::NOTCH;
}

bool EqViewModel::shelf_slope_applicable() const noexcept
{
    return draftBand_.filter_type == dsp::EqFilterType::LOW_SHELF
        || draftBand_.filter_type == dsp::EqFilterType::HIGH_SHELF;
}

bool EqViewModel::slope_applicable() const noexcept
{
    return draftBand_.filter_type == dsp::EqFilterType::HIGH_PASS
        || draftBand_.filter_type == dsp::EqFilterType::LOW_PASS;
}

int EqViewModel::maximum_band_count() const noexcept
{
    return multiband_ ? static_cast<int>(dsp::MultiBandEqParameters::maximum_bands) : 6;
}

bool EqViewModel::fixed_band_bank() const noexcept
{
    const auto& native=active_chain_state().native_mbeq_instance_id();
    return multiband_ && native && *native==instance_id();
}

bool EqViewModel::add_available() const noexcept
{
    return !fixed_band_bank() && committedBands_.size() < static_cast<std::size_t>(maximum_band_count());
}

bool EqViewModel::remove_available() const noexcept
{
    return !fixed_band_bank() && committedBands_.size() > 1U;
}

bool EqViewModel::route_available() const noexcept
{
    return !is_mono_prepared();
}

bool EqViewModel::mixed_routing() const noexcept
{
    std::set<dsp::EqRouting> activeRoutings;
    for (const auto& band : committedBands_) {
        if (band.enabled()) {
            activeRoutings.insert(band.routing());
        }
    }
    return activeRoutings.size() > 1U;
}

bool EqViewModel::is_default() const noexcept
{
    const auto& native=active_chain_state().native_mbeq_instance_id();
    if(native&&*native==instance_id()){
        const auto* params=active_chain_state().parameters_for_instance<dsp::MultiBandEqParameters>(instance_id());
        return params&&dsp::is_native_mbeq_neutral(*params)&&bypass();
    }
    return is_canonical_flat(committedBands_);
}

bool EqViewModel::bypass() const noexcept
{
    const auto& state = active_chain_state();
    const auto res = state.is_bypassed(instance_id());
    return res ? *res.value() : false;
}

bool EqViewModel::can_undo() const noexcept
{
    return !undoStack_.empty();
}

bool EqViewModel::can_redo() const noexcept
{
    return !redoStack_.empty();
}

QVariantList EqViewModel::band_summaries() const
{
    QVariantList list;
    list.reserve(static_cast<qsizetype>(committedBands_.size()));
    for (std::size_t i = 0; i < committedBands_.size(); ++i) {
        const auto& band = committedBands_[i];
        QVariantMap map;
        map.insert(QStringLiteral("index"), static_cast<int>(i));
        map.insert(QStringLiteral("bandId"), QString::fromStdString(band.band_id().to_string()));
        map.insert(QStringLiteral("enabled"), band.enabled());
        map.insert(QStringLiteral("filter"), filter_to_string(band.filter_type()));
        map.insert(QStringLiteral("routing"), routing_to_string(band.routing()));

        double freq = 1000.0;
        double gainVal = 0.0;
        bool gainApp = false;

        std::visit(
            [&freq, &gainVal, &gainApp](const auto& payload) {
                using T = std::decay_t<decltype(payload)>;
                if constexpr (std::is_same_v<T, dsp::BellPayload>) {
                    freq = payload.frequency_hz;
                    gainVal = payload.gain_db;
                    gainApp = true;
                } else if constexpr (std::is_same_v<T, dsp::NotchPayload>) {
                    freq = payload.frequency_hz;
                    gainApp = false;
                } else if constexpr (std::is_same_v<T, dsp::ShelfPayload>) {
                    freq = payload.frequency_hz;
                    gainVal = payload.gain_db;
                    gainApp = true;
                } else if constexpr (std::is_same_v<T, dsp::PassPayload>) {
                    freq = payload.frequency_hz;
                    gainApp = false;
                }
            },
            band.payload());

        if (i == selectedIndex_) {
            freq = draftBand_.frequency_hz;
            gainVal = draftBand_.gain_db;
            gainApp = gain_applicable();
        }

        map.insert(QStringLiteral("frequency"), freq);
        map.insert(QStringLiteral("gain"), gainVal);
        map.insert(QStringLiteral("gainApplicable"), gainApp);

        list.append(map);
    }
    return list;
}

QString EqViewModel::validation_field() const
{
    return validationField_;
}

QString EqViewModel::validation_message() const
{
    return validationMessage_;
}

quint64 EqViewModel::preview_generation() const noexcept
{
    return active_preview_controller().preview_generation();
}

QString EqViewModel::preview_status() const
{
    return active_preview_controller().preview_status();
}

QString EqViewModel::preview_error() const
{
    return active_preview_controller().preview_error();
}

QVariantList EqViewModel::selected_band_response_points() const
{
    return responseGrid_;
}

QVariantList EqViewModel::combined_response_points() const
{
    return combinedResponseGrid_;
}

bool EqViewModel::show_combined_response() const noexcept
{
    return showCombinedResponse_;
}

void EqViewModel::setShowCombinedResponse(bool show)
{
    if (showCombinedResponse_ == show) {
        return;
    }
    showCombinedResponse_ = show;
    emit changed(); // View state only: no undo snapshot, no audio preview request
}

dsp::ModuleInstanceId EqViewModel::instance_id() const noexcept
{
    return targetInstance_.value_or(active_chain_state().eq_instance_id());
}

bool EqViewModel::instance_current() const noexcept
{
    return authoritative_bands()!=nullptr;
}

bool EqViewModel::editor_authority_current() const noexcept
{
    // Reject a stale per-instance draft rather than writing another graph
    // or silently replacing newer parameters on this UUID.
    const auto* bands=authoritative_bands();
    return bands&&(!targetInstance_||*bands==committedBands_);
}

const dsp::ParametricEqParameters& EqViewModel::committed_parameters() const noexcept
{
    const auto* params=active_chain_state().parameters_for_instance<dsp::ParametricEqParameters>(instance_id());
    if(params)return *params;
    static const auto empty=*dsp::ParametricEqParameters::create_legacy_default().value();
    return empty; // inert display for a retired instance, never primary state
}

const std::vector<dsp::EqBandParameters>* EqViewModel::authoritative_bands() const noexcept
{
    const auto& state=active_chain_state();
    if(multiband_) {
        const auto* params=state.parameters_for_instance<dsp::MultiBandEqParameters>(instance_id());
        return params?&params->bands():nullptr;
    }
    const auto* params=state.parameters_for_instance<dsp::ParametricEqParameters>(instance_id());
    return params?&params->bands():nullptr;
}

core::Result<dsp::ModuleParameterPayload> EqViewModel::make_eq_payload(
    const std::vector<dsp::EqBandParameters>& bands) const
{
    using R=core::Result<dsp::ModuleParameterPayload>;
    if(multiband_) {
        const auto p=dsp::MultiBandEqParameters::create(bands);
        if(!p)return R::failure(*p.error());
        return R::success(dsp::ModuleParameterPayload{*p.value()});
    }
    const auto p=dsp::ParametricEqParameters::create(bands);
    if(!p)return R::failure(*p.error());
    return R::success(dsp::ModuleParameterPayload{*p.value()});
}

core::Status EqViewModel::write_eq(const dsp::ModuleParameterPayload& params,std::optional<bool> bypass)
{
    auto& state=active_chain_state();
    if(targetInstance_)return state.set_instance_state(*targetInstance_,params,bypass);
    const auto* peq=std::get_if<dsp::ParametricEqParameters>(&params);
    if(!peq)return core::Status::failure(core::Error{core::ErrorCode::InvalidArgument,
        "Primary PEQ editor requires six-band PEQ parameters."});
    const auto status=state.set_parametric_eq_parameters(*peq);
    if(!status||!bypass)return status;
    return state.set_user_bypass(instance_id(),*bypass);
}

std::uint64_t EqViewModel::stale_results_discarded() const noexcept
{
    return active_preview_controller().stale_results_discarded();
}

void EqViewModel::selectBand(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= committedBands_.size()) {
        return;
    }
    if (static_cast<std::size_t>(index) == selectedIndex_) {
        return;
    }
    selectedIndex_ = static_cast<std::size_t>(index);
    draftBand_ = band_to_draft(committedBands_[selectedIndex_]);
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::addBand()
{
    if (!editor_authority_current()||!add_available()) {
        return;
    }
    const auto preState = capture_current_snapshot();
    const auto newId = idGenerator_();
    auto defaultDraft = make_default_band(newId);
    auto newParam = make_band_parameters(defaultDraft, max_frequency_hz());
    if (!newParam) {
        return;
    }
    auto candidateBands=committedBands_;
    candidateBands.push_back(*newParam);
    auto paramsRes=make_eq_payload(candidateBands);
    if(!paramsRes||!write_eq(*paramsRes.value()))return;
    push_undo_snapshot(preState);
    committedBands_=std::move(candidateBands);

    selectedIndex_ = committedBands_.size() - 1U;
    draftBand_ = defaultDraft;

    update_response_grid();
    update_validation_state();
    emit changed();
    request_preview();
}

void EqViewModel::removeSelectedBand()
{
    if (!editor_authority_current()||!remove_available()) {
        return;
    }
    const auto preState = capture_current_snapshot();
    auto candidateBands = committedBands_;
    candidateBands.erase(candidateBands.begin() + selectedIndex_);
    auto paramsRes = make_eq_payload(candidateBands);
    if (!paramsRes) {
        return;
    }
    if(!write_eq(*paramsRes.value()))return;
    push_undo_snapshot(preState);
    committedBands_ = std::move(candidateBands);

    if (selectedIndex_ >= committedBands_.size()) {
        selectedIndex_ = committedBands_.size() - 1U;
    }
    draftBand_ = band_to_draft(committedBands_[selectedIndex_]);

    update_response_grid();
    emit changed();
    request_preview();
}

void EqViewModel::setEnabled(bool enabledVal)
{
    if (draftBand_.enabled == enabledVal) {
        return;
    }
    draftBand_.enabled = enabledVal;
    commitDraft();
}

void EqViewModel::setFilter(const QString& filterStr)
{
    const auto filterOpt = string_to_filter(filterStr);
    if (!filterOpt || *filterOpt == draftBand_.filter_type) {
        return;
    }

    draftBand_.filter_type = *filterOpt;
    switch (draftBand_.filter_type) {
    case dsp::EqFilterType::BELL:
        draftBand_.gain_db = 0.0;
        draftBand_.gain_text = QStringLiteral("0.0");
        draftBand_.q = 0.707;
        draftBand_.q_text = QStringLiteral("0.707");
        draftBand_.q_text_is_user_input = false;
        break;
    case dsp::EqFilterType::NOTCH:
        draftBand_.q = 0.707;
        draftBand_.q_text = QStringLiteral("0.707");
        draftBand_.q_text_is_user_input = false;
        break;
    case dsp::EqFilterType::LOW_SHELF:
    case dsp::EqFilterType::HIGH_SHELF:
        draftBand_.gain_db = 0.0;
        draftBand_.gain_text = QStringLiteral("0.0");
        draftBand_.shelf_slope = 1.0;
        draftBand_.shelf_slope_text = QStringLiteral("1");
        break;
    case dsp::EqFilterType::HIGH_PASS:
    case dsp::EqFilterType::LOW_PASS:
        draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_12;
        break;
    }

    commitDraft();
}

void EqViewModel::setRouting(const QString& routingStr)
{
    const auto routeOpt = string_to_routing(routingStr);
    if (!routeOpt || *routeOpt == draftBand_.routing) {
        return;
    }
    if (is_mono_prepared() && *routeOpt != dsp::EqRouting::STEREO) {
        return;
    }
    draftBand_.routing = *routeOpt;
    commitDraft();
}

void EqViewModel::setBypass(bool bypassVal)
{
    if (!editor_authority_current()||bypass() == bypassVal) return;
    const auto preState = capture_current_snapshot();
    auto& state = active_chain_state();
    if(!state.set_user_bypass(instance_id(),bypassVal))return;
    push_undo_snapshot(preState);

    emit changed();
    request_preview();
}

void EqViewModel::undo()
{
    if (undoStack_.empty()) {
        return;
    }
    if(!editor_authority_current())return;
    const auto preState = capture_current_snapshot();
    const auto prevSnapshot = undoStack_.back();
    if(!restore_snapshot(prevSnapshot))return;
    undoStack_.pop_back();
    redoStack_.push_back(preState);
    emit changed();
    request_preview();
}

void EqViewModel::redo()
{
    if (redoStack_.empty()) {
        return;
    }
    if(!editor_authority_current())return;
    const auto preState = capture_current_snapshot();
    const auto nextSnapshot = redoStack_.back();
    if(!restore_snapshot(nextSnapshot))return;
    redoStack_.pop_back();
    undoStack_.push_back(preState);
    emit changed();
    request_preview();
}

void EqViewModel::resetToFlat()
{
    if(!editor_authority_current())return;
    const auto& native=active_chain_state().native_mbeq_instance_id();
    if(multiband_&&native&&*native==instance_id()){
        const auto* authoritative=active_chain_state().parameters_for_instance<dsp::MultiBandEqParameters>(*native);
        if(!authoritative)return;
        if(dsp::is_native_mbeq_neutral(*authoritative)&&bypass())return;
        const auto prior=capture_current_snapshot();
        std::vector<core::Uuid> ids;
        for(const auto& band:authoritative->bands())ids.push_back(band.band_id());
        while(ids.size()<32U)ids.push_back(idGenerator_());
        const auto neutral=dsp::native_mbeq_neutral(ids);
        if(!neutral||!write_eq(dsp::ModuleParameterPayload{*neutral.value()},true))return;
        push_undo_snapshot(prior);
        committedBands_=neutral.value()->bands();
        selectedIndex_=0;
        draftBand_=band_to_draft(committedBands_.front());
        update_response_grid();
        update_validation_state();
        emit changed();
        request_preview();
        return;
    }
    if (is_canonical_flat(committedBands_) && !bypass()) {
        return; // Already canonical Flat AND not bypassed: true no-op
    }

    const auto preState = capture_current_snapshot();
    const auto defaultId = idGenerator_();
    auto flatDraft = make_default_band(defaultId);
    auto flatParam = make_band_parameters(flatDraft, max_frequency_hz());
    if (!flatParam) {
        return;
    }

    auto paramsRes=make_eq_payload({*flatParam});
    if(!paramsRes||!write_eq(*paramsRes.value(),false))return;
    push_undo_snapshot(preState);
    committedBands_={*flatParam};

    selectedIndex_ = 0;
    draftBand_ = flatDraft;

    update_response_grid();
    update_validation_state();
    emit changed();
    request_preview();
}

void EqViewModel::resetForNewSource()
{
    if(!instance_current())return;
    const auto& native=active_chain_state().native_mbeq_instance_id();
    if(multiband_&&native&&*native==instance_id()){
        resetToFlat();
        undoStack_.clear();redoStack_.clear();
        emit changed();
        return;
    }
    const auto defaultId = idGenerator_();
    const auto nextDraft = make_default_band(defaultId);
    const auto firstBandParam = make_band_parameters(nextDraft, max_frequency_hz());
    if(!firstBandParam)return;
    const auto paramsRes=make_eq_payload({*firstBandParam});
    if(!paramsRes||!write_eq(*paramsRes.value(),false))return;
    committedBands_={*firstBandParam};
    draftBand_=nextDraft;

    selectedIndex_ = 0;

    undoStack_.clear();
    redoStack_.clear();

    update_response_grid();
    update_validation_state();
    emit changed();
    request_preview();
}

void EqViewModel::refreshFromAuthority()
{
    const auto* authBands = authoritative_bands();
    if (authBands && !authBands->empty()) {
        committedBands_ = *authBands;
        selectedIndex_ = 0;
        draftBand_ = band_to_draft(committedBands_[0]);
    } else {
        const auto defaultId = idGenerator_();
        draftBand_ = make_default_band(defaultId);
        auto firstBandParam = make_band_parameters(draftBand_, max_frequency_hz());
        if (firstBandParam) {
            committedBands_ = { *firstBandParam };
        }
        selectedIndex_ = 0;
    }

    undoStack_.clear();
    redoStack_.clear();

    validationField_.clear();
    validationMessage_.clear();

    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::setDraftFrequency(double frequencyVal)
{
    setDraftFrequencyText(QString::number(frequencyVal));
}

void EqViewModel::setDraftGain(double gainVal)
{
    setDraftGainText((std::trunc(gainVal) == gainVal ? QString::number(gainVal, 'f', 1) : QString::number(gainVal)));
}

void EqViewModel::setDraftQ(double qVal)
{
    set_draft_q_text(QString::number(qVal), false);
}

void EqViewModel::setDraftShelfSlope(double shelfSlopeVal)
{
    setDraftShelfSlopeText(QString::number(shelfSlopeVal));
}

void EqViewModel::setDraftFieldValue(const QString& fieldName, double value)
{
    if (!std::isfinite(value)) return;
    if (fieldName == QStringLiteral("frequency")) {
        setDraftFrequency(value);
    } else if (fieldName == QStringLiteral("gain") && gain_applicable()) {
        setDraftGain(value);
    } else if (fieldName == QStringLiteral("q") && q_applicable()) {
        setDraftQ(value);
    } else if (fieldName == QStringLiteral("shelfSlope") && shelf_slope_applicable()) {
        setDraftShelfSlope(value);
    }
}

double EqViewModel::maximum_frequency_hz() const noexcept
{
    return max_frequency_hz();
}

void EqViewModel::setDraftFrequencyText(const QString& text)
{
    draftBand_.frequency_text = text;
    bool ok = false;
    const double val = text.toDouble(&ok);
    if (ok && std::isfinite(val)) {
        draftBand_.frequency_hz = val;
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::setDraftGainText(const QString& text)
{
    draftBand_.gain_text = text;
    bool ok = false;
    const double val = text.toDouble(&ok);
    if (ok && std::isfinite(val)) {
        draftBand_.gain_db = val;
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::setDraftQText(const QString& text)
{
    set_draft_q_text(text, true);
}

void EqViewModel::set_draft_q_text(const QString& text, bool userInput)
{
    draftBand_.q_text_is_user_input = userInput;
    draftBand_.q_text = text;
    bool ok = false;
    const double val = text.toDouble(&ok);
    if (ok && std::isfinite(val)) {
        draftBand_.q = val;
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::setDraftShelfSlopeText(const QString& text)
{
    draftBand_.shelf_slope_text = text;
    bool ok = false;
    const double val = text.toDouble(&ok);
    if (ok && std::isfinite(val)) {
        draftBand_.shelf_slope = val;
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::setDraftSlopeDbPerOct(int slope)
{
    switch (slope) {
    case 6: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_6; break;
    case 12: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_12; break;
    case 18: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_18; break;
    case 24: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_24; break;
    case 36: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_36; break;
    case 48: draftBand_.slope_db_per_octave = dsp::SlopeDbPerOctave::DB_48; break;
    default: return;
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

bool EqViewModel::commitDraft()
{
    if(!editor_authority_current()||selectedIndex_>=committedBands_.size())return false;
    // Focus loss, Enter and graph release may commit a completely untouched
    // field. Compare the full draft before parsing rounded display text.
    if(selectedIndex_<committedBands_.size()&&
       draftBand_==band_to_draft(committedBands_[selectedIndex_])) {
        update_validation_state();
        emit changed();
        return validationField_.isEmpty();
    }
    update_validation_state();
    if (!validationField_.isEmpty()) {
        emit changed();
        return false;
    }

    // Preserve exact committed values for fields not touched by this edit.
    // Their display strings may be rounded (notably the native 32-band centres).
    const auto priorDraft = band_to_draft(committedBands_[selectedIndex_]);
    const auto unchanged = [](double value, const QString& text, double priorValue, const QString& priorText) {
        return value == priorValue && text == priorText;
    };
    bool ok = false;

    const double freqVal = draftBand_.frequency_text.toDouble(&ok);
    if (!ok || !std::isfinite(freqVal)) {
        return false;
    }
    if (!unchanged(draftBand_.frequency_hz,draftBand_.frequency_text,priorDraft.frequency_hz,priorDraft.frequency_text))
        draftBand_.frequency_hz = freqVal;

    if (gain_applicable()) {
        const double g = draftBand_.gain_text.toDouble(&ok);
        if (!ok || !std::isfinite(g)) {
            return false;
        }
        if (!unchanged(draftBand_.gain_db,draftBand_.gain_text,priorDraft.gain_db,priorDraft.gain_text))
            draftBand_.gain_db = g;
    }

    if (q_applicable()) {
        const double qVal = draftBand_.q_text.toDouble(&ok);
        if (!ok || !std::isfinite(qVal)) {
            return false;
        }
        if (!unchanged(draftBand_.q,draftBand_.q_text,priorDraft.q,priorDraft.q_text))
            draftBand_.q = qVal;
    }

    if (shelf_slope_applicable()) {
        const double sVal = draftBand_.shelf_slope_text.toDouble(&ok);
        if (!ok || !std::isfinite(sVal)) {
            return false;
        }
        if (!unchanged(draftBand_.shelf_slope,draftBand_.shelf_slope_text,priorDraft.shelf_slope,priorDraft.shelf_slope_text))
            draftBand_.shelf_slope = sVal;
    }

    const bool retainedNeutral = multiband_ && draftBand_.frequency_hz == priorDraft.frequency_hz &&
        draftBand_.filter_type == dsp::EqFilterType::BELL &&
        draftBand_.routing == dsp::EqRouting::STEREO && draftBand_.gain_db == 0.0;
    auto bandParamOpt = make_band_parameters(draftBand_, retainedNeutral ? kMaxFreqCap : max_frequency_hz());
    if (!bandParamOpt) {
        return false;
    }

    auto candidateBands = committedBands_;
    candidateBands[selectedIndex_] = *bandParamOpt;

    auto candidateParamsRes = make_eq_payload(candidateBands);
    if (!candidateParamsRes) {
        return false;
    }

    const bool changedParameters=candidateBands!=committedBands_;
    if(changedParameters) {
        const auto preState=capture_current_snapshot();
        const auto status=write_eq(*candidateParamsRes.value());
        if(!status)return false;
        push_undo_snapshot(preState);
        committedBands_=std::move(candidateBands);
    }

    // Format raw text fields canonically after valid commit
    draftBand_.frequency_text = QString::number(draftBand_.frequency_hz);
    draftBand_.gain_text = (std::trunc(draftBand_.gain_db) == draftBand_.gain_db ? QString::number(draftBand_.gain_db, 'f', 1) : QString::number(draftBand_.gain_db));
    draftBand_.q_text = QString::number(draftBand_.q);
    draftBand_.q_text_is_user_input = false;
    draftBand_.shelf_slope_text = QString::number(draftBand_.shelf_slope);

    update_response_grid();
    update_validation_state();
    emit changed();
    if(changedParameters)request_preview();
    return true;
}

void EqViewModel::cancelDraft()
{
    draftBand_ = band_to_draft(committedBands_[selectedIndex_]);
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::graphDrag(double frequencyVal, double gainVal)
{
    if (!std::isfinite(frequencyVal) || !std::isfinite(gainVal)) return;
    frequencyVal = std::clamp(frequencyVal, kMinFreq, max_frequency_hz());
    gainVal = std::clamp(gainVal, kMinGain, kMaxGain);
    draftBand_.frequency_hz = frequencyVal;
    draftBand_.frequency_text = QString::number(frequencyVal, 'g', 12);
    if (gain_applicable()) {
        draftBand_.gain_db = gainVal;
        draftBand_.gain_text = (std::trunc(gainVal) == gainVal ? QString::number(gainVal, 'f', 1) : QString::number(gainVal));
    }
    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::graphRelease()
{
    if (!commitDraft() && selectedIndex_ < committedBands_.size()) cancelDraft();
}

void EqViewModel::adjustSecondaryParameter(int steps, bool shiftPressed)
{
    if (steps == 0) {
        return;
    }

    switch (draftBand_.filter_type) {
    case dsp::EqFilterType::BELL:
    case dsp::EqFilterType::NOTCH: {
        // Q multiplicative adjustment: normal ~3% per notch, Shift ~0.8% per notch
        const double factor = shiftPressed ? 1.008 : 1.03;
        double newQ = draftBand_.q * std::pow(factor, steps);
        newQ = std::clamp(newQ, kMinQ, kMaxQ);
        draftBand_.q = newQ;
        draftBand_.q_text = QString::number(newQ, 'f', 3);
        draftBand_.q_text_is_user_input = false;
        break;
    }
    case dsp::EqFilterType::LOW_SHELF:
    case dsp::EqFilterType::HIGH_SHELF: {
        // Shelf slope linear adjustment: normal ~0.05, Shift ~0.01
        const double stepVal = shiftPressed ? 0.01 : 0.05;
        double newSlope = draftBand_.shelf_slope + steps * stepVal;
        newSlope = std::clamp(newSlope, kMinSlope, kMaxSlope);
        draftBand_.shelf_slope = newSlope;
        draftBand_.shelf_slope_text = QString::number(newSlope, 'f', 2);
        break;
    }
    case dsp::EqFilterType::HIGH_PASS:
    case dsp::EqFilterType::LOW_PASS: {
        // Slope dB/oct discrete steps: 6, 12, 18, 24, 36, 48
        const std::array<int, 6> slopes{6, 12, 18, 24, 36, 48};
        int currentVal = static_cast<int>(draftBand_.slope_db_per_octave);
        auto it = std::find(slopes.begin(), slopes.end(), currentVal);
        int idx = (it != slopes.end()) ? static_cast<int>(std::distance(slopes.begin(), it)) : 1;
        idx = std::clamp(idx + (steps > 0 ? 1 : -1), 0, static_cast<int>(slopes.size() - 1));
        setDraftSlopeDbPerOct(slopes[static_cast<std::size_t>(idx)]);
        return;
    }
    }

    update_response_grid();
    update_validation_state();
    emit changed();
}

void EqViewModel::trigger_preview()
{
    update_response_grid();
    update_validation_state();
    request_preview();
}

core::SampleRate EqViewModel::current_sample_rate() const noexcept
{
    const auto& provider = active_preview_controller().snapshot_provider();
    if (provider) {
        const auto snapshot = provider();
        if (snapshot) {
            return snapshot->view().format().sample_rate();
        }
    }
    return *core::SampleRate::create(48000).value();
}

bool EqViewModel::is_mono_prepared() const noexcept
{
    const auto& provider = active_preview_controller().snapshot_provider();
    if (provider) {
        const auto snapshot = provider();
        if (snapshot) {
            return snapshot->view().format().channel_layout() == audio::ChannelLayout::MONO_C;
        }
    }
    return false;
}

double EqViewModel::max_frequency_hz() const noexcept
{
    const double Fs = static_cast<double>(current_sample_rate().value());
    return std::min(kMaxFreqCap, 0.45 * Fs);
}

EqViewModel::DraftBand EqViewModel::make_default_band(core::Uuid id) noexcept
{
    return DraftBand{
        .band_id = id,
        .enabled = true,
        .filter_type = dsp::EqFilterType::BELL,
        .routing = dsp::EqRouting::STEREO,
        .frequency_hz = 1000.0,
        .gain_db = 0.0,
        .q = 0.707,
        .shelf_slope = 1.0,
        .frequency_text = QStringLiteral("1000"),
        .gain_text = QStringLiteral("0.0"),
        .q_text = QStringLiteral("0.707"),
        .shelf_slope_text = QStringLiteral("1"),
        .slope_db_per_octave = dsp::SlopeDbPerOctave::DB_12,
    };
}

std::optional<dsp::EqBandParameters> EqViewModel::make_band_parameters(
    const DraftBand& draft,
    double max_freq)
{
    if (!std::isfinite(draft.frequency_hz)
        || draft.frequency_hz < kMinFreq
        || draft.frequency_hz > max_freq) {
        return std::nullopt;
    }

    dsp::EqBandPayload payload;
    switch (draft.filter_type) {
    case dsp::EqFilterType::BELL:
        if (!std::isfinite(draft.gain_db) || draft.gain_db < kMinGain || draft.gain_db > kMaxGain
            || !std::isfinite(draft.q) || draft.q < kMinQ || draft.q > kMaxQ) {
            return std::nullopt;
        }
        payload = dsp::BellPayload{draft.frequency_hz, draft.gain_db, draft.q};
        break;
    case dsp::EqFilterType::NOTCH:
        if (!std::isfinite(draft.q) || draft.q < kMinQ || draft.q > kMaxQ) {
            return std::nullopt;
        }
        payload = dsp::NotchPayload{draft.frequency_hz, draft.q};
        break;
    case dsp::EqFilterType::LOW_SHELF:
    case dsp::EqFilterType::HIGH_SHELF:
        if (!std::isfinite(draft.gain_db) || draft.gain_db < kMinGain || draft.gain_db > kMaxGain
            || !std::isfinite(draft.shelf_slope) || draft.shelf_slope < kMinSlope || draft.shelf_slope > kMaxSlope) {
            return std::nullopt;
        }
        payload = dsp::ShelfPayload{draft.frequency_hz, draft.gain_db, draft.shelf_slope};
        break;
    case dsp::EqFilterType::HIGH_PASS:
    case dsp::EqFilterType::LOW_PASS:
        payload = dsp::PassPayload{draft.frequency_hz, draft.slope_db_per_octave};
        break;
    }

    auto result = dsp::EqBandParameters::create(
        draft.band_id, draft.enabled, draft.filter_type, draft.routing, payload);
    if (!result) {
        return std::nullopt;
    }
    return *result.value();
}

void EqViewModel::update_response_grid()
{
    responseGrid_.clear();
    combinedResponseGrid_.clear();

    // Retain the saved nominal centre of an untouched neutral stereo MBEQ
    // band even when a lower-rate source cannot process that frequency.
    const bool retainedNeutral = multiband_ && selectedIndex_ < committedBands_.size() &&
        draftBand_.frequency_hz == band_to_draft(committedBands_[selectedIndex_]).frequency_hz &&
        draftBand_.frequency_text == band_to_draft(committedBands_[selectedIndex_]).frequency_text &&
        draftBand_.filter_type == dsp::EqFilterType::BELL &&
        draftBand_.routing == dsp::EqRouting::STEREO && draftBand_.gain_db == 0.0;
    const auto selectedBandOpt = make_band_parameters(draftBand_, retainedNeutral ? kMaxFreqCap : max_frequency_hz());

    const double minF = kMinFreq;
    const double maxF = max_frequency_hz();
    const double logMin = std::log(minF);
    const double logMax = std::log(maxF);

    std::vector<double> freqs;
    freqs.reserve(kResponseGridPoints + 256);

    // 1. Baseline log-spaced points
    for (std::size_t i = 0; i < kResponseGridPoints; ++i) {
        if (i == 0) {
            freqs.push_back(minF);
        } else if (i == kResponseGridPoints - 1) {
            freqs.push_back(maxF);
        } else {
            const double frac = static_cast<double>(i) / static_cast<double>(kResponseGridPoints - 1);
            const double f = std::exp(logMin + frac * (logMax - logMin));
            freqs.push_back(std::clamp(f, minF, maxF));
        }
    }

    auto inject_high_q_refinement = [&](double cf, double qVal) {
        if (qVal > 1.0 && cf >= minF && cf <= maxF) {
            const double bandwidthFrac = 1.0 / std::max(0.1, qVal);
            const std::array<double, 12> localRatios{
                1.0 - 0.5 * bandwidthFrac, 1.0 - 0.25 * bandwidthFrac,
                1.0 - 0.1 * bandwidthFrac, 1.0 - 0.05 * bandwidthFrac,
                1.0 - 0.02 * bandwidthFrac, 1.0 - 0.01 * bandwidthFrac,
                1.0 + 0.01 * bandwidthFrac, 1.0 + 0.02 * bandwidthFrac,
                1.0 + 0.05 * bandwidthFrac, 1.0 + 0.1 * bandwidthFrac,
                1.0 + 0.25 * bandwidthFrac, 1.0 + 0.5 * bandwidthFrac
            };
            for (const double ratio : localRatios) {
                const double rf = cf * ratio;
                if (rf >= minF && rf <= maxF) {
                    freqs.push_back(rf);
                }
            }
        }
    };

    // 2. Inject exact f0 of selected draft band and local high-Q refinement
    const double f0 = draftBand_.frequency_hz;
    if (f0 >= minF && f0 <= maxF) {
        freqs.push_back(f0);
    }
    if (draftBand_.filter_type == dsp::EqFilterType::BELL || draftBand_.filter_type == dsp::EqFilterType::NOTCH) {
        inject_high_q_refinement(f0, draftBand_.q);
    }

    // 3. Inject center frequency f0 and high-Q refinement for every enabled COMMITTED band
    for (const auto& band : committedBands_) {
        if (!band.enabled()) continue;
        std::visit([&](const auto& payload) {
            using T = std::decay_t<decltype(payload)>;
            const double cf = payload.frequency_hz;
            if (cf >= minF && cf <= maxF) {
                freqs.push_back(cf);
            }
            if constexpr (std::is_same_v<T, dsp::BellPayload> || std::is_same_v<T, dsp::NotchPayload>) {
                inject_high_q_refinement(cf, payload.q);
            }
        }, band.payload());
    }

    // 4. Sort and remove duplicates / near-duplicates
    std::sort(freqs.begin(), freqs.end());
    std::vector<double> uniqueFreqs;
    uniqueFreqs.reserve(freqs.size());
    for (const double f : freqs) {
        if (uniqueFreqs.empty() || std::abs(f - uniqueFreqs.back()) > 1e-6) {
            uniqueFreqs.push_back(f);
        }
    }

    // 5. Enforce hard point count cap <= 1024
    if (uniqueFreqs.size() > 1024) {
        uniqueFreqs.resize(1024);
    }

    // A. Selected Band Response
    if (selectedBandOpt) {
        auto pointsRes = [&] {
            if (multiband_) {
                const auto single = dsp::MultiBandEqParameters::create({*selectedBandOpt});
                if (single) return dsp::evaluate_multiband_eq_response(*single.value(), uniqueFreqs, current_sample_rate());
            }
            return dsp::evaluate_band_response(*selectedBandOpt, uniqueFreqs, current_sample_rate());
        }();
        if (pointsRes) {
            for (const auto& pt : *pointsRes.value()) {
                QVariantMap pointMap;
                pointMap.insert(QStringLiteral("frequency"), pt.frequency_hz);
                pointMap.insert(QStringLiteral("magnitudeDb"), pt.magnitude_db);
                pointMap.insert(QStringLiteral("phaseRad"), pt.phase_rad);
                responseGrid_.append(pointMap);
            }
        }
    }

    // B. Combined Whole-EQ Response across committed bands (using authoritative DSP API)
    const auto* multi=multiband_?active_chain_state().parameters_for_instance<dsp::MultiBandEqParameters>(instance_id()):nullptr;
    if(multiband_&&!multi)return;
    auto combinedPtsRes = multi
        ? dsp::evaluate_multiband_eq_response(*multi, uniqueFreqs, current_sample_rate())
        : dsp::evaluate_parametric_eq_response(committed_parameters(), uniqueFreqs, current_sample_rate());
    if (combinedPtsRes) {
        for (const auto& pt : *combinedPtsRes.value()) {
            QVariantMap pointMap;
            pointMap.insert(QStringLiteral("frequency"), pt.frequency_hz);
            pointMap.insert(QStringLiteral("magnitudeDb"), pt.magnitude_db);
            pointMap.insert(QStringLiteral("phaseRad"), pt.phase_rad);
            combinedResponseGrid_.append(pointMap);
        }
    }
}

void EqViewModel::push_undo_snapshot(EqStateSnapshot previousSnapshot)
{
    undoStack_.push_back(std::move(previousSnapshot));
    if (undoStack_.size() > 50U) {
        undoStack_.erase(undoStack_.begin());
    }
    redoStack_.clear();
}

EqViewModel::EqStateSnapshot EqViewModel::capture_current_snapshot() const
{
    return EqStateSnapshot{
        .bands = committedBands_,
        .selectedIndex = selectedIndex_,
        .bypass = bypass(),
    };
}

bool EqViewModel::restore_snapshot(const EqStateSnapshot& snapshot)
{
    if(snapshot.bands.empty())return false;
    const auto paramsRes=make_eq_payload(snapshot.bands);
    if(!paramsRes||!write_eq(*paramsRes.value(),snapshot.bypass))return false;
    committedBands_=snapshot.bands;

    selectedIndex_ = std::min(snapshot.selectedIndex, committedBands_.empty() ? 0U : committedBands_.size() - 1U);
    draftBand_ = band_to_draft(committedBands_[selectedIndex_]);

    update_response_grid();
    update_validation_state();
    return true;
}

void EqViewModel::update_validation_state()
{
    validationField_.clear();
    validationMessage_.clear();

    if (is_mono_prepared() && draftBand_.routing != dsp::EqRouting::STEREO) {
        validationField_ = QStringLiteral("routing");
        validationMessage_ = QStringLiteral("Mono sources only support STEREO routing.");
        return;
    }

    bool ok = false;
    const double freqVal = draftBand_.frequency_text.toDouble(&ok);
    if (!ok || !std::isfinite(freqVal)) {
        validationField_ = QStringLiteral("frequency");
        validationMessage_ = QStringLiteral("Invalid frequency numeric syntax.");
        return;
    }
    const double maxF = max_frequency_hz();
    const bool retainedNeutral = multiband_ && selectedIndex_ < committedBands_.size() &&
        draftBand_.frequency_hz == band_to_draft(committedBands_[selectedIndex_]).frequency_hz &&
        draftBand_.frequency_text == band_to_draft(committedBands_[selectedIndex_]).frequency_text &&
        draftBand_.filter_type == dsp::EqFilterType::BELL &&
        draftBand_.routing == dsp::EqRouting::STEREO && draftBand_.gain_db == 0.0;
    if (freqVal < kMinFreq || (freqVal > maxF && !retainedNeutral)) {
        validationField_ = QStringLiteral("frequency");
        validationMessage_ = QString::asprintf("Frequency must be between %.0f Hz and %.0f Hz.", kMinFreq, maxF);
        return;
    }

    if (gain_applicable()) {
        const double g = draftBand_.gain_text.toDouble(&ok);
        if (!ok || !std::isfinite(g)) {
            validationField_ = QStringLiteral("gain");
            validationMessage_ = QStringLiteral("Invalid gain numeric syntax.");
            return;
        }
        if (g < kMinGain || g > kMaxGain) {
            validationField_ = QStringLiteral("gain");
            validationMessage_ = QStringLiteral("Gain must be between -18 dB and +18 dB.");
            return;
        }
    }

    if (q_applicable()) {
        const double qVal = draftBand_.q_text.toDouble(&ok);
        if (!ok || !std::isfinite(qVal)) {
            validationField_ = QStringLiteral("q");
            validationMessage_ = QStringLiteral("Invalid Q numeric syntax.");
            return;
        }
        if (qVal < kMinQ || qVal > kMaxQ) {
            validationField_ = QStringLiteral("q");
            validationMessage_ = QStringLiteral("Q must be between 0.10 and 12.0.");
            return;
        }
    }

    if (shelf_slope_applicable()) {
        const double sVal = draftBand_.shelf_slope_text.toDouble(&ok);
        if (!ok || !std::isfinite(sVal)) {
            validationField_ = QStringLiteral("shelfSlope");
            validationMessage_ = QStringLiteral("Invalid shelf slope numeric syntax.");
            return;
        }
        if (sVal < kMinSlope || sVal > kMaxSlope) {
            validationField_ = QStringLiteral("shelfSlope");
            validationMessage_ = QStringLiteral("Shelf slope must be between 0.10 and 1.0.");
            return;
        }
    }
}

void EqViewModel::request_preview()
{
    active_preview_controller().request_preview();
}

}  // namespace rgsml::app
