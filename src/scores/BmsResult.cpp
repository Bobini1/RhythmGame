//
// Created by bobini on 27.09.23.
//

#include "BmsResult.h"

#include "gameplay/GeneratePermutation.h"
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
using profiles::NoteOrderAlgorithm;

constexpr auto sideColumnCount = 8;

auto
scoreUsesPre130Random(const uint64_t gameVersion) -> bool
{
    return support::unpackVersion(gameVersion) < std::tuple{ 1u, 3u, 0u };
}

auto
isFiveKeyMode(const charts::ChartData::Keymode keymode) -> bool
{
    return keymode == charts::ChartData::Keymode::K5 ||
           keymode == charts::ChartData::Keymode::K10;
}

auto
makeSideNotes() -> std::vector<std::vector<Note>>
{
    return std::vector<std::vector<Note>>(sideColumnCount);
}

auto
generateLr2SidePermutation(NoteOrderAlgorithm algorithm,
                           gameplay::Lr2Random& rng,
                           const bool k5) -> gameplay::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    if (k5) {
        using std::swap;
        swap(notes[5], notes[7]);
        noteSpan = std::span<std::vector<Note>>{ notes.data(), 6 };
    }
    return gameplay::generateLr2LanePermutation(noteSpan, algorithm, rng);
}

auto
generateBeatorajaSidePermutation(NoteOrderAlgorithm algorithm,
                                 const uint64_t seed,
                                 const bool k5) -> gameplay::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    if (k5) {
        using std::swap;
        swap(notes[5], notes[7]);
        noteSpan = std::span<std::vector<Note>>{ notes.data(), 6 };
    }
    return gameplay::generateBeatorajaLanePermutation(
      noteSpan, algorithm, static_cast<int64_t>(seed));
}

auto
generateGenericSidePermutation(NoteOrderAlgorithm algorithm,
                               const uint64_t seed,
                               const bool k5,
                               const bool usePre130) -> gameplay::ShuffleResult
{
    auto notes = makeSideNotes();
    auto noteSpan = std::span<std::vector<Note>>{ notes.data(), notes.size() };
    return gameplay::generatePermutation(
      noteSpan, algorithm, seed, k5, usePre130);
}

auto
generateSidePermutation(NoteOrderAlgorithm algorithm,
                        const uint64_t seed,
                        const bool k5,
                        const bool usePre130,
                        gameplay::Lr2Random* lr2RandomGenerator)
  -> gameplay::ShuffleResult
{
    if (gameplay::isBeatorajaNoteOrderAlgorithm(algorithm)) {
        return generateBeatorajaSidePermutation(algorithm, seed, k5);
    }
    if (gameplay::isLr2NoteOrderAlgorithm(algorithm) &&
        lr2RandomGenerator != nullptr) {
        return generateLr2SidePermutation(algorithm, *lr2RandomGenerator, k5);
    }
    return generateGenericSidePermutation(algorithm, seed, k5, usePre130);
}

auto
generateResultPermutation(charts::ChartData::Keymode keymode,
                          NoteOrderAlgorithm noteOrderAlgorithm,
                          NoteOrderAlgorithm noteOrderAlgorithmP2,
                          const QList<qint64>& randomSequence,
                          const uint64_t randomSeed,
                          const uint64_t gameVersion) -> QList<int>
{
    const auto usePre130 = scoreUsesPre130Random(gameVersion);
    const auto k5 = !usePre130 && isFiveKeyMode(keymode);

    auto lr2RandomGenerator =
      gameplay::isLr2NoteOrderAlgorithm(noteOrderAlgorithm) ||
          gameplay::isLr2NoteOrderAlgorithm(noteOrderAlgorithmP2)
        ? std::optional<gameplay::Lr2Random>{ static_cast<uint32_t>(randomSeed) }
        : std::nullopt;
    if (lr2RandomGenerator) {
        lr2RandomGenerator->discard(
          static_cast<std::size_t>(randomSequence.size()));
    }
    auto* lr2RandomGeneratorPtr =
      lr2RandomGenerator ? &*lr2RandomGenerator : nullptr;

    if (keymode == charts::ChartData::Keymode::K9) {
        std::array<std::vector<Note>, charts::BmsNotesData::columnNumber> notes;
        return gameplay::shufflePopn(
                 notes, noteOrderAlgorithm, randomSeed, lr2RandomGeneratorPtr)
          .columns;
    }
    auto result1 = generateSidePermutation(
      noteOrderAlgorithm, randomSeed, k5, usePre130, lr2RandomGeneratorPtr);
    if (!charts::isDp(keymode)) {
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
scores::BmsResult::updateFrom(const BmsResult& other)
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
scores::BmsResult::getMaxPoints() const -> double
{
    return maxPoints;
}
auto
scores::BmsResult::getMaxHits() const -> int
{
    return maxHits;
}
auto
scores::BmsResult::getPoints() const -> double
{
    return points;
}
auto
scores::BmsResult::getMaxCombo() const -> int
{
    return maxCombo;
}
auto
scores::BmsResult::getJudgementCounts() const -> const QList<int>&
{
    return judgementCounts;
}
auto
scores::BmsResult::getClearType() const -> const QString&
{
    return clearType;
}
auto
scores::BmsResult::getRandomSequence() const -> const QList<qint64>&
{
    return randomSequence;
}
scores::BmsResult::BmsResult(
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
  profiles::NoteOrderAlgorithm noteOrderAlgorithm,
  profiles::NoteOrderAlgorithm noteOrderAlgorithmP2,
  profiles::DpOptions dpOptions,
  charts::ChartData::Keymode keymode,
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
scores::BmsResult::save(db::SqliteCppDb& db,
                                int source,
                                int longNoteMode) const
{
    if (guid.isEmpty()) {
        return;
    }
    save(db, serializeRandomSequence(), source, longNoteMode);
}

auto
scores::BmsResult::clone() const -> std::unique_ptr<BmsResult>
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
scores::BmsResult::serializeRandomSequence() const -> QByteArray
{
    return support::compress(randomSequence);
}

void
scores::BmsResult::save(db::SqliteCppDb& db,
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
    statement.bind(11, judgementCounts[static_cast<int>(gameplay::Judgement::Poor)]);
    statement.bind(12, judgementCounts[static_cast<int>(gameplay::Judgement::EmptyPoor)]);
    statement.bind(13, judgementCounts[static_cast<int>(gameplay::Judgement::Bad)]);
    statement.bind(14, judgementCounts[static_cast<int>(gameplay::Judgement::Good)]);
    statement.bind(15, judgementCounts[static_cast<int>(gameplay::Judgement::Great)]);
    statement.bind(16, judgementCounts[static_cast<int>(gameplay::Judgement::Perfect)]);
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
scores::BmsResult::load(const DTO& dto) -> std::unique_ptr<BmsResult>
{
    auto judgementCounts = QList<int>(magic_enum::enum_count<gameplay::Judgement>());
    judgementCounts[static_cast<int>(gameplay::Judgement::Poor)] = dto.poorCount;
    judgementCounts[static_cast<int>(gameplay::Judgement::EmptyPoor)] =
      dto.emptyPoorCount;
    judgementCounts[static_cast<int>(gameplay::Judgement::Bad)] = dto.badCount;
    judgementCounts[static_cast<int>(gameplay::Judgement::Good)] = dto.goodCount;
    judgementCounts[static_cast<int>(gameplay::Judgement::Great)] = dto.greatCount;
    judgementCounts[static_cast<int>(gameplay::Judgement::Perfect)] = dto.perfectCount;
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
      static_cast<profiles::NoteOrderAlgorithm>(
        dto.noteOrderAlgorithm),
      static_cast<profiles::NoteOrderAlgorithm>(
        dto.noteOrderAlgorithmP2),
      static_cast<profiles::DpOptions>(dto.dpOptions),
      static_cast<charts::ChartData::Keymode>(dto.keymode),
      QString::fromStdString(dto.guid),
      QString::fromStdString(dto.sha256),
      QString::fromStdString(dto.md5),
      dto.gameVersion);
    result->unixTimestamp = dto.unixTimestamp;
    return result;
}
auto
scores::BmsResult::getUnixTimestamp() const -> int64_t
{
    return unixTimestamp;
}
auto
scores::BmsResult::getLength() const -> int64_t
{
    return length;
}
auto
scores::BmsResult::getGuid() const -> QString
{
    return guid;
}
auto
scores::BmsResult::getSha256() const -> QString
{
    return sha256;
}
auto
scores::BmsResult::getMd5() const -> QString
{
    return md5;
}
auto
scores::BmsResult::getRandomSeed() const -> uint64_t
{
    return randomSeed;
}
auto
scores::BmsResult::getNoteOrderAlgorithm() const
  -> profiles::NoteOrderAlgorithm
{
    return noteOrderAlgorithm;
}
auto
scores::BmsResult::getNoteOrderAlgorithmP2() const
  -> profiles::NoteOrderAlgorithm
{
    return noteOrderAlgorithmP2;
}
auto
scores::BmsResult::getDpOptions() const -> profiles::DpOptions
{
    return dpOptions;
}
auto
scores::BmsResult::getKeymode() const -> charts::ChartData::Keymode
{
    return keymode;
}
auto
scores::BmsResult::getPermutation() const -> const QList<int>&
{
    return permutation;
}
auto
scores::BmsResult::getGameVersion() const -> uint64_t
{
    return gameVersion;
}
auto
scores::BmsResult::getOwner() const -> const QString&
{
    return owner;
}
auto
scores::BmsResult::getNormalNoteCount() const -> int
{
    return normalNoteCount;
}
auto
scores::BmsResult::getScratchCount() const -> int
{
    return scratchCount;
}
auto
scores::BmsResult::getLnCount() const -> int
{
    return lnCount;
}
auto
scores::BmsResult::getBssCount() const -> int
{
    return bssCount;
}
auto
scores::BmsResult::getMineCount() const -> int
{
    return mineCount;
}
auto
scores::BmsResult::getMineHits() const -> int
{
    return mineHits;
}
auto
scores::BmsResult::toJson() const -> QJsonObject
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
scores::BmsResult::fromJson(const QJsonObject& obj)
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
        judgementCounts = QList<int>(magic_enum::enum_count<gameplay::Judgement>());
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

    auto noa = static_cast<profiles::NoteOrderAlgorithm>(
      obj["noteOrderAlgorithm"].toInt());
    auto noaP2 = static_cast<profiles::NoteOrderAlgorithm>(
      obj["noteOrderAlgorithmP2"].toInt());
    auto dpo =
      static_cast<profiles::DpOptions>(obj["dpOptions"].toInt());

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
                                  static_cast<charts::ChartData::Keymode>(keymode),
                                  guid,
                                  sha256,
                                  md5,
                                  gameVersion,
                                  owner);
    return result;
}
