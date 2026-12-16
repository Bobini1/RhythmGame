#pragma once

#include <QHash>
#include <QObject>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace library {

class ChartFolderModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(
      int sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)
    Q_PROPERTY(int keymodeFilter READ keymodeFilter WRITE setKeymodeFilter
                 NOTIFY keymodeFilterChanged)
    Q_PROPERTY(int difficultyFilter READ difficultyFilter WRITE
                 setDifficultyFilter NOTIFY difficultyFilterChanged)
    Q_PROPERTY(bool unscoredItemsLast READ unscoredItemsLast WRITE
                 setUnscoredItemsLast NOTIFY unscoredItemsLastChanged)
    Q_PROPERTY(
      QVariantMap scores READ scores WRITE setScores NOTIFY scoresChanged)

  public:
    explicit ChartFolderModel(QObject* parent = nullptr);

    int sortMode() const;
    void setSortMode(int value);
    int keymodeFilter() const;
    void setKeymodeFilter(int value);
    int difficultyFilter() const;
    void setDifficultyFilter(int value);
    bool unscoredItemsLast() const;
    void setUnscoredItemsLast(bool value);
    QVariantMap scores() const;
    void setScores(const QVariantMap& value);

    Q_INVOKABLE QVariantList filterAndSort(const QVariantList& input) const;
    Q_INVOKABLE int indexOfItem(const QVariantList& items,
                                const QVariant& item) const;
    Q_INVOKABLE bool sortModeUsesScores(int mode = -1) const;
    Q_INVOKABLE void rebuildFolderIndexes(const QVariantList& input);
    Q_INVOKABLE QStringList chartDirectories() const;
    Q_INVOKABLE QVariantList
    chartsForSameFolderAndKeymode(const QVariant& chart) const;
    Q_INVOKABLE int difficultyForChart(const QVariant& chart) const;

  signals:
    void sortModeChanged();
    void keymodeFilterChanged();
    void difficultyFilterChanged();
    void unscoredItemsLastChanged();
    void scoresChanged();

  private:
    int sortModeValue = 1;
    int keymodeFilterValue = 0;
    int difficultyFilterValue = 0;
    bool unscoredItemsLastValue = true;
    QVariantMap currentScores;
    QHash<QString, QHash<QString, QVariantList>> chartGroupsByFolderKeymode;
    QHash<QString, int> chartDifficultyByPathValue;
};

} // namespace library
