#include "rp_private_offline_gui_binding.hpp"
#include "rp_private_offline_presentation.hpp"
#include <QThread>
#include <QVariantMap>

namespace rgsml::app::internal {
using Presentation=RpPrivateOfflinePresentation;
namespace {
QString decimal(std::uint64_t n){return QString::number(static_cast<qulonglong>(n));}
QString family_text(Presentation::Family f){
    switch(f){
        case Presentation::Family::declip:return QStringLiteral("Declip");
        case Presentation::Family::declick:return QStringLiteral("Declick");
        case Presentation::Family::decrackle:return QStringLiteral("Decrackle");
        case Presentation::Family::denoise:return QStringLiteral("Denoise");
        case Presentation::Family::dehiss:return QStringLiteral("Dehiss");
        default:return {};
    }
}
QString draft_text(Presentation::DraftState state){
    switch(state){
        case Presentation::DraftState::pending:return QStringLiteral("Pending");
        case Presentation::DraftState::accepted:return QStringLiteral("Accepted draft");
        case Presentation::DraftState::deferred:return QStringLiteral("Deferred");
        case Presentation::DraftState::rejected:return QStringLiteral("Rejected");
    }
    return {};
}
}
struct RpPrivateOfflineGuiBinding::State final {
    QThread* const thread=QThread::currentThread();
    RpPrivateOfflineRoster& roster;
    RpPrivateSerialClosure& chain;
    const std::weak_ptr<const void> chainLease;
    std::weak_ptr<const void> rosterLease;
    std::optional<Presentation::View> view;
    bool busy=false;
    struct Guard final{bool& flag;explicit Guard(bool& f):flag(f){flag=true;}~Guard(){flag=false;}};
    State(RpPrivateOfflineRoster& r,RpPrivateSerialClosure& c,bool choice)
        :roster(r),chain(c),chainLease(c.review_transport_owner_lifetime()){
        if(choice){view=Presentation::snapshot(roster,chain);if(view)rosterLease=view->token.identity;}
    }
    [[nodiscard]] bool live()const noexcept{return !chainLease.expired()&&!rosterLease.expired();}
};
RpPrivateOfflineGuiBinding::RpPrivateOfflineGuiBinding(RpPrivateOfflineRoster& roster,
    RpPrivateSerialClosure& chain,bool explicitChoice)
    :state_(std::make_unique<State>(roster,chain,explicitChoice)){}
RpPrivateOfflineGuiBinding::~RpPrivateOfflineGuiBinding()=default;
bool RpPrivateOfflineGuiBinding::owner()const noexcept{
    return QThread::currentThread()==state_->thread&&thread()==state_->thread;
}
bool RpPrivateOfflineGuiBinding::available()const noexcept{
    return owner()&&state_->live()&&state_->view.has_value();
}
QString RpPrivateOfflineGuiBinding::revision_key()const{
    return available()?decimal(state_->view->token.revision):QString{};
}
QString RpPrivateOfflineGuiBinding::scope_summary()const{
    if(!available())return {};
    // This is a structural diagnostic readback, not a consent or claim
    // of authorization to apply either independent family.
    return state_->view->independent_dehum_recorded?
        QStringLiteral("DH stage recorded · DC diagnostic only"):
        QStringLiteral("DH separate · DC diagnostic only");
}
bool RpPrivateOfflineGuiBinding::can_undo()const noexcept{return available()&&state_->view->can_undo;}
bool RpPrivateOfflineGuiBinding::can_redo()const noexcept{return available()&&state_->view->can_redo;}
QVariantList RpPrivateOfflineGuiBinding::rows()const{
    QVariantList list;
    if(!available())return list;
    for(const auto& row:state_->view->rows)if(row.visible()){
        list.push_back(QVariantMap{{QStringLiteral("key"),decimal(row.key)},
            {QStringLiteral("family"),family_text(row.family)},
            {QStringLiteral("ordinal"),decimal(row.ordinal)},
            {QStringLiteral("draft"),draft_text(row.draft)},
            {QStringLiteral("retained"),row.generation_retained},
            {QStringLiteral("canAccept"),row.generation_retained&&row.draft!=Presentation::DraftState::accepted},
            {QStringLiteral("canDefer"),row.generation_retained&&row.draft!=Presentation::DraftState::deferred}});
    }
    return list;
}
QVariantList RpPrivateOfflineGuiBinding::families()const{
    QVariantList list;
    if(!available())return list;
    for(const auto& f:state_->view->families){
        const auto label=family_text(f.family);
        list.push_back(QVariantMap{{QStringLiteral("key"),label},
            {QStringLiteral("visibleCount"),decimal(f.visible())},
            {QStringLiteral("rejectedCount"),decimal(f.rejected)},
            {QStringLiteral("canReject"),f.can_reject()}});
    }
    return list;
}
bool RpPrivateOfflineGuiBinding::submitKey(const QString& intent,const QString& revisionKey,
    const QString& target,bool explicitChoice){
    if(!owner()||state_->busy||!explicitChoice||!available()||revisionKey!=revision_key())return false;
    State::Guard guard{state_->busy};
    const auto token=state_->view->token;
    bool ok=false;
    if(intent==QStringLiteral("trash")||intent==QStringLiteral("swipe")){
        for(const auto& row:state_->view->rows)if(row.visible()&&decimal(row.key)==target){
            ok=Presentation::gesture(state_->roster,state_->chain,token,row.key,
                intent==QStringLiteral("trash")?Presentation::RowGesture::trash:
                    Presentation::RowGesture::swipe_completed,true);
            break;
        }
    }else if(intent==QStringLiteral("accept")||intent==QStringLiteral("defer")){
        for(const auto& row:state_->view->rows)if(row.visible()&&row.generation_retained&&decimal(row.key)==target){
            ok=Presentation::choose_row(state_->roster,state_->chain,token,row.key,
                intent==QStringLiteral("accept")?Presentation::Choice::accept:Presentation::Choice::defer,true);
            break;
        }
    }else if(intent==QStringLiteral("family")){
        for(const auto& f:state_->view->families)if(f.can_reject()&&family_text(f.family)==target){
            ok=Presentation::reject_family(state_->roster,state_->chain,token,f.family,true);break;
        }
    }else if(target.isEmpty()){
        if(intent==QStringLiteral("undo"))ok=Presentation::undo(state_->roster,state_->chain,token,true);
        else if(intent==QStringLiteral("redo"))ok=Presentation::redo(state_->roster,state_->chain,token,true);
    }
    state_->view=state_->live()?Presentation::snapshot(state_->roster,state_->chain):std::nullopt;
    emit changed();
    return ok;
}
bool RpPrivateOfflineGuiBinding::refresh(){
    if(!owner()||state_->busy)return false;
    State::Guard guard{state_->busy};
    state_->view=state_->live()?Presentation::snapshot(state_->roster,state_->chain):std::nullopt;
    const bool ok=available();
    emit changed();
    return ok;
}
}
