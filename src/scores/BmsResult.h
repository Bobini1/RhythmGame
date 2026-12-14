//
// Created by bobini on 27.09.23.
//

#ifndef RHYTHMGAME_BMSRESULT_H
#define RHYTHMGAME_BMSRESULT_H

#include "charts/ChartData.h"

#include <magic_enum/magic_enum.hpp>
#include "gameplay/Judgement.h"
#include "db/SqliteCppDb.h"
#include "profiles/Vars.h"
#include "support/Version.h"

#include <QObject>
#include <QJsonObject>
namespace scores {
/**
 * @brief The aggregated info about a score.
 */
class BmsResult final : public QObject
{
    Q_OBJECT

    /**
     * @brief The maximum possible points achievable in the score.
     */
    Q_PROPERTY(double maxPoints READ getMaxPoints NOTIFY changed)
    /**
     * @brief The maximum number of possible hits (normal notes + long notes)
     * in the chart.
     */
    Q_PROPERTY(int maxHits READ getMaxHits NOTIFY changed)
    /**
     * @brief The number of normal notes in the chart.
     * @details Normal means not long notes, not mines, not invisible notes, not
     * scratches
     */
    Q_PROPERTY(int normalNoteCount READ getNormalNoteCount NOTIFY changed)
    /**
     * @brief The number of scratch notes in the chart.
     * @details Scratch notes are normal notes on scratch columns.
     */
    Q_PROPERTY(int scratchCount READ getScratchCount NOTIFY changed)
    /**
     * @brief The number of long notes in the chart excluding BSS (scratch lns).
     * @details A long note consists of an LN start and LN end. Such a pair
     * counts as one long note.
     */
    Q_PROPERTY(int lnCount READ getLnCount NOTIFY changed)
    /**
     * @brief The number of BSS (scratch long notes) in the chart.
     * @details A BSS consists of an ln start and ln end. Such a pair
     * counts as one BSS.
     */
    Q_PROPERTY(int bssCount READ getBssCount NOTIFY changed)
    /**
     * @brief The number of mines (landmines) in the chart.
     */
    Q_PROPERTY(int mineCount READ getMineCount NOTIFY changed)
    /**
     * @brief The points achieved in the score.
     */
    Q_PROPERTY(double points READ getPoints NOTIFY changed)
    /**
     * @brief The best combo achieved in the score.
     */
    Q_PROPERTY(int maxCombo READ getMaxCombo NOTIFY changed)
    /**
     * @brief The counts of each judgement type achieved in the score.
     * @details The order is defined in the gameplay::Judgement enum.
     * @see gameplay::Judgement
     */
    Q_PROPERTY(
      QList<int> judgementCounts READ getJudgementCounts NOTIFY changed)
    /**
     * @brief The number of mines hit in the score.
     */
    Q_PROPERTY(int mineHits READ getMineHits NOTIFY changed)
    /**
     * @brief The clear type achieved in the score.
     * @details This property indicates the type of clear achieved in the
     * score, such as "HARD", "EXHARD", "FC", "FAILED", etc.
     * For charts played with course gauges, it will always be "NOPLAY".
     */
    Q_PROPERTY(QString clearType READ getClearType NOTIFY changed)
    /**
     * @brief The random sequence used for parsing the chart.
     * @details If the chart uses
     * [#RANDOM](https://hitkey.nekokan.dyndns.info/cmds.htm#RANDOM),
     * this property provides the sequence of random values used to determine
     * the contents of the chart. If the chart does not use randomization,
     * this list will be empty.
     */
    Q_PROPERTY(
      QList<qint64> randomSequence READ getRandomSequence NOTIFY changed)
    /**
     * @brief The timestamp when the score was achieved, in Unix time.
     * @details This property records the time when the score was created,
     * represented as the number of seconds since January 1, 1970 (the Unix
     * epoch).
     */
    Q_PROPERTY(int64_t unixTimestamp READ getUnixTimestamp NOTIFY changed)
    /**
     * @brief The length of the chart in nanoseconds.
     * @details This property indicates the total duration of the chart from
     * start to finish, measured in nanoseconds.
     * @note This is based on the timestamp of the last visible note.
     */
    Q_PROPERTY(int64_t length READ getLength NOTIFY changed)
    /**
     * @brief The unique identifier for the score.
     * @details This GUID is generated when the gameplay::BmsLiveScore instance
     * is created and can be used to uniquely identify the score instance.
     */
    Q_PROPERTY(QString guid READ getGuid CONSTANT)
    /**
     * @brief The SHA-256 hash of the chart file, in hexadecimal upper-case
     * format.
     * @details This can be used to uniquely identify a chart file.
     */
    Q_PROPERTY(QString sha256 READ getSha256 NOTIFY changed)
    /**
     * @brief The MD5 hash of the chart file, in hexadecimal upper-case format.
     * @details This can be used to uniquely identify a chart file.
     */
    Q_PROPERTY(QString md5 READ getMd5 NOTIFY changed)
    /**
     * @brief The random seed used for note order shuffling.
     * @details This seed is used to initialize the mt19937 random number
     * generator for shuffling notes according to the selected note order
     * algorithm.
     * @note This seed is *not* used for #RANDOM parsing. Use randomSequence
     * for that.
     * @see profiles::NoteOrderAlgorithm
     * @see noteOrderAlgorithm
     */
    Q_PROPERTY(uint64_t randomSeed READ getRandomSeed NOTIFY changed)
    /**
     * @brief The note order algorithm used for the chart.
     * @details This property indicates the algorithm used to modify the
     * arrangement of notes in the chart.
     * @see profiles::note_order_algorithm::NoteOrderAlgorithm
     */
    Q_PROPERTY(profiles::NoteOrderAlgorithm noteOrderAlgorithm READ
                 getNoteOrderAlgorithm NOTIFY changed)
    /**
     * @brief The note order algorithm used for player 2 side in DP charts.
     * @see noteOrderAlgorithm
     */
    Q_PROPERTY(profiles::NoteOrderAlgorithm noteOrderAlgorithmP2 READ
                 getNoteOrderAlgorithmP2 NOTIFY changed)
    /**
     * @brief The DP options used for the score.
     * @details This property indicates the DP options that were active during
     * gameplay.
     * @see profiles::DpOptions
     */
    Q_PROPERTY(profiles::DpOptions dpOptions READ getDpOptions NOTIFY changed)
    /**
     * @brief The keymode of the chart.
     * @details Can be different from the keymode of chartData when
     * profiles::dp_options::DpOptions is battle.
     * @note This is the property used to determine which gampley screen to
     * load.
     */
    Q_PROPERTY(
      charts::ChartData::Keymode keymode READ getKeymode NOTIFY changed)
    /**
     * @brief The permutation of columns that resulted from
     * NoteOrderAlgorithm.
     * @details This is reconstructed from the saved
     * note-order settings and
     * random seed, so stored scores expose the
     * same lane layout that was known
     * during gameplay.
     */
    Q_PROPERTY(QList<int> permutation READ getPermutation NOTIFY changed)
    /**
     * @brief The game version where the score was achieved.
     *
     * @details For migrations.
     */
    Q_PROPERTY(uint64_t gameVersion READ getGameVersion NOTIFY changed)
    /**
     * @brief The owner of the score.
     * @details Local scores have an empty string as the source. For online
     * scores, this is a link to the profile this score belongs to.
     */
    Q_PROPERTY(QString owner READ getOwner NOTIFY changed)

    /** Whether the saved run has a recording, independently of whether it is
     * loaded. */
    Q_PROPERTY(bool replayAvailable READ isReplayAvailable NOTIFY changed)
    Q_PROPERTY(
      bool gaugeHistoryAvailable READ isGaugeHistoryAvailable NOTIFY changed)
    Q_PROPERTY(bool imported READ isImported NOTIFY changed)
    Q_PROPERTY(QString sourceName READ getSourceName NOTIFY changed)
    bool replayAvailable = false;
    bool gaugeHistoryAvailable = false;
    bool imported = false;
    QString sourceName = QStringLiteral("RhythmGame");

    double maxPoints;
    int maxHits;
    int normalNoteCount;
    int scratchCount;
    int lnCount;
    int bssCount;
    int mineCount;
    QString clearType;
    QList<int> judgementCounts = QList<int>(
      static_cast<qsizetype>(magic_enum::enum_count<gameplay::Judgement>()));
    QList<qint64> randomSequence;
    QString guid;
    QString sha256;
    QString md5;
    int mineHits;
    double points;
    int maxCombo;
    int64_t unixTimestamp;
    int64_t length;
    uint64_t randomSeed;
    profiles::NoteOrderAlgorithm noteOrderAlgorithm;
    profiles::NoteOrderAlgorithm noteOrderAlgorithmP2;
    profiles::DpOptions dpOptions;
    charts::ChartData::Keymode keymode;
    uint64_t gameVersion;
    QString owner;
    QList<int> permutation;

  public:
    struct DTO
    {
        double maxPoints{};
        int maxHits{};
        int normalNoteCount{};
        int scratchCount{};
        int lnCount{};
        int bssCount{};
        int mineCount{};
        std::string clearType;
        double points{};
        int maxCombo{};
        int poorCount{};
        int emptyPoorCount{};
        int badCount{};
        int goodCount{};
        int greatCount{};
        int perfectCount{};
        int mineHits{};
        std::string guid;
        std::string sha256;
        std::string md5;
        int64_t unixTimestamp{};
        int64_t length{};
        std::string randomSequence;
        int64_t randomSeed{};
        int noteOrderAlgorithm{};
        int noteOrderAlgorithmP2{};
        int dpOptions{};
        int keymode{};
        int64_t gameVersion{};
        std::string owner;
    };
    explicit BmsResult(double initialMaxPoints,
                       int initialMaxHits,
                       int initialNormalNoteCount,
                       int initialScratchCount,
                       int initialLnCount,
                       int initialBssCount,
                       int initialMineCount,
                       QString initialClearType,
                       QList<int> initialJudgementCounts,
                       int initialMineHits,
                       double initialPoints,
                       int initialMaxCombo,
                       int64_t initialUnixTimestamp,
                       int64_t initialLength,
                       QList<qint64> initialRandomSequence,
                       uint64_t initialRandomSeed,
                       profiles::NoteOrderAlgorithm initialNoteOrderAlgorithm,
                       profiles::NoteOrderAlgorithm initialNoteOrderAlgorithmP2,
                       profiles::DpOptions initialDpOptions,
                       charts::ChartData::Keymode initialKeymode,
                       QString initialGuid,
                       QString initialSha256,
                       QString initialMd5,
                       uint64_t initialGameVersion = support::currentVersion,
                       QString ownerArg = QStringLiteral(""),
                       QObject* parent = nullptr);

    auto getMaxPoints() const -> double;
    auto getMaxHits() const -> int;
    auto getNormalNoteCount() const -> int;
    auto getScratchCount() const -> int;
    auto getLnCount() const -> int;
    auto getBssCount() const -> int;
    auto getMineCount() const -> int;
    auto getPoints() const -> double;
    auto getMaxCombo() const -> int;
    auto getJudgementCounts() const -> const QList<int>&;
    auto getMineHits() const -> int;
    auto getClearType() const -> const QString&;
    auto getRandomSequence() const -> const QList<qint64>&;
    auto getUnixTimestamp() const -> int64_t;
    auto getLength() const -> int64_t;
    auto getGuid() const -> QString;
    auto getSha256() const -> QString;
    auto getMd5() const -> QString;
    auto getRandomSeed() const -> uint64_t;
    auto getNoteOrderAlgorithm() const -> profiles::NoteOrderAlgorithm;
    auto getNoteOrderAlgorithmP2() const -> profiles::NoteOrderAlgorithm;
    auto getDpOptions() const -> profiles::DpOptions;
    auto getKeymode() const -> charts::ChartData::Keymode;
    auto getPermutation() const -> const QList<int>&;
    auto getGameVersion() const -> uint64_t;
    auto getOwner() const -> const QString&;
    auto clone() const -> std::unique_ptr<BmsResult>;
    /** Updates cached metadata while keeping existing QML references valid. */
    bool updateFrom(const BmsResult& other);
    bool isReplayAvailable() const { return replayAvailable; }
    bool isGaugeHistoryAvailable() const { return gaugeHistoryAvailable; }
    bool isImported() const { return imported; }
    auto getSourceName() const -> QString { return sourceName; }
    // Set before publishing a newly constructed result to QML.
    void setStoredData(bool replay,
                       bool gauges,
                       bool fromImport,
                       QString source)
    {
        replayAvailable = replay;
        gaugeHistoryAvailable = gauges;
        imported = fromImport;
        sourceName = std::move(source);
    }

    void save(db::SqliteCppDb& db, int source = 0, int longNoteMode = 0) const;
    auto serializeRandomSequence() const -> QByteArray;
    void save(db::SqliteCppDb& db,
              const QByteArray& randomSequenceCompressed,
              int source,
              int longNoteMode) const;
    static auto load(const DTO& dto) -> std::unique_ptr<BmsResult>;
    auto toJson() const -> QJsonObject;
    static auto fromJson(const QJsonObject& obj) -> std::unique_ptr<BmsResult>;
  signals:
    void changed();
};

} // namespace scores

#endif // RHYTHMGAME_BMSRESULT_H
