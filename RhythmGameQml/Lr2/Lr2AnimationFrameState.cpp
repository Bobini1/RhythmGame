#include "Lr2AnimationFrameState.h"

#include "Lr2SkinClock.h"

#include <algorithm>
#include <cmath>

namespace qml::lr2 {
namespace rt = qml::lr2::runtime;

Lr2AnimationFrameState::Lr2AnimationFrameState(QObject* parent)
  : QObject(parent)
{
}

QObject*
Lr2AnimationFrameState::skinClock() const
{
    return skinClockValue;
}

void
Lr2AnimationFrameState::setSkinClock(QObject* clock)
{
    auto* typedClock = qobject_cast<Lr2SkinClock*>(clock);
    if (skinClockValue == typedClock) {
        return;
    }

    skinClockValue = typedClock;
    reconnectClock();
    emit skinClockChanged();
}

int
Lr2AnimationFrameState::clockMode() const
{
    return clockModeValue;
}

void
Lr2AnimationFrameState::setClockMode(int mode)
{
    mode = std::clamp(
      mode, static_cast<int>(ManualClock), static_cast<int>(SelectInfoClock));
    if (clockModeValue == mode) {
        return;
    }

    clockModeValue = mode;
    reconnectClock();
    emit clockModeChanged();
}

bool
Lr2AnimationFrameState::isEnabled() const
{
    return enabledValue;
}

void
Lr2AnimationFrameState::setEnabled(bool enabled)
{
    if (enabledValue == enabled) {
        return;
    }

    enabledValue = enabled;
    reconnectClock();
    emit enabledChanged();
    updateFrameIndex();
}

QVariant
Lr2AnimationFrameState::sourceData() const
{
    return sourceDataValue;
}

void
Lr2AnimationFrameState::setSourceData(const QVariant& sourceData)
{
    if (sourceDataValue == sourceData) {
        return;
    }

    sourceDataValue = sourceData;
    rebuildSource();
    emit sourceDataChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::skinTime() const
{
    return skinTimeValue;
}

void
Lr2AnimationFrameState::setSkinTime(int skinTime)
{
    skinTime = std::max(0, skinTime);
    if (skinTimeValue == skinTime) {
        return;
    }

    skinTimeValue = skinTime;
    emit skinTimeChanged();
    updateFrameIndex();
}

QVariant
Lr2AnimationFrameState::timers() const
{
    return currentTimers;
}

void
Lr2AnimationFrameState::setTimers(const QVariant& timers)
{
    if (currentTimers == timers) {
        return;
    }

    currentTimers = timers;
    emit timersChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::timerFire() const
{
    return timerFireValue;
}

void
Lr2AnimationFrameState::setTimerFire(int timerFire)
{
    if (timerFireValue == timerFire) {
        return;
    }

    timerFireValue = timerFire;
    emit timerFireChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::sourceTimeOffset() const
{
    return sourceTimeOffsetValue;
}

void
Lr2AnimationFrameState::setSourceTimeOffset(int offset)
{
    offset = std::max(0, offset);
    if (sourceTimeOffsetValue == offset) {
        return;
    }

    sourceTimeOffsetValue = offset;
    emit sourceTimeOffsetChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::frameOverride() const
{
    return frameOverrideValue;
}

void
Lr2AnimationFrameState::setFrameOverride(int frameOverride)
{
    if (frameOverrideValue == frameOverride) {
        return;
    }

    frameOverrideValue = frameOverride;
    emit frameOverrideChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::frameGroupSize() const
{
    return frameGroupSizeValue;
}

void
Lr2AnimationFrameState::setFrameGroupSize(int frameGroupSize)
{
    frameGroupSize = std::max(1, frameGroupSize);
    if (frameGroupSizeValue == frameGroupSize) {
        return;
    }

    frameGroupSizeValue = frameGroupSize;
    emit frameGroupSizeChanged();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::textureWidth() const
{
    return textureWidthValue;
}

void
Lr2AnimationFrameState::setTextureWidth(int textureWidth)
{
    textureWidth = std::max(0, textureWidth);
    if (textureWidthValue == textureWidth) {
        return;
    }

    textureWidthValue = textureWidth;
    emit textureWidthChanged();
    emit textureSizeChanged();
    updateSourceRegionExceedsTextureBounds();
    updateFrameIndex();
}

int
Lr2AnimationFrameState::textureHeight() const
{
    return textureHeightValue;
}

void
Lr2AnimationFrameState::setTextureHeight(int textureHeight)
{
    textureHeight = std::max(0, textureHeight);
    if (textureHeightValue == textureHeight) {
        return;
    }

    textureHeightValue = textureHeight;
    emit textureHeightChanged();
    emit textureSizeChanged();
    updateSourceRegionExceedsTextureBounds();
    updateFrameIndex();
}

QVector2D
Lr2AnimationFrameState::textureSize() const
{
    return QVector2D(static_cast<float>(std::max(1, textureWidthValue)),
                     static_cast<float>(std::max(1, textureHeightValue)));
}

qreal
Lr2AnimationFrameState::sourceHeightRatio() const
{
    return sourceHeightRatioValue;
}

void
Lr2AnimationFrameState::setSourceHeightRatio(qreal ratio)
{
    ratio = std::clamp(ratio, 0.0, 1.0);
    if (qFuzzyCompare(sourceHeightRatioValue, ratio)) {
        return;
    }
    sourceHeightRatioValue = ratio;
    emit sourceHeightRatioChanged();
    updateEffectiveSourceRects();
}

int
Lr2AnimationFrameState::frameIndex() const
{
    return frameIndexValue;
}

QVector4D
Lr2AnimationFrameState::sourceRect() const
{
    return sourceRectValue;
}

QRectF
Lr2AnimationFrameState::sourceClipRect() const
{
    return sourceClipRectValue;
}

QVector4D
Lr2AnimationFrameState::effectiveSourceRect() const
{
    return effectiveSourceRectValue;
}

QRectF
Lr2AnimationFrameState::effectiveSourceClipRect() const
{
    return effectiveSourceClipRectValue;
}

bool
Lr2AnimationFrameState::sourceRegionExceedsTextureBounds() const
{
    return currentSourceRegionExceedsTextureBounds;
}

void
Lr2AnimationFrameState::rebuildSource()
{
    Source next;
    rt::readSource(sourceDataValue, next);
    sourceValue = next;
    updateSourceRegionExceedsTextureBounds();
}

void
Lr2AnimationFrameState::updateSourceRegionExceedsTextureBounds()
{
    const bool next =
      sourceValue.valid && sourceValue.w > 0 && sourceValue.h > 0 &&
      textureWidthValue > 0 && textureHeightValue > 0 &&
      (sourceValue.x < 0 || sourceValue.y < 0 ||
       static_cast<qint64>(sourceValue.x) + sourceValue.w > textureWidthValue ||
       static_cast<qint64>(sourceValue.y) + sourceValue.h > textureHeightValue);
    if (currentSourceRegionExceedsTextureBounds == next) {
        return;
    }
    currentSourceRegionExceedsTextureBounds = next;
    emit sourceRegionExceedsTextureBoundsChanged();
}

void
Lr2AnimationFrameState::updateEffectiveSourceRects()
{
    QVector4D nextRect = sourceRectValue;
    nextRect.setW(nextRect.w() * static_cast<float>(sourceHeightRatioValue));
    if (effectiveSourceRectValue != nextRect) {
        effectiveSourceRectValue = nextRect;
        emit effectiveSourceRectChanged();
    }

    QRectF nextClipRect = sourceClipRectValue;
    nextClipRect.setHeight(nextClipRect.height() * sourceHeightRatioValue);
    if (effectiveSourceClipRectValue != nextClipRect) {
        effectiveSourceClipRectValue = nextClipRect;
        emit effectiveSourceClipRectChanged();
    }
}

void
Lr2AnimationFrameState::reconnectClock()
{
    if (clockConnection != nullptr) {
        QObject::disconnect(clockConnection);
        clockConnection = {};
    }

    if (!enabledValue || !skinClockValue || clockModeValue == ManualClock) {
        return;
    }

    switch (clockModeValue) {
        case RenderClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::renderSkinTimeChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        case SelectSourceClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::selectSourceSkinTimeChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        case BarClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::barSkinTimeChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        case GlobalClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::globalSkinTimeChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        case SelectLiveClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::selectLiveSkinTimeChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        case SelectInfoClock:
            clockConnection = QObject::connect(
              skinClockValue,
              &Lr2SkinClock::selectInfoElapsedChanged,
              this,
              &Lr2AnimationFrameState::updateSkinTimeFromClock);
            break;
        default:
            break;
    }

    updateSkinTimeFromClock();
}

void
Lr2AnimationFrameState::updateSkinTimeFromClock()
{
    if (!skinClockValue || clockModeValue == ManualClock) {
        return;
    }

    setSkinTime(clockSkinTime());
}

void
Lr2AnimationFrameState::updateFrameIndex()
{
    int next = 0;
    const int frames = frameCount(sourceValue);
    const int animationFrames = frameGroupSizeValue > 1
                                  ? std::max(1, frames / frameGroupSizeValue)
                                  : frames;

    if (enabledValue && frameOverrideValue >= 0) {
        next = std::clamp(frameOverrideValue, 0, std::max(0, frames - 1));
    } else if (enabledValue && sourceValue.valid && animationFrames > 1 &&
               sourceValue.cycle > 0) {
        const qreal fire = effectiveTimerFire();
        const qreal animTime = skinTimeValue - fire - sourceTimeOffsetValue;
        const qreal msPerFrame =
          static_cast<qreal>(sourceValue.cycle) / animationFrames;
        if (fire >= 0.0 && animTime >= 0.0 && msPerFrame >= 1.0) {
            const qreal phase =
              std::fmod(animTime, static_cast<qreal>(sourceValue.cycle));
            next = std::clamp(static_cast<int>(std::floor(phase / msPerFrame)),
                              0,
                              animationFrames - 1);
        }
    }

    const QVector4D nextRect =
      sourceRectFor(sourceValue, next, textureWidthValue, textureHeightValue);
    const QRectF nextClipRect = sourceClipRectFor(sourceValue, next);
    const bool frameChanged = frameIndexValue != next;
    const bool rectChanged = sourceRectValue != nextRect;
    const bool clipRectChanged = sourceClipRectValue != nextClipRect;

    if (frameChanged) {
        frameIndexValue = next;
        emit frameIndexChanged();
    }
    if (rectChanged) {
        sourceRectValue = nextRect;
        emit sourceRectChanged();
    }
    if (clipRectChanged) {
        sourceClipRectValue = nextClipRect;
        emit sourceClipRectChanged();
    }
    if (rectChanged || clipRectChanged) {
        updateEffectiveSourceRects();
    }
}

int
Lr2AnimationFrameState::clockSkinTime() const
{
    if (!skinClockValue) {
        return skinTimeValue;
    }

    switch (clockModeValue) {
        case RenderClock:
            return skinClockValue->renderSkinTime();
        case SelectSourceClock:
            return skinClockValue->selectSourceSkinTime();
        case BarClock:
            return skinClockValue->barSkinTime();
        case GlobalClock:
            return skinClockValue->globalSkinTime();
        case SelectLiveClock:
            return skinClockValue->selectLiveSkinTime();
        case SelectInfoClock:
            return skinClockValue->selectInfoElapsed();
        default:
            return skinTimeValue;
    }
}

qreal
Lr2AnimationFrameState::effectiveTimerFire() const
{
    if (timerFireValue > -2147483648) {
        return timerFireValue;
    }
    if (!currentTimers.isValid() || currentTimers.isNull()) {
        return 0.0;
    }
    return rt::timerValue(currentTimers, sourceValue.timer);
}

int
Lr2AnimationFrameState::frameCount(const Source& source)
{
    return std::max(1, source.divX) * std::max(1, source.divY);
}

QVector4D
Lr2AnimationFrameState::sourceRectFor(const Source& source,
                                      int frameIndex,
                                      int textureWidth,
                                      int textureHeight)
{
    if (!source.valid || textureWidth <= 0 || textureHeight <= 0 ||
        source.x < 0 || source.y < 0 || source.w <= 0 || source.h <= 0) {
        return QVector4D(0.0f, 0.0f, 1.0f, 1.0f);
    }

    const int divX = std::max(1, source.divX);
    const int divY = std::max(1, source.divY);
    const qreal cellW = static_cast<qreal>(source.w) / divX;
    const qreal cellH = static_cast<qreal>(source.h) / divY;
    const int col = frameIndex % divX;
    const int row = (frameIndex / divX) % divY;

    return QVector4D(
      static_cast<float>((source.x + col * cellW) / textureWidth),
      static_cast<float>((source.y + row * cellH) / textureHeight),
      static_cast<float>(cellW / textureWidth),
      static_cast<float>(cellH / textureHeight));
}

QRectF
Lr2AnimationFrameState::sourceClipRectFor(const Source& source, int frameIndex)
{
    if (!source.valid || source.w <= 0 || source.h <= 0) {
        return QRectF(0.0, 0.0, 0.0, 0.0);
    }

    const int divX = std::max(1, source.divX);
    const int divY = std::max(1, source.divY);
    const qreal cellW = static_cast<qreal>(source.w) / divX;
    const qreal cellH = static_cast<qreal>(source.h) / divY;
    const int col = frameIndex % divX;
    const int row = (frameIndex / divX) % divY;

    return QRectF(source.x + col * cellW, source.y + row * cellH, cellW, cellH);
}
} // namespace qml::lr2
