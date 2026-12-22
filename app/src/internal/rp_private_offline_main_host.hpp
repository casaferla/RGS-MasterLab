#pragma once
#include "rp_private_offline_gui_binding.hpp"
#include <QMetaObject>
#include <QPointer>
#include <QThread>
#include <QVariant>

namespace rgsml::app::internal {
// Non-owning typed presentation only. Caller keeps the native binding
// and roster/chain composition alive; no grant, playback or PCM mutation.
class RpPrivateOfflineMainHost final {
public:
    using Binding=RpPrivateOfflineGuiBinding;
    [[nodiscard]] static QObject* current(const QObject& root){
        if(root.thread()!=QThread::currentThread())return nullptr;
        return root.property("privateAutoHealOfflineRosterModel").value<QObject*>();
    }
    [[nodiscard]] static bool present(QObject& root,Binding& binding,bool explicitChoice){
        if(!explicitChoice||!same_thread(root,binding)||!binding.available()||
           binding.revision_key().isEmpty()||!root.property("privateAutoHealOfflineRosterBlocked").isValid()||
           root.property("privateAutoHealOfflineRosterBlocked").toBool()||
           (current(root)&&current(root)!=&binding))return false;
        const QPointer<QObject> r(&root);
        const QPointer<Binding> b(&binding);
        if(!invoke(root,&binding)||!r||!b)return false;
        return current(*r)==b.data()&&r->property("privateAutoHealOfflineRosterReady").toBool()&&b->available();
    }
    [[nodiscard]] static bool release(QObject& root,Binding& binding,bool explicitChoice){
        if(!explicitChoice||!same_thread(root,binding)||current(root)!=&binding)return false;
        const QPointer<QObject> r(&root);
        return invoke(root,nullptr)&&r&&current(*r)==nullptr;
    }
private:
    static bool same_thread(const QObject& root,const QObject& binding){
        return root.thread()==QThread::currentThread()&&binding.thread()==root.thread();
    }
    static bool invoke(QObject& root,QObject* candidate){
        QVariant result;
        return QMetaObject::invokeMethod(&root,"setPrivateAutoHealOfflineRoster",Qt::DirectConnection,
            Q_RETURN_ARG(QVariant,result),Q_ARG(QVariant,QVariant::fromValue(candidate)))&&result.toBool();
    }
};
}
