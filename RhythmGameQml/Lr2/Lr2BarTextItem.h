#pragma once

#include "Lr2BarPositionMap.h"
#include "Lr2TimelineState.h"

#include <QColor>
#include <QHash>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2SelectBarCell;

class Lr2BarTextItem : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariantList dsts READ dsts WRITE setDsts NOTIFY dstsChanged)
    Q_PROPERTY(
      QVariant srcData READ srcData WRITE setSrcData NOTIFY srcDataChanged)
    Q_PROPERTY(QVariantList barCells READ barCells WRITE setBarCells NOTIFY
                 barCellsChanged)
    Q_PROPERTY(qml::lr2::Lr2BarPositionMap* barPositionMap READ barPositionMap
                 WRITE setBarPositionMap NOTIFY barPositionMapChanged)
    Q_PROPERTY(qreal scaleOverride READ scaleOverride WRITE setScaleOverride
                 NOTIFY scaleOverrideChanged)
    Q_PROPERTY(bool supported READ isSupported NOTIFY supportedChanged)

  public:
    explicit Lr2BarTextItem(QQuickItem* parent = nullptr);
    ~Lr2BarTextItem() override;

    QVariantList dsts() const;
    void setDsts(const QVariantList& value);

    QVariant srcData() const;
    void setSrcData(const QVariant& value);

    QVariantList barCells() const;
    void setBarCells(const QVariantList& value);

    Lr2BarPositionMap* barPositionMap() const;
    void setBarPositionMap(Lr2BarPositionMap* value);

    qreal scaleOverride() const;
    void setScaleOverride(qreal value);

    bool isSupported() const;

  signals:
    void dstsChanged();
    void srcDataChanged();
    void barCellsChanged();
    void barPositionMapChanged();
    void scaleOverrideChanged();
    void supportedChanged();

  protected:
    QSGNode* updatePaintNode(QSGNode* oldNode,
                             UpdatePaintNodeData* data) override;

  private:
    struct Source
    {
        int titleType = -1;
        int align = 0;
        int fontSize = 0;
        int fontThickness = 0;
        int fontType = 0;
        bool bitmapFont = false;
        QString fontPath;
        QString fontFamily;
        bool isLr2Font = false;
    };

    struct TextImage
    {
        QImage image;
        QSizeF naturalSize;
    };

    void parseSource();
    void updateTimelineDsts();
    void reconnectCells();
    void reconnectPositionMap();
    void updateSupported();
    void requestSceneUpdate();
    TextImage textImageFor(const QString& text,
                           const QColor& color,
                           qreal boxHeight,
                           bool hasEdge);
    QImage scaledLr2TextImageFor(const QString& text,
                                 const QColor& color,
                                 const QSize& targetSize,
                                 bool smooth);

    QVariantList currentDsts;
    QVariantList timelineDsts;
    QVariant srcDataValue;
    QVariantList barCellValues;
    QVector<QPointer<Lr2SelectBarCell>> currentBarCells;
    QVector<QMetaObject::Connection> cellConnections;
    QPointer<Lr2BarPositionMap> barPositionMapValue;
    QMetaObject::Connection positionCoordinatesConnection;
    QMetaObject::Connection positionSlotOffsetConnection;
    QMetaObject::Connection positionSlotCountConnection;
    qreal scaleOverrideValue = 1.0;
    bool supported = false;
    bool hasUnsupportedBlend = false;
    Source sourceValue;
    Lr2TimelineState timeline;
    QHash<QString, TextImage> textImageCache;
    QHash<QString, QImage> scaledTextImageCache;
};
} // namespace qml::lr2
