#include "Lr2SelectUpdateController.h"

#include "Lr2SkinOptionRules.h"
#include "Lr2SkinRuntime.h"

#include <cstdlib>
#include <QStringList>

namespace qml::lr2 {
Lr2SelectUpdateController::Lr2SelectUpdateController(QObject* parent)
  : QObject(parent)
{
}

themes::lr2::Lr2SkinModel*
Lr2SelectUpdateController::skinModel() const
{
    return skinModelValue;
}

void
Lr2SelectUpdateController::setSkinModel(themes::lr2::Lr2SkinModel* model)
{
    if (skinModelValue == model) {
        return;
    }
    if (skinMetadataConnection != nullptr) {
        QObject::disconnect(skinMetadataConnection);
        skinMetadataConnection = {};
    }
    skinModelValue = model;
    if (skinModelValue) {
        skinMetadataConnection =
          QObject::connect(skinModelValue,
                           SIGNAL(skinMetadataChanged()),
                           this,
                           SLOT(refreshSkinOptionUsage()));
    }
    refreshSkinOptionUsage();
    emit skinModelChanged();
}

Lr2SkinRuntime*
Lr2SelectUpdateController::skinRuntime() const
{
    return skinRuntimeValue;
}

void
Lr2SelectUpdateController::setSkinRuntime(Lr2SkinRuntime* runtime)
{
    if (skinRuntimeValue == runtime) {
        return;
    }
    skinRuntimeValue = runtime;
    emit skinRuntimeChanged();
    applyRuntimeActiveOptions(currentRuntimeActiveOptions);
}

bool
Lr2SelectUpdateController::screenUpdatesActive() const
{
    return screenUpdatesActiveValue;
}
void
Lr2SelectUpdateController::setScreenUpdatesActive(bool active)
{
    if (screenUpdatesActiveValue == active) {
        return;
    }
    screenUpdatesActiveValue = active;
    selectRuntimeActiveOptionsDirty = true;
    emit screenUpdatesActiveChanged();
    refreshCurrentRuntimeActiveOptions();
}

QString
Lr2SelectUpdateController::effectiveScreenKey() const
{
    return effectiveScreenKeyValue;
}
void
Lr2SelectUpdateController::setEffectiveScreenKey(const QString& key)
{
    if (effectiveScreenKeyValue == key) {
        return;
    }
    effectiveScreenKeyValue = key;
    selectRuntimeActiveOptionsDirty = true;
    emit effectiveScreenKeyChanged();
    refreshCurrentRuntimeActiveOptions();
}

bool
Lr2SelectUpdateController::componentReady() const
{
    return componentReadyValue;
}
void
Lr2SelectUpdateController::setComponentReady(bool ready)
{
    if (componentReadyValue == ready) {
        return;
    }
    componentReadyValue = ready;
    emit componentReadyChanged();
    refreshCurrentRuntimeActiveOptions();
}

bool
Lr2SelectUpdateController::rankingMode() const
{
    return rankingModeValue;
}
void
Lr2SelectUpdateController::setRankingMode(bool active)
{
    if (rankingModeValue == active) {
        return;
    }
    rankingModeValue = active;
    emit rankingModeChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

int
Lr2SelectUpdateController::selectPanel() const
{
    return selectPanelValue;
}
void
Lr2SelectUpdateController::setSelectPanel(int panel)
{
    if (selectPanelValue == panel) {
        return;
    }
    selectPanelValue = panel;
    emit selectPanelChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::parseActiveOptions() const
{
    return currentParseActiveOptions;
}
void
Lr2SelectUpdateController::setParseActiveOptions(const QList<int>& options)
{
    if (currentParseActiveOptions == options) {
        return;
    }
    currentParseActiveOptions = options;
    emit parseActiveOptionsChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::runtimeActiveOptions() const
{
    return currentRuntimeActiveOptions;
}
void
Lr2SelectUpdateController::setRuntimeActiveOptions(const QList<int>& options)
{
    if (currentRuntimeActiveOptions == options) {
        return;
    }
    currentRuntimeActiveOptions = options;
    emit runtimeActiveOptionsChanged();
}

QList<int>
Lr2SelectUpdateController::barActiveOptions() const
{
    return currentBarActiveOptions;
}
void
Lr2SelectUpdateController::setBarActiveOptions(const QList<int>& options)
{
    if (currentBarActiveOptions == options) {
        return;
    }
    currentBarActiveOptions = options;
    emit barActiveOptionsChanged();
}

QList<int>
Lr2SelectUpdateController::baseActiveOptions() const
{
    return currentBaseActiveOptions;
}
void
Lr2SelectUpdateController::setBaseActiveOptions(const QList<int>& options)
{
    if (currentBaseActiveOptions == options) {
        return;
    }
    currentBaseActiveOptions = options;
    emit baseActiveOptionsChanged();
}

QList<int>
Lr2SelectUpdateController::selectCommonActiveOptions() const
{
    return currentSelectCommonActiveOptions;
}
void
Lr2SelectUpdateController::setSelectCommonActiveOptions(
  const QList<int>& options)
{
    if (currentSelectCommonActiveOptions == options) {
        return;
    }
    currentSelectCommonActiveOptions = options;
    selectRuntimeActiveOptionsDirty = true;
    emit selectCommonActiveOptionsChanged();
}

bool
Lr2SelectUpdateController::selectCommonActiveOptionsReady() const
{
    return selectCommonActiveOptionsReadyValue;
}
void
Lr2SelectUpdateController::setSelectCommonActiveOptionsReady(bool ready)
{
    if (selectCommonActiveOptionsReadyValue == ready) {
        return;
    }
    selectCommonActiveOptionsReadyValue = ready;
    emit selectCommonActiveOptionsReadyChanged();
}

QList<int>
Lr2SelectUpdateController::selectRuntimeActiveOptions() const
{
    return currentSelectRuntimeActiveOptions;
}
void
Lr2SelectUpdateController::setSelectRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentSelectRuntimeActiveOptions == options) {
        return;
    }
    currentSelectRuntimeActiveOptions = options;
    emit selectRuntimeActiveOptionsChanged();
}

QList<int>
Lr2SelectUpdateController::gameplayRuntimeActiveOptions() const
{
    return currentGameplayRuntimeActiveOptions;
}
void
Lr2SelectUpdateController::setGameplayRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentGameplayRuntimeActiveOptions == options) {
        return;
    }
    currentGameplayRuntimeActiveOptions = options;
    emit gameplayRuntimeActiveOptionsChanged();
}

QList<int>
Lr2SelectUpdateController::barRuntimeActiveOptions() const
{
    return currentBarRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setBarRuntimeActiveOptions(const QList<int>& options)
{
    if (currentBarRuntimeActiveOptions == options) {
        return;
    }
    currentBarRuntimeActiveOptions = options;
    emit barRuntimeActiveOptionsChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::baseRuntimeActiveOptions() const
{
    return currentBaseRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setBaseRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentBaseRuntimeActiveOptions == options) {
        return;
    }
    currentBaseRuntimeActiveOptions = options;
    emit baseRuntimeActiveOptionsChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::selectCommonRuntimeActiveOptions() const
{
    return currentSelectCommonRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setSelectCommonRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentSelectCommonRuntimeActiveOptions == options) {
        return;
    }
    currentSelectCommonRuntimeActiveOptions = options;
    emit selectCommonRuntimeActiveOptionsChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::selectRequiredRuntimeActiveOptions() const
{
    return currentSelectRequiredRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setSelectRequiredRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentSelectRequiredRuntimeActiveOptions == options) {
        return;
    }
    currentSelectRequiredRuntimeActiveOptions = options;
    emit selectRequiredRuntimeActiveOptionsChanged();
    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

QList<int>
Lr2SelectUpdateController::selectRuntimeGeneratedActiveOptions() const
{
    return currentSelectRuntimeGeneratedActiveOptions;
}

void
Lr2SelectUpdateController::setSelectRuntimeGeneratedActiveOptions(
  const QList<int>& options)
{
    updateSelectRuntimeGeneratedActiveOptions(options);
}

QList<int>
Lr2SelectUpdateController::selectDetailRuntimeActiveOptions() const
{
    return currentSelectDetailRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setSelectDetailRuntimeActiveOptions(
  const QList<int>& options)
{
    updateSelectDetailRuntimeActiveOptions(options);
}

QList<int>
Lr2SelectUpdateController::screenRuntimeActiveOptions() const
{
    return currentScreenRuntimeActiveOptions;
}

void
Lr2SelectUpdateController::setScreenRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentScreenRuntimeActiveOptions == options) {
        return;
    }
    currentScreenRuntimeActiveOptions = options;
    emit screenRuntimeActiveOptionsChanged();
    refreshCurrentRuntimeActiveOptions();
}

bool
Lr2SelectUpdateController::gameplayScreen() const
{
    return gameplayScreenValue;
}

void
Lr2SelectUpdateController::setGameplayScreen(bool active)
{
    if (gameplayScreenValue == active) {
        return;
    }
    gameplayScreenValue = active;
    emit gameplayScreenChanged();
    refreshCurrentRuntimeActiveOptions();
}

bool
Lr2SelectUpdateController::selectReplayOptionsUsed() const
{
    return selectReplayOptionsUsedValue;
}

bool
Lr2SelectUpdateController::selectScoreOptionIdsUsed() const
{
    return selectScoreOptionIdsUsedValue;
}

bool
Lr2SelectUpdateController::selectEntryStatusOptionsUsed() const
{
    return selectEntryStatusOptionsUsedValue;
}

bool
Lr2SelectUpdateController::selectDifficultyBarOptionsUsed() const
{
    return selectDifficultyBarOptionsUsedValue;
}

bool
Lr2SelectUpdateController::selectDifficultyLampOptionsUsed() const
{
    return selectDifficultyLampOptionsUsedValue;
}

bool
Lr2SelectUpdateController::selectDifficultyStateUsed() const
{
    return selectDifficultyStateUsedValue;
}

bool
Lr2SelectUpdateController::selectCourseDetailOptionsUsed() const
{
    return selectCourseDetailOptionsUsedValue;
}

bool
Lr2SelectUpdateController::selectRankingStatusOptionsUsed() const
{
    return selectRankingStatusOptionsUsedValue;
}

bool
Lr2SelectUpdateController::refreshBaseActiveOptions()
{
    const QList<int> nextBar = mergedNumberArray(
      selectStaticOptions(true, false), currentBarRuntimeActiveOptions);
    const bool barChanged = currentBarActiveOptions != nextBar;
    if (barChanged) {
        setBarActiveOptions(nextBar);
    }

    const QList<int> nextBase = mergedNumberArray(
      mergedNumberArray(nextBar, selectStaticOptions(false, true)),
      currentBaseRuntimeActiveOptions);
    const bool baseChanged = currentBaseActiveOptions != nextBase;
    if (baseChanged) {
        setBaseActiveOptions(nextBase);
    }

    const QList<int> nextSelectCommonBase =
      mergedNumberArray(nextBase, currentSelectCommonRuntimeActiveOptions);
    const QList<int> nextSelectCommon = mergedNumberArray(
      nextSelectCommonBase, currentSelectRequiredRuntimeActiveOptions);
    const bool selectCommonChanged =
      currentSelectCommonActiveOptions != nextSelectCommon;
    setSelectCommonActiveOptionsReady(true);
    if (selectCommonChanged) {
        setSelectCommonActiveOptions(nextSelectCommon);
    }

    return barChanged || baseChanged || selectCommonChanged;
}

bool
Lr2SelectUpdateController::refreshSelectRuntimeActiveOptions()
{
    if (!screenUpdatesActiveValue) {
        return false;
    }
    if (effectiveScreenKeyValue != QStringLiteral("select")) {
        const QList<int> next = currentScreenRuntimeActiveOptions;
        if (currentRuntimeActiveOptions == next) {
            return false;
        }
        applyChangedRuntimeActiveOptions(next);
        return true;
    }
    if (!selectCommonActiveOptionsReadyValue) {
        refreshBaseActiveOptions();
    }
    if (!selectRuntimeActiveOptionsDirty) {
        return false;
    }

    QList<int> next = currentSelectCommonActiveOptions;
    next.reserve(currentSelectCommonActiveOptions.size() +
                 currentSelectRuntimeGeneratedActiveOptions.size() +
                 currentSelectDetailRuntimeActiveOptions.size());
    for (int value : currentSelectRuntimeGeneratedActiveOptions) {
        appendUniqueOption(next, value);
    }
    for (int value : currentSelectDetailRuntimeActiveOptions) {
        appendUniqueOption(next, value);
    }
    if (currentRuntimeActiveOptions == next) {
        selectRuntimeActiveOptionsDirty = false;
        return false;
    }
    if (currentSelectRuntimeActiveOptions != next) {
        currentSelectRuntimeActiveOptions = next;
        emit selectRuntimeActiveOptionsChanged();
    }
    selectRuntimeActiveOptionsDirty = false;
    applyChangedRuntimeActiveOptions(next);
    return true;
}

bool
Lr2SelectUpdateController::refreshGameplayRuntimeActiveOptions()
{
    if (!gameplayScreenValue) {
        return false;
    }

    const QList<int> next = currentScreenRuntimeActiveOptions;
    if (currentRuntimeActiveOptions == next) {
        return false;
    }
    setGameplayRuntimeActiveOptions(next);
    applyChangedRuntimeActiveOptions(next);
    return true;
}

bool
Lr2SelectUpdateController::updateSelectRuntimeGeneratedActiveOptions(
  const QList<int>& options)
{
    if (currentSelectRuntimeGeneratedActiveOptions == options) {
        return false;
    }
    currentSelectRuntimeGeneratedActiveOptions = options;
    selectRuntimeActiveOptionsDirty = true;
    emit selectRuntimeGeneratedActiveOptionsChanged();
    return true;
}

bool
Lr2SelectUpdateController::updateSelectDetailRuntimeActiveOptions(
  const QList<int>& options)
{
    if (currentSelectDetailRuntimeActiveOptions == options) {
        return false;
    }
    currentSelectDetailRuntimeActiveOptions = options;
    selectRuntimeActiveOptionsDirty = true;
    emit selectDetailRuntimeActiveOptionsChanged();
    return true;
}

void
Lr2SelectUpdateController::refreshCurrentRuntimeActiveOptions()
{
    if (!screenUpdatesActiveValue) {
        return;
    }
    refreshSelectRuntimeActiveOptions();
    refreshGameplayRuntimeActiveOptions();
}

void
Lr2SelectUpdateController::applyRuntimeActiveOptions(const QList<int>& value)
{
    if (currentRuntimeActiveOptions != value) {
        currentRuntimeActiveOptions = value;
        emit runtimeActiveOptionsChanged();
    }
    if (skinRuntimeValue) {
        skinRuntimeValue->setRuntimeActiveOptions(value);
    }
}

void
Lr2SelectUpdateController::applyChangedRuntimeActiveOptions(
  const QList<int>& value)
{
    currentRuntimeActiveOptions = value;
    emit runtimeActiveOptionsChanged();
    if (skinRuntimeValue) {
        skinRuntimeValue->setRuntimeActiveOptions(value);
    }
}

QList<int>
Lr2SelectUpdateController::mergedNumberArray(const QList<int>& first,
                                             const QList<int>& second) const
{
    if (first.isEmpty()) {
        return second;
    }
    if (second.isEmpty()) {
        return first;
    }

    QList<int> result = first;
    result.reserve(first.size() + second.size());
    for (int value : second) {
        appendUniqueOption(result, value);
    }
    return result;
}
QList<int>
Lr2SelectUpdateController::selectStaticOptions(bool includeRankingOption,
                                               bool includePanelOption) const
{
    QList<int> result;
    const QList<int> source = effectiveSkinActiveOptions.isEmpty()
                                ? currentParseActiveOptions
                                : effectiveSkinActiveOptions;
    for (int option : source) {
        if (!Lr2SkinOptionRules::isRuntimeOwnedOptionValue(option)) {
            appendUniqueSkinOption(result, option);
        }
    }

    appendDefaultOptionIfMissing(result, { 910, 911, 912, 913 }, 910);
    appendDefaultOptionIfMissing(result, { 920, 921, 922 }, 920);

    appendUniqueSkinOption(result, 20);
    appendUniqueSkinOption(result, 46);
    appendUniqueSkinOption(result, 52);
    appendUniqueSkinOption(result, 572);
    appendUniqueSkinOption(result, 622);
    appendUniqueSkinOption(result, 624);

    if (includeRankingOption) {
        appendUniqueSkinOption(result, rankingModeValue ? 621 : 620);
    }
    if (includePanelOption) {
        appendUniqueSkinOption(
          result, selectPanelValue > 0 ? 20 + selectPanelValue : 20);
    }
    return result;
}

bool
Lr2SelectUpdateController::skinUsesOption(int option) const
{
    if (!skinOptionFilterActive) {
        return true;
    }
    return usedSkinOptions.contains(std::abs(option));
}

bool
Lr2SelectUpdateController::skinUsesAnyOption(
  std::initializer_list<int> options) const
{
    if (!skinOptionFilterActive) {
        return true;
    }
    for (int option : options) {
        if (usedSkinOptions.contains(std::abs(option))) {
            return true;
        }
    }
    return false;
}

bool
Lr2SelectUpdateController::skinUsesOptionRange(int first, int last) const
{
    if (!skinOptionFilterActive) {
        return true;
    }
    for (int option = first; option <= last; ++option) {
        if (usedSkinOptions.contains(std::abs(option))) {
            return true;
        }
    }
    return false;
}

bool
Lr2SelectUpdateController::skinUsesAnySelectElementOption(
  std::initializer_list<int> options) const
{
    if (!selectElementOptionsAvailable) {
        return skinUsesAnyOption(options);
    }
    for (int option : options) {
        if (usedSelectElementOptions.contains(std::abs(option))) {
            return true;
        }
    }
    return false;
}

bool
Lr2SelectUpdateController::skinUsesSelectElementOptionRange(int first,
                                                            int last) const
{
    if (!selectElementOptionsAvailable) {
        return skinUsesOptionRange(first, last);
    }
    for (int option = first; option <= last; ++option) {
        if (usedSelectElementOptions.contains(std::abs(option))) {
            return true;
        }
    }
    return false;
}

void
Lr2SelectUpdateController::refreshSkinOptionUsage()
{
    auto* model = skinModelValue.data();
    const QVariantList usedOptionsValue =
      (model != nullptr) ? model->usedOptions() : QVariantList{};
    const QVariantList usedElementOptionsValue =
      (model != nullptr) ? model->usedElementOptions() : QVariantList{};
    const QList<int> nextEffectiveSkinActiveOptions = intList(
      (model != nullptr) ? model->effectiveActiveOptions() : QVariantList{});
    const bool nextSkinUsesSelectDifficultySource =
      (model != nullptr) && model->usesSelectDifficultySource();

    QSet<int> nextUsedSkinOptions;
    for (int option : intList(usedOptionsValue)) {
        nextUsedSkinOptions.insert(std::abs(option));
    }

    QSet<int> nextUsedSelectElementOptions;
    for (int option : intList(usedElementOptionsValue)) {
        const int id = std::abs(option);
        nextUsedSkinOptions.insert(id);
        nextUsedSelectElementOptions.insert(id);
    }

    const bool nextSkinOptionFilterActive = !nextUsedSkinOptions.isEmpty();
    const bool nextSelectElementOptionsAvailable = model != nullptr;
    const bool metadataChanged =
      usedSkinOptions != nextUsedSkinOptions ||
      usedSelectElementOptions != nextUsedSelectElementOptions ||
      effectiveSkinActiveOptions != nextEffectiveSkinActiveOptions ||
      skinUsesSelectDifficultySource != nextSkinUsesSelectDifficultySource ||
      skinOptionFilterActive != nextSkinOptionFilterActive ||
      selectElementOptionsAvailable != nextSelectElementOptionsAvailable;
    if (!metadataChanged) {
        return;
    }

    usedSkinOptions = nextUsedSkinOptions;
    usedSelectElementOptions = nextUsedSelectElementOptions;
    effectiveSkinActiveOptions = nextEffectiveSkinActiveOptions;
    skinUsesSelectDifficultySource = nextSkinUsesSelectDifficultySource;
    skinOptionFilterActive = nextSkinOptionFilterActive;
    selectElementOptionsAvailable = nextSelectElementOptionsAvailable;

    const bool nextReplayOptionsUsed = skinUsesAnySelectElementOption({ 196,
                                                                        197,
                                                                        198,
                                                                        1196,
                                                                        1197,
                                                                        1198,
                                                                        1199,
                                                                        1200,
                                                                        1201,
                                                                        1202,
                                                                        1203,
                                                                        1204,
                                                                        1205,
                                                                        1206,
                                                                        1207,
                                                                        1208 });
    const bool nextScoreOptionIdsUsed =
      skinUsesSelectElementOptionRange(118, 130) ||
      skinUsesAnySelectElementOption({ 144, 145, 1128 });
    const bool nextEntryStatusOptionsUsed =
      skinUsesSelectElementOptionRange(100, 130) ||
      skinUsesSelectElementOptionRange(200, 207) ||
      skinUsesAnySelectElementOption({ 1100, 1101, 1102, 1103, 1104 });
    const bool nextDifficultyBarOptionsUsed =
      skinUsesSelectElementOptionRange(70, 79) ||
      skinUsesSelectElementOptionRange(500, 570);
    const bool nextDifficultyLampOptionsUsed =
      skinUsesSelectElementOptionRange(520, 570);
    const bool nextDifficultyStateUsed =
      nextDifficultyBarOptionsUsed || skinUsesSelectDifficultySource;
    const bool nextCourseDetailOptionsUsed =
      skinUsesAnySelectElementOption({ 290, 293 }) ||
      skinUsesSelectElementOptionRange(1002, 1017) ||
      skinUsesSelectElementOptionRange(580, 589) ||
      skinUsesSelectElementOptionRange(700, 755);
    const bool nextRankingStatusOptionsUsed =
      skinUsesSelectElementOptionRange(600, 616);

    bool usageChanged = false;
    const auto assignUsage = [&usageChanged](bool& current, bool next) {
        if (current == next) {
            return;
        }
        current = next;
        usageChanged = true;
    };

    assignUsage(selectReplayOptionsUsedValue, nextReplayOptionsUsed);
    assignUsage(selectScoreOptionIdsUsedValue, nextScoreOptionIdsUsed);
    assignUsage(selectEntryStatusOptionsUsedValue, nextEntryStatusOptionsUsed);
    assignUsage(selectDifficultyBarOptionsUsedValue,
                nextDifficultyBarOptionsUsed);
    assignUsage(selectDifficultyLampOptionsUsedValue,
                nextDifficultyLampOptionsUsed);
    assignUsage(selectDifficultyStateUsedValue, nextDifficultyStateUsed);
    assignUsage(selectCourseDetailOptionsUsedValue,
                nextCourseDetailOptionsUsed);
    assignUsage(selectRankingStatusOptionsUsedValue,
                nextRankingStatusOptionsUsed);

    if (usageChanged) {
        emit selectOptionUsageChanged();
    }

    refreshBaseActiveOptions();
    refreshCurrentRuntimeActiveOptions();
}

void
Lr2SelectUpdateController::appendUniqueOption(QList<int>& options,
                                              int option) const
{
    for (int existing : options) {
        if (existing == option) {
            return;
        }
    }
    options.append(option);
}

void
Lr2SelectUpdateController::appendUniqueSkinOption(QList<int>& options,
                                                  int option) const
{
    if (!skinUsesOption(option)) {
        return;
    }
    appendUniqueOption(options, option);
}

void
Lr2SelectUpdateController::appendDefaultOptionIfMissing(
  QList<int>& options,
  const QList<int>& choices,
  int fallback) const
{
    bool anyUsed = false;
    for (int choice : choices) {
        if (skinUsesOption(choice)) {
            anyUsed = true;
            break;
        }
    }
    if (!anyUsed) {
        return;
    }

    for (int choice : choices) {
        for (int option : options) {
            if (std::abs(option) == std::abs(choice)) {
                return;
            }
        }
    }
    appendUniqueSkinOption(options, fallback);
}

QList<int>
Lr2SelectUpdateController::intList(const QVariantList& values) const
{
    QList<int> result;
    result.reserve(values.size());
    for (const QVariant& value : values) {
        result.append(value.toInt());
    }
    return result;
}
} // namespace qml::lr2
