#include "Lr2SelectBarModel.h"

#include "Lr2SelectBarCell.h"

#include <QQmlEngine>

#include <algorithm>

namespace qml::lr2 {
namespace {

int
positiveModulo(int value, int modulus)
{
    if (modulus <= 0) {
        return 0;
    }
    const int remainder = value % modulus;
    return remainder < 0 ? remainder + modulus : remainder;
}

} // namespace

Lr2SelectBarModel::Lr2SelectBarModel(QObject* parent)
  : QAbstractListModel(parent)
{
}

int
Lr2SelectBarModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(rows.size());
}

QVariant
Lr2SelectBarModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rows.size()) {
        return {};
    }
    return roleData(rows.at(index.row()), role);
}

QHash<int, QByteArray>
Lr2SelectBarModel::roleNames() const
{
    return {
        { RowRole, "row" },
        { SlotRole, "slot" },
        { SourceRowRole, "sourceRow" },
        { EntryKeyRole, "entryKey" },
        { TextRole, "text" },
        { TitleTypeRole, "titleType" },
        { BodyTypeRole, "bodyType" },
        { PlayLevelRole, "playLevel" },
        { DifficultyRole, "difficulty" },
        { KeymodeRole, "keymode" },
        { ChartLikeRole, "chartLike" },
        { EntryLikeRole, "entryLike" },
        { FolderLikeRole, "folderLike" },
        { RankingRole, "ranking" },
        { LampRole, "lamp" },
        { RankRole, "rank" },
        { LabelMaskRole, "labelMask" },
        { GraphLampsRole, "graphLamps" },
        { GraphRanksRole, "graphRanks" },
        { RawItemRole, "rawItem" },
        { ArenaAvailabilityRole, "arenaAvailability" },
    };
}

Lr2SelectItemModel*
Lr2SelectBarModel::sourceModel() const
{
    return sourceModelValue;
}

void
Lr2SelectBarModel::setSourceModel(Lr2SelectItemModel* model)
{
    if (sourceModelValue == model) {
        return;
    }
    disconnectSourceModel();
    sourceModelValue = model;
    connectSourceModel();
    rebuildRows();
    emit sourceModelChanged();
}

int
Lr2SelectBarModel::logicalCount() const
{
    return logicalCountValue;
}

void
Lr2SelectBarModel::setLogicalCount(int count)
{
    const int next = std::max(0, count);
    if (logicalCountValue == next) {
        return;
    }
    logicalCountValue = next;
    const int countForRows = sourceCount();
    currentIndexValue =
      countForRows > 0 ? positiveModulo(currentIndexValue, countForRows) : 0;
    rebuildRows();
    emit logicalCountChanged();
}

int
Lr2SelectBarModel::rowCountLimit() const
{
    return rowCountLimitValue;
}

void
Lr2SelectBarModel::setRowCountLimit(int count)
{
    const int next = std::max(0, count);
    if (rowCountLimitValue == next) {
        return;
    }
    rowCountLimitValue = next;
    rebuildRows();
    emit rowCountLimitChanged();
}

int
Lr2SelectBarModel::centerRow() const
{
    return centerRowValue;
}

void
Lr2SelectBarModel::setCenterRow(int row)
{
    if (centerRowValue == row) {
        return;
    }
    centerRowValue = row;
    rebuildRows();
    emit centerRowChanged();
}

int
Lr2SelectBarModel::currentIndex() const
{
    return currentIndexValue;
}

void
Lr2SelectBarModel::setCurrentIndex(int index)
{
    const int count = sourceCount();
    const int nextIndex = count > 0 ? positiveModulo(index, count) : 0;
    if (currentIndexValue == nextIndex) {
        return;
    }
    if (count <= 0) {
        currentIndexValue = 0;
        rebuildRows();
        emit currentIndexChanged();
        return;
    }

    int delta = nextIndex - currentIndexValue;
    if (count > 1) {
        if (delta > count / 2) {
            delta -= count;
        } else if (delta < -count / 2) {
            delta += count;
        }
    }
    if (std::abs(delta) >= 1 && std::abs(delta) <= rows.size() &&
        rows.size() > 1) {
        const int step = delta > 0 ? 1 : -1;
        for (int i = 0; i < std::abs(delta); ++i) {
            currentIndexValue = positiveModulo(currentIndexValue + step, count);
            scrollBy(step);
        }
    } else {
        currentIndexValue = nextIndex;
        rebuildRows();
    }
    emit currentIndexChanged();
}

Lr2SelectVisualState*
Lr2SelectBarModel::visualState() const
{
    return visualStateValue;
}

void
Lr2SelectBarModel::setVisualState(Lr2SelectVisualState* state)
{
    if (visualStateValue == state) {
        return;
    }
    disconnectVisualState();
    visualStateValue = state;
    connectVisualState();
    syncCurrentIndexFromVisualState();
    emit visualStateChanged();
}

int
Lr2SelectBarModel::slotOffset() const
{
    return slotOffsetValue;
}

QVariantList
Lr2SelectBarModel::cells() const
{
    return cellValues;
}

void
Lr2SelectBarModel::rebuild()
{
    rebuildRows();
}

void
Lr2SelectBarModel::scrollBy(int delta)
{
    if (delta == 0 || rows.size() <= 1) {
        emitAllRowsChanged();
        return;
    }

    if (std::abs(delta) != 1) {
        rebuildRows();
        return;
    }

    if (delta > 0) {
        const int last = static_cast<int>(rows.size() - 1);
        const int recycledSlot = slotOffsetValue;
        BarRow row = rows.takeFirst();
        rows.append(row);
        setSlotOffsetValue(slotOffsetValue + 1);
        syncRowSlots();
        BarRow& recycled = rows[last];
        recycled.visualRow = last;
        recycled.sourceRow = sourceRowForVisualRow(last);
        recycled.slot = recycledSlot;
        updateCellAtSlot(recycledSlot, recycled);
    } else {
        const int recycledSlot =
          positiveModulo(slotOffsetValue - 1, static_cast<int>(rows.size()));
        BarRow row = rows.takeLast();
        rows.prepend(row);
        setSlotOffsetValue(slotOffsetValue - 1);
        syncRowSlots();
        BarRow& recycled = rows[0];
        recycled.visualRow = 0;
        recycled.sourceRow = sourceRowForVisualRow(0);
        recycled.slot = recycledSlot;
        updateCellAtSlot(recycledSlot, recycled);
    }
}

int
Lr2SelectBarModel::slotForRow(int row) const
{
    return row >= 0 && row < rows.size()
             ? positiveModulo(row + slotOffsetValue,
                              static_cast<int>(rows.size()))
             : -1;
}

QVariant
Lr2SelectBarModel::sourceData(const BarRow& row, int sourceRole) const
{
    const auto* model = sourceModelValue.data();
    if (model == nullptr || row.sourceRow < 0 ||
        row.sourceRow >= model->rowCount()) {
        return {};
    }
    return model->data(model->index(row.sourceRow, 0), sourceRole);
}

QVariant
Lr2SelectBarModel::roleData(const BarRow& row, int role) const
{
    switch (role) {
        case RowRole:
            return row.visualRow;
        case SlotRole:
            return row.slot;
        case SourceRowRole:
            return row.sourceRow;
        case EntryKeyRole:
            return sourceData(row, Lr2SelectItemModel::KeyRole);
        case Qt::DisplayRole:
        case TextRole:
            return sourceData(row, Lr2SelectItemModel::DisplayTextRole);
        case TitleTypeRole:
            return sourceData(row, Lr2SelectItemModel::TitleTypeRole);
        case BodyTypeRole:
            return sourceData(row, Lr2SelectItemModel::BodyTypeRole);
        case PlayLevelRole:
            return sourceData(row, Lr2SelectItemModel::PlayLevelRole);
        case DifficultyRole:
            return sourceData(row, Lr2SelectItemModel::DifficultyRole);
        case KeymodeRole:
            return sourceData(row, Lr2SelectItemModel::KeymodeRole);
        case ChartLikeRole:
            return sourceData(row, Lr2SelectItemModel::IsChartRole);
        case EntryLikeRole:
            return sourceData(row, Lr2SelectItemModel::IsEntryRole);
        case FolderLikeRole:
            return sourceData(row, Lr2SelectItemModel::IsFolderLikeRole);
        case RankingRole:
            return sourceData(row, Lr2SelectItemModel::IsRankingEntryRole);
        case LampRole:
            return sourceData(row, Lr2SelectItemModel::LampRole);
        case RankRole:
            return sourceData(row, Lr2SelectItemModel::ScoreRankRole);
        case LabelMaskRole:
            return sourceData(row, Lr2SelectItemModel::LabelMaskRole);
        case GraphLampsRole:
            return sourceData(row, Lr2SelectItemModel::FolderGraphLampsRole);
        case GraphRanksRole:
            return sourceData(row, Lr2SelectItemModel::FolderGraphRanksRole);
        case RawItemRole:
            return sourceData(row, Lr2SelectItemModel::RawItemRole);
        case ArenaAvailabilityRole:
            return sourceData(row, Lr2SelectItemModel::ArenaAvailabilityRole);
        default:
            return {};
    }
}

int
Lr2SelectBarModel::sourceCount() const
{
    const auto* model = sourceModelValue.data();
    const int modelCount = model != nullptr ? model->rowCount() : 0;
    if (modelCount <= 0) {
        return 0;
    }
    return logicalCountValue > 0 ? std::min(logicalCountValue, modelCount)
                                 : modelCount;
}

int
Lr2SelectBarModel::normalizedSourceRow(int row) const
{
    const int count = sourceCount();
    return count > 0 ? positiveModulo(row, count) : -1;
}

int
Lr2SelectBarModel::sourceRowForVisualRow(int visualRow) const
{
    return normalizedSourceRow(currentIndexValue + visualRow - centerRowValue);
}

void
Lr2SelectBarModel::disconnectSourceModel()
{
    for (const QMetaObject::Connection& connection : sourceConnections) {
        disconnect(connection);
    }
    sourceConnections.clear();
}

void
Lr2SelectBarModel::connectSourceModel()
{
    if (!sourceModelValue) {
        return;
    }
    sourceConnections.append(connect(sourceModelValue,
                                     &QAbstractItemModel::modelReset,
                                     this,
                                     &Lr2SelectBarModel::rebuildRows));
    sourceConnections.append(connect(sourceModelValue,
                                     &QAbstractItemModel::rowsInserted,
                                     this,
                                     &Lr2SelectBarModel::rebuildRows));
    sourceConnections.append(connect(sourceModelValue,
                                     &QAbstractItemModel::rowsRemoved,
                                     this,
                                     &Lr2SelectBarModel::rebuildRows));
    sourceConnections.append(connect(sourceModelValue,
                                     &QAbstractItemModel::rowsMoved,
                                     this,
                                     &Lr2SelectBarModel::rebuildRows));
    sourceConnections.append(connect(
      sourceModelValue,
      &QAbstractItemModel::dataChanged,
      this,
      [this](const QModelIndex& topLeft,
             const QModelIndex& bottomRight,
             const QList<int>& roles) {
          updateCellsForSourceRows(topLeft.row(), bottomRight.row());
          if (!roles.isEmpty() &&
              !roles.contains(Lr2SelectItemModel::ArenaAvailabilityRole)) {
              return;
          }
          for (int row = 0; row < rows.size(); ++row) {
              const int sourceRow = rows.at(row).sourceRow;
              if (sourceRow >= topLeft.row() &&
                  sourceRow <= bottomRight.row()) {
                  emit dataChanged(
                    index(row, 0), index(row, 0), { ArenaAvailabilityRole });
              }
          }
      }));
}

void
Lr2SelectBarModel::disconnectVisualState()
{
    if (visualStateConnection != nullptr) {
        disconnect(visualStateConnection);
        visualStateConnection = {};
    }
}

void
Lr2SelectBarModel::connectVisualState()
{
    if (!visualStateValue) {
        return;
    }
    visualStateConnection =
      connect(visualStateValue,
              &Lr2SelectVisualState::baseIndexChanged,
              this,
              &Lr2SelectBarModel::syncCurrentIndexFromVisualState);
}

void
Lr2SelectBarModel::syncCurrentIndexFromVisualState()
{
    if (const auto* state = visualStateValue.data()) {
        setCurrentIndex(state->baseIndex());
    }
}

void
Lr2SelectBarModel::rebuildRows()
{
    beginResetModel();
    rows.clear();
    const int count = sourceCount();
    if (count > 0 && rowCountLimitValue > 0) {
        rows.reserve(rowCountLimitValue);
        for (int row = 0; row < rowCountLimitValue; ++row) {
            rows.append(BarRow{
              .visualRow = row,
              .sourceRow = sourceRowForVisualRow(row),
              .slot = row,
            });
        }
    }
    ensureCellList(static_cast<int>(rows.size()));
    slotOffsetValue = 0;
    updateAllCells();
    endResetModel();
    emit slotOffsetChanged();
    emit cellsChanged();
}

void
Lr2SelectBarModel::emitAllRowsChanged()
{
    if (rows.isEmpty()) {
        return;
    }
    updateAllCells();
}

void
Lr2SelectBarModel::ensureCellList(int count)
{
    while (cellObjects.size() > count) {
        delete cellObjects.takeLast();
        cellValues.removeLast();
    }
    while (cellObjects.size() < count) {
        auto* cell = new Lr2SelectBarCell(this);
        QQmlEngine::setObjectOwnership(cell, QQmlEngine::CppOwnership);
        cellObjects.append(cell);
        cellValues.append(QVariant::fromValue(static_cast<QObject*>(cell)));
    }
}

void
Lr2SelectBarModel::setSlotOffsetValue(int offset)
{
    const int next = positiveModulo(offset, static_cast<int>(rows.size()));
    if (slotOffsetValue == next) {
        return;
    }
    slotOffsetValue = next;
    emit slotOffsetChanged();
}

void
Lr2SelectBarModel::syncRowSlots()
{
    for (int row = 0; row < rows.size(); ++row) {
        rows[row].visualRow = row;
        rows[row].slot = slotForRow(row);
    }
}

void
Lr2SelectBarModel::updateCellAtSlot(int slot, const BarRow& row)
{
    if (slot < 0 || slot >= cellObjects.size() || !cellObjects.at(slot)) {
        return;
    }
    auto* cell = cellObjects.at(slot).data();
    if (!sourceModelValue || !sourceModelValue->populateBarCell(
                               row.sourceRow, row.visualRow, cell)) {
        return;
    }
}

void
Lr2SelectBarModel::updateCellForVisualRow(int row)
{
    if (row < 0 || row >= rows.size()) {
        return;
    }
    updateCellAtSlot(rows.at(row).slot, rows.at(row));
}

void
Lr2SelectBarModel::updateCellsForSourceRows(int first, int last)
{
    if (rows.isEmpty()) {
        return;
    }
    if (first > last) {
        std::swap(first, last);
    }
    for (int row = 0; row < rows.size(); ++row) {
        const int sourceRow = rows.at(row).sourceRow;
        if (sourceRow < first || sourceRow > last) {
            continue;
        }
        updateCellForVisualRow(row);
    }
}

void
Lr2SelectBarModel::updateAllCells()
{
    ensureCellList(static_cast<int>(rows.size()));
    for (int row = 0; row < rows.size(); ++row) {
        updateCellForVisualRow(row);
    }
}
} // namespace qml::lr2
