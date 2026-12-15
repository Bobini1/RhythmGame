#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2SelectVisualState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal visualIndex READ visualIndex WRITE setVisualIndex NOTIFY
                 visualIndexChanged)
    Q_PROPERTY(int logicalCount READ logicalCount WRITE setLogicalCount NOTIFY
                 logicalCountChanged)
    Q_PROPERTY(int scrollDirection READ scrollDirection WRITE setScrollDirection
                 NOTIFY scrollDirectionChanged)
    Q_PROPERTY(int scrollDownDirection READ scrollDownDirection WRITE
                 setScrollDownDirection NOTIFY scrollDownDirectionChanged)
    Q_PROPERTY(int fixed READ fixed NOTIFY fixedChanged)
    Q_PROPERTY(int rawFixed READ rawFixed NOTIFY rawFixedChanged)
    Q_PROPERTY(int baseIndex READ baseIndex NOTIFY baseIndexChanged)
    Q_PROPERTY(
      int cursorBaseIndex READ cursorBaseIndex NOTIFY cursorBaseIndexChanged)
    Q_PROPERTY(qreal offset READ offset NOTIFY offsetChanged)
    Q_PROPERTY(bool animationRunning READ animationRunning NOTIFY
                 animationRunningChanged)

  public:
    explicit Lr2SelectVisualState(QObject* parent = nullptr);

    qreal visualIndex() const;
    void setVisualIndex(qreal value);

    int logicalCount() const;
    void setLogicalCount(int value);

    int scrollDirection() const;
    void setScrollDirection(int value);

    int scrollDownDirection() const;
    void setScrollDownDirection(int value);

    int fixed() const;
    int rawFixed() const;
    int baseIndex() const;
    int cursorBaseIndex() const;
    qreal offset() const;
    bool animationRunning() const;

    Q_INVOKABLE void jumpTo(qreal value);
    Q_INVOKABLE void startAnimation(qreal from,
                                    qreal to,
                                    int durationMs,
                                    qreal nowMs);
    Q_INVOKABLE bool advanceAnimation(qreal nowMs);
    Q_INVOKABLE void stopAnimation();

  signals:
    void visualIndexChanged();
    void logicalCountChanged();
    void scrollDirectionChanged();
    void scrollDownDirectionChanged();
    void fixedChanged();
    void rawFixedChanged();
    void baseIndexChanged();
    void cursorBaseIndexChanged();
    void offsetChanged();
    void logicalPositionChanged();
    void animationRunningChanged();
    void animationFinished();

  private:
    void setVisualIndexValue(qreal value);
    void recompute();

    qreal visualIndexValue = 0.0;
    int logicalCountValue = 0;
    int scrollDirectionValue = 0;
    int scrollDownDirectionValue = 2;
    int fixedValue = 0;
    int rawFixedValue = 0;
    int baseIndexValue = 0;
    int cursorBaseIndexValue = 0;
    qreal offsetValue = 0.0;
    bool animationRunningValue = false;
    qreal animationFrom = 0.0;
    qreal animationTo = 0.0;
    qreal animationStartMs = 0.0;
    qreal animationEndMs = 0.0;
};
} // namespace qml::lr2
