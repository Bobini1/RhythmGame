//
// Created by PC on 06/02/2025.
//

#ifndef NOTESTATE_H
#define NOTESTATE_H

#include "charts/BmsNotes.h"
#include "HitEvent.h"
#include "support/NullVariant.h"

#include <QAbstractProxyModel>
#include <boost/icl/interval_map.hpp>

#include <limits>
#include <optional>
#include <utility>

namespace gameplay {
class NoteState
{
    Q_GADGET
    Q_PROPERTY(charts::Note note MEMBER note)
    Q_PROPERTY(qint64 index MEMBER index)
    /**
     * The latest hit data for this note.
     */
    Q_PROPERTY(QVariant hitData MEMBER hitData)
    /**
     * The latest hit data for the other end of this note, if it is an LN begin
     * or LN end.
     */
    Q_PROPERTY(QVariant otherEndHitData MEMBER otherEndHitData)
    /**
     * Whether this note is below the bottom of the visible area.
     */
    Q_PROPERTY(bool belowBottom MEMBER belowBottom)
  public:
    charts::Note note;
    qint64 index{};
    QVariant hitData = support::nullVariant();
    QVariant otherEndHitData = support::nullVariant();
    bool hit = false;
    bool otherEndHit = false;
    bool belowBottom = false;
    double longNoteEndPosition = std::numeric_limits<double>::infinity();
};

/**
 * @brief The state of a single column, including its notes and whether it is
 * currently pressed.
 * @see NoteState
 */
class ColumnState final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(bool pressed READ isPressed NOTIFY pressedChanged)
    Q_PROPERTY(
      bool holdingLongNote READ isHoldingLongNote NOTIFY holdingLongNoteChanged)

    QList<NoteState> notes;
    QList<int> timeToPositionIndexMapping;
    boost::icl::interval_map<double, std::set<qint64>> lnBodies;
    int64_t elapsed{};
    bool pressed = false;
    bool holdingLongNote = false;
    void setPressed(bool newPressed);
    void setHoldingLongNote(bool newHoldingLongNote);

  public:
    enum Role
    {
        NoteTypeRole = Qt::UserRole + 1,
        NotePositionRole,
        NoteHitRole,
        NoteOtherEndHitRole,
        BelowBottomRole,
        LongNoteEndPositionRole,
        VisibleNoteRole,
        HeldLongNoteRole,
        StaticLongNoteCandidateRole,
    };

    explicit ColumnState(QList<NoteState> initialNotes,
                         QObject* parent = nullptr);
    auto rowCount(const QModelIndex& parent) const -> int override;
    auto data(const QModelIndex& index, int role) const -> QVariant override;
    auto roleNames() const -> QHash<int, QByteArray> override;
    void onHitEvent(HitEvent hit);
    auto isPressed() const -> bool;
    auto isHoldingLongNote() const -> bool;
    auto getNotes() const -> const QList<NoteState>& { return notes; }
    auto getNotes() -> QList<NoteState>& { return notes; }
    auto mapTimeIndexToPositionIndex(int64_t timeIndex) const -> int;
    /** First and last LN begin rows whose bodies cross this position. */
    auto getLnBeginBounds(double position) const
      -> std::optional<std::pair<int, int>>;

  signals:
    void pressedChanged();
    void holdingLongNoteChanged();
};

class BarLineState
{
    Q_GADGET
    Q_PROPERTY(charts::Time time MEMBER time)
    Q_PROPERTY(qint64 index MEMBER index)

  public:
    charts::Time time;
    qint64 index{};
};

/**
 * @brief The state of the barlines in the chart.
 * @see BarLineState
 */
class BarLinesState final : public QAbstractListModel
{
    Q_OBJECT
    QList<BarLineState> barLines;

  public:
    explicit BarLinesState(QList<BarLineState> initialBarLines,
                           QObject* parent = nullptr);
    auto rowCount(const QModelIndex& parent) const -> int override;
    auto data(const QModelIndex& index, int role) const -> QVariant override;
    auto getBarlines() const -> const QList<BarLineState>&;
};

/**
 * @brief A filter model that only shows the notes that are in the visible
 * area.
 * @see ColumnState
 */
class Filter : public QAbstractProxyModel
{
    Q_OBJECT
    /**
     * The top position of the visible area expressed in beats.
     */
    Q_PROPERTY(double topPosition READ getTopPosition WRITE setTopPosition
                 NOTIFY topPositionChanged)
    /**
     * The bottom position of the visible area expressed in beats.
     */
    Q_PROPERTY(double bottomPosition READ getBottomPosition WRITE
                 setBottomPosition NOTIFY bottomPositionChanged)
    Q_PROPERTY(bool pressed READ isPressed NOTIFY pressedChanged)
    Q_PROPERTY(
      bool holdingLongNote READ isHoldingLongNote NOTIFY holdingLongNoteChanged)

    double topPosition = 0.0;
    double bottomPosition = 0.0;
    int bottomRow = 0;
    int firstRow = 0;
    int endRow = 0;
    bool pressed = false;
    bool holdingLongNote = false;
    void setPressed(bool newPressed);
    void setHoldingLongNote(bool newHoldingLongNote);
    ColumnState* columnState;
    void setRows(int first, int end);

  public:
    explicit Filter(ColumnState* initialColumnState, QObject* parent = nullptr);

    auto getTopPosition() const -> double { return topPosition; }
    void setTopPosition(double value);
    auto getBottomPosition() const -> double { return bottomPosition; }
    void setBottomPosition(double value);
    Q_INVOKABLE void setVisibleRange(double bottom,
                                     double top,
                                     double trailingSpan = 0);
    auto isPressed() const -> bool { return pressed; }
    auto isHoldingLongNote() const -> bool { return holdingLongNote; }
    auto index(int row,
               int column = 0,
               const QModelIndex& parent = QModelIndex()) const
      -> QModelIndex override;
    auto parent(const QModelIndex& child) const -> QModelIndex override;
    auto rowCount(const QModelIndex& parent) const -> int override;
    auto columnCount(const QModelIndex& parent) const -> int override;
    auto mapToSource(const QModelIndex& proxyIndex) const
      -> QModelIndex override;
    auto mapFromSource(const QModelIndex& sourceIndex) const
      -> QModelIndex override;
  signals:
    void topPositionChanged();
    void bottomPositionChanged();
    void pressedChanged();
    void holdingLongNoteChanged();
};

/**
 * @brief A filter model that only shows the barlines that are in the visible
 * area.
 * @see BarLinesState
 */
class BarlineFilter : public QAbstractProxyModel
{
    Q_OBJECT
    /**
     * The top position of the visible area expressed in beats.
     */
    Q_PROPERTY(double topPosition READ getTopPosition WRITE setTopPosition
                 NOTIFY topPositionChanged)
    /**
     * The bottom position of the visible area expressed in beats.
     */
    Q_PROPERTY(double bottomPosition READ getBottomPosition WRITE
                 setBottomPosition NOTIFY bottomPositionChanged)

    double topPosition = 0.0;
    double bottomPosition = 0.0;
    int bottomRow = 0;
    int topRow = 0;

  public:
    explicit BarlineFilter(BarLinesState* barLinesState,
                           QObject* parent = nullptr);

    auto getTopPosition() const -> double { return topPosition; }
    void setTopPosition(double value);
    auto getBottomPosition() const -> double { return bottomPosition; }
    void setBottomPosition(double value);
    Q_INVOKABLE void setVisibleRange(double bottom, double top);
  signals:
    void topPositionChanged();
    void bottomPositionChanged();

  public:
    // QAbstractProxyModel overrides
    auto mapToSource(const QModelIndex& proxyIndex) const
      -> QModelIndex override;
    auto mapFromSource(const QModelIndex& sourceIndex) const
      -> QModelIndex override;
    auto index(int row,
               int column = 0,
               const QModelIndex& parent = QModelIndex()) const
      -> QModelIndex override;
    auto parent(const QModelIndex& child) const -> QModelIndex override;
    auto rowCount(const QModelIndex& parent) const -> int override;
    auto columnCount(const QModelIndex& parent) const -> int override;
    auto data(const QModelIndex& index, int role = Qt::DisplayRole) const
      -> QVariant override;
};

/**
 * @brief The state of gameplay columns and barlines.
 */
class GameplayState final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QList<Filter*> columnStates READ getColumnFilters CONSTANT)
    Q_PROPERTY(BarlineFilter* barLinesState READ getBarLineFilter CONSTANT)

    BarLinesState* barLinesState;
    BarlineFilter* barLineFilter = nullptr;
    QList<ColumnState*> columnStates;
    QList<Filter*> columnFilters;
    double position = 0.0;
    std::optional<double> noteVisiblePositionSpan;
    double trailingNoteSpan = 0;
    std::optional<double> barLineVisiblePositionSpan;

    void updateVisibleRanges();

  public:
    GameplayState(QList<ColumnState*> initialColumnStates,
                  BarLinesState* initialBarLinesState,
                  QObject* parent = nullptr);
    auto getColumnStates() -> QList<ColumnState*>;
    auto getColumnFilters() -> QList<Filter*>;
    auto getBarLinesState() const -> BarLinesState*;
    auto getBarLineFilter() const -> BarlineFilter*;
    Q_INVOKABLE int noteTypeAt(int column, int noteIndex) const;
    void setPosition(double value);
    /** Signed distances from the judgement line to the far clipping edge.
     * Negative spans show positions behind the current position. Infinite
     * spans show the entire chart when `#SPEED` collapses it onto the line.
     */
    Q_INVOKABLE void setVisiblePositionSpans(double noteSpan,
                                             double barLineSpan,
                                             double trailingSpan = 0);
};

} // namespace gameplay

#endif // NOTESTATE_H
