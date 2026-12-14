#pragma once

#include <QObject>
#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2SkinElementActiveOptionsState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
      QVariantList activeOptions READ activeOptions NOTIFY activeOptionsChanged)
    Q_PROPERTY(bool active READ isActive NOTIFY activeOptionsChanged)

  public:
    explicit Lr2SkinElementActiveOptionsState(QObject* parent = nullptr);

    QVariantList activeOptions() const;
    bool isActive() const;
    QSet<int> activeOptionSet() const;
    bool setActiveOptions(const QVariantList& value, bool active = true);

  signals:
    void activeOptionsChanged();

  private:
    QVariantList currentActiveOptions;
    QSet<int> activeOptionSetValue;
    bool activeValue = true;
};
} // namespace qml::lr2
