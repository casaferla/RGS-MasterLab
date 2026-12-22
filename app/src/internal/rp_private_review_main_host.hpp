#pragma once
#include "rp_private_review_gui_binding.hpp"
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QThread>
#include <QVariant>

namespace rgsml::app::internal {
// Non-owning typed presentation handoff. The caller retains the admitted
// review and GUI binding until exact retirement; this never installs PCM,
// creates authority, starts observation, or calls playback.
class RpPrivateReviewMainHost final {
public:
    [[nodiscard]] static QObject* current(const QObject& root) {
        if(root.thread()!=QThread::currentThread())return nullptr;
        return root.property("privateAutoHealReviewModel").value<QObject*>();
    }
    [[nodiscard]] static bool present(QObject& root,RpPrivateReviewGuiBinding& binding,
        bool explicitChoice) {
        if(!explicitChoice||!same_thread(root,binding)||!binding.attached()||
           !binding.available()||binding.binding_key().isEmpty())return false;
        const auto key=binding.binding_key();
        const QPointer<QObject> guardedRoot(&root);
        const QPointer<RpPrivateReviewGuiBinding> guardedBinding(&binding);
        if(!invoke(root,&binding)||!guardedRoot||!guardedBinding)return false;
        return current(*guardedRoot)==guardedBinding.data()&&guardedRoot->property("privateAutoHealReviewAttached").toBool()&&
            guardedBinding->attached()&&guardedBinding->available()&&guardedBinding->binding_key()==key;
    }
    // A failed retirement is still an attached owner. Never clear it.
    [[nodiscard]] static bool release(QObject& root,RpPrivateReviewGuiBinding& binding,
        bool explicitChoice) {
        if(!explicitChoice||!same_thread(root,binding)||binding.attached()||
           current(root)!=&binding)return false;
        const QPointer<QObject> guardedRoot(&root);
        return invoke(root,nullptr)&&guardedRoot&&current(*guardedRoot)==nullptr&&
            !guardedRoot->property("privateAutoHealReviewAttached").toBool();
    }
private:
    [[nodiscard]] static bool same_thread(const QObject& root,const QObject& binding) {
        return root.thread()==QThread::currentThread()&&binding.thread()==root.thread();
    }
    [[nodiscard]] static bool invoke(QObject& root,QObject* candidate) {
        QVariant result;
        return QMetaObject::invokeMethod(&root,"setPrivateAutoHealReview",Qt::DirectConnection,
            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant::fromValue(candidate)))&&result.toBool();
    }
};
}
