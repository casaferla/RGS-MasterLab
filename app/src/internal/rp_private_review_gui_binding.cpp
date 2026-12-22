#include "rp_private_review_gui_binding.hpp"
#include "rp_private_windows_stopped_review.hpp"
#include <QAbstractEventDispatcher>
#include <QThread>
#include <QTimer>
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
    QTimer* observer{};
    const QThread* const creationThread=QThread::currentThread();
    [[nodiscard]] bool current()const noexcept{
        return review&&lease&&!ownerLifetime.expired()&&review->gui_binding_current(lease);
    }
    [[nodiscard]] qulonglong next()noexcept{
        if(sequence==(std::numeric_limits<qulonglong>::max)())return 0;
        return ++sequence;
    }
};
RpPrivateReviewGuiBinding::RpPrivateReviewGuiBinding(QObject* parent)
    :QObject(parent),state_(std::make_unique<State>()){
    // A child timer follows QObject affinity and is never a worker clock.
    // Observation only: the worker's existing poll/revocation rules apply.
    state_->observer=new QTimer(this);
    state_->observer->setInterval(50);
    state_->observer->setTimerType(Qt::CoarseTimer);
    connect(state_->observer,&QTimer::timeout,this,[this]{
        if(!owner()){state_->observer->stop();return;}
        if(state_->busy)return;
        if(!refresh())state_->observer->stop();
    });
}
RpPrivateReviewGuiBinding::~RpPrivateReviewGuiBinding(){
    if(QThread::currentThread()==thread())state_->observer->stop();
    if(owner()&&state_->current()&&!state_->busy)
        (void)state_->review->retire_gui_binding(state_->lease);
}
bool RpPrivateReviewGuiBinding::owner()const noexcept{
    return QThread::currentThread()==state_->creationThread&&thread()==state_->creationThread;
}
bool RpPrivateReviewGuiBinding::attached()const noexcept{return owner()&&state_->current();}
bool RpPrivateReviewGuiBinding::bound_to(const RpPrivateWindowsStoppedReview& review)const noexcept{
    return attached()&&state_->review==&review;
}
bool RpPrivateReviewGuiBinding::available()const noexcept{
    return attached()&&state_->shown&&!state_->shown->epoch.expired()&&state_->revision!=0;
}
qulonglong RpPrivateReviewGuiBinding::binding_id()const noexcept{return attached()?state_->bindingId:0;}
qulonglong RpPrivateReviewGuiBinding::revision()const noexcept{return available()?state_->revision:0;}
QString RpPrivateReviewGuiBinding::binding_key()const{
    const auto id=binding_id();return id?QString::number(id):QString{};
}
QString RpPrivateReviewGuiBinding::revision_key()const{
    const auto id=revision();return id?QString::number(id):QString{};
}
void RpPrivateReviewGuiBinding::clear_locked()noexcept{
    state_->observer->stop();
    state_->shown.reset();state_->lease.reset();state_->ownerLifetime.reset();
    state_->review=nullptr;state_->bindingId=0;state_->revision=0;
}
bool RpPrivateReviewGuiBinding::observation_dispatcher()const noexcept{
    return owner()&&QAbstractEventDispatcher::instance(QThread::currentThread())!=nullptr;
}
bool RpPrivateReviewGuiBinding::attach(RpPrivateWindowsStoppedReview& review,bool explicitChoice){
    return attach_impl(review,explicitChoice,false);
}
bool RpPrivateReviewGuiBinding::attach_observed(RpPrivateWindowsStoppedReview& review,bool explicitChoice){
    return attach_impl(review,explicitChoice,true);
}
bool RpPrivateReviewGuiBinding::attach_impl(RpPrivateWindowsStoppedReview& review,bool explicitChoice,bool observe){
    if(!owner()||state_->busy||!explicitChoice||attached()||(observe&&!observation_dispatcher()))return false;
    Busy guard{state_->busy};
    const bool hadLease=bool(state_->lease);
    clear_locked();
    // An expired prior owner may still have been displayed. A refused
    // replacement must also notify that its stale projection was cleared.
    const auto refused=[&]{if(hadLease)emit changed();return false;};
    const auto lifetime=review.gui_owner_lifetime();
    if(lifetime.expired())return refused();
    const auto id=state_->next(),rev=state_->next();
    if(!id||!rev)return refused();
    const std::shared_ptr<const void> lease=std::make_shared<const int>(0);
    const auto shown=review.claim_gui_binding(lease,true);
    if(!shown||lifetime.expired())return refused();
    state_->review=&review;state_->ownerLifetime=lifetime;state_->lease=lease;
    state_->shown=shown;state_->bindingId=id;state_->revision=rev;
    if(observe){
        state_->observer->start();
        if(!state_->observer->isActive()||!available()){
            // Do not publish a half-open active view. Preserve an exact
            // unavailable lease if safe retirement cannot complete.
            state_->observer->stop();
            if(state_->current())(void)state_->review->retire_gui_binding(state_->lease);
            state_->shown.reset();state_->revision=0;
            if(!state_->current())clear_locked();
            emit changed();
            return false;
        }
    }
    emit changed();
    return available()&&(!observe||state_->observer->isActive());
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
        // No repeated retirement or automatic retry after loss.
        state_->observer->stop();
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
        state_->observer->stop();
        state_->shown.reset();
        (void)state_->review->retire_gui_binding(state_->lease);
        if(!state_->current())clear_locked();
        emit changed();return false;
    }
    if(semantic||cursor)emit changed();
    return available();
}
bool RpPrivateReviewGuiBinding::observation_active()const noexcept{
    return owner()&&state_->observer->isActive();
}
bool RpPrivateReviewGuiBinding::start_observation(){
    if(!observation_dispatcher()||state_->busy||!available()||state_->observer->isActive())return false;
    state_->observer->start();
    return state_->observer->isActive();
}
bool RpPrivateReviewGuiBinding::stop_observation(){
    if(!owner()||state_->busy||!state_->observer->isActive())return false;
    state_->observer->stop();
    return true;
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
    state_->observer->stop();
    const auto retired=state_->review->retire_gui_binding(state_->lease);
    state_->shown.reset();state_->revision=0;
    if(!state_->current())clear_locked();
    emit changed();
    return bool(retired)&&!attached();
}
bool RpPrivateReviewGuiBinding::submitKey(const QString& intent,const QString& key,
    const QString& frame,bool automaticValue,bool explicitChoice){
    if(!owner()||!explicitChoice||key.isEmpty()||key!=revision_key())return false;
    int action=-1;
    if(intent==QStringLiteral("play"))action=Play;
    else if(intent==QStringLiteral("pause"))action=Pause;
    else if(intent==QStringLiteral("stop"))action=Stop;
    else if(intent==QStringLiteral("seek"))action=SeekSource;
    else if(intent==QStringLiteral("automatic"))action=SetAutomatic;
    else if(intent==QStringLiteral("a"))action=SelectA;
    else if(intent==QStringLiteral("b"))action=SelectB;
    else return false;
    bool ok=false;
    const auto sourceFrame=frame.toLongLong(&ok,10);
    if(!ok||frame!=QString::number(sourceFrame)||sourceFrame<0||
       (action!=SeekSource&&sourceFrame!=0))return false;
    return submit(action,revision(),sourceFrame,automaticValue,true);
}
bool RpPrivateReviewGuiBinding::closeKey(const QString& key,bool explicitChoice){
    if(!owner()||!explicitChoice||key.isEmpty()||key!=binding_key())return false;
    return closeReview(binding_id(),true);
}
QString RpPrivateReviewGuiBinding::family_text()const{
    if(!available())return {};
    using Family=View::Family;
    switch(state_->shown->family){
    case Family::declip:return QStringLiteral("Declip");
    case Family::declick:return QStringLiteral("Declick");
    case Family::decrackle:return QStringLiteral("Decrackle");
    case Family::denoise:return QStringLiteral("Denoise");
    case Family::dehiss:return QStringLiteral("Dehiss");
    }
    return {};
}
QString RpPrivateReviewGuiBinding::state_text()const{
    if(!available())return attached()?QStringLiteral("Unavailable — close or retry"):QStringLiteral("Not attached");
    using Playback=core::PlaybackState;
    switch(state_->shown->state){
    case Playback::STOPPED:return QStringLiteral("Stopped");
    case Playback::PLAYING:return QStringLiteral("Playing");
    case Playback::PAUSED:return QStringLiteral("Paused");
    default:return {};
    }
}
qlonglong RpPrivateReviewGuiBinding::sample_rate()const noexcept{
    return available()?static_cast<qlonglong>(state_->shown->sample_rate_hz):0;
}
qulonglong RpPrivateReviewGuiBinding::ordinal()const noexcept{
    return available()?static_cast<qulonglong>(state_->shown->ordinal):0;
}
qlonglong RpPrivateReviewGuiBinding::source_frames()const noexcept{
    return available()?static_cast<qlonglong>(state_->shown->source.end().value()):0;
}
qlonglong RpPrivateReviewGuiBinding::crop_begin()const noexcept{
    return available()?static_cast<qlonglong>(state_->shown->crop.begin().value()):0;
}
qlonglong RpPrivateReviewGuiBinding::crop_end()const noexcept{
    return available()?static_cast<qlonglong>(state_->shown->crop.end().value()):0;
}
qlonglong RpPrivateReviewGuiBinding::cursor_frame()const noexcept{
    return available()?static_cast<qlonglong>(state_->shown->source_position.value()):0;
}
QString RpPrivateReviewGuiBinding::selected_arm()const{
    return available()?arm_text(state_->shown->selected_finite_arm):QString{};
}
QString RpPrivateReviewGuiBinding::consumed_arm()const{
    return available()?arm_text(state_->shown->consumed_arm):QString{};
}
bool RpPrivateReviewGuiBinding::protected_loop()const noexcept{return available()&&state_->shown->protected_loop;}
bool RpPrivateReviewGuiBinding::automatic()const noexcept{return available()&&state_->shown->automatic;}
bool RpPrivateReviewGuiBinding::policy_pending()const noexcept{return available()&&state_->shown->policy_pending;}
bool RpPrivateReviewGuiBinding::qualification_only()const noexcept{return available()&&state_->shown->qualification_only;}
bool RpPrivateReviewGuiBinding::a_consumed()const noexcept{return available()&&state_->shown->without_consumed;}
bool RpPrivateReviewGuiBinding::b_consumed()const noexcept{return available()&&state_->shown->with_consumed;}
// Structural affordances only. Independent command policy is checked
// again by the owner at dispatch; an enabled button is not a permit.
bool RpPrivateReviewGuiBinding::can_play()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::play}));
}
bool RpPrivateReviewGuiBinding::can_pause()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::pause}));
}
bool RpPrivateReviewGuiBinding::can_stop()const noexcept{return available();}
bool RpPrivateReviewGuiBinding::can_seek()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::seek_source,state_->shown->crop.begin()}));
}
bool RpPrivateReviewGuiBinding::can_select_a()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::select_a}));
}
bool RpPrivateReviewGuiBinding::can_select_b()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::select_b}));
}
bool RpPrivateReviewGuiBinding::can_change_automatic()const noexcept{
    return available()&&bool(rp_private_review_presentation_request(*state_->shown,
        {RpPrivateReviewPresentationCommand::Action::set_automatic,core::FrameIndex{0},!state_->shown->automatic}));
}
}
