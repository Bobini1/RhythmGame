//
// Created by bobini on 30.09.23.
//

#include "BmsReplayData.h"

#include <QDataStream>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonObject>
#include <spdlog/spdlog.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <zstd.h>

namespace scores {
auto
BmsReplayData::clone() const -> std::unique_ptr<BmsReplayData>
{
    auto copy =
      std::make_unique<BmsReplayData>(QList<gameplay::HitEvent>{}, guid);
    copy->hitEvents = hitEvents;
    copy->earlyTimingCounts = earlyTimingCounts;
    copy->lateTimingCounts = lateTimingCounts;
    copy->totalEarly = totalEarly;
    copy->totalLate = totalLate;
    return copy;
}

namespace {

constexpr quint32 replayBlobMagic = 0x52475032; // "RGP2"
constexpr quint8 replayBlobVersion = 1;
constexpr qsizetype timingBucketCount = 6;

struct LegacyHitEvent
{
    int64_t offsetFromStart{};
    std::optional<gameplay::BmsPoints> points;
    std::optional<int> noteIndex;
    int column{};
    gameplay::HitEvent::Action action{};
    bool noteRemoved{};
};

auto
operator<<(QDataStream& stream, const LegacyHitEvent& tap) -> QDataStream&
{
    auto points = tap.points.has_value()
                    ? QVariant::fromValue(tap.points.value())
                    : QVariant{};
    stream << static_cast<qint64>(tap.offsetFromStart) << points << tap.column
           << tap.noteIndex.value_or(-1) << tap.action << tap.noteRemoved;
    return stream;
}

auto
operator>>(QDataStream& stream, LegacyHitEvent& tap) -> QDataStream&
{
    qint64 offsetFromStart;
    QVariant points;
    int column;
    int noteIndex;
    gameplay::HitEvent::Action action;
    bool noteRemoved;
    stream >> offsetFromStart >> points >> column >> noteIndex >> action >>
      noteRemoved;
    tap.offsetFromStart = offsetFromStart;
    tap.points = points.isNull()
                   ? std::nullopt
                   : std::optional(points.value<gameplay::BmsPoints>());
    tap.noteIndex = noteIndex == -1 ? std::nullopt : std::optional(noteIndex);
    tap.column = column;
    tap.action = action;
    tap.noteRemoved = noteRemoved;
    return stream;
}

auto
compressRaw(const QByteArray& raw) -> QByteArray
{
    using namespace std::string_literals;
    auto compressed = QByteArray{};
    compressed.resize(ZSTD_compressBound(raw.size()));
    auto compressedSize = ZSTD_compress(
      compressed.data(), compressed.size(), raw.data(), raw.size(), 1);
    if (ZSTD_isError(compressedSize)) {
        throw std::runtime_error("Failed to compress replay data: "s +
                                 ZSTD_getErrorName(compressedSize));
    }
    return compressed.left(static_cast<qsizetype>(compressedSize));
}

auto
decompressRaw(const QByteArray& compressed) -> QByteArray
{
    using namespace std::string_literals;
    auto decompressedSize =
      ZSTD_getFrameContentSize(compressed.data(), compressed.size());
    if (ZSTD_isError(decompressedSize)) {
        throw std::runtime_error("Failed to inspect replay data: "s +
                                 ZSTD_getErrorName(decompressedSize));
    }
    auto raw = QByteArray{};
    raw.resize(static_cast<qsizetype>(decompressedSize));
    decompressedSize = ZSTD_decompress(
      raw.data(), raw.size(), compressed.data(), compressed.size());
    if (ZSTD_isError(decompressedSize)) {
        throw std::runtime_error("Failed to decompress replay data: "s +
                                 ZSTD_getErrorName(decompressedSize));
    }
    raw.resize(static_cast<qsizetype>(decompressedSize));
    return raw;
}

auto
inferLegacyKey(int column) -> std::optional<input::BmsKey>
{
    if (column == static_cast<int>(input::BmsKey::Col1sUp) ||
        column == static_cast<int>(input::BmsKey::Col2sUp)) {
        return static_cast<input::BmsKey>(column);
    }
    if (column >= static_cast<int>(input::BmsKey::Col11) &&
        column <= static_cast<int>(input::BmsKey::Col2sUp)) {
        return static_cast<input::BmsKey>(column);
    }
    return std::nullopt;
}

auto
timingBucketForJudgement(gameplay::Judgement judgement) -> int
{
    switch (judgement) {
        case gameplay::Judgement::Perfect:
            return 0;
        case gameplay::Judgement::Great:
            return 1;
        case gameplay::Judgement::Good:
            return 2;
        case gameplay::Judgement::Bad:
            return 3;
        case gameplay::Judgement::Poor:
            return 4;
        case gameplay::Judgement::EmptyPoor:
            return 5;
        default:
            return -1;
    }
}

auto
totalTimingCount(const QList<int>& counts) -> int
{
    auto total = 0;
    for (auto bucket = 0; bucket <= 3 && bucket < counts.size(); ++bucket) {
        total += counts[bucket];
    }
    return total;
}

auto
serializeReplayData(const QList<gameplay::HitEvent>& hitEvents) -> QByteArray
{
    auto raw = QByteArray{};
    auto stream = QDataStream(&raw, QIODevice::WriteOnly);
    stream << replayBlobMagic << replayBlobVersion << hitEvents;
    return compressRaw(raw);
}

auto
deserializeReplayData(const QByteArray& data) -> QList<gameplay::HitEvent>
{
    auto raw = decompressRaw(data);
    auto stream = QDataStream(&raw, QIODevice::ReadOnly);
    auto magic = quint32{};
    stream >> magic;
    if (magic == replayBlobMagic) {
        auto version = quint8{};
        stream >> version;
        if (version != replayBlobVersion) {
            throw std::runtime_error("Unsupported replay blob version");
        }
        auto hitEvents = QList<gameplay::HitEvent>{};
        stream >> hitEvents;
        return hitEvents;
    }

    stream.device()->seek(0);
    auto legacyEvents = QList<LegacyHitEvent>{};
    stream >> legacyEvents;
    auto hitEvents = QList<gameplay::HitEvent>{};
    hitEvents.reserve(legacyEvents.size());
    for (const auto& legacy : legacyEvents) {
        hitEvents.append(gameplay::HitEvent(legacy.column,
                                            inferLegacyKey(legacy.column),
                                            legacy.noteIndex,
                                            legacy.offsetFromStart,
                                            legacy.points,
                                            legacy.action,
                                            legacy.noteRemoved));
    }
    return hitEvents;
}

} // namespace

BmsReplayData::BmsReplayData(QList<gameplay::HitEvent> hitEvents,
                             QString guid,
                             QObject* parent)
  : QObject(parent)
  , hitEvents(std::move(hitEvents))
  , guid(std::move(guid))
{
    updateTimingCounts();
}

auto
BmsReplayData::getHitEvents() const -> const QList<gameplay::HitEvent>&
{
    return hitEvents;
}
auto
BmsReplayData::getEarlyTimingCounts() const -> QList<int>
{
    return earlyTimingCounts;
}
auto
BmsReplayData::getLateTimingCounts() const -> QList<int>
{
    return lateTimingCounts;
}
auto
BmsReplayData::getTotalEarly() const -> int
{
    return totalEarly;
}
auto
BmsReplayData::getTotalLate() const -> int
{
    return totalLate;
}
auto
BmsReplayData::getGuid() const -> QString
{
    return guid;
}
void
BmsReplayData::save(db::SqliteCppDb& db) const
{
    if (guid.isEmpty()) {
        return;
    }
    save(db, serialize());
}

auto
BmsReplayData::serialize() const -> QByteArray
{
    return serializeReplayData(hitEvents);
}

void
BmsReplayData::save(db::SqliteCppDb& db, const QByteArray& serialized) const
{
    if (guid.isEmpty()) {
        return;
    }
    auto statement =
      db.createStatement("INSERT OR REPLACE INTO replay_data (score_guid, "
                         "replay_data) VALUES (?, ?)");
    statement.bind(1, guid.toStdString());
    statement.bind(2, serialized.constData(), serialized.size());
    statement.execute();
}
auto
BmsReplayData::load(const DTO& dto) -> std::unique_ptr<BmsReplayData>
{
    auto data = QByteArray::fromStdString(dto.hitEvents);
    return std::make_unique<BmsReplayData>(deserializeReplayData(data),
                                           QString::fromStdString(dto.guid));
}

void
BmsReplayData::migrateStoredReplayData(db::SqliteCppDb& db)
{
    auto statement = db.createStatement(
      "SELECT id, score_guid, replay_data FROM replay_data;");
    const auto rows =
      statement
        .executeAndGetAll<std::tuple<int64_t, std::string, std::string>>();
    auto update = db.createStatement(
      "UPDATE replay_data SET replay_data = ? WHERE id = ?;");
    for (const auto& [id, guid, replayData] : rows) {
        try {
            const auto hitEvents =
              deserializeReplayData(QByteArray::fromStdString(replayData));
            const auto serialized = serializeReplayData(hitEvents);
            update.reset();
            update.bind(1, serialized.data(), serialized.size());
            update.bind(2, id);
            update.execute();
        } catch (const std::exception& e) {
            spdlog::warn(
              "Failed to migrate replay data {}: {}", guid, e.what());
        }
    }
}

auto
BmsReplayData::toJsonArray() const -> QJsonArray
{
    QJsonArray arr;
    for (const auto& e : getHitEvents()) {
        QJsonObject o;
        o["offsetFromStart"] = static_cast<qint64>(e.getOffsetFromStart());
        auto pts = e.getPointsOptional();
        if (pts.has_value()) {
            QJsonObject p;
            p["value"] = pts->getValue();
            p["judgement"] = static_cast<int>(pts->getJudgement());
            p["deviation"] = static_cast<qint64>(pts->getDeviation());
            o["points"] = p;
        } else {
            o["points"] = QJsonValue();
        }
        o["column"] = e.getColumn();
        o["key"] = e.getKey();
        o["noteIndex"] = e.getNoteIndex();
        o["action"] = static_cast<int>(e.getAction());
        o["noteRemoved"] = e.getNoteRemoved();
        arr.append(o);
    }
    return arr;
}

auto
BmsReplayData::fromJsonArray(const QJsonArray& array)
  -> QList<gameplay::HitEvent>
{
    QList<gameplay::HitEvent> ret;
    for (const auto& v : array) {
        if (!v.isObject())
            continue;
        auto o = v.toObject();
        auto offset =
          static_cast<int64_t>(o["offsetFromStart"].toVariant().toLongLong());
        std::optional<gameplay::BmsPoints> pts;
        if (o.contains("points") && o["points"].isObject()) {
            auto p = o["points"].toObject();
            double value = p["value"].toDouble();
            auto judgement =
              static_cast<gameplay::Judgement>(p["judgement"].toInt());
            int64_t deviation =
              static_cast<int64_t>(p["deviation"].toVariant().toLongLong());
            pts = gameplay::BmsPoints(value, judgement, deviation);
        }
        const auto column = o["column"].toInt();
        const auto key = o.contains("key") ? o["key"].toInt(-1) : -1;
        const auto noteIndex = o["noteIndex"].toInt(-1);
        const auto action =
          static_cast<gameplay::HitEvent::Action>(o["action"].toInt());
        const auto noteRemoved = o["noteRemoved"].toBool();
        ret.append(gameplay::HitEvent(
          column,
          key == -1
            ? std::optional<input::BmsKey>{}
            : std::optional<input::BmsKey>(static_cast<input::BmsKey>(key)),
          noteIndex == -1 ? std::optional<int>{} : std::optional(noteIndex),
          offset,
          pts,
          action,
          noteRemoved));
    }
    return ret;
}

void
BmsReplayData::updateTimingCounts()
{
    earlyTimingCounts = QList<int>(timingBucketCount);
    lateTimingCounts = QList<int>(timingBucketCount);
    for (const auto& hit : hitEvents) {
        const auto points = hit.getPointsOptional();
        if (!points.has_value()) {
            continue;
        }
        const auto bucket = timingBucketForJudgement(points->getJudgement());
        if (bucket < 0) {
            continue;
        }
        auto& counts =
          points->getDeviation() < 0 ? earlyTimingCounts : lateTimingCounts;
        counts[bucket] = counts[bucket] + 1;
    }
    totalEarly = totalTimingCount(earlyTimingCounts);
    totalLate = totalTimingCount(lateTimingCounts);
}
} // namespace scores
