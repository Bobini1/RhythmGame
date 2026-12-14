#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace gameplay {
class ChartRunner;
class CourseRunner;
class Player;
} // namespace gameplay

namespace qml::lr2 {
class Lr2GameplayFrameState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject* chart READ chart WRITE setChart NOTIFY chartChanged)
    Q_PROPERTY(qreal progressPosition READ progressPosition NOTIFY
                 progressPositionChanged)
    Q_PROPERTY(qreal position1 READ position1 NOTIFY position1Changed)
    Q_PROPERTY(qreal position2 READ position2 NOTIFY position2Changed)
    Q_PROPERTY(qreal speedMultiplier1 READ speedMultiplier1 NOTIFY
                 speedMultipliersChanged)
    Q_PROPERTY(qreal speedMultiplier2 READ speedMultiplier2 NOTIFY
                 speedMultipliersChanged)
    Q_PROPERTY(qreal gaugeValue1 READ gaugeValue1 NOTIFY gaugeValue1Changed)
    Q_PROPERTY(qreal gaugeValue2 READ gaugeValue2 NOTIFY gaugeValue2Changed)
    Q_PROPERTY(QString activeGaugeName1 READ activeGaugeName1 NOTIFY
                 activeGaugeName1Changed)
    Q_PROPERTY(QString activeGaugeName2 READ activeGaugeName2 NOTIFY
                 activeGaugeName2Changed)
    Q_PROPERTY(int rhythmTimerSkinTime READ rhythmTimerSkinTime NOTIFY
                 rhythmTimerSkinTimeChanged)

  public:
    explicit Lr2GameplayFrameState(QObject* parent = nullptr);

    QObject* chart() const;
    void setChart(QObject* chart);

    qreal progressPosition() const;
    qreal position1() const;
    qreal position2() const;
    qreal positionAtRenderTime(int side) const;
    qreal speedMultiplier1() const { return speedMultiplier1Value; }
    qreal speedMultiplier2() const { return speedMultiplier2Value; }
    qreal gaugeValue1() const;
    qreal gaugeValue2() const;
    QString activeGaugeName1() const;
    QString activeGaugeName2() const;
    int rhythmTimerSkinTime() const;

    Q_INVOKABLE qreal beatAt(int side, qint64 timestamp) const;
    Q_INVOKABLE void refresh(int frameSkinTime);
    Q_INVOKABLE void reset();

  signals:
    void chartChanged();
    void progressPositionChanged();
    void position1Changed();
    void position2Changed();
    void speedMultipliersChanged();
    void gaugeValue1Changed();
    void gaugeValue2Changed();
    void activeGaugeName1Changed();
    void activeGaugeName2Changed();
    void rhythmTimerSkinTimeChanged();

  private:
    struct GaugeSnapshot
    {
        qreal value = 0.0;
        QString name;
    };

    void cacheChartObjects();
    void reconnectGaugeSignals();
    void refreshGaugeStates();
    static GaugeSnapshot activeGaugeForPlayer(const gameplay::Player* player);
    void setProgressPosition(qreal value);
    void setPosition1(qreal value);
    void setPosition2(qreal value);
    void setGaugeValue1(qreal value);
    void setGaugeValue2(qreal value);
    void setActiveGaugeName1(const QString& value);
    void setActiveGaugeName2(const QString& value);
    void setGaugeState1(const GaugeSnapshot& state);
    void setGaugeState2(const GaugeSnapshot& state);
    void setRhythmTimerSkinTime(int value);
    static bool sameReal(qreal lhs, qreal rhs);

    QPointer<QObject> chartObject;
    QPointer<gameplay::ChartRunner> chartValue;
    QPointer<gameplay::CourseRunner> course;
    QPointer<gameplay::Player> player1;
    QPointer<gameplay::Player> player2;
    QList<QMetaObject::Connection> gaugeConnections;
    bool useDoublePlayLanes = false;
    int lastProgressFrameSkinTime = -1;
    qreal progressPositionValue = 0.0;
    qreal position1Value = 0.0;
    qreal position2Value = 0.0;
    qreal speedMultiplier1Value = 1.0;
    qreal speedMultiplier2Value = 1.0;
    qreal gaugeValue1Value = 0.0;
    qreal gaugeValue2Value = 0.0;
    QString activeGaugeName1Value;
    QString activeGaugeName2Value;
    int rhythmTimerSkinTimeValue = -1;
};
} // namespace qml::lr2
