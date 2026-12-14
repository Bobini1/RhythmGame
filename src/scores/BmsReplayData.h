//
// Created by bobini on 30.09.23.
//

#ifndef RHYTHMGAME_BMSREPLAYDATA_H
#define RHYTHMGAME_BMSREPLAYDATA_H

#include "gameplay/HitEvent.h"
#include "db/SqliteCppDb.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QJsonArray>
namespace scores {

class BmsReplayData final : public QObject
{
    Q_OBJECT

    /**
     * @brief The list of hit events that occurred during the score.
     */
    Q_PROPERTY(QList<gameplay::HitEvent> hitEvents READ getHitEvents CONSTANT)
    /** Timing buckets: Perfect, Great, Good, Bad, Poor, EmptyPoor.
     * Negative deviation is early; zero and positive deviation are late.
     * Calculated from the loaded replay, not stored in the score database. */
    Q_PROPERTY(QList<int> earlyTimingCounts READ getEarlyTimingCounts CONSTANT)
    Q_PROPERTY(QList<int> lateTimingCounts READ getLateTimingCounts CONSTANT)
    /** Totals include only Perfect through Bad (the first four buckets). */
    Q_PROPERTY(int totalEarly READ getTotalEarly CONSTANT)
    Q_PROPERTY(int totalLate READ getTotalLate CONSTANT)
    /**
     * @brief The identifier of the score this replay data belongs to.
     */
    Q_PROPERTY(QString guid READ getGuid CONSTANT)

    QList<gameplay::HitEvent> hitEvents;
    QList<int> earlyTimingCounts;
    QList<int> lateTimingCounts;
    int totalEarly{};
    int totalLate{};
    QString guid;

  public:
    explicit BmsReplayData(QList<gameplay::HitEvent> initialHitEvents,
                           QString initialGuid,
                           QObject* parent = nullptr);
    auto getHitEvents() const -> const QList<gameplay::HitEvent>&;
    auto getEarlyTimingCounts() const -> QList<int>;
    auto getLateTimingCounts() const -> QList<int>;
    auto getTotalEarly() const -> int;
    auto getTotalLate() const -> int;
    auto getGuid() const -> QString;

    struct DTO
    {
        int64_t id{};
        std::string guid;
        std::string hitEvents;
    };

    void save(db::SqliteCppDb& db) const;
    auto serialize() const -> QByteArray;
    void save(db::SqliteCppDb& db, const QByteArray& serialized) const;
    static auto load(const DTO& dto) -> std::unique_ptr<BmsReplayData>;
    static void migrateStoredReplayData(db::SqliteCppDb& db);
    auto toJsonArray() const -> QJsonArray;
    static auto fromJsonArray(const QJsonArray& array)
      -> QList<gameplay::HitEvent>;
    void updateTimingCounts();
    auto clone() const -> std::unique_ptr<BmsReplayData>;
};

} // namespace scores

#endif // RHYTHMGAME_BMSREPLAYDATA_H
