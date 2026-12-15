#pragma once

#include <QObject>
#include <QAbstractListModel>
#include <QHash>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace qml::lr2 {
struct Lr2SelectScoreCountsData
{
    int play = 0;
    int clear = 0;
    int fail = 0;
    int noplay = 0;
    int assist = 0;
    int easy = 0;
    int normal = 0;
    int hard = 0;
    int exhard = 0;
    int fc = 0;
    int perfect = 0;
    int max = 0;
    int minBadPoor = 0;
};

class Lr2SelectScoreCounts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int play READ play NOTIFY changed)
    Q_PROPERTY(int clear READ clear NOTIFY changed)
    Q_PROPERTY(int fail READ fail NOTIFY changed)
    Q_PROPERTY(int noplay READ noplay NOTIFY changed)
    Q_PROPERTY(int assist READ assist NOTIFY changed)
    Q_PROPERTY(int easy READ easy NOTIFY changed)
    Q_PROPERTY(int normal READ normal NOTIFY changed)
    Q_PROPERTY(int hard READ hard NOTIFY changed)
    Q_PROPERTY(int exhard READ exhard NOTIFY changed)
    Q_PROPERTY(int fc READ fc NOTIFY changed)
    Q_PROPERTY(int perfect READ perfect NOTIFY changed)
    Q_PROPERTY(int max READ max NOTIFY changed)
    Q_PROPERTY(int minBadPoor READ minBadPoor NOTIFY changed)

  public:
    explicit Lr2SelectScoreCounts(QObject* parent = nullptr);

    int play() const;
    int clear() const;
    int fail() const;
    int noplay() const;
    int assist() const;
    int easy() const;
    int normal() const;
    int hard() const;
    int exhard() const;
    int fc() const;
    int perfect() const;
    int max() const;
    int minBadPoor() const;

    bool hasValues() const;
    bool setValues(const Lr2SelectScoreCountsData& values);
    void clearValues();

  signals:
    void changed();

  private:
    int playValue = 0;
    int clearValue = 0;
    int failValue = 0;
    int noplayValue = 0;
    int assistValue = 0;
    int easyValue = 0;
    int normalValue = 0;
    int hardValue = 0;
    int exhardValue = 0;
    int fcValue = 0;
    int perfectValue = 0;
    int maxValue = 0;
    int minBadPoorValue = 0;
};

struct Lr2SelectScoreStatsData
{
    bool valid = false;
    int pg = 0;
    int gr = 0;
    int gd = 0;
    int bd = 0;
    int poor = 0;
    int miss = 0;
    int pr = 0;
    int totalJudgements = 1;
    int comboBreak = 0;
    int badPoor = 0;
    int maxCombo = 0;
    double score = 0.0;
    double exscore = 0.0;
    double maxPoints = 0.0;
    QVariant early{};
    QVariant late{};
    int totalEarly = 0;
    int totalLate = 0;

    bool operator==(const Lr2SelectScoreStatsData& other) const;
};

class Lr2SelectScoreStats : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int pg READ pg NOTIFY changed)
    Q_PROPERTY(int gr READ gr NOTIFY changed)
    Q_PROPERTY(int gd READ gd NOTIFY changed)
    Q_PROPERTY(int bd READ bd NOTIFY changed)
    Q_PROPERTY(int poor READ poor NOTIFY changed)
    Q_PROPERTY(int miss READ miss NOTIFY changed)
    Q_PROPERTY(int pr READ pr NOTIFY changed)
    Q_PROPERTY(int totalJudgements READ totalJudgements NOTIFY changed)
    Q_PROPERTY(int comboBreak READ comboBreak NOTIFY changed)
    Q_PROPERTY(int badPoor READ badPoor NOTIFY changed)
    Q_PROPERTY(int maxCombo READ maxCombo NOTIFY changed)
    Q_PROPERTY(double score READ score NOTIFY changed)
    Q_PROPERTY(double exscore READ exscore NOTIFY changed)
    Q_PROPERTY(double maxPoints READ maxPoints NOTIFY changed)
    Q_PROPERTY(QVariant early READ early NOTIFY changed)
    Q_PROPERTY(QVariant late READ late NOTIFY changed)
    Q_PROPERTY(int totalEarly READ totalEarly NOTIFY changed)
    Q_PROPERTY(int totalLate READ totalLate NOTIFY changed)

  public:
    explicit Lr2SelectScoreStats(QObject* parent = nullptr);

    bool hasValues() const;
    int pg() const;
    int gr() const;
    int gd() const;
    int bd() const;
    int poor() const;
    int miss() const;
    int pr() const;
    int totalJudgements() const;
    int comboBreak() const;
    int badPoor() const;
    int maxCombo() const;
    double score() const;
    double exscore() const;
    double maxPoints() const;
    QVariant early() const;
    QVariant late() const;
    int totalEarly() const;
    int totalLate() const;

    const Lr2SelectScoreStatsData& values() const;
    bool setValues(const Lr2SelectScoreStatsData& value);
    void clearValues();

  signals:
    void changed();

  private:
    Lr2SelectScoreStatsData currentValues;
};

struct Lr2SelectScoreSummaryData
{
    QVariant bestScore;
    Lr2SelectScoreStatsData bestStats;
    Lr2SelectScoreCountsData counts;
    QString clearType = QStringLiteral("NOPLAY");
    int lamp = 0;
    int rank = 0;
    double scoreRate = 0.0;
    QVariantList optionIds;
};

struct Lr2SelectScoreSummaryCacheKey
{
    QString identifier;
    int scoreGeneration = 0;

    bool operator==(const Lr2SelectScoreSummaryCacheKey& other) const
    {
        return identifier == other.identifier &&
               scoreGeneration == other.scoreGeneration;
    }
};

inline size_t
qHash(const Lr2SelectScoreSummaryCacheKey& key, size_t seed = 0)
{
    seed = ::qHash(key.identifier, seed);
    return ::qHash(key.scoreGeneration, seed);
}

class Lr2SelectScoreSummary : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariant bestScore READ bestScore NOTIFY changed)
    Q_PROPERTY(bool hasScore READ hasScore NOTIFY changed)
    Q_PROPERTY(QObject* bestStats READ bestStatsObject NOTIFY changed)
    Q_PROPERTY(QObject* scoreCounts READ scoreCountsObject NOTIFY changed)
    Q_PROPERTY(QString clearType READ clearType NOTIFY changed)
    Q_PROPERTY(int lamp READ lamp NOTIFY changed)
    Q_PROPERTY(int rank READ rank NOTIFY changed)
    Q_PROPERTY(double scoreRate READ scoreRate NOTIFY changed)
    Q_PROPERTY(QVariant optionIds READ optionIds NOTIFY changed)

  public:
    explicit Lr2SelectScoreSummary(QObject* parent = nullptr);

    QVariant bestScore() const;
    bool hasScore() const;
    QObject* bestStatsObject() const;
    Lr2SelectScoreStats* bestStatsStats() const;
    QObject* scoreCountsObject() const;
    Lr2SelectScoreCounts* scoreCounts() const;
    QString clearType() const;
    int lamp() const;
    int rank() const;
    double scoreRate() const;
    QVariant optionIds() const;

    bool setValues(const Lr2SelectScoreSummaryData& values);
    void clearValues();

  signals:
    void changed();

  private:
    QVariant bestScoreValue;
    Lr2SelectScoreStats currentBestStats;
    Lr2SelectScoreCounts currentScoreCounts;
    QString clearTypeValue = QStringLiteral("NOPLAY");
    int lampValue = 0;
    int rankValue = 0;
    double scoreRateValue = 0.0;
    QVariantList currentOptionIds;
};

class Lr2SelectDifficultyModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

  public:
    enum Role
    {
        DifficultyRole = Qt::UserRole + 1,
        CountRole,
        PlayLevelRole,
        LampRole,
    };
    Q_ENUM(Role)

    explicit Lr2SelectDifficultyModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE int countForDifficulty(int difficulty) const;
    Q_INVOKABLE int playLevelForDifficulty(int difficulty) const;
    Q_INVOKABLE int lampForDifficulty(int difficulty) const;
    Q_INVOKABLE QVariantList optionIdsForKeymode(int keymode,
                                                 bool includeLamps) const;

    bool setRows(const QVariantList& counts,
                 const QVariantList& levels,
                 const QVariantList& lamps,
                 int selectedDifficulty = 0,
                 int selectedLamp = 0);

  private:
    struct Row
    {
        int difficulty = 0;
        int count = 0;
        int playLevel = 0;
        int lamp = 0;

        bool operator==(const Row& other) const;
    };

    bool setRows(QList<Row> nextRows);
    const Row* rowForDifficulty(int difficulty) const;
    static QList<Row> rowsFromValues(const QVariantList& counts,
                                     const QVariantList& levels,
                                     const QVariantList& lamps,
                                     int selectedDifficulty,
                                     int selectedLamp);
    QList<Row> currentRows;
};

class Lr2SelectDetailState : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int scoreGeneration READ scoreGeneration WRITE setScoreGeneration
                 NOTIFY scoreGenerationChanged)
    Q_PROPERTY(int listGeneration READ listGeneration WRITE setListGeneration
                 NOTIFY listGenerationChanged)
    Q_PROPERTY(QVariant item READ item WRITE setItem NOTIFY itemChanged)
    Q_PROPERTY(QVariant chartData READ chartData WRITE setChartData NOTIFY
                 chartDataChanged)
    Q_PROPERTY(QObject* summary READ summaryObject CONSTANT)
    Q_PROPERTY(QObject* bestStats READ bestStatsObject NOTIFY bestStatsChanged)
    Q_PROPERTY(QObject* scoreCounts READ scoreCountsObject CONSTANT)
    Q_PROPERTY(QVariant scoreOptionIds READ scoreOptionIds WRITE
                 setScoreOptionIds NOTIFY scoreOptionIdsChanged)
    Q_PROPERTY(qml::lr2::Lr2SelectDifficultyModel* difficultyModel READ
                 difficultyModel CONSTANT)
    Q_PROPERTY(int selectedItemRevision READ selectedItemRevision NOTIFY
                 selectedItemRevisionChanged)
    Q_PROPERTY(int selectedChartRevision READ selectedChartRevision NOTIFY
                 selectedChartRevisionChanged)
    Q_PROPERTY(int selectedScoreRevision READ selectedScoreRevision NOTIFY
                 selectedScoreRevisionChanged)
    Q_PROPERTY(int selectedDifficultyRevision READ selectedDifficultyRevision
                 NOTIFY selectedDifficultyRevisionChanged)

  public:
    explicit Lr2SelectDetailState(QObject* parent = nullptr);

    int scoreGeneration() const;
    void setScoreGeneration(int value);

    int listGeneration() const;
    void setListGeneration(int value);

    QVariant item() const;
    void setItem(const QVariant& value);

    QVariant chartData() const;
    void setChartData(const QVariant& value);

    QObject* summaryObject() const;
    Lr2SelectScoreSummary* summary() const;

    QObject* bestStatsObject() const;

    QObject* scoreCountsObject() const;
    Lr2SelectScoreCounts* scoreCounts() const;

    QVariant scoreOptionIds() const;
    void setScoreOptionIds(const QVariant& value);

    Lr2SelectDifficultyModel* difficultyModel();
    int selectedItemRevision() const;
    int selectedChartRevision() const;
    int selectedScoreRevision() const;
    int selectedDifficultyRevision() const;

    Q_INVOKABLE bool selectedIdentityMatches(
      const QString& itemKey,
      const QString& targetItemKey,
      bool rankingMode,
      int scoreGeneration,
      int listGeneration,
      bool useBeatorajaSemantics,
      bool buildScoreOptionIds,
      bool difficultyStateUsed,
      bool difficultyLampStateUsed) const;
    Q_INVOKABLE bool refreshSelectedFromVariantIdentityForIdentifier(
      const QString& itemKey,
      const QString& targetItemKey,
      bool rankingMode,
      int scoreGeneration,
      int listGeneration,
      const QVariant& item,
      const QVariant& chartData,
      const QVariantList& scoreList,
      const QString& scoreIdentifier,
      int selectedDifficulty,
      const QVariantList& difficultyCounts,
      const QVariantList& difficultyLevels,
      const QVariantList& difficultyLamps,
      bool useBeatorajaSemantics,
      bool buildScoreOptionIds,
      bool difficultyStateUsed,
      bool difficultyLampStateUsed);
    Q_INVOKABLE QObject* cachedScoreSummaryForIdentifier(
      const QString& identifier,
      int scoreGeneration,
      const QVariantList& scoreList,
      bool useBeatorajaSemantics,
      bool buildScoreOptionIds);
    Q_INVOKABLE bool hasCachedScoreSummaryForIdentifier(
      const QString& identifier,
      int scoreGeneration,
      bool useBeatorajaSemantics,
      bool buildScoreOptionIds);
    Q_INVOKABLE bool resolvesSelectedNumberValue(int num) const;
    Q_INVOKABLE QVariant resolvedSelectedNumberValue(int num) const;
    Q_INVOKABLE int selectedNumberValue(int num) const;
    Q_INVOKABLE double selectedBarGraphValue(int type) const;
    Q_INVOKABLE void clearScoreSummaryCache();
    Q_INVOKABLE void clear();

  signals:
    void scoreGenerationChanged();
    void listGenerationChanged();
    void itemChanged();
    void chartDataChanged();
    void summaryChanged();
    void bestStatsChanged();
    void scoreCountsChanged();
    void scoreOptionIdsChanged();
    void selectedItemRevisionChanged();
    void selectedChartRevisionChanged();
    void selectedScoreRevisionChanged();
    void selectedDifficultyRevisionChanged();

  private:
    bool selectedRefreshMatches(const QString& itemKey,
                                const QString& targetItemKey,
                                bool rankingMode,
                                int scoreGeneration,
                                int listGeneration,
                                bool useBeatorajaSemantics,
                                bool buildScoreOptionIds,
                                bool difficultyStateUsed,
                                bool difficultyLampStateUsed) const;
    void rememberSelectedIdentity(const QString& itemKey,
                                  const QString& targetItemKey,
                                  bool rankingMode,
                                  bool difficultyStateUsed,
                                  bool difficultyLampStateUsed);
    void clearSelectedIdentity();
    bool applyRefreshData(int scoreGeneration,
                          int listGeneration,
                          const QVariant& item,
                          const QVariant& chartData,
                          bool useBeatorajaSemantics,
                          bool buildScoreOptionIds,
                          const Lr2SelectScoreSummaryData& scoreSummary,
                          bool& itemDidChange,
                          bool& chartDidChange,
                          bool& scoreDidChange);
    const Lr2SelectScoreSummaryData& cachedScoreSummaryData(
      const Lr2SelectScoreSummaryCacheKey& cacheKey,
      const QVariantList& scoreList,
      bool useBeatorajaSemantics,
      bool buildScoreOptionIds);
    void ensureScoreSummaryCacheSemantics(bool useBeatorajaSemantics,
                                          bool buildScoreOptionIds);
    void advanceSelectedRevisions(bool itemDidChange,
                                  bool chartDidChange,
                                  bool scoreDidChange,
                                  bool difficultyDidChange);

    int scoreGenerationValue = -1;
    int listGenerationValue = -1;
    bool currentUseBeatorajaSemantics = false;
    bool currentBuildScoreOptionIds = true;
    bool selectedIdentityValid = false;
    QString selectedItemKey;
    QString selectedTargetItemKey;
    bool selectedRankingMode = false;
    bool selectedDifficultyStateUsed = true;
    bool selectedDifficultyLampStateUsed = true;
    QVariant itemValue;
    QVariant chartDataValue;
    Lr2SelectScoreSummary summaryValue;
    QVariant currentScoreOptionIds;
    Lr2SelectDifficultyModel difficultyModelValue;
    int selectedItemRevisionValue = 0;
    int selectedChartRevisionValue = 0;
    int selectedScoreRevisionValue = 0;
    int selectedDifficultyRevisionValue = 0;
    struct CachedScoreSummary
    {
        Lr2SelectScoreSummaryData data;
        Lr2SelectScoreSummary* object = nullptr;
    };
    QHash<Lr2SelectScoreSummaryCacheKey, CachedScoreSummary> scoreSummaryCache;
    bool scoreSummaryCacheSemanticsInitialized = false;
    bool scoreSummaryCacheUseBeatorajaSemantics = false;
    bool scoreSummaryCacheBuildScoreOptionIds = true;
};
} // namespace qml::lr2

Q_DECLARE_METATYPE(qml::lr2::Lr2SelectScoreCounts*)
Q_DECLARE_METATYPE(qml::lr2::Lr2SelectScoreStats*)
Q_DECLARE_METATYPE(qml::lr2::Lr2SelectScoreSummary*)
