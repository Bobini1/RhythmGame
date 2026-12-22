#pragma once

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QList>
#include <QThreadPool>
#include "Lr2SkinParser.h"

namespace themes::lr2 {

class Lr2SkinModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(
      QString csvPath READ csvPath WRITE setCsvPath NOTIFY csvPathChanged)
    Q_PROPERTY(QVariantMap settingValues READ settingValues WRITE
                 setSettingValues NOTIFY settingValuesChanged)
    Q_PROPERTY(QVariantList activeOptions READ activeOptions WRITE
                 setActiveOptions NOTIFY activeOptionsChanged)
    Q_PROPERTY(int startInput READ startInput NOTIFY skinMetadataChanged)
    Q_PROPERTY(int sceneTime READ sceneTime NOTIFY skinMetadataChanged)
    Q_PROPERTY(int loadStart READ loadStart NOTIFY skinMetadataChanged)
    Q_PROPERTY(int loadEnd READ loadEnd NOTIFY skinMetadataChanged)
    Q_PROPERTY(int playStart READ playStart NOTIFY skinMetadataChanged)
    Q_PROPERTY(int fadeOut READ fadeOut NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList pomyuCycles READ pomyuCycles NOTIFY skinMetadataChanged)
    Q_PROPERTY(int judgeRegions READ judgeRegions NOTIFY skinMetadataChanged)
    Q_PROPERTY(int judgeTimer READ judgeTimer NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      int noteExpansionWidth READ noteExpansionWidth NOTIFY skinMetadataChanged)
    Q_PROPERTY(int noteExpansionHeight READ noteExpansionHeight NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(int missedNoteY READ missedNoteY NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool maxJudge3 READ maxJudge3 NOTIFY skinMetadataChanged)
    Q_PROPERTY(int finishMargin READ finishMargin NOTIFY skinMetadataChanged)
    Q_PROPERTY(int skip READ skip NOTIFY skinMetadataChanged)
    Q_PROPERTY(int skinWidth READ skinWidth NOTIFY skinMetadataChanged)
    Q_PROPERTY(int skinHeight READ skinHeight NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList effectiveActiveOptions READ effectiveActiveOptions
                 NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList usedOptions READ usedOptions NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList usedElementOptions READ usedElementOptions NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList conditionOptions READ conditionOptions NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList barLampVariants READ barLampVariants NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList barLevelVariants READ barLevelVariants NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList barRows READ barRows NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList barBodyTypes READ barBodyTypes NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList barTitleTypes READ barTitleTypes NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList helpFiles READ helpFiles NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantMap mouseCursor READ mouseCursor NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool hasMouseHover READ hasMouseHover NOTIFY skinMetadataChanged)
    Q_PROPERTY(int scratchRotationSides READ scratchRotationSides NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QString transColor READ transColor NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool hasTransColor READ hasTransColor NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QString laneCoverSource READ laneCoverSource NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool reloadBanner READ reloadBanner NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool usesStageFileSource READ usesStageFileSource NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(
      bool usesBackBmpSource READ usesBackBmpSource NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      bool usesBannerSource READ usesBannerSource NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool usesSelectChartRenderer READ usesSelectChartRenderer NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(bool usesSelectDifficultySource READ usesSelectDifficultySource
                 NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool hasNowJudgeMaxGaugeVariant1 READ hasNowJudgeMaxGaugeVariant1
                 NOTIFY skinMetadataChanged)
    Q_PROPERTY(bool hasNowJudgeMaxGaugeVariant2 READ hasNowJudgeMaxGaugeVariant2
                 NOTIFY skinMetadataChanged)
    Q_PROPERTY(int barCenter READ barCenter NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      int barAvailableStart READ barAvailableStart NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      int barAvailableEnd READ barAvailableEnd NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList noteSources READ noteSources NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList mineSources READ mineSources NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList lnStartSources READ lnStartSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(
      QVariantList lnEndSources READ lnEndSources NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList lnBodySources READ lnBodySources NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList lnBodyActiveSources READ lnBodyActiveSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoNoteSources READ autoNoteSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoMineSources READ autoMineSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoLnStartSources READ autoLnStartSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoLnEndSources READ autoLnEndSources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoLnBodySources READ autoLnBodySources NOTIFY
                 skinMetadataChanged)
    Q_PROPERTY(QVariantList autoLnBodyActiveSources READ autoLnBodyActiveSources
                 NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList noteDsts READ noteDsts NOTIFY skinMetadataChanged)
    Q_PROPERTY(
      QVariantList lineSources READ lineSources NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList lineDsts READ lineDsts NOTIFY skinMetadataChanged)
    Q_PROPERTY(QVariantList gameplayPreloadSources READ gameplayPreloadSources
                 NOTIFY skinMetadataChanged)

  public:
    enum Roles
    {
        TypeRole = Qt::UserRole + 1,
        SrcRole,
        DstsRole
    };

    explicit Lr2SkinModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index,
                  int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString csvPath() const;
    void setCsvPath(const QString& path);
    QVariantMap settingValues() const;
    void setSettingValues(const QVariantMap& values);
    QVariantList activeOptions() const;
    void setActiveOptions(const QVariantList& options);
    int startInput() const;
    int sceneTime() const;
    int loadStart() const;
    int loadEnd() const;
    int playStart() const;
    int fadeOut() const;
    QVariantList pomyuCycles() const { return playOptions.pomyuCycles; }
    int judgeRegions() const { return playOptions.judgeRegions; }
    int judgeTimer() const { return playOptions.judgeTimer; }
    int noteExpansionWidth() const { return playOptions.noteExpansionWidth; }
    int noteExpansionHeight() const { return playOptions.noteExpansionHeight; }
    int missedNoteY() const { return playOptions.missedNoteY; }
    bool maxJudge3() const { return playOptions.maxJudge3; }
    int finishMargin() const;
    int skip() const;
    int skinWidth() const;
    int skinHeight() const;
    QVariantList effectiveActiveOptions() const;
    QVariantList usedOptions() const;
    QVariantList usedElementOptions() const;
    QVariantList conditionOptions() const;
    QVariantList barLampVariants() const;
    QVariantList barLevelVariants() const;
    QVariantList barRows() const;
    QVariantList barBodyTypes() const;
    QVariantList barTitleTypes() const;
    QVariantList helpFiles() const;
    QVariantMap mouseCursor() const;
    bool hasMouseHover() const;
    int scratchRotationSides() const;
    QString transColor() const;
    bool hasTransColor() const;
    QString laneCoverSource() const;
    bool reloadBanner() const;
    bool usesStageFileSource() const;
    bool usesBackBmpSource() const;
    bool usesBannerSource() const;
    bool usesSelectChartRenderer() const;
    bool usesSelectDifficultySource() const;
    bool hasNowJudgeMaxGaugeVariant1() const;
    bool hasNowJudgeMaxGaugeVariant2() const;
    int barCenter() const;
    int barAvailableStart() const;
    int barAvailableEnd() const;
    QVariantList noteSources() const;
    QVariantList mineSources() const;
    QVariantList lnStartSources() const;
    QVariantList lnEndSources() const;
    QVariantList lnBodySources() const;
    QVariantList lnBodyActiveSources() const;
    QVariantList autoNoteSources() const;
    QVariantList autoMineSources() const;
    QVariantList autoLnStartSources() const;
    QVariantList autoLnEndSources() const;
    QVariantList autoLnBodySources() const;
    QVariantList autoLnBodyActiveSources() const;
    QVariantList noteDsts() const;
    QVariantList lineSources() const;
    QVariantList lineDsts() const;
    QVariantList gameplayPreloadSources() const;

  signals:
    void csvPathChanged();
    void settingValuesChanged();
    void activeOptionsChanged();
    void skinMetadataChanged();
    void skinContentsChanged();
    void skinLoaded();

  private:
    void loadSkin();
    void requestAsyncLoad();
    void startAsyncLoad();
    void handleAsyncLoadFinished();
    void applySkinData(const Lr2SkinData& skinData);
    bool applyElements(QList<Lr2Element> elements);

    QList<Lr2Element> currentElements;
    Lr2SkinDefinition definitionValue;
    struct PreparedSkin
    {
        Lr2SkinDefinition definition;
        Lr2SkinData data;
    };
    QFutureWatcher<PreparedSkin> loadWatcher;
    QSet<QString> dependencies;
    QSet<QString> repairPaths;
    QSet<QString> missingInputs;
    QVariantMap randomChoices;
    bool recompile = false;
    bool optionsPending = false;
    bool keepSceneTiming = false;
    QThreadPool assetPool;
    QString csvPathValue;
    QVariantMap currentSettingValues;
    QVariantList currentActiveOptions;
    QVariantList currentEffectiveActiveOptions;
    QVariantList currentUsedOptions;
    QVariantList currentUsedElementOptions;
    QVariantList currentConditionOptions;
    QVariantList currentBarLampVariants;
    QVariantList currentBarLevelVariants;
    QVariantList currentBarRows;
    QVariantList currentBarBodyTypes;
    QVariantList currentBarTitleTypes;
    QVariantList currentHelpFiles;
    QVariantMap mouseCursorValue;
    bool hasMouseHoverValue = false;
    int currentScratchRotationSides = 0;
    QString transColorValue = "#000000";
    bool hasTransColorValue = false;
    QString laneCoverSourceValue;
    bool reloadBannerValue = false;
    bool usesStageFileSourceValue = false;
    bool usesBackBmpSourceValue = false;
    bool usesBannerSourceValue = false;
    bool usesSelectChartRendererValue = false;
    bool usesSelectDifficultySourceValue = false;
    bool hasNowJudgeMaxGaugeVariant1Value = false;
    bool hasNowJudgeMaxGaugeVariant2Value = false;
    int startInputValue = 0;
    int sceneTimeValue = 0;
    int loadStartValue = 0;
    int loadEndValue = 0;
    int playStartValue = 2000;
    int fadeOutValue = 0;
    Lr2PlayOptions playOptions;
    int finishMarginValue = 0;
    int skipValue = 0;
    int skinWidthValue = 640;
    int skinHeightValue = 480;
    int barCenterValue = 0;
    int barAvailableStartValue = 0;
    int barAvailableEndValue = -1;
    QVariantList currentNoteSources;
    QVariantList currentMineSources;
    QVariantList currentLnStartSources;
    QVariantList currentLnEndSources;
    QVariantList currentLnBodySources;
    QVariantList currentLnBodyActiveSources;
    QVariantList currentAutoNoteSources;
    QVariantList currentAutoMineSources;
    QVariantList currentAutoLnStartSources;
    QVariantList currentAutoLnEndSources;
    QVariantList currentAutoLnBodySources;
    QVariantList currentAutoLnBodyActiveSources;
    QVariantList currentNoteDsts;
    QVariantList currentLineSources;
    QVariantList currentLineDsts;
    QVariantList currentGameplayPreloadSources;
    bool hasLoadedSkin = false;
    quint64 requestedLoadGeneration = 0;
    quint64 runningLoadGeneration = 0;
    bool loadActive = false;
    bool reloadPending = false;
};

} // namespace themes::lr2
