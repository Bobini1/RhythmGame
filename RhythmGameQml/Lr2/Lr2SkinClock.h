#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2SkinClock : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal nowMs READ nowMs WRITE setNowMs NOTIFY nowMsChanged)
    Q_PROPERTY(qreal sceneStartMs READ sceneStartMs WRITE setSceneStartMs NOTIFY
                 sceneStartMsChanged)
    Q_PROPERTY(int resolutionMs READ resolutionMs WRITE setResolutionMs NOTIFY
                 resolutionMsChanged)
    Q_PROPERTY(QString screenKey READ screenKey WRITE setScreenKey NOTIFY
                 screenKeyChanged)
    Q_PROPERTY(int selectAnimationLimit READ selectAnimationLimit WRITE
                 setSelectAnimationLimit NOTIFY selectAnimationLimitChanged)
    Q_PROPERTY(int barAnimationLimit READ barAnimationLimit WRITE
                 setBarAnimationLimit NOTIFY barAnimationLimitChanged)
    Q_PROPERTY(
      int selectInfoAnimationLimit READ selectInfoAnimationLimit WRITE
        setSelectInfoAnimationLimit NOTIFY selectInfoAnimationLimitChanged)
    Q_PROPERTY(
      int selectInfoStartSkinTime READ selectInfoStartSkinTime WRITE
        setSelectInfoStartSkinTime NOTIFY selectInfoStartSkinTimeChanged)
    Q_PROPERTY(
      int globalSkinTime READ globalSkinTime NOTIFY globalSkinTimeChanged)
    Q_PROPERTY(int selectLiveSkinTime READ selectLiveSkinTime NOTIFY
                 selectLiveSkinTimeChanged)
    Q_PROPERTY(int selectSourceSkinTime READ selectSourceSkinTime NOTIFY
                 selectSourceSkinTimeChanged)
    Q_PROPERTY(int selectInfoElapsed READ selectInfoElapsed NOTIFY
                 selectInfoElapsedChanged)
    Q_PROPERTY(
      int renderSkinTime READ renderSkinTime NOTIFY renderSkinTimeChanged)
    Q_PROPERTY(int barSkinTime READ barSkinTime NOTIFY barSkinTimeChanged)

  public:
    explicit Lr2SkinClock(QObject* parent = nullptr);

    qreal nowMs() const;
    void setNowMs(qreal value);

    qreal sceneStartMs() const;
    void setSceneStartMs(qreal value);

    int resolutionMs() const;
    void setResolutionMs(int value);

    QString screenKey() const;
    void setScreenKey(const QString& value);

    int selectAnimationLimit() const;
    void setSelectAnimationLimit(int value);

    int barAnimationLimit() const;
    void setBarAnimationLimit(int value);

    int selectInfoAnimationLimit() const;
    void setSelectInfoAnimationLimit(int value);

    int selectInfoStartSkinTime() const;
    void setSelectInfoStartSkinTime(int value);

    int globalSkinTime() const;
    int selectLiveSkinTime() const;
    int selectSourceSkinTime() const;
    int selectInfoElapsed() const;
    int renderSkinTime() const;
    int barSkinTime() const;

    Q_INVOKABLE qreal quantize(qreal now) const;
    Q_INVOKABLE void advance(qreal now);
    Q_INVOKABLE void advanceFrame(qreal now);
    Q_INVOKABLE void advancePreciseFrame(qreal now);
    Q_INVOKABLE void restart(qreal now);
    Q_INVOKABLE void restartSelectInfoTimer();

  signals:
    void nowMsChanged();
    void sceneStartMsChanged();
    void resolutionMsChanged();
    void screenKeyChanged();
    void selectAnimationLimitChanged();
    void barAnimationLimitChanged();
    void selectInfoAnimationLimitChanged();
    void selectInfoStartSkinTimeChanged();
    void globalSkinTimeChanged();
    void selectLiveSkinTimeChanged();
    void selectSourceSkinTimeChanged();
    void selectInfoElapsedChanged();
    void renderSkinTimeChanged();
    void barSkinTimeChanged();

  private:
    void recompute();
    void advanceTo(qreal now, bool notifyNow);
    static bool sameReal(qreal lhs, qreal rhs);

    qreal currentNowMs = 0.0;
    qreal currentSceneStartMs = 0.0;
    int currentResolutionMs = 10;
    QString screenKeyValue;
    int selectAnimationLimitValue = 3200;
    int barAnimationLimitValue = 2200;
    int selectInfoAnimationLimitValue = 1000;
    int selectInfoStartSkinTimeValue = 0;
    int globalSkinTimeValue = 0;
    int selectLiveSkinTimeValue = 0;
    int selectSourceSkinTimeValue = 0;
    int selectInfoElapsedValue = 0;
    int renderSkinTimeValue = 0;
    int barSkinTimeValue = 0;
};
} // namespace qml::lr2
