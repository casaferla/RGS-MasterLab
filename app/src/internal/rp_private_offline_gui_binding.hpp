#pragma once
#include <QObject>
#include <QString>
#include <QVariantList>
#include <memory>

namespace rgsml::app::internal {
class RpPrivateOfflineRoster;
class RpPrivateSerialClosure;
// Private, explicitly composed metadata-only QObject. Never owns audio,
// grants a stage, registers a service, or binds itself to Main.
class RpPrivateOfflineGuiBinding final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString revisionKey READ revision_key NOTIFY changed)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QVariantList families READ families NOTIFY changed)
    Q_PROPERTY(bool canUndo READ can_undo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ can_redo NOTIFY changed)
    Q_PROPERTY(QString scopeSummary READ scope_summary NOTIFY changed)
public:
    explicit RpPrivateOfflineGuiBinding(RpPrivateOfflineRoster& roster,
        RpPrivateSerialClosure& chain,bool explicitChoice);
    ~RpPrivateOfflineGuiBinding() override;
    [[nodiscard]] bool available()const noexcept;
    [[nodiscard]] QString revision_key()const;
    [[nodiscard]] QString scope_summary()const;
    [[nodiscard]] QVariantList rows()const;
    [[nodiscard]] QVariantList families()const;
    [[nodiscard]] bool can_undo()const noexcept;
    [[nodiscard]] bool can_redo()const noexcept;
    bool refresh();
    Q_INVOKABLE bool submitKey(const QString& intent,const QString& revisionKey,
        const QString& target,bool explicitChoice);
signals:
    void changed();
private:
    struct State;
    std::unique_ptr<State> state_;
    [[nodiscard]] bool owner()const noexcept;
};
}
