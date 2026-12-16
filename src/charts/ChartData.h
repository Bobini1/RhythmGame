//
// Created by bobini on 14.08.23.
//

#ifndef RHYTHMGAME_CHARTDATA_H
#define RHYTHMGAME_CHARTDATA_H

#include <QQmlEngine>
#include <QJsonObject>
#include <QByteArray>
#include "db/SqliteCppDb.h"
#include "gameplay/Judgement.h"
#include <QHash>
#include <QPair>
#include "BmsNotes.h"
namespace charts {

/**
 * @brief Metadata and basic stats of a chart.
 * @details When loading a chart, the ChartData might be different than what was
 * cached in the database, because the chart file might have changed or it
 * contained [#RANDOM](https://hitkey.nekokan.dyndns.info/cmds.htm#RANDOM),
 * which generates a different chart each time the chart is parsed.
 * In the latter case you can use the randomSequence property to recreate the
 * same chart.
 */
class ChartData : public QObject
{
    Q_OBJECT

  public:
    /**
     * @details The keymode of the chart, i.e. how many keys/columns it has.
     * If the DP option "Battle" is enabled, an SP chart will have 14 keys
     * regardless, so pay attention to that.
     */
    enum class Keymode
    {
        K5 = 5,
        K7 = 7,
        K10 = 10,
        K9 = 9,
        K14 = 14
    };
    Q_ENUM(Keymode)

    enum class HistogramNoteType
    {
        Normal,
        Scratch,
        LongNote,
        BssNote,
        Landmine,
        Invisible
    };
    Q_ENUM(HistogramNoteType)

  private:
    /** @brief The title of the chart. */
    Q_PROPERTY(QString title READ getTitle CONSTANT)
    /** @brief The artist of the chart. */
    Q_PROPERTY(QString artist READ getArtist CONSTANT)
    /** @brief The subtitle of the chart. */
    Q_PROPERTY(QString subtitle READ getSubtitle CONSTANT)
    /** @brief The subartist of the chart. */
    Q_PROPERTY(QString subartist READ getSubartist CONSTANT)
    /** @brief The genre of the chart. */
    Q_PROPERTY(QString genre READ getGenre CONSTANT)
    /** @brief The path to the chart's stagefile. */
    Q_PROPERTY(QString stageFile READ getStageFile CONSTANT)
    /** @brief The path to the chart's banner. */
    Q_PROPERTY(QString banner READ getBanner CONSTANT)
    /** @brief The path to the chart's backbmp. */
    Q_PROPERTY(QString backBmp READ getBackBmp CONSTANT)
    /** @brief A directly usable Image source for the chart's stagefile. */
    Q_PROPERTY(QString stageFileSource READ getStageFileSource CONSTANT)
    /** @brief A directly usable Image source for the chart's banner. */
    Q_PROPERTY(QString bannerSource READ getBannerSource CONSTANT)
    /** @brief A directly usable Image source for the chart's backbmp. */
    Q_PROPERTY(QString backBmpSource READ getBackBmpSource CONSTANT)
    /**
     * @brief The rank of the chart, converted to defexrank format.
     * @details Determines the timing windows for judgements. 25=veryhard,
     * 50=hard, 75=normal, 100=easy, like in lr2oraja. Interpolated linearly.
     * @see https://hitkey.nekokan.dyndns.info/cmds.htm#RANK
     * @see https://hitkey.nekokan.dyndns.info/cmds.htm#DEFEXRANK
     * @see
     * gameplay::rules::lr2_timing_windows::Lr2TimingWindows::getTimingWindows()
     */
    Q_PROPERTY(double rank READ getRank CONSTANT)
    /**
     * @brief The total value of the chart.
     * @details RhythmGame's gauges use the same total value system as LR2.
     * @see https://iidx.org/misc/iidx_lr2_beatoraja_diff#gauge-types
     */
    Q_PROPERTY(double total READ getTotal CONSTANT)
    /**
     * @brief The play level of the chart.
     * @details This is purely visual. How you display it is up to you.
     * @see https://hitkey.nekokan.dyndns.info/cmds.htm#PLAYLEVEL
     */
    Q_PROPERTY(int playLevel READ getPlayLevel CONSTANT)
    /**
     * @brief The difficulty of the chart.
     * @details This is purely visual. How you display it is up to you.
     * @see https://hitkey.nekokan.dyndns.info/cmds.htm#DIFFICULTY
     */
    Q_PROPERTY(int difficulty READ getDifficulty CONSTANT)
    /**
     * @brief The number of normal notes in the chart.
     * @details Normal means not long notes, not mines, not invisible notes, not
     * scratches
     */
    Q_PROPERTY(int normalNoteCount READ getNormalNoteCount CONSTANT)
    /**
     * @brief The number of scratch notes in the chart.
     * @details Scratch notes are normal notes on scratch columns.
     */
    Q_PROPERTY(int scratchCount READ getScratchCount CONSTANT)
    /**
     * @brief The number of long notes in the chart excluding BSS (scratch lns).
     * @details A long note consists of an LN start and LN end. Such a pair
     * counts as one long note.
     */
    Q_PROPERTY(int lnCount READ getLnCount CONSTANT)
    /**
     * @brief The number of BSS (scratch long notes) in the chart.
     * @details A BSS consists of an ln start and ln end. Such a pair
     * counts as one BSS.
     */
    Q_PROPERTY(int bssCount READ getBssCount CONSTANT)
    /**
     * @brief The number of mines (landmines) in the chart.
     */
    Q_PROPERTY(int mineCount READ getMineCount CONSTANT)
    /**
     * @brief The length of the chart in nanoseconds.
     * @details This property indicates the total duration of the chart from
     * start to finish, measured in nanoseconds.
     * @note This is based on the timestamp of the last visible note.
     */
    Q_PROPERTY(int64_t length READ getLength CONSTANT)
    /**
     * @brief The path to the chart file.
     * @details This is an absolute path.
     */
    Q_PROPERTY(QString path READ getPath CONSTANT)
    /**
     * @brief The parent directory of the directory containing the chart file.
     * @details This is an absolute path.
     */
    Q_PROPERTY(QString directory READ getDirectory CONSTANT)
    /**
     * @brief The directory containing the chart file.
     * @details This is an absolute path.
     */
    Q_PROPERTY(QString chartDirectory READ getChartDirectory CONSTANT)
    /**
     * @brief The SHA-256 hash of the chart file, in hexadecimal upper-case
     * format.
     * @details This can be used to uniquely identify a chart file.
     */
    Q_PROPERTY(QString sha256 READ getSha256 CONSTANT)
    /**
     * @brief The MD5 hash of the chart file, in hexadecimal upper-case format.
     * @details This can be used to uniquely identify a chart file.
     */
    Q_PROPERTY(QString md5 READ getMd5 CONSTANT)
    /**
     * @brief Whether the chart uses
     * [#RANDOM](https://hitkey.nekokan.dyndns.info/cmds.htm#RANDOM).
     * @details If true, the randomSequence property can be used to recreate
     * the same chart.
     */
    Q_PROPERTY(bool isRandom READ getIsRandom CONSTANT)
    /**
     * @brief The random sequence used for parsing the chart.
     * @details If the chart uses
     * [#RANDOM](https://hitkey.nekokan.dyndns.info/cmds.htm#RANDOM),
     * this property provides the sequence of random values used to determine
     * the contents of the chart. If the chart does not use randomization,
     * this list will be empty.
     */
    Q_PROPERTY(QList<qint64> randomSequence READ getRandomSequence CONSTANT)
    /**
     * @brief The keymode of the chart, i.e. how many keys/columns it has.
     * If the DP option "Battle" is enabled, an SP chart will have 14 keys
     * regardless, so pay attention to that.
     * @see Keymode
     */
    Q_PROPERTY(Keymode keymode READ getKeymode CONSTANT)
    /**
     * @brief The initial BPM of the chart.
     * @details This is the BPM at the start of the chart, before any BPM
     * changes.
     */
    Q_PROPERTY(double initialBpm READ getInitialBpm CONSTANT)
    /**
     * @brief The maximum BPM of the chart.
     */
    Q_PROPERTY(double maxBpm READ getMaxBpm CONSTANT)
    /**
     * @brief The minimum BPM of the chart.
     */
    Q_PROPERTY(double minBpm READ getMinBpm CONSTANT)
    /**
     * @brief The main BPM of the chart.
     * @details The main BPM is the BPM that is active for the longest time
     * during the chart.
     */
    Q_PROPERTY(double mainBpm READ getMainBpm CONSTANT)
    /**
     * @brief The average BPM of the chart.
     * @details The average BPM is the time-weighted average BPM of the chart.
     */
    Q_PROPERTY(double avgBpm READ getAvgBpm CONSTANT)
    /**
     * @brief The peak density of the chart.
     * @details The maximum note density within any time window.
     */
    Q_PROPERTY(double peakDensity READ getPeakDensity CONSTANT)
    /**
     * @brief The average density of the chart.
     * @details The average note density throughout the chart.
     */
    Q_PROPERTY(double avgDensity READ getAvgDensity CONSTANT)
    /**
     * @brief The ending density of the chart.
     * @details The note density at the end of the chart.
     */
    Q_PROPERTY(double endDensity READ getEndDensity CONSTANT)
    /**
     * @brief The histogram data representing the distribution of notes,
     * grouped by note type.
     * @details Each sublist represents a different note type.
     * @see HistogramNoteType
     */
    Q_PROPERTY(
      QList<QList<qint64>> histogramData READ getHistogramData CONSTANT)
    /**
     * @brief The list of BPM changes in the chart.
     */
    Q_PROPERTY(QList<BpmChange> bpmChanges READ getBpmChanges CONSTANT)
    /**
     * @brief The game version where the chart was parsed.
     */
    Q_PROPERTY(quint64 gameVersion READ getGameVersion CONSTANT)
    /**
     * @brief The timing windows for the chart based on its rank.
     * @details Returns a list of maps, each with "judgement" (string) and
     * "earlyNs"/"lateNs" (qint64) keys. The list is ordered from widest
     * window (Bad) to narrowest (Perfect). Window values are symmetric
     * half-widths in nanoseconds. Based on LR2 timing window specification.
     */
    Q_PROPERTY(QVariantList timingWindows READ getTimingWindows CONSTANT)

  public:
    auto clone(QObject* parent = nullptr) const -> std::unique_ptr<ChartData>;
    ChartData(QString initialTitle,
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
              QObject* parent = nullptr);

    [[nodiscard]] auto getTitle() const -> const QString&;
    [[nodiscard]] auto getArtist() const -> const QString&;
    [[nodiscard]] auto getSubtitle() const -> const QString&;
    [[nodiscard]] auto getSubartist() const -> const QString&;
    [[nodiscard]] auto getGenre() const -> const QString&;
    [[nodiscard]] auto getStageFile() const -> const QString&;
    [[nodiscard]] auto getBanner() const -> const QString&;
    [[nodiscard]] auto getBackBmp() const -> const QString&;
    [[nodiscard]] auto getStageFileSource() const -> QString;
    [[nodiscard]] auto getBannerSource() const -> QString;
    [[nodiscard]] auto getBackBmpSource() const -> QString;
    Q_INVOKABLE [[nodiscard]] QString assetSource(
      const QString& relativePath) const;
    [[nodiscard]] auto getNormalNoteCount() const -> int;
    [[nodiscard]] auto getScratchCount() const -> int;
    [[nodiscard]] auto getLnCount() const -> int;
    [[nodiscard]] auto getBssCount() const -> int;
    [[nodiscard]] auto getMineCount() const -> int;
    [[nodiscard]] auto getLength() const -> int64_t;
    [[nodiscard]] auto getInitialBpm() const -> double;
    [[nodiscard]] auto getMaxBpm() const -> double;
    [[nodiscard]] auto getMinBpm() const -> double;
    [[nodiscard]] auto getMainBpm() const -> double;
    [[nodiscard]] auto getAvgBpm() const -> double;
    [[nodiscard]] auto getPeakDensity() const -> double;
    [[nodiscard]] auto getAvgDensity() const -> double;
    [[nodiscard]] auto getEndDensity() const -> double;
    [[nodiscard]] auto getPath() const -> QString;
    [[nodiscard]] auto getRank() const -> double;
    [[nodiscard]] auto getTotal() const -> double;
    [[nodiscard]] auto getPlayLevel() const -> int;
    [[nodiscard]] auto getDifficulty() const -> int;
    [[nodiscard]] auto getSha256() const -> const QString&;
    [[nodiscard]] auto getMd5() const -> const QString&;
    [[nodiscard]] auto getIsRandom() const -> bool;
    [[nodiscard]] auto getRandomSequence() const -> const QList<qint64>&;
    [[nodiscard]] auto getKeymode() const -> Keymode;
    [[nodiscard]] auto getDirectory() const -> QString;
    [[nodiscard]] auto getChartDirectory() const -> QString;
    [[nodiscard]] auto getHistogramData() -> QList<QList<qint64>>&;
    [[nodiscard]] auto getBpmChanges() -> QList<BpmChange>&;
    [[nodiscard]] auto getGameVersion() const -> quint64;
    [[nodiscard]] auto getTimingWindows() const -> QVariantList;
    [[nodiscard]] auto getTimingWindowsHash() const
      -> QHash<gameplay::Judgement, QPair<qint64, qint64>>;

    struct DTO
    {
        int id{};
        std::string title;
        std::string artist;
        std::string subtitle;
        std::string subartist;
        std::string genre;
        std::string stageFile;
        std::string banner;
        std::string backBmp;
        double rank{};
        double total{};
        int playLevel{};
        int difficulty{};
        int isRandom{};
        std::string randomSequence;
        int normalNoteCount{};
        int scratchCount{};
        int lnCount{};
        int bssCount{};
        int mineCount{};
        int64_t length{};
        double initialBpm{};
        double maxBpm{};
        double minBpm{};
        double mainBpm{};
        double avgBpm{};
        double peakDensity{};
        double avgDensity{};
        double endDensity{};
        std::string path;
        int64_t directory{};
        std::string sha256;
        std::string md5;
        int keymode{};
        int64_t gameVersion{};
        std::string bpmChanges;
        std::string histogramData;
    };

    struct PreparedData
    {
        QByteArray randomSequence;
        QByteArray histogramData;
        QByteArray bpmChanges;
    };

    auto hasNotes() const -> bool;
    auto prepareSave() const -> PreparedData;
    auto save(db::SqliteCppDb& db) const -> void;
    auto save(db::SqliteCppDb& db, int64_t newDirectory) const -> void;
    void save(db::SqliteCppDb& db,
              int64_t newDirectory,
              const PreparedData& prepared) const;
    static auto load(const DTO& chartDataDto) -> std::unique_ptr<ChartData>;
    static auto loadForBrowsing(const DTO& chartDataDto)
      -> std::unique_ptr<ChartData>;
    auto toJson() const -> QJsonObject;

  private:
    QString title;
    QString artist;
    QString level;
    QString subtitle;
    QString subartist;
    QString genre;
    QString stageFile;
    QString banner;
    QString backBmp;
    QList<qint64> randomSequence;
    double rank;
    double total;
    int playLevel;
    int difficulty;
    bool isRandom;
    int normalNoteCount;
    int scratchCount;
    int lnCount;
    int bssCount;
    int mineCount;
    int64_t length;
    double initialBpm;
    double maxBpm;
    double minBpm;
    double mainBpm;
    double avgBpm;
    double peakDensity;
    double avgDensity;
    double endDensity;
    QString path;
    int catalogId = 0;
    int64_t directory;
    QString sha256;
    QString md5;
    Keymode keymode;
    quint64 gameVersion;
    // Folder listings usually only inspect the graph for the focused chart.
    void loadGraph() const;
    mutable QByteArray compressedHistogram;
    mutable QByteArray compressedBpms;
    mutable QList<QList<qint64>> histogramData;
    mutable QList<BpmChange> bpmChanges;
};

auto
isDp(ChartData::Keymode keymode) -> bool;

} // namespace charts

#endif // RHYTHMGAME_CHARTDATA_H
