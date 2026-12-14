#include "Lr2GameplayPositionTransform.h"

#include "Lr2GameplayFrameState.h"
#include "gameplay/ChartRunner.h"

#include <QMatrix4x4>
#include <QQuickWindow>

#include <cmath>

namespace qml::lr2 {
using gameplay::Player;

Lr2GameplayPositionTransform::Lr2GameplayPositionTransform(QObject* parent)
  : QQuickTransform(parent)
{
}

Lr2GameplayFrameState*
Lr2GameplayPositionTransform::frameState() const
{
    return frameStateValue;
}

void
Lr2GameplayPositionTransform::setFrameState(Lr2GameplayFrameState* state)
{
    if (frameStateValue == state) {
        return;
    }
    frameStateValue = state;
    reconnectPositionSignal();
    emit frameStateChanged();
    update();
}

QObject*
Lr2GameplayPositionTransform::player() const
{
    return playerValue;
}

void
Lr2GameplayPositionTransform::setPlayer(QObject* player)
{
    if (playerValue == player) {
        return;
    }
    playerValue = player;
    reconnectPositionSignal();
    emit playerChanged();
    update();
}

QQuickItem*
Lr2GameplayPositionTransform::targetItem() const
{
    return targetItemValue;
}

void
Lr2GameplayPositionTransform::setTargetItem(QQuickItem* item)
{
    if (targetItemValue == item) {
        return;
    }

    if (targetWindowConnection != nullptr) {
        disconnect(targetWindowConnection);
        targetWindowConnection = {};
    }
    if (targetDestroyedConnection != nullptr) {
        disconnect(targetDestroyedConnection);
        targetDestroyedConnection = {};
    }

    targetItemValue = item;
    if (targetItemValue) {
        targetWindowConnection =
          connect(targetItemValue,
                  &QQuickItem::windowChanged,
                  this,
                  &Lr2GameplayPositionTransform::reconnectRenderFrameSignal);
        targetDestroyedConnection =
          connect(targetItemValue, &QObject::destroyed, this, [this]() {
              targetItemValue = nullptr;
              reconnectRenderFrameSignal(nullptr);
              emit targetItemChanged();
          });
    }

    reconnectRenderFrameSignal(targetItemValue ? targetItemValue->window()
                                               : nullptr);
    emit targetItemChanged();
    update();
}

int
Lr2GameplayPositionTransform::side() const
{
    return sideValue;
}

void
Lr2GameplayPositionTransform::setSide(int side)
{
    side = side == 2 ? 2 : 1;
    if (sideValue == side) {
        return;
    }
    sideValue = side;
    reconnectPositionSignal();
    emit sideChanged();
    update();
}

qreal
Lr2GameplayPositionTransform::multiplier() const
{
    return multiplierValue;
}

void
Lr2GameplayPositionTransform::setMultiplier(qreal multiplier)
{
    if (!std::isfinite(multiplier)) {
        multiplier = 0.0;
    }
    if (std::abs(multiplierValue - multiplier) <= 0.000001) {
        return;
    }
    multiplierValue = multiplier;
    emit multiplierChanged();
    update();
}

void
Lr2GameplayPositionTransform::applyTo(QMatrix4x4* matrix) const
{
    if ((matrix == nullptr) || multiplierValue == 0.0) {
        return;
    }

    qreal position = 0.0;
    if (frameStateValue) {
        position = frameStateValue->positionAtRenderTime(sideValue);
    } else if (const auto* player = qobject_cast<Player*>(playerValue.data())) {
        position = player->getPosition();
    }
    if (std::isfinite(position)) {
        matrix->translate(0.0F, static_cast<float>(position * multiplierValue));
    }
}

void
Lr2GameplayPositionTransform::reconnectPositionSignal()
{
    if (positionConnection != nullptr) {
        disconnect(positionConnection);
        positionConnection = {};
    }

    if (auto* player = qobject_cast<Player*>(playerValue.data())) {
        positionConnection = connect(player,
                                     &Player::positionChanged,
                                     this,
                                     &Lr2GameplayPositionTransform::update);
        return;
    }

    if (frameStateValue) {
        positionConnection =
          sideValue == 2 ? connect(frameStateValue,
                                   &Lr2GameplayFrameState::position2Changed,
                                   this,
                                   &Lr2GameplayPositionTransform::update)
                         : connect(frameStateValue,
                                   &Lr2GameplayFrameState::position1Changed,
                                   this,
                                   &Lr2GameplayPositionTransform::update);
    }
}

void
Lr2GameplayPositionTransform::reconnectRenderFrameSignal(QQuickWindow* window)
{
    if (renderFrameConnection != nullptr) {
        disconnect(renderFrameConnection);
        renderFrameConnection = {};
    }

    if (window != nullptr) {
        renderFrameConnection =
          connect(window,
                  &QQuickWindow::beforeSynchronizing,
                  this,
                  &Lr2GameplayPositionTransform::updateForRenderFrame,
                  Qt::DirectConnection);
    }
}

void
Lr2GameplayPositionTransform::updateForRenderFrame()
{
    update();
}
} // namespace qml::lr2
