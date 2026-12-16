//
// Created by bobini on 14.08.23.
//

#include "ChartData.h"
#include "library/SongAssetStore.h"
#include "support/Compress.h"
#include <QFileInfo>
#include <spdlog/spdlog.h>
#include "BmsNotes.h"
#include <memory>
#include <utility>
#include <algorithm>
#include <array>
#include <spdlog/spdlog.h>
#include <QJsonArray>

namespace {
// BPM blobs written before API 1.0 omitted the unscaled beat position.
// Keep reading those catalogs; new blobs preserve the exact source values.
struct StoredBpmChanges
{
    QList<charts::BpmChange> values;
};
constexpr quint32 bpmFormat = 0x52474232; // RGB2

auto
operator<<(QDataStream& stream, const StoredBpmChanges& changes) -> QDataStream&
{
    return stream << bpmFormat << changes.values;
}

auto
operator>>(QDataStream& stream, StoredBpmChanges& changes) -> QDataStream&
{
    quint32 marker{};
    stream >> marker;
    if (marker == bpmFormat) {
        return stream >> changes.values;
    }
    if (marker > stream.device()->bytesAvailable() / 32) {
        stream.setStatus(QDataStream::ReadCorruptData);
        return stream;
    }
    for (quint32 i = 0; i < marker; ++i) {
        charts::BpmChange change;
        qint64 timestamp{};
        stream >> timestamp >> change.time.position >> change.bpm >>
          change.scroll;
        change.time.timestamp = timestamp;
        if (!changes.values.isEmpty()) {
            const auto& previous = changes.values.last();
            change.time.beatPosition =
              previous.time.beatPosition +
              (static_cast<double>(timestamp - previous.time.timestamp)) *
                previous.bpm / 60'000'000'000.0;
        }
        changes.values.append(change);
    }
    return stream;
}
}

charts::ChartData::ChartData(QString initialTitle,
                             QString initialArtist,
                             QString initialSubtitle,
                             QString initialSubartist,
                             QString initialGenre,
                             QString initialStageFile,
                             QString initialBanner,
                             QString initialBackBmp,
                             double initialRank,
                             double initialTotal,
                             int initialPlayLevel,
                             int initialDifficulty,
                             bool initialIsRandom,
                             QList<qint64> initialRandomSequence,
                             int initialNormalNoteCount,
                             int initialScratchCount,
                             int initialLnCount,
                             int initialBssCount,
                             int initialMineCount,
                             int64_t initialLength,
                             double bpm,
                             double initialMaxBpm,
                             double initialMinBpm,
                             double initialMainBpm,
                             double initialAvgBpm,
                             double initialPeakDensity,
                             double initialAvgDensity,
                             double initialEndDensity,
                             QString pathArg,
                             int64_t initialDirectory,
                             QString initialSha256,
                             QString initialMd5,
                             Keymode initialKeymode,
                             QList<QList<qint64>> initialHistogramData,
                             QList<BpmChange> initialBpmChanges,
                             quint64 initialGameVersion,
                             QObject* parent)
  : QObject(parent)
  , title(std::move(initialTitle))
  , artist(std::move(initialArtist))
  , subtitle(std::move(initialSubtitle))
  , subartist(std::move(initialSubartist))
  , genre(std::move(initialGenre))
  , stageFile(std::move(initialStageFile))
  , banner(std::move(initialBanner))
  , backBmp(std::move(initialBackBmp))
  , randomSequence(std::move(initialRandomSequence))
  , rank(initialRank)
  , total(initialTotal)
  , playLevel(initialPlayLevel)
  , difficulty(initialDifficulty)
  , isRandom(initialIsRandom)
  , normalNoteCount(initialNormalNoteCount)
  , scratchCount(initialScratchCount)
  , lnCount(initialLnCount)
  , bssCount(initialBssCount)
  , mineCount(initialMineCount)
  , length(initialLength)
  , initialBpm(bpm)
  , maxBpm(initialMaxBpm)
  , minBpm(initialMinBpm)
  , mainBpm(initialMainBpm)
  , avgBpm(initialAvgBpm)
  , peakDensity(initialPeakDensity)
  , avgDensity(initialAvgDensity)
  , endDensity(initialEndDensity)
  , path(std::move(pathArg))
  , directory(initialDirectory)
  , sha256(std::move(initialSha256))
  , md5(std::move(initialMd5))
  , keymode(initialKeymode)
  , gameVersion(initialGameVersion)
  , histogramData(std::move(initialHistogramData))
  , bpmChanges(std::move(initialBpmChanges))
{
}
auto
charts::ChartData::clone(QObject* parent) const -> std::unique_ptr<ChartData>
{
    loadGraph();
    return std::make_unique<ChartData>(title,
                                       artist,
                                       subtitle,
                                       subartist,
                                       genre,
                                       stageFile,
                                       banner,
                                       backBmp,
                                       rank,
                                       total,
                                       playLevel,
                                       difficulty,
                                       isRandom,
                                       randomSequence,
                                       normalNoteCount,
                                       scratchCount,
                                       lnCount,
                                       bssCount,
                                       mineCount,
                                       length,
                                       initialBpm,
                                       maxBpm,
                                       minBpm,
                                       mainBpm,
                                       avgBpm,
                                       peakDensity,
                                       avgDensity,
                                       endDensity,
                                       path,
                                       directory,
                                       sha256,
                                       md5,
                                       keymode,
                                       histogramData,
                                       bpmChanges,
                                       gameVersion,
                                       parent);
}

auto
charts::ChartData::getTitle() const -> const QString&
{
    return title;
}
auto
charts::ChartData::getArtist() const -> const QString&
{
    return artist;
}
auto
charts::ChartData::getNormalNoteCount() const -> int
{
    return normalNoteCount;
}
auto
charts::ChartData::getScratchCount() const -> int
{
    return scratchCount;
}
auto
charts::ChartData::getLength() const -> int64_t
{
    return length;
}
auto
charts::ChartData::getPath() const -> QString
{
    return path;
}
auto
charts::ChartData::getRank() const -> double
{
    return rank;
}
auto
charts::ChartData::getTotal() const -> double
{
    return total;
}
auto
charts::ChartData::getPlayLevel() const -> int
{
    return playLevel;
}
auto
charts::ChartData::getDifficulty() const -> int
{
    return difficulty;
}
auto
charts::ChartData::getSubtitle() const -> const QString&
{
    return subtitle;
}
auto
charts::ChartData::getSubartist() const -> const QString&
{
    return subartist;
}
auto
charts::ChartData::getGenre() const -> const QString&
{
    return genre;
}
auto
charts::ChartData::save(db::SqliteCppDb& db) const -> void
{
    save(db, directory);
}

auto
charts::ChartData::hasNotes() const -> bool
{
    return normalNoteCount > 0 || scratchCount > 0 || lnCount > 0 ||
           bssCount > 0 || mineCount > 0;
}

auto
charts::ChartData::prepareSave() const -> PreparedData
{
    loadGraph();
    return { support::compress(randomSequence),
             support::compress(histogramData),
             support::compress(StoredBpmChanges{ bpmChanges }) };
}

auto
charts::ChartData::save(db::SqliteCppDb& db, int64_t newDirectory) const -> void
{
    save(db, newDirectory, prepareSave());
}

void
charts::ChartData::save(db::SqliteCppDb& db,
                        int64_t newDirectory,
                        const PreparedData& prepared) const
{
    if (!hasNotes()) {
        return;
    }
    auto query = db.createStatement(
      "INSERT OR REPLACE INTO charts (title, artist, subtitle, subartist, "
      "genre, stage_file, banner, back_bmp, rank, total, play_level, "
      "difficulty, is_random, random_sequence, normal_note_count, "
      "scratch_count, ln_count, "
      "bss_count, mine_count, length, initial_bpm, max_bpm, "
      "min_bpm, main_bpm, avg_bpm, peak_density, avg_density, end_density, "
      "path, chart_directory, directory, sha256, "
      "md5, keymode, game_version) "
      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, "
      "?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING id;");
    query.bind(1, title.toStdString());
    query.bind(2, artist.toStdString());
    query.bind(3, subtitle.toStdString());
    query.bind(4, subartist.toStdString());
    query.bind(5, genre.toStdString());
    query.bind(6, stageFile.toStdString());
    query.bind(7, banner.toStdString());
    query.bind(8, backBmp.toStdString());
    query.bind(9, rank);
    query.bind(10, total);
    query.bind(11, playLevel);
    query.bind(12, difficulty);
    query.bind(13, isRandom);
    query.bindBlob(14, prepared.randomSequence);
    query.bind(15, normalNoteCount);
    query.bind(16, scratchCount);
    query.bind(17, lnCount);
    query.bind(18, bssCount);
    query.bind(19, mineCount);
    query.bind(20, length);
    query.bind(21, initialBpm);
    query.bind(22, maxBpm);
    query.bind(23, minBpm);
    query.bind(24, mainBpm);
    query.bind(25, avgBpm);
    query.bind(26, peakDensity);
    query.bind(27, avgDensity);
    query.bind(28, endDensity);
    query.bind(29, path.toStdString());
    query.bind(30, getChartDirectory().toStdString());
    if (newDirectory == -1) {
        query.bind(31);
    } else {
        query.bind(31, newDirectory);
    }
    query.bind(32, sha256.toStdString());
    query.bind(33, md5.toStdString());
    query.bind(34, static_cast<int>(keymode));
    query.bind(35, static_cast<int64_t>(gameVersion));
    auto query2 =
      db.createStatement("INSERT OR REPLACE INTO histogram_data "
                         "(histogram_data, bpms, chart_id) VALUES (?, ?, ?);");

    query2.bindBlob(1, prepared.histogramData);
    query2.bindBlob(2, prepared.bpmChanges);

    auto transaction = db.transaction();
    const auto id = query.executeAndGet<int64_t>().value();
    query2.bind(3, id);
    query2.execute();
    transaction.commit();
}
auto
charts::ChartData::getSha256() const -> const QString&
{
    return sha256;
}
auto
charts::ChartData::getMd5() const -> const QString&
{
    return md5;
}

auto
charts::ChartData::load(const DTO& chartDataDto) -> std::unique_ptr<ChartData>
{
    auto chart = loadForBrowsing(chartDataDto);
    chart->loadGraph();
    return chart;
}

auto
charts::ChartData::loadForBrowsing(const DTO& chartDataDto)
  -> std::unique_ptr<ChartData>
{
    auto chart = std::make_unique<ChartData>(
      QString::fromStdString(chartDataDto.title),
      QString::fromStdString(chartDataDto.artist),
      QString::fromStdString(chartDataDto.subtitle),
      QString::fromStdString(chartDataDto.subartist),
      QString::fromStdString(chartDataDto.genre),
      QString::fromStdString(chartDataDto.stageFile),
      QString::fromStdString(chartDataDto.banner),
      QString::fromStdString(chartDataDto.backBmp),
      chartDataDto.rank,
      chartDataDto.total,
      chartDataDto.playLevel,
      chartDataDto.difficulty,
      static_cast<bool>(chartDataDto.isRandom),
      support::decompress<QList<qint64>>(
        QByteArray::fromStdString(chartDataDto.randomSequence)),
      chartDataDto.normalNoteCount,
      chartDataDto.scratchCount,
      chartDataDto.lnCount,
      chartDataDto.bssCount,
      chartDataDto.mineCount,
      chartDataDto.length,
      chartDataDto.initialBpm,
      chartDataDto.maxBpm,
      chartDataDto.minBpm,
      chartDataDto.mainBpm,
      chartDataDto.avgBpm,
      chartDataDto.peakDensity,
      chartDataDto.avgDensity,
      chartDataDto.endDensity,
      QString::fromStdString(chartDataDto.path),
      chartDataDto.directory,
      QString::fromStdString(chartDataDto.sha256),
      QString::fromStdString(chartDataDto.md5),
      static_cast<Keymode>(chartDataDto.keymode),
      QList<QList<qint64>>{},
      QList<BpmChange>{},
      chartDataDto.gameVersion);
    chart->catalogId = chartDataDto.id;
    chart->compressedHistogram =
      QByteArray::fromStdString(chartDataDto.histogramData);
    chart->compressedBpms = QByteArray::fromStdString(chartDataDto.bpmChanges);
    return chart;
}

void
charts::ChartData::loadGraph() const
{
    if (!compressedHistogram.isEmpty()) {
        try {
            histogramData = support::decompress<QList<QList<qint64>>>(
              std::exchange(compressedHistogram, {}));
        } catch (const std::runtime_error& error) {
            spdlog::warn("Invalid chart histogram for {}: {}",
                         path.toStdString(),
                         error.what());
        }
    }
    if (!compressedBpms.isEmpty()) {
        try {
            bpmChanges = support::decompress<StoredBpmChanges>(
                           std::exchange(compressedBpms, {}))
                           .values;
        } catch (const std::runtime_error& error) {
            spdlog::warn("Invalid chart BPM data for {}: {}",
                         path.toStdString(),
                         error.what());
        }
    }
}
auto
charts::isDp(ChartData::Keymode keymode) -> bool
{
    return keymode == ChartData::Keymode::K10 ||
           keymode == ChartData::Keymode::K14;
}
auto
charts::ChartData::getIsRandom() const -> bool
{
    return isRandom;
}
auto
charts::ChartData::getRandomSequence() const -> const QList<qint64>&
{
    return randomSequence;
}
auto
charts::ChartData::getKeymode() const -> Keymode
{
    return keymode;
}
auto
charts::ChartData::getStageFile() const -> const QString&
{
    return stageFile;
}
auto
charts::ChartData::getBanner() const -> const QString&
{
    return banner;
}
auto
charts::ChartData::getBackBmp() const -> const QString&
{
    return backBmp;
}
auto
charts::ChartData::getStageFileSource() const -> QString
{
    return assetSource(stageFile);
}
auto
charts::ChartData::getBannerSource() const -> QString
{
    return assetSource(banner);
}
auto
charts::ChartData::getBackBmpSource() const -> QString
{
    return assetSource(backBmp);
}
auto
charts::ChartData::assetSource(const QString& relativePath) const -> QString
{
    return library::SongAssetStore::imageUrl(
      getChartDirectory(), relativePath, catalogId);
}
auto
charts::ChartData::getDirectory() const -> QString
{
    if (directory == 0) {
        return "";
    }
    auto dir = getChartDirectory();
    dir = dir.left(dir.size() - 1);
    return dir.left(dir.lastIndexOf('/') + 1);
}
auto
charts::ChartData::getChartDirectory() const -> QString
{
    if (path.startsWith(QStringLiteral("backbeat:/"))) {
        return path.left(path.lastIndexOf('/') + 1);
    }
    return QFileInfo{ path }.absolutePath() + '/';
}
auto
charts::ChartData::getHistogramData() -> QList<QList<qint64>>&
{
    loadGraph();
    return histogramData;
}
auto
charts::ChartData::getBpmChanges() -> QList<BpmChange>&
{
    loadGraph();
    return bpmChanges;
}
auto
charts::ChartData::getGameVersion() const -> quint64
{
    return gameVersion;
}
auto
charts::ChartData::getInitialBpm() const -> double
{
    return initialBpm;
}
auto
charts::ChartData::getMaxBpm() const -> double
{
    return maxBpm;
}
auto
charts::ChartData::getMinBpm() const -> double
{
    return minBpm;
}
auto
charts::ChartData::getMainBpm() const -> double
{
    return mainBpm;
}
auto
charts::ChartData::getAvgBpm() const -> double
{
    return avgBpm;
}
auto
charts::ChartData::getPeakDensity() const -> double
{
    return peakDensity;
}
auto
charts::ChartData::getAvgDensity() const -> double
{
    return avgDensity;
}
auto
charts::ChartData::getEndDensity() const -> double
{
    return endDensity;
}
auto
charts::ChartData::getLnCount() const -> int
{
    return lnCount;
}
auto
charts::ChartData::getBssCount() const -> int
{
    return bssCount;
}
auto
charts::ChartData::getMineCount() const -> int
{
    return mineCount;
}
auto
charts::ChartData::toJson() const -> QJsonObject
{
    loadGraph();
    QJsonObject obj;
    obj["title"] = title;
    obj["artist"] = artist;
    obj["subtitle"] = subtitle;
    obj["subartist"] = subartist;
    obj["genre"] = genre;
    obj["stageFile"] = stageFile;
    obj["banner"] = banner;
    obj["backBmp"] = backBmp;
    obj["rank"] = rank;
    obj["total"] = total;
    obj["playLevel"] = playLevel;
    obj["difficulty"] = difficulty;
    obj["normalNoteCount"] = normalNoteCount;
    obj["scratchCount"] = scratchCount;
    obj["lnCount"] = lnCount;
    obj["bssCount"] = bssCount;
    obj["mineCount"] = mineCount;
    obj["length"] = static_cast<qint64>(length);
    obj["sha256"] = sha256;
    obj["md5"] = md5;
    obj["initialBpm"] = initialBpm;
    obj["maxBpm"] = maxBpm;
    obj["minBpm"] = minBpm;
    obj["mainBpm"] = mainBpm;
    obj["avgBpm"] = avgBpm;
    obj["peakDensity"] = peakDensity;
    obj["avgDensity"] = avgDensity;
    obj["endDensity"] = endDensity;
    obj["isRandom"] = isRandom;
    QJsonArray seq;
    for (auto v : randomSequence) {
        seq.append(static_cast<qint64>(v));
    }
    obj["randomSequence"] = seq;
    obj["keymode"] = static_cast<int>(keymode);
    QJsonArray histogramJson;
    for (const auto& list : histogramData) {
        QJsonArray sub;
        for (auto v : list) {
            sub.append(static_cast<qint64>(v));
        }
        histogramJson.append(sub);
    }
    obj["histogramData"] = histogramJson;
    QJsonArray bpmJson;
    for (const auto& bpm : bpmChanges) {
        QJsonObject o;
        o["time"] = static_cast<qint64>(bpm.time.timestamp);
        o["position"] = bpm.time.position;
        o["beatPosition"] = bpm.time.beatPosition;
        o["bpm"] = bpm.bpm;
        o["scroll"] = bpm.scroll;
        bpmJson.append(o);
    }
    obj["bpmChanges"] = bpmJson;
    obj["gameVersion"] = static_cast<qint64>(gameVersion);
    return obj;
}

auto
charts::ChartData::getTimingWindows() const -> QVariantList
{
    const auto hash = getTimingWindowsHash();
    QVariantList result;

    auto appendIf = [&](gameplay::Judgement j, const QString& name) {
        if (!hash.contains(j)) {
            return;
        }
        const auto p = hash.value(j);
        const qint64 early = p.first < 0 ? -p.first : p.first;
        const qint64 late = p.second;
        QVariantMap m;
        m[QStringLiteral("judgement")] = name;
        m[QStringLiteral("earlyNs")] =
          QVariant::fromValue(static_cast<qint64>(early));
        m[QStringLiteral("lateNs")] =
          QVariant::fromValue(static_cast<qint64>(late));
        result.append(m);
    };

    appendIf(gameplay::Judgement::EmptyPoor, QString::fromLatin1("EmptyPoor"));
    appendIf(gameplay::Judgement::Bad, QString::fromLatin1("Bad"));
    appendIf(gameplay::Judgement::Good, QString::fromLatin1("Good"));
    appendIf(gameplay::Judgement::Great, QString::fromLatin1("Great"));
    appendIf(gameplay::Judgement::Perfect, QString::fromLatin1("Perfect"));

    return result;
}

auto
charts::ChartData::getTimingWindowsHash() const
  -> QHash<gameplay::Judgement, QPair<qint64, qint64>>
{
    QHash<gameplay::Judgement, QPair<qint64, qint64>> ret;
    static constexpr qint64 kMs = 1'000'000LL;

    if (keymode == Keymode::K9) {
        const auto window = [&](gameplay::Judgement j, qint64 us) {
            ret.insert(j, { -us * 1000, us * 1000 });
        };
        ret.insert(gameplay::Judgement::EmptyPoor, { -500 * kMs, 175 * kMs });
        window(gameplay::Judgement::Bad, 183000);
        window(
          gameplay::Judgement::Good,
          static_cast<qint64>(std::clamp(1170.0 * rank, 20000.0, 183000.0)));
        window(
          gameplay::Judgement::Great,
          static_cast<qint64>(std::clamp(500.0 * rank, 20000.0, 183000.0)));
        window(gameplay::Judgement::Perfect, 20000);
        return ret;
    }

    constexpr auto perfectMsBase = std::array{ 8.0, 15.0, 18.0, 21.0 };
    constexpr auto greatMsBase = std::array{ 24.0, 30.0, 40.0, 60.0 };
    constexpr auto goodMsBase = std::array{ 40.0, 60.0, 100.0, 120.0 };

    auto r = rank;
    auto interp = [](double a, double b, double t) { return a + (b - a) * t; };

    auto perfectMs = 0.0;
    auto greatMs = 0.0;
    auto goodMs = 0.0;

    if (r <= 0.0) {
        perfectMs = 0.0;
        greatMs = 0.0;
        goodMs = 0.0;
    } else if (r <= 25.0) {
        auto t = (r - 0.0) / 25.0;
        perfectMs = interp(0.0, perfectMsBase[0], t);
        greatMs = interp(0.0, greatMsBase[0], t);
        goodMs = interp(0.0, goodMsBase[0], t);
    } else if (r <= 50.0) {
        auto t = (r - 25.0) / 25.0;
        perfectMs = interp(perfectMsBase[0], perfectMsBase[1], t);
        greatMs = interp(greatMsBase[0], greatMsBase[1], t);
        goodMs = interp(goodMsBase[0], goodMsBase[1], t);
    } else if (r <= 75.0) {
        auto t = (r - 50.0) / 25.0;
        perfectMs = interp(perfectMsBase[1], perfectMsBase[2], t);
        greatMs = interp(greatMsBase[1], greatMsBase[2], t);
        goodMs = interp(goodMsBase[1], goodMsBase[2], t);
    } else if (r <= 100.0) {
        auto t = (r - 75.0) / 25.0;
        perfectMs = interp(perfectMsBase[2], perfectMsBase[3], t);
        greatMs = interp(greatMsBase[2], greatMsBase[3], t);
        goodMs = interp(goodMsBase[2], goodMsBase[3], t);
    } else {
        auto scale = r / 100.0;
        perfectMs = perfectMsBase[3] * scale;
        greatMs = greatMsBase[3] * scale;
        goodMs = goodMsBase[3] * scale;
    }

    constexpr double badMsBase = 200.0;
    constexpr double emptyPoorEarlyMs = 1000.0;

    auto effectiveBadMs = badMsBase;
    if (goodMs > effectiveBadMs) {
        effectiveBadMs = goodMs;
    }
    auto effectiveEmptyPoorEarlyMs = emptyPoorEarlyMs;
    if (effectiveBadMs > effectiveEmptyPoorEarlyMs) {
        effectiveEmptyPoorEarlyMs = effectiveBadMs;
    }

    // EmptyPoor: open(-effectiveEmptyPoorEarlyMs, 0ms) -> store as {-earlyNs,
    // 0}
    ret.insert(gameplay::Judgement::EmptyPoor,
               { -static_cast<qint64>(effectiveEmptyPoorEarlyMs * kMs),
                 static_cast<qint64>(0) });

    // Bad
    ret.insert(gameplay::Judgement::Bad,
               { -static_cast<qint64>(effectiveBadMs * kMs),
                 static_cast<qint64>(effectiveBadMs * kMs) });

    // Good
    ret.insert(gameplay::Judgement::Good,
               { -static_cast<qint64>(goodMs * kMs),
                 static_cast<qint64>(goodMs * kMs) });

    // Great
    ret.insert(gameplay::Judgement::Great,
               { -static_cast<qint64>(greatMs * kMs),
                 static_cast<qint64>(greatMs * kMs) });

    // Perfect
    ret.insert(gameplay::Judgement::Perfect,
               { -static_cast<qint64>(perfectMs * kMs),
                 static_cast<qint64>(perfectMs * kMs) });

    return ret;
}
