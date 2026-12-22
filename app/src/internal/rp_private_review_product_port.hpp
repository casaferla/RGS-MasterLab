#pragma once
#include "rp_private_review_main_host.hpp"
#include "rp_private_windows_stopped_review.hpp"
#include "rp_private_native_authority_handoff.hpp"
#include "rp_private_native_candidate_evidence.hpp"
#include <QPointer>
#include <limits>

namespace rgsml::app::internal {
// Private Product-side retention and presentation. QML receives only the
// read-only exclusion and a keyed retirement-only command. No grant issuer
// or QML installation method.
class RpPrivateReviewProductPort final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool retained READ retained NOTIFY changed)
    Q_PROPERTY(QString recoveryKey READ recovery_key NOTIFY changed)
public:
    using Review=RpPrivateWindowsStoppedReview;
    using Binding=RpPrivateReviewGuiBinding;
    using Host=RpPrivateReviewMainHost;
    using Handoff=RpPrivateNativeAuthorityHandoff;
    // Private opaque transaction. Cannot be constructed from an arbitrary
    // diagnostic observation or transferred to another Product owner.
    class PreparedNative final {
    public:
        PreparedNative(const PreparedNative&)=delete;
        PreparedNative& operator=(const PreparedNative&)=delete;
        [[nodiscard]] Handoff::Phase phase()const noexcept{return handoff_.phase();}
    private:
        friend class RpPrivateReviewProductPort;
        PreparedNative(RpPrivateReviewProductPort& port,QObject& root,qulonglong sequence,
            Handoff::Observation exact,Handoff::Weak protection,Handoff::Decision protectionDecision,
            Handoff::Weak audition,Handoff::Decision auditionDecision)
            :port_(&port),root_(&root),sequence_(sequence),exact_(std::move(exact)),
             handoff_(exact_,std::move(protection),std::move(protectionDecision),
                std::move(audition),std::move(auditionDecision)){}
        const QPointer<RpPrivateReviewProductPort> port_;
        const QPointer<QObject> root_;
        const qulonglong sequence_;
        const Handoff::Observation exact_;
        Handoff handoff_;
    };
    using Prepared=std::shared_ptr<PreparedNative>;
    explicit RpPrivateReviewProductPort(QObject* parent=nullptr):QObject(parent){}
    [[nodiscard]] bool retained()const noexcept{return owner()&&(busy_||bool(review_));}
    // An unpresentable retained owner has no ordinary review Close button.
    // Expose an opaque, exact retention identity for close-only recovery.
    [[nodiscard]] QString recovery_key()const{
        return owner()&&review_&&!presented_&&retentionSequence_?
            QString::number(retentionSequence_):QString{};
    }
    Q_INVOKABLE bool closeRetainedKey(const QString& key,bool explicitChoice){
        if(!owner()||busy_||!explicitChoice||key.isEmpty()||key!=recovery_key())return false;
        return close(true);
    }
    [[nodiscard]] bool set_root(QObject& root){
        if(!owner()||retained()||root.thread()!=thread()||root_)return false;
        root_=&root;return true;
    }
    [[nodiscard]] bool ready()const{
        return owner()&&!retained()&&retentionSequence_!=(std::numeric_limits<qulonglong>::max)()&&root_ready();
    }
private:
    // Recheck after the synchronous changed() notification at transaction
    // entry. Exclusion is already held, but the root may have disappeared
    // or its presentation admission may have changed.
    [[nodiscard]] bool root_admissible()const{
        return root_&&root_->thread()==thread()&&
            root_->property("masteringWorkspace").isValid()&&
            root_->property("monitorExclusive").isValid()&&root_->property("pairedAuditionActive").isValid()&&
            !root_->property("masteringWorkspace").toBool()&&
            !root_->property("monitorExclusive").toBool()&&
            !root_->property("pairedAuditionActive").toBool();
    }
    [[nodiscard]] bool root_ready()const{
        return root_admissible()&&Host::current(*root_)==nullptr;
    }
public:
    // Transfer exact shared lifetimes for an already admitted STOPPED
    // observed view. No new transport authority is obtained here.
    [[nodiscard]] bool present_admitted(std::shared_ptr<Review> review,
        std::shared_ptr<Binding> binding,bool explicitChoice){
        if(!explicitChoice||!ready()||!review||!binding||binding->thread()!=thread()||
           !binding->bound_to(*review)||!binding->available()||!binding->observation_active()||
           binding->state_text()!=QStringLiteral("Stopped")||
           binding->cursor_frame()!=binding->crop_begin()||binding->a_consumed()||binding->b_consumed())return false;
        Busy hold{*this};
        if(!root_ready()||!binding->bound_to(*review)||!binding->available()||
           !binding->observation_active()||binding->state_text()!=QStringLiteral("Stopped")||
           binding->cursor_frame()!=binding->crop_begin()||binding->a_consumed()||binding->b_consumed())return false;
        retain(std::move(review),std::move(binding));
        if(root_ready()&&Host::present(*root_,*binding_,true)&&root_admissible()){
            presented_=true;return true;
        }
        // Transfer failed after retention. Retire the exact owner, not a
        // detached view; a failed retirement keeps the exclusion in place.
        (void)retire_retained();
        return false;
    }
    // No implicit consent or repair promotion. A detached binding alone
    // is not proof of retirement: the actual worker owner must be inactive.
    [[nodiscard]] bool release_retired(bool explicitChoice){
        if(!owner()||busy_||!explicitChoice)return false;
        if(!review_)return true;
        if(review_->active()||!binding_||binding_->attached())return false;
        Busy hold{*this};
        return clear_retired();
    }
    [[nodiscard]] bool close(bool explicitChoice){
        if(!owner()||busy_||!explicitChoice||!review_||!binding_)return false;
        Busy hold{*this};
        return retire_retained();
    }
    // Read-only preparation on the actual Product owner. No retention,
    // policy callback, PCM installation or physical audition.
    [[nodiscard]] std::optional<Review::Probe::NativeEndpointReceipt> observe_native_candidate(
        Review::Chain& chain,const Review::Chain::DownstreamTap& tap,
        const std::shared_ptr<const Review::Input>& input,Review::Mode mode,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!ready()||!input)return {};
        try{
            const auto observed=Review::Probe::inspect_native_endpoint(chain,tap,input,mode,true,cancel);
            if(!observed||!ready()||!native_receipt_ready(chain,input,mode,*observed.value(),cancel))return {};
            return *observed.value();
        }catch(...){return {};}
    }
    // Produce a read-only evidence packet from a fresh Product observation.
    // The final reprobe is mandatory after PCM inspection. No issuer or
    // installation callback is invoked, even when the packet is complete.
    [[nodiscard]] std::optional<QJsonObject> inspect_native_candidate_evidence(
        Review::Chain& chain,const Review::Chain::DownstreamTap& tap,
        const std::shared_ptr<const Review::Input>& input,Review::Mode mode,bool explicitChoice,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!ready()||!input)return {};
        const QPointer<QObject> root(root_);
        const auto sequence=retentionSequence_;
        try{
            const auto first=observe_native_candidate(chain,tap,input,mode,true,cancel);
            if(!first||!root||root_!=root||sequence!=retentionSequence_)return {};
            const auto evidence=RpPrivateNativeCandidateEvidence::capture(*first,input,cancel);
            if(!evidence)return {};
            const auto after=observe_native_candidate(chain,tap,input,mode,true,cancel);
            if(!after||!root||root_!=root||sequence!=retentionSequence_||
               !Review::Probe::exact_native_observation(*first,*after))return {};
            return evidence->report();
        }catch(...){return {};}
    }
    // Only a freshly observed actual native endpoint can create this
    // transaction. The supplied decisions remain external to Product.
    [[nodiscard]] Prepared prepare_native_handoff(Review::Chain& chain,const Review::Chain::DownstreamTap& tap,
        const std::shared_ptr<const Review::Input>& input,Review::Mode mode,bool explicitChoice,
        Handoff::Weak protection,Handoff::Decision protectionDecision,
        Handoff::Weak audition,Handoff::Decision auditionDecision,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!ready()||!protectionDecision||!auditionDecision||
           !Review::NativePermit::independent(protection,audition))return {};
        const auto sequence=retentionSequence_;
        const QPointer<QObject> root(root_);
        try{
            const auto observed=observe_native_candidate(chain,tap,input,mode,true,cancel);
            if(!observed||!root||root_!=root||sequence!=retentionSequence_||!ready())return {};
            const Handoff::Weak inputIdentity=observed->input_identity;
            for(const auto& issuer:{protection,audition})
                if(!Review::NativePermit::independent(issuer,inputIdentity)||
                   !Review::NativePermit::independent(issuer,observed->owner_identity))return {};
            return Prepared(new PreparedNative(*this,*root,sequence,*observed,std::move(protection),
                std::move(protectionDecision),std::move(audition),std::move(auditionDecision)));
        }catch(...){return {};}
    }
    [[nodiscard]] bool approve_prepared_protection(Prepared prepared,Review::Chain& chain,
        const Review::Chain::DownstreamTap& tap,const std::shared_ptr<const Review::Input>& input,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!prepared_owner(prepared)||
           prepared->phase()!=Handoff::Phase::fresh)return false;
        if(!prepared_current(prepared,chain,tap,input,cancel)||
           !prepared->handoff_.approve_protection(prepared->exact_,true)||
           !prepared_current(prepared,chain,tap,input,cancel)){
            (void)prepared->handoff_.revoke();return false;
        }
        return true;
    }
    [[nodiscard]] bool approve_prepared_audition(Prepared prepared,Review::Chain& chain,
        const Review::Chain::DownstreamTap& tap,const std::shared_ptr<const Review::Input>& input,
        bool explicitChoice,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!prepared_owner(prepared)||
           prepared->phase()!=Handoff::Phase::protection_approved)return false;
        if(!prepared_current(prepared,chain,tap,input,cancel)||
           !prepared->handoff_.approve_audition(prepared->exact_,true)||
           !prepared_current(prepared,chain,tap,input,cancel)){
            (void)prepared->handoff_.revoke();return false;
        }
        return true;
    }
    [[nodiscard]] bool cancel_prepared(Prepared prepared,bool explicitChoice){
        return explicitChoice&&prepared_owner(prepared)&&prepared->handoff_.revoke();
    }
    // An additional explicit installation decision is required. This is
    // not wired to startup or QML. No permission is inferred from preparation.
    [[nodiscard]] bool open_prepared_native(Prepared prepared,Review::Chain& chain,
        const Review::Chain::DownstreamTap& tap,std::shared_ptr<const Review::Input> input,
        bool explicitChoice,Review::Admission admission,Review::Protection protection,
        Review::EndpointAdmission endpoint,Review::CommandAdmission commands,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!prepared_owner(prepared)||prepared->phase()!=Handoff::Phase::both_approved||
           !admission||!protection||!endpoint||!commands)return false;
        if(!prepared_current(prepared,chain,tap,input,cancel)){
            (void)prepared->handoff_.revoke();return false;
        }
        try{
            auto sources=prepared->handoff_.take_sources(prepared->exact_,true);
            if(!sources||!prepared_current(prepared,chain,tap,input,cancel)){
                (void)prepared->handoff_.revoke();return false;
            }
            // Keep the exact handoff owner alive for the lifetime of the
            // installed review, not merely the opening call.
            auto command=[prepared,policy=std::move(commands)](const auto& b,const auto& d,const auto& c){
                return prepared->phase()==Handoff::Phase::handed_off&&policy(b,d,c)&&
                    prepared->phase()==Handoff::Phase::handed_off;
            };
            const bool opened=open_native_from_issuers(chain,tap,std::move(input),prepared->exact_.parked.mode,
                true,prepared->exact_,std::move(admission),std::move(protection),std::move(endpoint),
                std::move(sources->protection),std::move(sources->audition),std::move(command),cancel);
            if(!opened)(void)prepared->handoff_.revoke();
            return opened;
        }catch(...){(void)prepared->handoff_.revoke();return false;}
    }
    // Separate external source entry; no issuer is registered here and
    // this is not a QML method. Recheck the exact retained host between
    // issuer queries, not just around the combined callback.
    [[nodiscard]] bool open_native_from_issuers(Review::Chain& chain,const Review::Chain::DownstreamTap& tap,
        std::shared_ptr<const Review::Input> input,Review::Mode mode,bool explicitChoice,
        Review::Probe::NativeEndpointReceipt observed,Review::Admission admission,
        Review::Protection protection,Review::EndpointAdmission endpoint,
        Review::NativeIssuer protectionIssuer,Review::NativeIssuer auditionIssuer,
        Review::CommandAdmission commands,const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!ready()||!protectionIssuer.query||!auditionIssuer.query||
           !Review::NativePermit::independent(protectionIssuer.identity,auditionIssuer.identity))return false;
        const QPointer<RpPrivateReviewProductPort> self(this);
        const QPointer<QObject> exactRoot(root_);
        const auto sequence=retentionSequence_+1;
        auto boundary=[self,exactRoot,sequence]{
            return self&&exactRoot&&self->owner()&&self->root_==exactRoot&&
                self->review_&&self->binding_&&self->retentionSequence_==sequence&&self->root_admissible()&&
                (self->presented_?Host::current(*exactRoot)==self->binding_.get()&&
                    exactRoot->property("privateAutoHealReviewAttached").toBool():self->root_ready());
        };
        return open_native(chain,tap,std::move(input),mode,true,std::move(observed),std::move(admission),
            std::move(protection),std::move(endpoint),Review::compose_native_admission(
                std::move(protectionIssuer),std::move(auditionIssuer),std::move(boundary)),std::move(commands),cancel);
    }
    // External endpoint observation and independent grants are mandatory.
    // The port does not issue them, infer consent, or expose this to QML.
    [[nodiscard]] bool open_native(Review::Chain& chain,const Review::Chain::DownstreamTap& tap,
        std::shared_ptr<const Review::Input> input,Review::Mode mode,bool explicitChoice,
        Review::Probe::NativeEndpointReceipt observed,Review::Admission admission,
        Review::Protection protection,Review::EndpointAdmission endpoint,
        Review::NativeAdmission grants,Review::CommandAdmission commands,
        const std::atomic<bool>* cancel=nullptr){
        if(!explicitChoice||!ready()||!input||!admission||!protection||!endpoint||!grants||!commands||
           !native_receipt_ready(chain,input,mode,observed,cancel))return false;
        Busy hold{*this};
        if(!root_ready()||!native_receipt_ready(chain,input,mode,observed,cancel))return false;
        retain(std::make_shared<Review>(chain),std::make_shared<Binding>());
        const QPointer<RpPrivateReviewProductPort> self(this);
        const QPointer<QObject> exactRoot(root_);
        // The native review can outlive a refused presentation. Every
        // policy bridge is tied to this port, root and exact retention,
        // never a captured raw QObject or a subsequent installation.
        const std::weak_ptr<const int> exact=retentionIdentity_;
        const auto current=[self,exactRoot,exact]{
            const auto lease=exact.lock();
            return self&&exactRoot&&lease&&self->owner()&&
                self->root_==exactRoot&&self->retentionIdentity_==lease&&self->root_admissible()&&
                (self->presented_?Host::current(*exactRoot)==self->binding_.get()&&
                    exactRoot->property("privateAutoHealReviewAttached").toBool():self->root_ready());
        };
        auto admitted=[current,policy=std::move(admission)](const auto& receipt){
            return current()&&policy(receipt)&&current();
        };
        auto protectedDevice=[current,policy=std::move(protection)](const auto& b,const auto& d){
            return current()&&policy(b,d)&&current();
        };
        auto endpointAdmitted=[current,policy=std::move(endpoint)](const auto& b,const auto& e){
            return current()&&policy(b,e)&&current();
        };
        auto externalGrants=[current,policy=std::move(grants)](const auto& receipt)
            ->std::optional<Review::NativeGrants>{
            if(!current())return {};
            auto result=policy(receipt);
            return current()?result:std::nullopt;
        };
        auto commandAdmitted=[current,policy=std::move(commands)](const auto& b,const auto& d,const auto& c){
            return current()&&policy(b,d,c)&&current();
        };
        if(!review_->begin_native_active_review(tap,std::move(input),mode,true,observed,
            std::move(admitted),std::move(protectedDevice),std::move(endpointAdmitted),
            std::move(externalGrants),std::move(commandAdmitted),cancel)){
            if(!review_->active())(void)clear_retired();
            return false;
        }
        if(current()&&binding_->attach_observed(*review_,true)&&current()&&root_&&
           Host::present(*root_,*binding_,true)&&root_admissible()){
            presented_=true;return true;
        }
        // Never start an unpresentable installation. Failed retirement
        // remains retained for explicit retry, with ordinary UI excluded.
        (void)retire_retained();
        return false;
    }
signals:
    void changed();
private:
    QPointer<QObject> root_;
    std::shared_ptr<Review> review_;
    std::shared_ptr<Binding> binding_;
    QMetaObject::Connection bindingChanged_;
    std::shared_ptr<const int> retentionIdentity_;
    bool busy_{},presented_{};
    qulonglong retentionSequence_{};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==thread();}
    [[nodiscard]] static bool native_receipt_ready(const Review::Chain& chain,
        const std::shared_ptr<const Review::Input>& input,Review::Mode mode,
        const Review::Probe::NativeEndpointReceipt& observed,const std::atomic<bool>* cancel){
        return (mode==Review::Mode::finite||mode==Review::Mode::protected_loop)&&
            (!cancel||!cancel->load(std::memory_order_acquire))&&
            observed.current_for(chain,input)&&
            Review::Probe::exact_receipt(observed.parked,
                Review::Probe::Receipt{input->binding(),mode,observed.parked.worker})&&
            observed.endpoint.well_formed()&&
            !observed.endpoint.qualification_only&&observed.parked.mode==mode&&
            observed.endpoint.parked==observed.parked.worker;
    }
    // A preparation is not a reservation. Reprobe before and after each
    // explicit decision; a competing retention or changed endpoint voids it.
    [[nodiscard]] bool prepared_owner(const Prepared& prepared)const{
        return owner()&&prepared&&prepared->port_==this;
    }
    [[nodiscard]] bool prepared_current(const Prepared& prepared,Review::Chain& chain,
        const Review::Chain::DownstreamTap& tap,const std::shared_ptr<const Review::Input>& input,
        const std::atomic<bool>* cancel){
        if(!prepared_owner(prepared)||!prepared->root_||root_!=prepared->root_||
           prepared->sequence_!=retentionSequence_||!ready())return false;
        const auto observed=observe_native_candidate(chain,tap,input,prepared->exact_.parked.mode,true,cancel);
        return observed&&prepared_owner(prepared)&&prepared->root_&&root_==prepared->root_&&
            prepared->sequence_==retentionSequence_&&ready()&&
            Review::Probe::exact_native_observation(prepared->exact_,*observed);
    }
    bool retire_retained(){
        if(!review_||!binding_)return false;
        if(binding_->attached()){
            if(!binding_->closeReview(binding_->binding_id(),true))return false;
        }else if(review_->active()&&!review_->retire())return false;
        return clear_retired();
    }
    bool clear_retired(){
        if(!review_||review_->active()||!binding_||binding_->attached())return false;
        // A retired owner may still need explicit host release. Preserve
        // recovery affordance if the host refuses rather than orphan it.
        presented_=false;
        if(root_){
            auto* current=Host::current(*root_);
            if(current==binding_.get()&&!Host::release(*root_,*binding_,true))return false;
            if(Host::current(*root_)!=nullptr)return false;
        }
        disconnect(bindingChanged_);
        retentionIdentity_.reset();
        binding_.reset();review_.reset();
        return true;
    }
    void retain(std::shared_ptr<Review> review,std::shared_ptr<Binding> binding){
        retentionIdentity_=std::make_shared<const int>(0);
        ++retentionSequence_;
        presented_=false;
        review_=std::move(review);binding_=std::move(binding);
        bindingChanged_=connect(binding_.get(),&Binding::changed,this,[this]{
            // The GUI close action already retired the worker. Clear
            // the Product lease after the binding's own stack unwinds.
            if(!busy_&&review_&&!review_->active()&&!binding_->attached()){
                const std::weak_ptr<const int> exact=retentionIdentity_;
                QMetaObject::invokeMethod(this,[this,exact]{
                    const auto old=exact.lock();
                    if(old&&old==retentionIdentity_)(void)release_retired(true);
                },Qt::QueuedConnection);
            }
        });
    }
    struct Busy final{
        RpPrivateReviewProductPort& self;
        explicit Busy(RpPrivateReviewProductPort& p):self(p){self.busy_=true;emit self.changed();}
        ~Busy(){self.busy_=false;emit self.changed();}
    };
};
}
