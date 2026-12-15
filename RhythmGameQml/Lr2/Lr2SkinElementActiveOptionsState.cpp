#include "Lr2SkinElementActiveOptionsState.h"

namespace qml::lr2 {
Lr2SkinElementActiveOptionsState::Lr2SkinElementActiveOptionsState(
  QObject* parent)
  : QObject(parent)
{
}

QVariantList
Lr2SkinElementActiveOptionsState::activeOptions() const
{
    return currentActiveOptions;
}

bool
Lr2SkinElementActiveOptionsState::isActive() const
{
    return activeValue;
}

QSet<int>
Lr2SkinElementActiveOptionsState::activeOptionSet() const
{
    return activeOptionSetValue;
}

bool
Lr2SkinElementActiveOptionsState::setActiveOptions(const QVariantList& value,
                                                   bool active)
{
    if (currentActiveOptions == value && activeValue == active) {
        return false;
    }

    currentActiveOptions = value;
    activeValue = active;
    activeOptionSetValue.clear();
    for (const QVariant& option : currentActiveOptions) {
        bool ok = false;
        const int optionValue = option.toInt(&ok);
        if (ok) {
            activeOptionSetValue.insert(optionValue);
        }
    }
    emit activeOptionsChanged();
    return true;
}
} // namespace qml::lr2
