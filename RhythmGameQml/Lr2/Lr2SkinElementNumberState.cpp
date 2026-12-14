#include "Lr2SkinElementNumberState.h"

#include <limits>

namespace qml::lr2 {
Lr2SkinElementNumberState::Lr2SkinElementNumberState(QObject* parent)
  : QObject(parent)
{
}

int
Lr2SkinElementNumberState::dependencyMask() const
{
    return dependencyMaskValue;
}

int
Lr2SkinElementNumberState::revision() const
{
    return revisionValue;
}

void
Lr2SkinElementNumberState::setDependencyMask(int dependencyMask)
{
    if (dependencyMaskValue == dependencyMask) {
        return;
    }
    dependencyMaskValue = dependencyMask;
    emit dependencyMaskChanged();
}

void
Lr2SkinElementNumberState::refresh()
{
    revisionValue =
      revisionValue == std::numeric_limits<int>::max() ? 0 : revisionValue + 1;
    emit revisionChanged();
}
} // namespace qml::lr2
