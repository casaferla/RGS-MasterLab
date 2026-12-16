#pragma once
#include "rp_private_review_main_host.hpp"
#include "rp_private_windows_stopped_review.hpp"
#include <QPointer>

namespace rgsml::app::internal {
// Private Product-side retention and presentation. QML receives only the
// read-only exclusion bit. No grant issuer or QML installation method.
class RpPrivateReviewProductPort final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool retained READ retained NOTIFY changed)
public:
    using Review=RpPrivateWindowsStoppedReview;
    using Binding=RpPrivateReviewGuiBinding;
    using Host=RpPrivateReviewMainHost;
    explicit RpPrivateReviewProductPort(QObject* parent=nullptr):QObject(parent){}
    [[nodiscard]] bool retained()const noexcept{return owner()&&(busy_||bool(review_));}
    [[nodiscard]] bool set_root(QObject& root){
        if(!owner()||retained()||root.thread()!=thread()||root_)return false;
        root_=&root;return true;
    }
    [[nodiscard]] bool ready()const{
        return owner()&&!retained()&&root_&&root_->thread()==thread()&&
            !root_->property("masteringWorkspace").toBool()&&
            !root_->property("monitorExclusive").toBool()&&
            !root_->property("pairedAuditionActive").toBool()&&Host::current(*root_)==nullptr;
    }
    // Transfer exact shared lifetimes for an already admitted STOPPED
    // observed view. No new transport authority is obtained here.
    [[nodiscard]] bool present_admitted(std::shared_ptr<Review> review,
        std::shared_ptr<Binding> binding,bool explicitChoice){
        if(!explicitChoice||!ready()||!review||!binding||binding->thread()!=thread()||
           !binding->bound_to(*review)||!binding->available()||!binding->observation_active())return false;
        Busy hold{*this};
        retain(std::move(review),std::move(binding));
        return root_&&Host::present(*root_,*binding_,true);
    }
signals:
    void changed();
private:
    QPointer<QObject> root_;
    std::shared_ptr<Review> review_;
    std::shared_ptr<Binding> binding_;
    QMetaObject::Connection bindingChanged_;
    bool busy_{};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==thread();}
    void retain(std::shared_ptr<Review> review,std::shared_ptr<Binding> binding){
        review_=std::move(review);binding_=std::move(binding);
        bindingChanged_=connect(binding_.get(),&Binding::changed,this,[this]{
            emit changed();
            // The GUI close action already retired the worker. Clear
            // the Product lease after the binding's own stack unwinds.
            if(!busy_&&review_&&!review_->active()&&!binding_->attached())
                QMetaObject::invokeMethod(this,[this]{(void)release_retired(true);},Qt::QueuedConnection);
        });
    }
    struct Busy final{
        RpPrivateReviewProductPort& self;
        explicit Busy(RpPrivateReviewProductPort& p):self(p){self.busy_=true;emit self.changed();}
        ~Busy(){self.busy_=false;emit self.changed();}
    };
};
}
