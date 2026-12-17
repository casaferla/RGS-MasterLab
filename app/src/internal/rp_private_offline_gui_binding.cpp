#include "rp_private_offline_gui_binding.hpp"
#include "rp_private_offline_presentation.hpp"
#include <QThread>
#include <QVariantMap>

namespace rgsml::app::internal {
using Presentation=RpPrivateOfflinePresentation;
namespace {
QString decimal(std::uint64_t n){return QString::number(static_cast<qulonglong>(n));}
}
struct RpPrivateOfflineGuiBinding::State final {
    QThread* const thread=QThread::currentThread();
    RpPrivateOfflineRoster& roster;
    RpPrivateSerialClosure& chain;
    const std::weak_ptr<const void> chainLease;
    std::weak_ptr<const void> rosterLease;
    std::optional<Presentation::View> view;
    bool busy=false;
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
bool RpPrivateOfflineGuiBinding::can_undo()const noexcept{return available()&&state_->view->can_undo;}
bool RpPrivateOfflineGuiBinding::can_redo()const noexcept{return available()&&state_->view->can_redo;}
QVariantList RpPrivateOfflineGuiBinding::rows()const{return {};}
QVariantList RpPrivateOfflineGuiBinding::families()const{return {};}
bool RpPrivateOfflineGuiBinding::refresh(){
    if(!owner()||state_->busy)return false;
    state_->busy=true;
    state_->view=state_->live()?Presentation::snapshot(state_->roster,state_->chain):std::nullopt;
    const bool ok=available();
    emit changed();
    state_->busy=false;
    return ok;
}
}
