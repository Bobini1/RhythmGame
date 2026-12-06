//
// Created by bobini on 27.09.23.
//

#include "BmsResult.h"

#include "support/GeneratePermutation.h"
#include "support/Version.h"

#include <QIODevice>
#include <QDataStream>
#include <QDateTime>
#include <support/Compress.h>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <optional>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

namespace {
using Note = charts::BmsNotesData::Note;
using gameplay_logic::ChartData;
using resource_managers::NoteOrderAlgorithm;

constexpr auto sideColumnCount = 8;

auto
scoreUsesPre130Random(const uint64_t gameVersion) -> bool
{
    return support::unpackVersion(gameVersion) < std::tuple{ 1u, 3u, 0u };
}

auto
isFiveKeyMode(const ChartData::Keymode keymode) -> bool
{
    return keymode == ChartData::Keymode::K5 ||
           keymode == ChartData::Keymode::K10;
}

auto
makeSideNotes() -> std::vector<std::vector<Note>>
{
    return std::vector<std::vector<Note>>(sideColumnCount);
}

auto
generateLr2SidePermutation(NoteOrderAlgorithm algorithm,
                           support::Lr2Random& rng,
                           const bool k5) -> support::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    if (k5) {
        using std::swap;
        swap(notes[5], notes[7]);
        noteSpan = std::span<std::vector<Note>>{ notes.data(), 6 };
    }
    return support::generateLr2LanePermutation(noteSpan, algorithm, rng);
}

auto
generateBeatorajaSidePermutation(NoteOrderAlgorithm algorithm,
                                 const uint64_t seed,
                                 const bool k5) -> support::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    if (k5) {
        using std::swap;
        swap(notes[5], notes[7]);
        noteSpan = std::span<std::vector<Note>>{ notes.data(), 6 };
    }
    return support::generateBeatorajaLanePermutation(
      noteSpan, algorithm, static_cast<int64_t>(seed));
}

auto
generateGenericSidePermutation(NoteOrderAlgorithm algorithm,
                               const uint64_t seed,
                               const bool k5,
                               const bool usePre130) -> support::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    return support::generatePermutation(
      noteSpan, algorithm, seed, k5, usePre130);
}

auto
generateSidePermutation(NoteOrderAlgorithm algorithm,
                        const uint64_t seed,
                        const bool k5,
                        const bool usePre130,
                        support::Lr2Random* lr2RandomGenerator)
  -> support::ShuffleResult
{
    if (support::isBeatorajaNoteOrderAlgorithm(algorithm)) {
        return generateBeatorajaSidePermutation(algorithm, seed, k5);
    }
    if (support::isLr2NoteOrderAlgorithm(algorithm) &&
        lr2RandomGenerator != nullptr) {
        return generateLr2SidePermutation(algorithm, *lr2RandomGenerator, k5);
    }
    return generateGenericSidePermutation(algorithm, seed, k5, usePre130);
}

auto
generateResultPermutation(ChartData::Keymode keymode,
                          NoteOrderAlgorithm noteOrderAlgorithm,
                          NoteOrderAlgorithm noteOrderAlgorithmP2,
                          const QList<qint64>& randomSequence,
                          const uint64_t randomSeed,
                          const uint64_t gameVersion) -> QList<int>
{
    const auto usePre130 = scoreUsesPre130Random(gameVersion);
    const auto k5 = !usePre130 && isFiveKeyMode(keymode);

    auto lr2RandomGenerator =
      support::isLr2NoteOrderAlgorithm(noteOrderAlgorithm) ||
          support::isLr2NoteOrderAlgorithm(noteOrderAlgorithmP2)
        ? std::optional<support::Lr2Random>{ static_cast<uint32_t>(randomSeed) }
        : std::nullopt;
    if (lr2RandomGenerator) {
        lr2RandomGenerator->discard(
          static_cast<std::size_t>(randomSequence.size()));
    }
    auto* lr2RandomGeneratorPtr =
      lr2RandomGenerator ? &*lr2RandomGenerator : nullptr;

    if (keymode == ChartData::Keymode::K9) {
        std::array<std::vector<Note>, charts::BmsNotesData::columnNumber> notes;
        return support::shufflePopn(
                 notes, noteOrderAlgorithm, randomSeed, lr2RandomGeneratorPtr)
          .columns;
    }
    auto result1 = generateSidePermutation(
      noteOrderAlgorithm, randomSeed, k5, usePre130, lr2RandomGeneratorPtr);
    if (!gameplay_logic::isDp(keymode)) {
        return result1.columns;
    }

    auto result2 = generateSidePermutation(noteOrderAlgorithmP2,
                                           result1.seed + 1,
                                           k5,
                                           usePre130,
                                           lr2RandomGeneratorPtr);
    return result1.columns + result2.columns;
}
} // namespace

bool
gameplay_logic::BmsResult::updateFrom(const BmsResult& other)
{
    Q_ASSERT(guid == other.guid);
    const auto fields = [](auto& value) {
        return std::tie(value.replayAvailable,
                        value.gaugeHistoryAvailable,
                        value.imported,
                        value.sourceName,
                        value.maxPoints,
                        value.maxHits,
                        value.normalNoteCount,
                        value.scratchCount,
                        value.lnCount,
                        value.bssCount,
                        value.mineCount,
                        value.clearType,
                        value.judgementCounts,
                        value.randomSequence,
                        value.sha256,
                        value.md5,
                        value.mineHits,
                        value.points,
                        value.maxCombo,
                        value.unixTimestamp,
                        value.length,
                        value.randomSeed,
                        value.noteOrderAlgorithm,
                        value.noteOrderAlgorithmP2,
                        value.dpOptions,
                        value.keymode,
                        value.gameVersion,
                        value.owner,
                        value.permutation);
    };
    if (fields(*this) == fields(other))
        return false;
    fields(*this) = fields(other);
    emit changed();
    return true;
}

auto
gameplay_logic::BmsResult::getMaxPoints() const -> double
{
    return maxPoints;
}
auto
gameplay_logic::BmsResult::getMaxHits() const -> int
{
    return maxHits;
}
auto
gameplay_logic::BmsResult::getPoints() const -> double
{
    return points;
}
auto
gameplay_logic::BmsResult::getMaxCombo() const -> int
{
    return maxCombo;
}
auto
gameplay_logic::BmsResult::getJudgementCounts() const -> const QList<int>&
{
    return judgementCounts;
}
auto
gameplay_logic::BmsResult::getClearType() const -> const QString&
{
    return clearType;
}
auto
gameplay_logic::BmsResult::getRandomSequence() const -> const QList<qint64>&
{
    return randomSequence;
}
gameplay_logic::BmsResult::BmsResult(
  double maxPoints,
  int maxHits,
  int normalNoteCount,
  int scratchCount,
  int lnCount,
  int bssCount,
  int mineCount,
  QString clearType,
  QList<int> judgementCounts,
  int mineHits,
  double points,
  int maxCombo,
  int64_t unixTimestamp,
  int64_t length,
  QList<qint64> randomSequence,
  uint64_t randomSeed,
  resource_managers::NoteOrderAlgorithm noteOrderAlgorithm,
  resource_managers::NoteOrderAlgorithm noteOrderAlgorithmP2,
  resource_managers::DpOptions dpOptions,
  ChartData::Keymode keymode,
  QString guid,
  QString sha256,
  QString md5,
  uint64_t gameVersion,
  QString owner,
  QObject* parent)
  : QObject(parent)
  , maxPoints(maxPoints)
  , maxHits(maxHits)
  , normalNoteCount(normalNoteCount)
  , scratchCount(scratchCount)
  , lnCount(lnCount)
  , bssCount(bssCount)
  , mineCount(mineCount)
  , clearType(std::move(clearType))
  , judgementCounts(std::move(judgementCounts))
  , randomSequence(std::move(randomSequence))
  , guid(std::move(guid))
  , sha256(std::move(sha256))
  , md5(std::move(md5))
  , mineHits(mineHits)
  , points(points)
  , maxCombo(maxCombo)
  , unixTimestamp(unixTimestamp)
  , length(length)
  , randomSeed(randomSeed)
  , noteOrderAlgorithm(noteOrderAlgorithm)
  , noteOrderAlgorithmP2(noteOrderAlgorithmP2)
  , dpOptions(dpOptions)
  , keymode(keymode)
  , gameVersion(gameVersion)
  , owner(std::move(owner))
  , permutation(generateResultPermutation(this->keymode,
                                          this->noteOrderAlgorithm,
                                          this->noteOrderAlgorithmP2,
                                          this->randomSequence,
                                          this->randomSeed,
                                          this->gameVersion))
{
}
void
gameplay_logic::BmsResult::save(db::SqliteCppDb& db,
                                int source,
                                int longNoteMode) const
{
    if (guid.isEmpty()) {
        return;
    }
    save(db, serializeRandomSequence(), source, longNoteMode);
}

auto
gameplay_logic::BmsResult::clone() const -> std::unique_ptr<BmsResult>
{
    auto copy = std::make_unique<BmsResult>(maxPoints,
                                            maxHits,
                                            normalNoteCount,
                                            scratchCount,
                                            lnCount,
                                            bssCount,
                                            mineCount,
                                            clearType,
                                            judgementCounts,
                                            mineHits,
                                            points,
                                            maxCombo,
                                            unixTimestamp,
                                            length,
                                            randomSequence,
                                            randomSeed,
                                            noteOrderAlgorithm,
                                            noteOrderAlgorithmP2,
                                            dpOptions,
                                            keymode,
                                            guid,
                                            sha256,
                                            md5,
                                            gameVersion,
                                            owner);
    copy->setStoredData(
      replayAvailable, gaugeHistoryAvailable, imported, sourceName);
    return copy;
}

auto
gameplay_logic::BmsResult::serializeRandomSequence() const -> QByteArray
{
    return support::compress(randomSequence);
}

void
gameplay_logic::BmsResult::save(db::SqliteCppDb& db,
                                const QByteArray& randomSequenceCompressed,
                                int source,
                                int longNoteMode) const
{
    if (guid.isEmpty()) {
        return;
    }
    auto statement = db.createStatement(
      "INSERT INTO score ("
      "max_points, "
      "max_hits, "
      "normal_note_count, "
      "scratch_count, "
      "ln_count, "
      "bss_count, "
      "mine_count, "
      "clear_type, "
      "points, "
      "max_combo, "
      "poor, "
      "empty_poor, "
      "bad, "
      "good, "
      "great, "
      "perfect,"
      "mine_hits,"
      "guid,"
      "sha256,"
      "md5,"
      "unix_timestamp,"
      "length,"
      "random_sequence,"
      "random_seed,"
      "note_order_algorithm,"
      "note_order_algorithm_p2,"
      "dp_options,"
      "keymode,"
      "game_version,"
      "owner,"
      "source,"
      "ln_mode"
      ")"
      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
      "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
      "ON CONFLICT(guid) DO UPDATE SET "
      "max_points=excluded.max_points, "
      "max_hits=excluded.max_hits, "
      "normal_note_count=excluded.normal_note_count, "
      "scratch_count=excluded.scratch_count, "
      "ln_count=excluded.ln_count, "
      "bss_count=excluded.bss_count, "
      "mine_count=excluded.mine_count, "
      "clear_type=excluded.clear_type, points=excluded.points, "
      "max_combo=excluded.max_combo, poor=excluded.poor, "
      "empty_poor=excluded.empty_poor, bad=excluded.bad, "
      "good=excluded.good, great=excluded.great, "
      "perfect=excluded.perfect, mine_hits=excluded.mine_hits, "
      "sha256=excluded.sha256, md5=excluded.md5, "
      "unix_timestamp=excluded.unix_timestamp, "
      "length=excluded.length, "
      "random_sequence=excluded.random_sequence, "
      "random_seed=excluded.random_seed, "
      "note_order_algorithm=excluded.note_order_algorithm, "
      "note_order_algorithm_p2=excluded.note_order_algorithm_p2, "
      "dp_options=excluded.dp_options, "
      "keymode=excluded.keymode, game_version=excluded.game_version, "
      "owner=excluded.owner, source=excluded.source, "
      "ln_mode=excluded.ln_mode "
      "WHERE score.source <> 0;");
    statement.bind(1, maxPoints);
    statement.bind(2, maxHits);
    statement.bind(3, normalNoteCount);
    statement.bind(4, scratchCount);
    statement.bind(5, lnCount);
    statement.bind(6, bssCount);
    statement.bind(7, mineCount);
    statement.bind(8, clearType.toStdString());
    statement.bind(9, points);
    statement.bind(10, maxCombo);
    statement.bind(11, judgementCounts[static_cast<int>(Judgement::Poor)]);
    statement.bind(12, judgementCounts[static_cast<int>(Judgement::EmptyPoor)]);
    statement.bind(13, judgementCounts[static_cast<int>(Judgement::Bad)]);
    statement.bind(14, judgementCounts[static_cast<int>(Judgement::Good)]);
    statement.bind(15, judgementCounts[static_cast<int>(Judgement::Great)]);
    statement.bind(16, judgementCounts[static_cast<int>(Judgement::Perfect)]);
    statement.bind(17, mineHits);
    statement.bind(18, guid.toStdString());
    statement.bind(19, sha256.toStdString());
    statement.bind(20, md5.toStdString());
    statement.bind(21, unixTimestamp);
    statement.bind(22, length);
    statement.bind(23,
                   randomSequenceCompressed.constData(),
                   randomSequenceCompressed.size());
    statement.bind(24, static_cast<int64_t>(randomSeed));
    statement.bind(25, static_cast<int>(noteOrderAlgorithm));
    statement.bind(26, static_cast<int>(noteOrderAlgorithmP2));
    statement.bind(27, static_cast<int>(dpOptions));
    statement.bind(28, static_cast<int>(keymode));
    statement.bind(29, static_cast<int64_t>(gameVersion));
    statement.bind(30, owner.toStdString());
    statement.bind(31, source);
    statement.bind(32, longNoteMode);
    statement.execute();
}
auto
gameplay_logic::BmsResult::load(const DTO& dto) -> std::unique_ptr<BmsResult>
{
    auto judgementCounts = QList<int>(magic_enum::enum_count<Judgement>());
    judgementCounts[static_cast<int>(Judgement::Poor)] = dto.poorCount;
    judgementCounts[static_cast<int>(Judgement::EmptyPoor)] =
      dto.emptyPoorCount;
    judgementCounts[static_cast<int>(Judgement::Bad)] = dto.badCount;
    judgementCounts[static_cast<int>(Judgement::Good)] = dto.goodCount;
    judgementCounts[static_cast<int>(Judgement::Great)] = dto.greatCount;
    judgementCounts[static_cast<int>(Judgement::Perfect)] = dto.perfectCount;
    auto randomSequence = support::decompress<QList<qint64>>(
      QByteArray::fromStdString(dto.randomSequence));
    auto result = std::make_unique<BmsResult>(
      dto.maxPoints,
      dto.maxHits,
      dto.normalNoteCount,
      dto.scratchCount,
      dto.lnCount,
      dto.bssCount,
      dto.mineCount,
      QString::fromStdString(dto.clearType),
      judgementCounts,
      dto.mineHits,
      dto.points,
      dto.maxCombo,
      dto.unixTimestamp,
      dto.length,
      randomSequence,
      dto.randomSeed,
      static_cast<resource_managers::NoteOrderAlgorithm>(
        dto.noteOrderAlgorithm),
      static_cast<resource_managers::NoteOrderAlgorithm>(
        dto.noteOrderAlgorithmP2),
      static_cast<resource_managers::DpOptions>(dto.dpOptions),
      static_cast<ChartData::Keymode>(dto.keymode),
      QString::fromStdString(dto.guid),
      QString::fromStdString(dto.sha256),
      QString::fromStdString(dto.md5),
      dto.gameVersion);
    result->unixTimestamp = dto.unixTimestamp;
    return result;
}
auto
gameplay_logic::BmsResult::getUnixTimestamp() const -> int64_t
{
    return unixTimestamp;
}
auto
gameplay_logic::BmsResult::getLength() const -> int64_t
{
    return length;
}
auto
gameplay_logic::BmsResult::getGuid() const -> QString
{
    return guid;
}
auto
gameplay_logic::BmsResult::getSha256() const -> QString
{
    return sha256;
}
auto
gameplay_logic::BmsResult::getMd5() const -> QString
{
    return md5;
}
auto
gameplay_logic::BmsResult::getRandomSeed() const -> uint64_t
{
    return randomSeed;
}
auto
gameplay_logic::BmsResult::getNoteOrderAlgorithm() const
  -> resource_managers::NoteOrderAlgorithm
{
    return noteOrderAlgorithm;
}
auto
gameplay_logic::BmsResult::getNoteOrderAlgorithmP2() const
  -> resource_managers::NoteOrderAlgorithm
{
    return noteOrderAlgorithmP2;
}
auto
gameplay_logic::BmsResult::getDpOptions() const -> resource_managers::DpOptions
{
    return dpOptions;
}
auto
gameplay_logic::BmsResult::getKeymode() const -> ChartData::Keymode
{
    return keymode;
}
auto
gameplay_logic::BmsResult::getPermutation() const -> const QList<int>&
{
    return permutation;
}
auto
gameplay_logic::BmsResult::getGameVersion() const -> uint64_t
{
    return gameVersion;
}
auto
gameplay_logic::BmsResult::getOwner() const -> const QString&
{
    return owner;
}
auto
gameplay_logic::BmsResult::getNormalNoteCount() const -> int
{
    return normalNoteCount;
}
auto
gameplay_logic::BmsResult::getScratchCount() const -> int
{
    return scratchCount;
}
auto
gameplay_logic::BmsResult::getLnCount() const -> int
{
    return lnCount;
}
auto
gameplay_logic::BmsResult::getBssCount() const -> int
{
    return bssCount;
}
auto
gameplay_logic::BmsResult::getMineCount() const -> int
{
    return mineCount;
}
auto
gameplay_logic::BmsResult::getMineHits() const -> int
{
    return mineHits;
}
auto
gameplay_logic::BmsResult::toJson() const -> QJsonObject
{
    QJsonObject obj;
    obj["maxPoints"] = maxPoints;
    obj["maxHits"] = maxHits;
    obj["normalNoteCount"] = normalNoteCount;
    obj["scratchCount"] = scratchCount;
    obj["lnCount"] = lnCount;
    obj["bssCount"] = bssCount;
    obj["mineCount"] = mineCount;
    obj["points"] = points;
    obj["maxCombo"] = maxCombo;
    QJsonArray jc;
    for (auto v : judgementCounts)
        jc.append(v);
    obj["judgementCounts"] = jc;
    obj["mineHits"] = mineHits;
    obj["clearType"] = clearType;
    QJsonArray seq;
    for (auto v : randomSequence)
        seq.append(static_cast<qint64>(v));
    obj["randomSequence"] = seq;
    obj["unixTimestamp"] = static_cast<qint64>(unixTimestamp);
    obj["length"] = static_cast<qint64>(length);
    obj["guid"] = guid;
    obj["sha256"] = sha256;
    obj["md5"] = md5;
    // Store randomSeed and gameVersion as strings per API requirements
    obj["randomSeed"] = static_cast<qint64>(randomSeed);
    obj["noteOrderAlgorithm"] = static_cast<int>(noteOrderAlgorithm);
    obj["noteOrderAlgorithmP2"] = static_cast<int>(noteOrderAlgorithmP2);
    obj["dpOptions"] = static_cast<int>(dpOptions);
    obj["keymode"] = static_cast<int>(keymode);
    obj["gameVersion"] = static_cast<qint64>(gameVersion);
    return obj;
}

auto
gameplay_logic::BmsResult::fromJson(const QJsonObject& obj)
  -> std::unique_ptr<BmsResult>
{
    // Required fields / best-effort parse
    auto maxPoints = obj["maxPoints"].toDouble();
    auto maxHits = obj["maxHits"].toInt();
    auto normalNoteCount = obj["normalNoteCount"].toInt();
    auto scratchCount = obj["scratchCount"].toInt();
    auto lnCount = obj["lnCount"].toInt();
    auto bssCount = obj["bssCount"].toInt();
    auto mineCount = obj["mineCount"].toInt();
    auto points = obj["points"].toDouble();
    auto maxCombo = obj["maxCombo"].toInt();
    auto judgementCounts = QList<int>{};
    if (obj.contains("judgementCounts") && obj["judgementCounts"].isArray()) {
        for (const auto& v : obj["judgementCounts"].toArray()) {
            judgementCounts.append(v.toInt());
        }
    } else {
        judgementCounts = QList<int>(magic_enum::enum_count<Judgement>());
    }
    int mineHits = obj["mineHits"].toInt();
    auto clearType = obj["clearType"].toString();
    QList<qint64> randomSequence;
    if (obj.contains("randomSequence") && obj["randomSequence"].isArray()) {
        for (const auto& v : obj["randomSequence"].toArray()) {
            randomSequence.append(
              static_cast<qint64>(v.toVariant().toLongLong()));
        }
    }
    auto unixTimestamp =
      static_cast<int64_t>(obj["unixTimestamp"].toVariant().toLongLong());
    auto length = static_cast<int64_t>(obj["length"].toVariant().toLongLong());
    auto guid = obj["guid"].toString();
    auto sha256 = obj["sha256"].toString();
    auto md5 = obj["md5"].toString();

    auto randomSeed = obj["randomSeed"].toInteger();

    auto noa = static_cast<resource_managers::NoteOrderAlgorithm>(
      obj["noteOrderAlgorithm"].toInt());
    auto noaP2 = static_cast<resource_managers::NoteOrderAlgorithm>(
      obj["noteOrderAlgorithmP2"].toInt());
    auto dpo =
      static_cast<resource_managers::DpOptions>(obj["dpOptions"].toInt());

    auto keymode = obj.contains("keymode") ? obj["keymode"].toInt() : 0;

    auto gameVersion = obj["gameVersion"].toInteger();

    auto owner = obj["_links"]["user"].toString();

    auto result =
      std::make_unique<BmsResult>(maxPoints,
                                  maxHits,
                                  normalNoteCount,
                                  scratchCount,
                                  lnCount,
                                  bssCount,
                                  mineCount,
                                  clearType,
                                  judgementCounts,
                                  mineHits,
                                  points,
                                  maxCombo,
                                  unixTimestamp,
                                  length,
                                  randomSequence,
                                  randomSeed,
                                  noa,
                                  noaP2,
                                  dpo,
                                  static_cast<ChartData::Keymode>(keymode),
                                  guid,
                                  sha256,
                                  md5,
                                  gameVersion,
                                  owner);
    return result;
}
