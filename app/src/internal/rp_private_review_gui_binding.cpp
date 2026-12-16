#include "rp_private_review_gui_binding.hpp"
#include "rp_private_windows_stopped_review.hpp"
#include <QThread>
#include <limits>

namespace rgsml::app::internal {
namespace {
struct Busy final {
    bool& flag;
    explicit Busy(bool& f):flag(f){flag=true;}
    ~Busy(){flag=false;}
};
using View=RpPrivateReviewPresentation;
using Arm=View::Arm;
QString arm_text(const std::optional<Arm>& arm){
    if(!arm)return {};
    return *arm==Arm::without_intervention?QStringLiteral("A"):QStringLiteral("B");
}
}
struct RpPrivateReviewGuiBinding::State final {
    RpPrivateWindowsStoppedReview* review{};
    std::weak_ptr<const void> ownerLifetime;
    std::shared_ptr<const void> lease;
    std::optional<View> shown;
    qulonglong bindingId{},revision{},sequence{};
    bool busy{};
    [[nodiscard]] bool current()const noexcept{
        return review&&lease&&!ownerLifetime.expired()&&review->gui_binding_current(lease);
    }
    [[nodiscard]] qulonglong next()noexcept{
        if(sequence==(std::numeric_limits<qulonglong>::max)())return 0;
        return ++sequence;
    }
};
RpPrivateReviewGuiBinding::RpPrivateReviewGuiBinding(QObject* parent)
    :QObject(parent),state_(std::make_unique<State>()){}
RpPrivateReviewGuiBinding::~RpPrivateReviewGuiBinding(){
    if(owner()&&state_->current()&&!state_->busy)
        (void)state_->review->retire_gui_binding(state_->lease);
}
bool RpPrivateReviewGuiBinding::owner()const noexcept{return QThread::currentThread()==thread();}
bool RpPrivateReviewGuiBinding::attached()const noexcept{return owner()&&state_->current();}
bool RpPrivateReviewGuiBinding::available()const noexcept{
    return attached()&&state_->shown&&!state_->shown->epoch.expired()&&state_->revision!=0;
}
qulonglong RpPrivateReviewGuiBinding::binding_id()const noexcept{return attached()?state_->bindingId:0;}
qulonglong RpPrivateReviewGuiBinding::revision()const noexcept{return available()?state_->revision:0;}
void RpPrivateReviewGuiBinding::clear_locked()noexcept{
    state_->shown.reset();state_->lease.reset();state_->ownerLifetime.reset();
    state_->review=nullptr;state_->bindingId=0;state_->revision=0;
}
bool RpPrivateReviewGuiBinding::attach(RpPrivateWindowsStoppedReview& review,bool explicitChoice){
    if(!owner()||state_->busy||!explicitChoice||attached())return false;
    Busy guard{state_->busy};
    clear_locked();
    const auto lifetime=review.gui_owner_lifetime();
    if(lifetime.expired())return false;
    const auto id=state_->next(),rev=state_->next();
    if(!id||!rev)return false;
    const std::shared_ptr<const void> lease=std::make_shared<const int>(0);
    const auto shown=review.claim_gui_binding(lease,true);
    if(!shown||lifetime.expired())return false;
    state_->review=&review;state_->ownerLifetime=lifetime;state_->lease=lease;
    state_->shown=shown;state_->bindingId=id;state_->revision=rev;
    emit changed();
    return available();
}
bool RpPrivateReviewGuiBinding::refresh_locked(){
    if(!state_->current()){
        const bool changedState=bool(state_->lease);
        clear_locked();
        if(changedState)emit changed();
        return false;
    }
    const auto now=state_->review->presentation();
    if(!now||!state_->current()){
        const bool changedState=bool(state_->shown);
        state_->shown.reset();state_->revision=0;
        if(!state_->current())clear_locked();
        if(changedState)emit changed();
        return false;
    }
    const bool semantic=!state_->shown||!rp_private_review_presentation_current(*state_->shown,*now);
    const bool cursor=!state_->shown||state_->shown->source_position!=now->source_position;
    if(semantic)state_->revision=state_->next();
    state_->shown=now;
    if(!state_->revision){
        state_->shown.reset();
        (void)state_->review->retire_gui_binding(state_->lease);
        if(!state_->current())clear_locked();
        emit changed();return false;
    }
    if(semantic||cursor)emit changed();
    return available();
}
bool RpPrivateReviewGuiBinding::refresh(){
    if(!owner()||state_->busy)return false;
    Busy guard{state_->busy};
    return refresh_locked();
}
bool RpPrivateReviewGuiBinding::submit(int intent,qulonglong rev,qlonglong sourceFrame,
    bool automaticValue,bool explicitChoice){
    if(!owner()||state_->busy||!explicitChoice||!available()||rev!=state_->revision)return false;
    using Command=RpPrivateReviewPresentationCommand;
    using Action=Command::Action;
    std::optional<Action> action;
    switch(intent){
    case Play:action=Action::play;break;
    case Pause:action=Action::pause;break;
    case Stop:action=Action::stop;break;
    case SeekSource:action=Action::seek_source;break;
    case SetAutomatic:action=Action::set_automatic;break;
    case SelectA:action=Action::select_a;break;
    case SelectB:action=Action::select_b;break;
    default:return false;
    }
    Busy guard{state_->busy};
    const auto shown=*state_->shown;
    const auto accepted=state_->review->command_presented(shown,
        Command{*action,core::FrameIndex{static_cast<std::int64_t>(sourceFrame)},automaticValue},true);
    const bool current=refresh_locked();
    return bool(accepted)&&current;
}
bool RpPrivateReviewGuiBinding::closeReview(qulonglong id,bool explicitChoice){
    if(!owner()||state_->busy||!explicitChoice||!attached()||id!=state_->bindingId)return false;
    Busy guard{state_->busy};
    const auto retired=state_->review->retire_gui_binding(state_->lease);
    state_->shown.reset();state_->revision=0;
    if(!state_->current())clear_locked();
    emit changed();
    return bool(retired)&&!attached();
}
}
