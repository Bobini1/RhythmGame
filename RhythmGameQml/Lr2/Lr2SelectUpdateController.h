#pragma once

#include <QMetaObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <initializer_list>

#include "Lr2SkinRuntime.h"
#include "themes/lr2/Lr2SkinModel.h"

namespace qml::lr2 {
class Lr2SelectUpdateController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(themes::lr2::Lr2SkinModel* skinModel READ skinModel WRITE
                 setSkinModel NOTIFY skinModelChanged)
    Q_PROPERTY(qml::lr2::Lr2SkinRuntime* skinRuntime READ skinRuntime WRITE
                 setSkinRuntime NOTIFY skinRuntimeChanged)
    Q_PROPERTY(bool screenUpdatesActive READ screenUpdatesActive WRITE
                 setScreenUpdatesActive NOTIFY screenUpdatesActiveChanged)
    Q_PROPERTY(QString effectiveScreenKey READ effectiveScreenKey WRITE
                 setEffectiveScreenKey NOTIFY effectiveScreenKeyChanged)
    Q_PROPERTY(bool componentReady READ componentReady WRITE setComponentReady
                 NOTIFY componentReadyChanged)
    Q_PROPERTY(bool rankingMode READ rankingMode WRITE setRankingMode NOTIFY
                 rankingModeChanged)
    Q_PROPERTY(int selectPanel READ selectPanel WRITE setSelectPanel NOTIFY
                 selectPanelChanged)
    Q_PROPERTY(QList<int> parseActiveOptions READ parseActiveOptions WRITE
                 setParseActiveOptions NOTIFY parseActiveOptionsChanged)
    Q_PROPERTY(QList<int> runtimeActiveOptions READ runtimeActiveOptions WRITE
                 setRuntimeActiveOptions NOTIFY runtimeActiveOptionsChanged)
    Q_PROPERTY(QList<int> barActiveOptions READ barActiveOptions WRITE
                 setBarActiveOptions NOTIFY barActiveOptionsChanged)
    Q_PROPERTY(QList<int> baseActiveOptions READ baseActiveOptions WRITE
                 setBaseActiveOptions NOTIFY baseActiveOptionsChanged)
    Q_PROPERTY(
      QList<int> selectCommonActiveOptions READ selectCommonActiveOptions WRITE
        setSelectCommonActiveOptions NOTIFY selectCommonActiveOptionsChanged)
    Q_PROPERTY(
      bool selectCommonActiveOptionsReady READ selectCommonActiveOptionsReady
        WRITE setSelectCommonActiveOptionsReady NOTIFY
          selectCommonActiveOptionsReadyChanged)
    Q_PROPERTY(QList<int> selectRuntimeActiveOptions READ
                 selectRuntimeActiveOptions WRITE setSelectRuntimeActiveOptions
                   NOTIFY selectRuntimeActiveOptionsChanged)
    Q_PROPERTY(
      QList<int> gameplayRuntimeActiveOptions READ gameplayRuntimeActiveOptions
        WRITE setGameplayRuntimeActiveOptions NOTIFY
          gameplayRuntimeActiveOptionsChanged)
    Q_PROPERTY(
      QList<int> barRuntimeActiveOptions READ barRuntimeActiveOptions WRITE
        setBarRuntimeActiveOptions NOTIFY barRuntimeActiveOptionsChanged)
    Q_PROPERTY(
      QList<int> baseRuntimeActiveOptions READ baseRuntimeActiveOptions WRITE
        setBaseRuntimeActiveOptions NOTIFY baseRuntimeActiveOptionsChanged)
    Q_PROPERTY(QList<int> selectCommonRuntimeActiveOptions READ
                 selectCommonRuntimeActiveOptions WRITE
                   setSelectCommonRuntimeActiveOptions NOTIFY
                     selectCommonRuntimeActiveOptionsChanged)
    Q_PROPERTY(QList<int> selectRequiredRuntimeActiveOptions READ
                 selectRequiredRuntimeActiveOptions WRITE
                   setSelectRequiredRuntimeActiveOptions NOTIFY
                     selectRequiredRuntimeActiveOptionsChanged)
    Q_PROPERTY(QList<int> selectRuntimeGeneratedActiveOptions READ
                 selectRuntimeGeneratedActiveOptions WRITE
                   setSelectRuntimeGeneratedActiveOptions NOTIFY
                     selectRuntimeGeneratedActiveOptionsChanged)
    Q_PROPERTY(QList<int> selectDetailRuntimeActiveOptions READ
                 selectDetailRuntimeActiveOptions WRITE
                   setSelectDetailRuntimeActiveOptions NOTIFY
                     selectDetailRuntimeActiveOptionsChanged)
    Q_PROPERTY(QList<int> screenRuntimeActiveOptions READ
                 screenRuntimeActiveOptions WRITE setScreenRuntimeActiveOptions
                   NOTIFY screenRuntimeActiveOptionsChanged)
    Q_PROPERTY(bool gameplayScreen READ gameplayScreen WRITE setGameplayScreen
                 NOTIFY gameplayScreenChanged)
    Q_PROPERTY(bool selectReplayOptionsUsed READ selectReplayOptionsUsed NOTIFY
                 selectOptionUsageChanged)
    Q_PROPERTY(bool selectScoreOptionIdsUsed READ selectScoreOptionIdsUsed
                 NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(bool selectEntryStatusOptionsUsed READ
                 selectEntryStatusOptionsUsed NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(bool selectDifficultyBarOptionsUsed READ
                 selectDifficultyBarOptionsUsed NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(
      bool selectDifficultyLampOptionsUsed READ selectDifficultyLampOptionsUsed
        NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(bool selectDifficultyStateUsed READ selectDifficultyStateUsed
                 NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(bool selectCourseDetailOptionsUsed READ
                 selectCourseDetailOptionsUsed NOTIFY selectOptionUsageChanged)
    Q_PROPERTY(bool selectRankingStatusOptionsUsed READ
                 selectRankingStatusOptionsUsed NOTIFY selectOptionUsageChanged)

  public:
    explicit Lr2SelectUpdateController(QObject* parent = nullptr);

    themes::lr2::Lr2SkinModel* skinModel() const;
    void setSkinModel(themes::lr2::Lr2SkinModel* model);

    Lr2SkinRuntime* skinRuntime() const;
    void setSkinRuntime(Lr2SkinRuntime* runtime);

    bool screenUpdatesActive() const;
    void setScreenUpdatesActive(bool active);

    QString effectiveScreenKey() const;
    void setEffectiveScreenKey(const QString& key);

    bool componentReady() const;
    void setComponentReady(bool ready);

    bool rankingMode() const;
    void setRankingMode(bool active);

    int selectPanel() const;
    void setSelectPanel(int panel);

    QList<int> parseActiveOptions() const;
    void setParseActiveOptions(const QList<int>& options);

    QList<int> runtimeActiveOptions() const;
    void setRuntimeActiveOptions(const QList<int>& options);

    QList<int> barActiveOptions() const;
    void setBarActiveOptions(const QList<int>& options);

    QList<int> baseActiveOptions() const;
    void setBaseActiveOptions(const QList<int>& options);

    QList<int> selectCommonActiveOptions() const;
    void setSelectCommonActiveOptions(const QList<int>& options);

    bool selectCommonActiveOptionsReady() const;
    void setSelectCommonActiveOptionsReady(bool ready);

    QList<int> selectRuntimeActiveOptions() const;
    void setSelectRuntimeActiveOptions(const QList<int>& options);

    QList<int> gameplayRuntimeActiveOptions() const;
    void setGameplayRuntimeActiveOptions(const QList<int>& options);

    QList<int> barRuntimeActiveOptions() const;
    void setBarRuntimeActiveOptions(const QList<int>& options);

    QList<int> baseRuntimeActiveOptions() const;
    void setBaseRuntimeActiveOptions(const QList<int>& options);

    QList<int> selectCommonRuntimeActiveOptions() const;
    void setSelectCommonRuntimeActiveOptions(const QList<int>& options);

    QList<int> selectRequiredRuntimeActiveOptions() const;
    void setSelectRequiredRuntimeActiveOptions(const QList<int>& options);

    QList<int> selectRuntimeGeneratedActiveOptions() const;
    void setSelectRuntimeGeneratedActiveOptions(const QList<int>& options);

    QList<int> selectDetailRuntimeActiveOptions() const;
    void setSelectDetailRuntimeActiveOptions(const QList<int>& options);

    QList<int> screenRuntimeActiveOptions() const;
    void setScreenRuntimeActiveOptions(const QList<int>& options);

    bool gameplayScreen() const;
    void setGameplayScreen(bool active);

    bool selectReplayOptionsUsed() const;
    bool selectScoreOptionIdsUsed() const;
    bool selectEntryStatusOptionsUsed() const;
    bool selectDifficultyBarOptionsUsed() const;
    bool selectDifficultyLampOptionsUsed() const;
    bool selectDifficultyStateUsed() const;
    bool selectCourseDetailOptionsUsed() const;
    bool selectRankingStatusOptionsUsed() const;

    Q_INVOKABLE bool refreshBaseActiveOptions();
    Q_INVOKABLE bool refreshSelectRuntimeActiveOptions();
    Q_INVOKABLE bool refreshGameplayRuntimeActiveOptions();
    Q_INVOKABLE bool updateSelectRuntimeGeneratedActiveOptions(
      const QList<int>& options);
    Q_INVOKABLE bool updateSelectDetailRuntimeActiveOptions(
      const QList<int>& options);

  signals:
    void skinModelChanged();
    void skinRuntimeChanged();
    void screenUpdatesActiveChanged();
    void effectiveScreenKeyChanged();
    void componentReadyChanged();
    void rankingModeChanged();
    void selectPanelChanged();
    void parseActiveOptionsChanged();
    void runtimeActiveOptionsChanged();
    void barActiveOptionsChanged();
    void baseActiveOptionsChanged();
    void selectCommonActiveOptionsChanged();
    void selectCommonActiveOptionsReadyChanged();
    void selectRuntimeActiveOptionsChanged();
    void gameplayRuntimeActiveOptionsChanged();
    void barRuntimeActiveOptionsChanged();
    void baseRuntimeActiveOptionsChanged();
    void selectCommonRuntimeActiveOptionsChanged();
    void selectRequiredRuntimeActiveOptionsChanged();
    void selectRuntimeGeneratedActiveOptionsChanged();
    void selectDetailRuntimeActiveOptionsChanged();
    void screenRuntimeActiveOptionsChanged();
    void gameplayScreenChanged();
    void selectOptionUsageChanged();

  private slots:
    void refreshSkinOptionUsage();

  private:
    void applyRuntimeActiveOptions(const QList<int>& value);
    void applyChangedRuntimeActiveOptions(const QList<int>& value);
    void refreshCurrentRuntimeActiveOptions();
    QList<int> mergedNumberArray(const QList<int>& first,
                                 const QList<int>& second) const;
    QList<int> selectStaticOptions(bool includeRankingOption,
                                   bool includePanelOption) const;
    bool skinUsesOption(int option) const;
    bool skinUsesAnyOption(std::initializer_list<int> options) const;
    bool skinUsesOptionRange(int first, int last) const;
    bool skinUsesAnySelectElementOption(
      std::initializer_list<int> options) const;
    bool skinUsesSelectElementOptionRange(int first, int last) const;
    void appendUniqueOption(QList<int>& options, int option) const;
    void appendUniqueSkinOption(QList<int>& options, int option) const;
    void appendDefaultOptionIfMissing(QList<int>& options,
                                      const QList<int>& choices,
                                      int fallback) const;
    QList<int> intList(const QVariantList& values) const;

    QPointer<themes::lr2::Lr2SkinModel> skinModelValue;
    QPointer<Lr2SkinRuntime> skinRuntimeValue;
    bool screenUpdatesActiveValue = false;
    QString effectiveScreenKeyValue;
    bool componentReadyValue = false;
    bool rankingModeValue = false;
    int selectPanelValue = 0;
    QMetaObject::Connection skinMetadataConnection;
    QSet<int> usedSkinOptions;
    QSet<int> usedSelectElementOptions;
    QList<int> effectiveSkinActiveOptions;
    bool skinUsesSelectDifficultySource = false;
    bool skinOptionFilterActive = false;
    bool selectElementOptionsAvailable = false;
    bool selectReplayOptionsUsedValue = true;
    bool selectScoreOptionIdsUsedValue = true;
    bool selectEntryStatusOptionsUsedValue = true;
    bool selectDifficultyBarOptionsUsedValue = true;
    bool selectDifficultyLampOptionsUsedValue = true;
    bool selectDifficultyStateUsedValue = true;
    bool selectCourseDetailOptionsUsedValue = true;
    bool selectRankingStatusOptionsUsedValue = true;
    QList<int> currentParseActiveOptions;
    QList<int> currentRuntimeActiveOptions;
    QList<int> currentBarActiveOptions;
    QList<int> currentBaseActiveOptions;
    QList<int> currentSelectCommonActiveOptions;
    bool selectCommonActiveOptionsReadyValue = false;
    bool selectRuntimeActiveOptionsDirty = true;
    QList<int> currentSelectRuntimeActiveOptions;
    QList<int> currentGameplayRuntimeActiveOptions;
    QList<int> currentBarRuntimeActiveOptions;
    QList<int> currentBaseRuntimeActiveOptions;
    QList<int> currentSelectCommonRuntimeActiveOptions;
    QList<int> currentSelectRequiredRuntimeActiveOptions;
    QList<int> currentSelectRuntimeGeneratedActiveOptions;
    QList<int> currentSelectDetailRuntimeActiveOptions;
    QList<int> currentScreenRuntimeActiveOptions;
    bool gameplayScreenValue = false;
};
} // namespace qml::lr2
