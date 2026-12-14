#include "Lr2SkinElementTimerState.h"

namespace qml::lr2 {
Lr2SkinElementTimerState::Lr2SkinElementTimerState(QObject* parent)
    : QObject(parent) {}

bool Lr2SkinElementTimerState::dstTimerCanFire() const {
    return dstTimerCanFireValue;
}

bool Lr2SkinElementTimerState::srcTimerCanFire() const {
    return srcTimerCanFireValue;
}

int Lr2SkinElementTimerState::dstTimerFire() const {
    return dstTimerFireValue;
}

int Lr2SkinElementTimerState::srcTimerFire() const {
    return srcTimerFireValue;
}

void Lr2SkinElementTimerState::setSnapshot(bool dstCanFire,
                                           int dstFire,
                                           bool srcCanFire,
                                           int srcFire) {
    const bool dstCanFireChanged = dstTimerCanFireValue != dstCanFire;
    const bool srcCanFireChanged = srcTimerCanFireValue != srcCanFire;
    const bool dstFireChanged = dstTimerFireValue != dstFire;
    const bool srcFireChanged = srcTimerFireValue != srcFire;
    if (!dstCanFireChanged && !srcCanFireChanged && !dstFireChanged && !srcFireChanged) {
        return;
    }

    dstTimerCanFireValue = dstCanFire;
    srcTimerCanFireValue = srcCanFire;
    dstTimerFireValue = dstFire;
    srcTimerFireValue = srcFire;

    if (dstCanFireChanged) {
        emit dstTimerCanFireChanged();
    }
    if (srcCanFireChanged) {
        emit srcTimerCanFireChanged();
    }
    if (dstFireChanged) {
        emit dstTimerFireChanged();
    }
    if (srcFireChanged) {
        emit srcTimerFireChanged();
    }
}
} // namespace qml::lr2
