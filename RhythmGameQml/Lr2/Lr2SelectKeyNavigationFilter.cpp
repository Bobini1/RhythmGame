#include "Lr2SelectKeyNavigationFilter.h"

#include <QEvent>
#include <QKeyEvent>

namespace qml::lr2 {
Lr2SelectKeyNavigationFilter::Lr2SelectKeyNavigationFilter(QObject* parent)
  : QObject(parent)
{
}

Lr2SelectKeyNavigationFilter::~Lr2SelectKeyNavigationFilter()
{
    uninstallTargetFilter();
}

QObject*
Lr2SelectKeyNavigationFilter::target() const
{
    return targetValue;
}

void
Lr2SelectKeyNavigationFilter::setTarget(QObject* target)
{
    if (targetValue == target) {
        return;
    }

    uninstallTargetFilter();
    targetValue = target;
    installTargetFilter();
    emit targetChanged();
}

bool
Lr2SelectKeyNavigationFilter::selectScrollReady() const
{
    return selectScrollReadyValue;
}

void
Lr2SelectKeyNavigationFilter::setSelectScrollReady(bool ready)
{
    if (selectScrollReadyValue == ready) {
        return;
    }

    selectScrollReadyValue = ready;
    emit selectScrollReadyChanged();
}

Lr2SelectNavigationController*
Lr2SelectKeyNavigationFilter::navigationController() const
{
    return navigationControllerValue;
}

void
Lr2SelectKeyNavigationFilter::setNavigationController(
  Lr2SelectNavigationController* controller)
{
    if (navigationControllerValue == controller) {
        return;
    }

    navigationControllerValue = controller;
    emit navigationControllerChanged();
}

bool
Lr2SelectKeyNavigationFilter::eventFilter(QObject* watched, QEvent* event)
{
    Lr2SelectNavigationController* controller =
      navigationControllerValue.data();
    if (watched != targetValue || event->type() != QEvent::KeyPress ||
        (controller == nullptr) || !selectScrollReady()) {
        return QObject::eventFilter(watched, event);
    }

    auto* keyEvent = static_cast<QKeyEvent*>(event);
    switch (keyEvent->key()) {
        case Qt::Key_Up:
            controller->decrementViewIndex(keyEvent->isAutoRepeat());
            keyEvent->accept();
            return true;
        case Qt::Key_Down:
            controller->incrementViewIndex(keyEvent->isAutoRepeat());
            keyEvent->accept();
            return true;
        default:
            return QObject::eventFilter(watched, event);
    }
}

void
Lr2SelectKeyNavigationFilter::uninstallTargetFilter()
{
    if (targetValue) {
        targetValue->removeEventFilter(this);
    }
}

void
Lr2SelectKeyNavigationFilter::installTargetFilter()
{
    if (targetValue) {
        targetValue->installEventFilter(this);
    }
}
} // namespace qml::lr2
