#pragma once

#include "charts/ChartData.h"

#include <QObject>
#include <QPointer>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
class Lr2ChartDataSnapshot : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QVariant chart READ chart WRITE setChart NOTIFY chartChanged)
    Q_PROPERTY(bool hasHistogram READ hasHistogram NOTIFY dataChanged)
    Q_PROPERTY(QString md5 READ md5 NOTIFY dataChanged)
    Q_PROPERTY(qint64 length READ length NOTIFY dataChanged)
    Q_PROPERTY(int normalNoteCount READ normalNoteCount NOTIFY dataChanged)
    Q_PROPERTY(int scratchCount READ scratchCount NOTIFY dataChanged)
    Q_PROPERTY(int lnCount READ lnCount NOTIFY dataChanged)
    Q_PROPERTY(int bssCount READ bssCount NOTIFY dataChanged)
    Q_PROPERTY(int mineCount READ mineCount NOTIFY dataChanged)
    Q_PROPERTY(QVariantList histogramData READ histogramData NOTIFY dataChanged)
    Q_PROPERTY(
      QVariantList normalDensityData READ normalDensityData NOTIFY dataChanged)
    Q_PROPERTY(int normalDensityMax READ normalDensityMax NOTIFY dataChanged)

  public:
    explicit Lr2ChartDataSnapshot(QObject* parent = nullptr);

    QVariant chart() const;
    void setChart(QObject* value);
    void setChart(const QVariant& value);

    bool hasHistogram() const;
    QString md5() const;
    qint64 length() const;
    int normalNoteCount() const;
    int scratchCount() const;
    int lnCount() const;
    int bssCount() const;
    int mineCount() const;
    QVariantList histogramData() const;
    QVariantList normalDensityData() const;
    int normalDensityMax() const;

  signals:
    void chartChanged();
    void dataChanged();

  private:
    void refresh();

    QPointer<QObject> chartValue;
    bool hasHistogramValue = false;
    QString md5Value;
    qint64 lengthValue = 0;
    int normalNoteCountValue = 0;
    int scratchCountValue = 0;
    int lnCountValue = 0;
    int bssCountValue = 0;
    int mineCountValue = 0;
    QVariantList histogramDataValue;
    QVariantList normalDensityDataValue;
    int normalDensityMaxValue = 20;
};
} // namespace qml::lr2
