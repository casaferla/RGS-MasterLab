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
signals:
    void changed();
private:
    QPointer<QObject> root_;
    std::shared_ptr<Review> review_;
    std::shared_ptr<Binding> binding_;
    QMetaObject::Connection bindingChanged_;
    bool busy_{};
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==thread();}
    struct Busy final{
        RpPrivateReviewProductPort& self;
        explicit Busy(RpPrivateReviewProductPort& p):self(p){self.busy_=true;emit self.changed();}
        ~Busy(){self.busy_=false;emit self.changed();}
    };
};
}
