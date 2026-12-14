#pragma once

#include "Lr2BarBaseStateResolver.h"
#include "Lr2SelectBarModel.h"
#include "Lr2SelectVisualState.h"

#include <QObject>
#include <QPointer>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2BarPositionMap : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qml::lr2::Lr2BarBaseStateResolver* baseStateResolver READ
                 baseStateResolver WRITE setBaseStateResolver NOTIFY
                   baseStateResolverChanged)
    Q_PROPERTY(qreal scrollOffset READ scrollOffset WRITE setScrollOffset NOTIFY
                 scrollOffsetChanged)
    Q_PROPERTY(int slotOffset READ slotOffset WRITE setSlotOffset NOTIFY
                 slotOffsetChanged)
    Q_PROPERTY(qml::lr2::Lr2SelectBarModel* slotOffsetModel READ slotOffsetModel
                 WRITE setSlotOffsetModel NOTIFY slotOffsetModelChanged)
    Q_PROPERTY(
      int slotCount READ slotCount WRITE setSlotCount NOTIFY slotCountChanged)
    Q_PROPERTY(qml::lr2::Lr2SelectVisualState* visualState READ visualState
                 WRITE setVisualState NOTIFY visualStateChanged)
    Q_PROPERTY(int count READ count NOTIFY coordinatesChanged)

  public:
    explicit Lr2BarPositionMap(QObject* parent = nullptr);

    Lr2BarBaseStateResolver* baseStateResolver() const;
    void setBaseStateResolver(Lr2BarBaseStateResolver* resolver);

    qreal scrollOffset() const;
    void setScrollOffset(qreal offset);

    int slotOffset() const;
    void setSlotOffset(int offset);

    Lr2SelectBarModel* slotOffsetModel() const;
    void setSlotOffsetModel(Lr2SelectBarModel* model);

    int slotCount() const;
    void setSlotCount(int count);

    Lr2SelectVisualState* visualState() const;
    void setVisualState(Lr2SelectVisualState* state);

    int count() const;

    Q_INVOKABLE qreal xAt(int row) const;
    Q_INVOKABLE qreal yAt(int row) const;
    Q_INVOKABLE bool validAt(int row) const;
    Q_INVOKABLE int slotForRow(int row) const;
    Q_INVOKABLE int rowForSlot(int slot) const;

  signals:
    void baseStateResolverChanged();
    void scrollOffsetChanged();
    void slotOffsetChanged();
    void slotOffsetModelChanged();
    void slotCountChanged();
    void visualStateChanged();
    void coordinatesChanged();

  private:
    void rebuildBaseCoordinatesFromResolver();
    void rebuildDrawCoordinates();
    void notifyCoordinatesChanged();
    void syncSlotOffsetFromModel();

    QVector<qreal> baseXs;
    QVector<qreal> baseYs;
    QVector<qreal> drawXs;
    QVector<qreal> drawYs;
    QVector<bool> validRows;
    QPointer<Lr2BarBaseStateResolver> baseStateResolverValue;
    QMetaObject::Connection baseStateResolverConnection;
    qreal scrollOffsetValue = 0.0;
    int slotOffsetValue = 0;
    QPointer<Lr2SelectBarModel> slotOffsetModelValue;
    QMetaObject::Connection slotOffsetModelConnection;
    int slotCountValue = 0;
    QPointer<Lr2SelectVisualState> visualStateValue;
    QMetaObject::Connection visualStateOffsetConnection;
};
} // namespace qml::lr2
