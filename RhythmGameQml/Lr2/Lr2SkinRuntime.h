#pragma once

#include "Lr2SkinElementActiveOptionsState.h"
#include "Lr2SkinElementDescriptorValue.h"
#include "Lr2SkinElementNumberState.h"
#include "Lr2SkinRuntimeTypes.h"
#include "Lr2SkinTimerState.h"

#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>

namespace qml::lr2 {
class Lr2SkinElementTimerState;

class Lr2SkinRuntime : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QObject* skinModel READ skinModel WRITE setSkinModel NOTIFY
                 skinModelChanged)
    Q_PROPERTY(QList<int> runtimeActiveOptions READ runtimeActiveOptions WRITE
                 setRuntimeActiveOptions NOTIFY runtimeActiveOptionsChanged)
    Q_PROPERTY(qml::lr2::Lr2SkinTimerState* timerState READ timerState WRITE
                 setTimerState NOTIFY timerStateChanged)
    Q_PROPERTY(QString screenKey READ screenKey WRITE setScreenKey NOTIFY
                 screenKeyChanged)
    Q_PROPERTY(bool gameplayScreen READ gameplayScreen WRITE setGameplayScreen
                 NOTIFY gameplayScreenChanged)
    Q_PROPERTY(
      qreal selectBarElementSortBase READ selectBarElementSortBase WRITE
        setSelectBarElementSortBase NOTIFY selectBarElementSortBaseChanged)
    Q_PROPERTY(QVariantList elementDescriptors READ elementDescriptors NOTIFY
                 elementDescriptorsChanged)
    Q_PROPERTY(int descriptorRevision READ descriptorRevision NOTIFY
                 elementDescriptorsChanged)
    Q_PROPERTY(QVariantList elementTimerStates READ elementTimerStates NOTIFY
                 elementTimerStatesChanged)
    Q_PROPERTY(QVariantList noteDstTimerFires READ noteDstTimerFires NOTIFY
                 noteDstTimerFiresChanged)
    Q_PROPERTY(QVariantList lineDstTimerFires READ lineDstTimerFires NOTIFY
                 lineDstTimerFiresChanged)
    Q_PROPERTY(bool noteFieldUsesActiveOptions READ noteFieldUsesActiveOptions
                 NOTIFY noteFieldUsesActiveOptionsChanged)
    Q_PROPERTY(bool usesGameplayHitEvents READ usesGameplayHitEvents NOTIFY
                 usesGameplayHitEventsChanged)

  public:
    explicit Lr2SkinRuntime(QObject* parent = nullptr);

    QObject* skinModel() const;
    void setSkinModel(QObject* model);

    QList<int> runtimeActiveOptions() const;
    void setRuntimeActiveOptions(const QList<int>& value);

    Lr2SkinTimerState* timerState() const;
    void setTimerState(Lr2SkinTimerState* value);

    QString screenKey() const;
    void setScreenKey(const QString& value);

    bool gameplayScreen() const;
    void setGameplayScreen(bool value);

    qreal selectBarElementSortBase() const;
    void setSelectBarElementSortBase(qreal value);

    QVariantList elementDescriptors() const;
    int descriptorRevision() const;
    QVariantList elementTimerStates() const;
    QVariantList noteDstTimerFires() const;
    QVariantList lineDstTimerFires() const;

    Q_INVOKABLE qml::lr2::Lr2SkinElementDescriptorValue descriptor(
      int index) const;
    Q_INVOKABLE QVariantList elementActiveOptionsForElement(int index) const;
    Q_INVOKABLE qml::lr2::Lr2SkinElementActiveOptionsState*
    elementActiveOptionsState(int index) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue staticStateForElement(
      int index) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue stateForElement(
      int index,
      int skinTime) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue sliderTrackStateForElement(
      int index,
      int skinTime) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue noteDstState(
      int index,
      int skinTime) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue lineDstState(
      int index,
      int skinTime) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue
    noteDstStateForTimerFire(int index, int skinTime, int timerFire) const;
    Q_INVOKABLE qml::lr2::Lr2TimelineStateValue
    lineDstStateForTimerFire(int index, int skinTime, int timerFire) const;
    Q_INVOKABLE bool noteDstStateUsesSkinTime(int index) const;
    Q_INVOKABLE bool lineDstStateUsesSkinTime(int index) const;
    Q_INVOKABLE int dstTimerFire(int index) const;
    Q_INVOKABLE int srcTimerFire(int index) const;
    Q_INVOKABLE bool dstTimerCanFire(int index) const;
    Q_INVOKABLE bool srcTimerCanFire(int index) const;
    Q_INVOKABLE QObject* elementTimerState(int index) const;
    Q_INVOKABLE qml::lr2::Lr2SkinElementNumberState* elementNumberState(
      int index) const;
    Q_INVOKABLE void refreshGameplayNumbers(int dirtyMask);
    bool noteFieldUsesActiveOptions() const;
    bool usesGameplayHitEvents() const;

  signals:
    void skinModelChanged();
    void runtimeActiveOptionsChanged();
    void timerStateChanged();
    void screenKeyChanged();
    void gameplayScreenChanged();
    void selectBarElementSortBaseChanged();
    void elementDescriptorsChanged();
    void elementTimerStatesChanged();
    void noteDstTimerFiresChanged();
    void lineDstTimerFiresChanged();
    void noteFieldUsesActiveOptionsChanged();
    void usesGameplayHitEventsChanged();

  private slots:
    void rebuildDescriptors();
    void updateTimerFires();
    void updateGameplayTimerFires();
    void updateSelectInfoTimerFires();

  private:
    struct TimerSnapshot
    {
        bool dstTimerCanFire = false;
        bool srcTimerCanFire = false;
        int dstTimerFire = -1;
        int srcTimerFire = -1;
    };

    struct ElementDescriptor : public Lr2SkinElementDescriptorValue
    {
        qml::lr2::runtime::Source source;
        QVector<qml::lr2::runtime::Dst> dsts;
        qml::lr2::runtime::DstAnalysis dstAnalysis;
        bool elementActive = true;
        QVariantList elementActiveOptions;
        Lr2TimelineStateValue staticState;
        TimerSnapshot timers;
    };

    struct LaneDescriptor
    {
        QVector<qml::lr2::runtime::Dst> dsts;
        qml::lr2::runtime::DstAnalysis analysis;
        Lr2TimelineStateValue staticState;
    };

    QVariant modelData(int row, const char* roleName) const;
    QVariantList modelListProperty(const char* name) const;
    LaneDescriptor buildLaneDescriptor(const QVariant& dsts) const;
    ElementDescriptor buildDescriptor(int index,
                                      int type,
                                      const QVariant& sourceValue,
                                      const QVariantList& dstValues,
                                      const QVariantList& noteDsts) const;
    TimerSnapshot timerSnapshotFor(const ElementDescriptor& descriptor) const;
    Lr2TimelineStateValue stateForLane(const QVector<LaneDescriptor>& lanes,
                                       const QVariantList& timerFires,
                                       int index,
                                       int skinTime) const;
    Lr2TimelineStateValue stateForLaneWithTimerFire(
      const QVector<LaneDescriptor>& lanes,
      int index,
      int skinTime,
      int timerFire) const;
    bool laneStateUsesSkinTime(const QVector<LaneDescriptor>& lanes,
                               int index) const;
    int laneTimerFire(const LaneDescriptor& lane) const;
    QVariantList timerFiresForLanes(const QVector<LaneDescriptor>& lanes) const;
    void updateNoteFieldTimerFires();
    const ElementDescriptor* descriptorAt(int index) const;
    void updateTimerFiresForIndexes(const QVector<int>& indexes);
    void ensureElementTimerStateCount(int count);
    void ensureElementNumberStateCount(int count);
    void ensureElementActiveOptionsStateCount(int count);
    void updateElementTimerState(int index, const TimerSnapshot& snapshot);
    bool updateElementActiveOptionsState(int index,
                                         const QVariantList& activeOptions,
                                         bool active);
    void updateSelectBarElementSortZ();
    void resetElementTimerStates();
    void resetElementNumberStates();
    void resetElementActiveOptionsStates();
    void reconnectSkinModel();
    void reconnectTimerState();
    void refreshActiveOptions(const QVector<int>& changedOptionIds = {});
    void notifyElementDataChanged();

    QPointer<QAbstractItemModel> skinModelValue;
    QPointer<Lr2SkinTimerState> timerStateValue;
    QList<int> currentRuntimeActiveOptions;
    QSet<int> activeOptionSetValue;
    QString screenKeyValue;
    bool gameplayScreenValue = false;
    qreal selectBarElementSortBaseValue = 0.0;
    QVector<ElementDescriptor> descriptors;
    int descriptorRevisionValue = 0;
    QVector<Lr2SkinElementTimerState*> currentElementTimerStates;
    QVector<Lr2SkinElementNumberState*> elementNumberStates;
    QVector<Lr2SkinElementActiveOptionsState*> elementActiveOptionsStates;
    std::array<QVector<int>, 8> numberDescriptorIndexesByDependency;
    QVector<int> numberRefreshIndexMarks;
    int numberRefreshMark = 0;
    QVector<int> activeOptionDescriptorIndexes;
    QHash<int, QVector<int>> activeOptionDescriptorIndexesByOption;
    QVector<int> activeOptionRefreshIndexMarks;
    int activeOptionRefreshMark = 0;
    QVector<int> timerDescriptorIndexes;
    QVector<int> selectInfoTimerDescriptorIndexes;
    QHash<int, QVector<int>> timerDescriptorIndexesByTimer;
    QSet<int> noteFieldTimerIds;
    QVector<LaneDescriptor> noteLaneDescriptors;
    QVector<LaneDescriptor> lineLaneDescriptors;
    QVariantList currentNoteDstTimerFires;
    QVariantList currentLineDstTimerFires;
    bool currentNoteFieldUsesActiveOptions = false;
    bool currentUsesGameplayHitEvents = false;
    QList<QMetaObject::Connection> skinModelConnections;
    QList<QMetaObject::Connection> timerStateConnections;
};
} // namespace qml::lr2
