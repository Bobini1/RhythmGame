#include "Lr2SelectInfoTimerBridge.h"

#include "Lr2SelectNavigationController.h"
#include "Lr2SkinClock.h"

namespace qml::lr2 {
Lr2SelectInfoTimerBridge::Lr2SelectInfoTimerBridge(QObject* parent)
  : QObject(parent)
{
}

Lr2SelectNavigationController*
Lr2SelectInfoTimerBridge::navigationController() const
{
    return navigationControllerValue;
}

void
Lr2SelectInfoTimerBridge::setNavigationController(
  Lr2SelectNavigationController* controller)
{
    if (navigationControllerValue == controller) {
        return;
    }

    if (focusedStateConnection != nullptr) {
        disconnect(focusedStateConnection);
    }

    navigationControllerValue = controller;
    if (navigationControllerValue) {
        focusedStateConnection =
          connect(navigationControllerValue,
                  &Lr2SelectNavigationController::focusedStateChanged,
                  this,
                  &Lr2SelectInfoTimerBridge::restartFromFocusChange);
    } else {
        focusedStateConnection = {};
    }
    emit navigationControllerChanged();
}

Lr2SkinClock*
Lr2SelectInfoTimerBridge::clock() const
{
    return clockValue;
}

void
Lr2SelectInfoTimerBridge::setClock(Lr2SkinClock* clock)
{
    if (clockValue == clock) {
        return;
    }
    clockValue = clock;
    emit clockChanged();
}

bool
Lr2SelectInfoTimerBridge::isActive() const
{
    return activeValue;
}

void
Lr2SelectInfoTimerBridge::setActive(bool active)
{
    if (activeValue == active) {
        return;
    }
    activeValue = active;
    emit activeChanged();
}

void
Lr2SelectInfoTimerBridge::restartFromFocusChange()
{
    if (auto* activeClock = clockValue.data();
        activeValue && activeClock != nullptr) {
        activeClock->restartSelectInfoTimer();
    }
}
} // namespace qml::lr2
