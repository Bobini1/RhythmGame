//
// Created by bobini on 05.04.24.
//

#include <memory>
#include <spdlog/spdlog.h>
#include <QFile>
#include <QFileInfo>
#include <QScopedValueRollback>
#include <QSet>
#include "Vars.h"
#include "themes/AssetWatcher.h"

#include "profiles/ProfileList.h"
#include "themes/ThemeFamily.h"
#include "support/PathToQString.h"
#include "support/QStringToPath.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <qdir.h>
#include <utility>
profiles::GeneralVars::GeneralVars(QList<QString> initialAssetsPaths,
                                   QObject* parent)
  : QObject(parent)
  , assetsPaths(std::move(initialAssetsPaths))
{
    resetBgm();
    resetSoundset();
    auto& watcher = themes::AssetWatcher::instance();
    QSet<QString> folders;
    for (const auto& base : std::as_const(assetsPaths)) {
        folders.insert(QDir::cleanPath(base + "bgm"));
        folders.insert(QDir::cleanPath(base + "soundsets"));
    }
    watcher.replace(this, folders);
    connect(&watcher,
            &themes::AssetWatcher::changed,
            this,
            [this, folders](const QSet<QString>& paths) {
                if (!folders.intersects(paths)) {
                    return;
                }
                if (getAvailableBgms().contains(getBgm())) {
                    setBgm(getBgm());
                } else {
                    resetBgm();
                }
                if (getAvailableSoundsets().contains(getSoundset())) {
                    setSoundset(getSoundset());
                } else {
                    resetSoundset();
                }
                emit audioFoldersChanged();
            });
}
auto
profiles::GeneralVars::getNoteScreenTimeMillis() const -> double
{
    return noteScreenTimeMillis;
}
void
profiles::GeneralVars::setNoteScreenTimeMillis(double value)
{
    if (!std::isfinite(value) || value < 1) {
        return;
    }
    if (noteScreenTimeMillis == value) {
        return;
    }
    noteScreenTimeMillis = value;
    emit noteScreenTimeMillisChanged();
}
void
profiles::GeneralVars::resetNoteScreenTimeMillis()
{
    setNoteScreenTimeMillis(1000);
}
auto
profiles::GeneralVars::getLaneCoverOn() const -> bool
{
    return laneCoverOn;
}
void
profiles::GeneralVars::setLaneCoverOn(bool value)
{
    if (laneCoverOn == value) {
        return;
    }
    laneCoverOn = value;
    emit laneCoverOnChanged();
}
void
profiles::GeneralVars::resetLaneCoverOn()
{
    setLaneCoverOn(false);
}

auto
profiles::GeneralVars::getLaneCoverRatio() const -> double
{
    return laneCoverRatio;
}
void
profiles::GeneralVars::setLaneCoverRatio(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (laneCoverRatio == value) {
        return;
    }
    laneCoverRatio = value;
    emit laneCoverRatioChanged();
}
void
profiles::GeneralVars::resetLaneCoverRatio()
{
    setLaneCoverRatio(0.1);
}

auto
profiles::GeneralVars::getLiftOn() const -> bool
{
    return liftOn;
}
void
profiles::GeneralVars::setLiftOn(bool value)
{
    if (liftOn == value) {
        return;
    }
    liftOn = value;
    emit liftOnChanged();
}

void
profiles::GeneralVars::resetLiftOn()
{
    setLiftOn(false);
}

auto
profiles::GeneralVars::getLiftRatio() const -> double
{
    return liftRatio;
}
void
profiles::GeneralVars::setLiftRatio(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (liftRatio == value) {
        return;
    }
    liftRatio = value;
    emit liftRatioChanged();
}
void
profiles::GeneralVars::resetLiftRatio()
{
    setLiftRatio(0.1);
}
auto
profiles::GeneralVars::getHiddenOn() const -> bool
{
    return hiddenOn;
}
void
profiles::GeneralVars::setHiddenOn(bool value)
{
    if (hiddenOn == value) {
        return;
    }
    hiddenOn = value;
    emit hiddenOnChanged();
}
void
profiles::GeneralVars::resetHiddenOn()
{
    setHiddenOn(false);
}

auto
profiles::GeneralVars::getHiddenRatio() const -> double
{
    return hiddenRatio;
}
void
profiles::GeneralVars::setHiddenRatio(double value)
{
    value = std::clamp(value, 0.0, 1.0);
    if (hiddenRatio == value) {
        return;
    }
    hiddenRatio = value;
    emit hiddenRatioChanged();
}
void
profiles::GeneralVars::resetHiddenRatio()
{
    setHiddenRatio(0.1);
}

auto
profiles::GeneralVars::getBgaOn() const -> bool
{
    return bgaMode != 0;
}
void
profiles::GeneralVars::setBgaOn(bool value)
{
    setBgaMode(value ? 1 : 0);
}

void
profiles::GeneralVars::resetBgaOn()
{
    setBgaOn(true);
}

auto
profiles::GeneralVars::getBgaMode() const -> int
{
    return bgaMode;
}

void
profiles::GeneralVars::setBgaMode(int value)
{
    value = std::clamp(value, 0, 2);
    const auto oldBgaOn = getBgaOn();
    if (bgaMode == value) {
        return;
    }
    bgaMode = value;
    emit bgaModeChanged();
    if (oldBgaOn != getBgaOn()) {
        emit bgaOnChanged();
    }
}

void
profiles::GeneralVars::resetBgaMode()
{
    setBgaMode(1);
}

auto
profiles::GeneralVars::getBgaSize() const -> int
{
    return bgaSize;
}
void
profiles::GeneralVars::setBgaSize(int value)
{
    value = std::clamp(value, 0, 1);
    if (bgaSize == value) {
        return;
    }
    bgaSize = value;
    emit bgaSizeChanged();
}
void
profiles::GeneralVars::resetBgaSize()
{
    setBgaSize(0);
}

auto
profiles::GeneralVars::getScoreGraphEnabled() const -> bool
{
    return scoreGraphEnabled;
}
void
profiles::GeneralVars::setScoreGraphEnabled(bool value)
{
    if (scoreGraphEnabled == value) {
        return;
    }
    scoreGraphEnabled = value;
    emit scoreGraphEnabledChanged();
}
void
profiles::GeneralVars::resetScoreGraphEnabled()
{
    setScoreGraphEnabled(true);
}

auto
profiles::GeneralVars::getGhostPosition() const -> int
{
    return ghostPosition;
}
void
profiles::GeneralVars::setGhostPosition(int value)
{
    value = std::clamp(value, 0, 3);
    if (ghostPosition == value) {
        return;
    }
    ghostPosition = value;
    emit ghostPositionChanged();
}
void
profiles::GeneralVars::resetGhostPosition()
{
    setGhostPosition(0);
}

auto
profiles::GeneralVars::getReplayType() const -> int
{
    return replayType;
}
void
profiles::GeneralVars::setReplayType(int value)
{
    value = std::clamp(value, 0, 3);
    if (replayType == value) {
        return;
    }
    replayType = value;
    emit replayTypeChanged();
}
void
profiles::GeneralVars::resetReplayType()
{
    setReplayType(0);
}

auto
profiles::GeneralVars::getArenaOverlayHintVersion() const -> int
{
    return arenaOverlayHintVersion;
}
void
profiles::GeneralVars::setArenaOverlayHintVersion(int value)
{
    value = std::max(0, value);
    if (arenaOverlayHintVersion == value) {
        return;
    }
    arenaOverlayHintVersion = value;
    emit arenaOverlayHintVersionChanged();
}
void
profiles::GeneralVars::resetArenaOverlayHintVersion()
{
    setArenaOverlayHintVersion(0);
}

auto
profiles::GeneralVars::getNoteOrderAlgorithm() const -> NoteOrderAlgorithm
{
    return noteOrderAlgorithm;
}
void
profiles::GeneralVars::setNoteOrderAlgorithm(NoteOrderAlgorithm value)
{
    if (noteOrderAlgorithm == value) {
        return;
    }
    noteOrderAlgorithm = value;
    emit noteOrderAlgorithmChanged();
}
void
profiles::GeneralVars::resetNoteOrderAlgorithm()
{
    setNoteOrderAlgorithm(NoteOrderAlgorithm::Normal);
}

auto
profiles::GeneralVars::getNoteOrderAlgorithmP2() const -> NoteOrderAlgorithm
{
    return noteOrderAlgorithmP2;
}
void
profiles::GeneralVars::setNoteOrderAlgorithmP2(NoteOrderAlgorithm value)
{
    if (noteOrderAlgorithmP2 == value) {
        return;
    }
    noteOrderAlgorithmP2 = value;
    emit noteOrderAlgorithmP2Changed();
}

void
profiles::GeneralVars::resetNoteOrderAlgorithmP2()
{
    setNoteOrderAlgorithmP2(NoteOrderAlgorithm::Normal);
}

auto
profiles::GeneralVars::getHiSpeedFix() const -> HiSpeedFix
{
    return hiSpeedFix;
}
void
profiles::GeneralVars::setHiSpeedFix(HiSpeedFix value)
{
    if (hiSpeedFix == value) {
        return;
    }
    hiSpeedFix = value;
    emit hiSpeedFixChanged();
}

void
profiles::GeneralVars::resetHiSpeedFix()
{
    setHiSpeedFix(HiSpeedFix::Main);
}

auto
profiles::GeneralVars::getDpOptions() const -> DpOptions
{
    return dpOptions;
}
void
profiles::GeneralVars::setDpOptions(DpOptions value)
{
    if (dpOptions == value) {
        return;
    }
    dpOptions = value;
    emit dpOptionsChanged();
}

void
profiles::GeneralVars::resetDpOptions()
{
    setDpOptions(DpOptions::Off);
}

auto
profiles::GeneralVars::getGaugeType() const -> QString
{
    return gaugeType;
}
void
profiles::GeneralVars::setGaugeType(const QString& value)
{
    if (gaugeType == value) {
        return;
    }
    gaugeType = value;
    emit gaugeTypeChanged();
}
void
profiles::GeneralVars::resetGaugeType()
{
    setGaugeType("FC");
}
auto
profiles::GeneralVars::getGaugeMode() const -> GaugeMode
{
    return gaugeMode;
}
void
profiles::GeneralVars::setGaugeMode(GaugeMode value)
{
    if (gaugeMode == value) {
        return;
    }
    gaugeMode = value;
    emit gaugeModeChanged();
}

void
profiles::GeneralVars::resetGaugeMode()
{
    setGaugeMode(GaugeMode::SelectToUnder);
}

auto
profiles::GeneralVars::getBottomShiftableGauge() const -> QString
{
    return bottomShiftableGauge;
}
void
profiles::GeneralVars::setBottomShiftableGauge(const QString& value)
{
    if (bottomShiftableGauge == value) {
        return;
    }
    bottomShiftableGauge = value;
    emit bottomShiftableGaugeChanged();
}
void
profiles::GeneralVars::resetBottomShiftableGauge()
{
    setBottomShiftableGauge("AEASY");
}

auto
profiles::GeneralVars::getAvatar() const -> QString
{
    return avatar;
}
void
profiles::GeneralVars::setAvatar(QString value)
{
    if (avatar == value) {
        return;
    }
    const auto url = QUrl{ value };
    const auto sourcePath = url.toLocalFile();
    const auto isAbsolute = QDir::isAbsolutePath(sourcePath);
    if (!value.startsWith("image://avatar/") && !isAbsolute) {
        spdlog::warn(
          "Avatar must start with image://avatar/ or be an absolute path: {}",
          value.toStdString());
        return;
    }
    if (!isAbsolute) {
        auto filename = value;
        filename.remove(0, QStringLiteral("image://avatar/").length());
        // ensure it exists
        for (const auto& path : assetsPaths) {
            if (QFileInfo::exists(path + "avatars/" + filename)) {
                avatar = value;
                emit avatarChanged();
                return;
            }
        }
        spdlog::warn(
          "Requested avatar file does not exist in any avatar folder: {}",
          value.toStdString());
        return;
    }
    auto file = QFile{ sourcePath };
    if (!file.open(QIODevice::ReadOnly)) {
        spdlog::warn("Failed to open avatar file: {}", value.toStdString());
        return;
    }
    const auto fileName = QFileInfo{ file.fileName() }.fileName();
    const auto targetPath = assetsPaths[0] + "avatars/" + fileName;
    const auto sourceStdPath = support::qStringToPath(sourcePath);
    const auto targetStdPath = support::qStringToPath(targetPath);
    if (auto err = std::error_code{};
        !equivalent(targetStdPath, sourceStdPath, err)) {
        // If this picture is currently used by the game, it won't be
        // overwritten (remove will fail).
        QFile::remove(targetPath);
        if (!file.copy(targetPath)) {
            spdlog::warn("Failed to copy avatar file to the avatar folder: {}",
                         value.toStdString());
            return;
        }
    }
    value = "image://avatar/" + fileName;
    avatar = value;
    emit avatarChanged();
}
void
profiles::GeneralVars::resetAvatar()
{
    setAvatar("mascot.png");
}

auto
profiles::GeneralVars::getName() const -> QString
{
    return name;
}
void
profiles::GeneralVars::setName(const QString& value)
{
    if (name == value) {
        return;
    }
    name = value;
    emit nameChanged();
}
void
profiles::GeneralVars::resetName()
{
    setName("Default");
}
auto
profiles::GeneralVars::getLanguage() const -> QString
{
    return language;
}
void
profiles::GeneralVars::setLanguage(const QString& value)
{
    if (language == value) {
        return;
    }
    language = value;
    emit languageChanged();
}
void
profiles::GeneralVars::resetLanguage()
{
    setLanguage(QLocale::system().bcp47Name());
}
auto
profiles::GeneralVars::getOffset() const -> double
{
    return offset;
}
void
profiles::GeneralVars::setOffset(double value)
{
    if (offset == value) {
        return;
    }
    offset = value;
    emit offsetChanged();
}
void
profiles::GeneralVars::resetOffset()
{
    setOffset(0.0);
}
auto
profiles::GeneralVars::getScoreTarget() const -> ScoreTarget
{
    return scoreTarget;
}
void
profiles::GeneralVars::setScoreTarget(ScoreTarget value)
{
    if (scoreTarget == value) {
        return;
    }
    scoreTarget = value;
    emit scoreTargetChanged();
}
void
profiles::GeneralVars::resetScoreTarget()
{
    setScoreTarget(ScoreTarget::BestScore);
}
auto
profiles::GeneralVars::getTargetScoreFraction() const -> double
{
    return targetScoreFraction;
}
void
profiles::GeneralVars::setTargetScoreFraction(double value)
{
    if (targetScoreFraction == value) {
        return;
    }
    targetScoreFraction = value;
    emit targetScoreFractionChanged();
}
void
profiles::GeneralVars::resetTargetScoreFraction()
{
    setTargetScoreFraction(8.0 / 9.0);
}
auto
profiles::GeneralVars::getDefaultTargetScoreFraction() const -> double
{
    return defaultTargetScoreFraction;
}
void
profiles::GeneralVars::setDefaultTargetScoreFraction(double value)
{
    if (defaultTargetScoreFraction == value) {
        return;
    }
    defaultTargetScoreFraction = value;
    emit defaultTargetScoreFractionChanged();
}
void
profiles::GeneralVars::resetDefaultTargetScoreFraction()
{
    setDefaultTargetScoreFraction(0.9);
}

auto
profiles::GeneralVars::getSelectSortMode() const -> SelectSortMode
{
    return selectSortMode;
}

void
profiles::GeneralVars::setSelectSortMode(SelectSortMode value)
{
    if (selectSortMode == value) {
        return;
    }
    selectSortMode = value;
    emit selectSortModeChanged();
}

void
profiles::GeneralVars::resetSelectSortMode()
{
    setSelectSortMode(SelectSortMode::Title);
}

auto
profiles::GeneralVars::getSelectKeymodeFilter() const -> SelectKeymodeFilter
{
    return selectKeymodeFilter;
}

void
profiles::GeneralVars::setSelectKeymodeFilter(SelectKeymodeFilter value)
{
    if (selectKeymodeFilter == value) {
        return;
    }
    selectKeymodeFilter = value;
    emit selectKeymodeFilterChanged();
}

void
profiles::GeneralVars::resetSelectKeymodeFilter()
{
    setSelectKeymodeFilter(SelectKeymodeFilter::All);
}
auto
profiles::GeneralVars::getWebApiUrl() const -> QString
{
    return websiteBaseUrl + "/api/";
}
auto
profiles::GeneralVars::getWebsiteBaseUrl() const -> QString
{
    return websiteBaseUrl;
}
void
profiles::GeneralVars::setWebsiteBaseUrl(const QString& value)
{
    if (websiteBaseUrl == value) {
        return;
    }
    websiteBaseUrl = value;
    emit websiteBaseUrlChanged();
}
void
profiles::GeneralVars::resetWebsiteBaseUrl()
{
    setWebsiteBaseUrl("https://rhythmgame.eu");
}

auto
profiles::GeneralVars::getRankingProvider() const
  -> online::OnlineRankingModel::Provider
{
    return rankingProvider;
}

void
profiles::GeneralVars::setRankingProvider(
  online::OnlineRankingModel::Provider value)
{
    switch (value) {
        case online::OnlineRankingModel::Provider::RhythmGame:
        case online::OnlineRankingModel::Provider::Tachi:
        case online::OnlineRankingModel::Provider::LR2IR:
            break;
        default:
            value = online::OnlineRankingModel::Provider::RhythmGame;
            break;
    }
    if (rankingProvider == value) {
        return;
    }
    rankingProvider = value;
    emit rankingProviderChanged();
}

void
profiles::GeneralVars::resetRankingProvider()
{
    setRankingProvider(online::OnlineRankingModel::Provider::RhythmGame);
}

auto
profiles::GeneralVars::getBgm() const -> QString
{
    // Return just the folder name
    auto parts = bgmPath.split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return "";
    }
    return parts.last();
}
void
profiles::GeneralVars::setBgm(const QString& value)
{
    auto currentBgm = getBgm();
    auto currentBgmPath = bgmPath;
    // Look for the folder in the assets paths
    auto found = false;
    auto path = QString{};
    for (const auto& assetsPath : assetsPaths) {
        const auto fullPath = assetsPath + "bgm/" + value + "/";
        if (QDir(fullPath).exists()) {
            found = true;
            path = fullPath;
            break;
        }
    }
    if (!found) {
        spdlog::debug("BGM folder not found in any assets path: {}",
                      value.toStdString());
        return;
    }
    bgmPath = path;
    if (currentBgm != getBgm()) {
        emit bgmChanged();
    }
    if (currentBgmPath != bgmPath) {
        emit bgmPathChanged();
    }
}
void
profiles::GeneralVars::resetBgm()
{
    auto currentBgm = getBgm();
    auto currentBgmPath = bgmPath;
    // set "Trance" or first available folder
    auto found = false;
    for (const auto& assetsPath : assetsPaths) {
        const auto fullPath = assetsPath + "bgm/Trance/";
        if (QDir(fullPath).exists()) {
            bgmPath = fullPath;
            found = true;
            break;
        }
    }
    if (!found) {
        for (const auto& assetsPath : assetsPaths) {
            const auto bgmFolder = assetsPath + "bgm/";
            const auto dir = QDir(bgmFolder);
            const auto entries =
              dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (!entries.isEmpty()) {
                bgmPath = bgmFolder + entries.first() + "/";
                found = true;
                break;
            }
        }
    }
    if (!found) {
        bgmPath = "";
    }
    if (currentBgm != getBgm()) {
        emit bgmChanged();
    }
    if (currentBgmPath != bgmPath) {
        emit bgmPathChanged();
    }
}
auto
profiles::GeneralVars::getBgmPath() const -> QString
{
    return bgmPath;
}
auto
profiles::GeneralVars::getSoundset() const -> QString
{
    // Return just the folder name
    auto parts = soundsetPath.split('/', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return "";
    }
    return parts.last();
}
void
profiles::GeneralVars::setSoundset(const QString& value)
{
    auto currentSoundset = getSoundset();
    auto currentSoundsetPath = soundsetPath;
    // Look for the folder in the assets paths
    auto found = false;
    auto path = QString{};
    for (const auto& assetsPath : assetsPaths) {
        const auto fullPath = assetsPath + "soundsets/" + value + "/";
        if (QDir(fullPath).exists()) {
            found = true;
            path = fullPath;
            break;
        }
    }
    if (!found) {
        spdlog::debug("Soundset folder not found in any assets path: {}",
                      value.toStdString());
        return;
    }
    soundsetPath = path;
    if (currentSoundset != getSoundset()) {
        emit soundsetChanged();
    }
    if (currentSoundsetPath != soundsetPath) {
        emit soundsetPathChanged();
    }
}
void
profiles::GeneralVars::resetSoundset()
{
    auto current = getSoundset();
    auto currentPath = soundsetPath;
    // set "default" or first available folder
    auto found = false;
    for (const auto& assetsPath : assetsPaths) {
        const auto fullPath = assetsPath + "soundsets/Brook/";
        if (QDir(fullPath).exists()) {
            soundsetPath = fullPath;
            found = true;
            break;
        }
    }
    if (!found) {
        for (const auto& assetsPath : assetsPaths) {
            const auto soundsetsFolder = assetsPath + "soundsets/";
            const auto dir = QDir(soundsetsFolder);
            const auto entries =
              dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (!entries.isEmpty()) {
                soundsetPath = soundsetsFolder + entries.first() + "/";
                found = true;
                break;
            }
        }
    }
    if (!found) {
        soundsetPath = "";
    }
    if (current != getSoundset()) {
        emit soundsetChanged();
    }
    if (currentPath != soundsetPath) {
        emit soundsetPathChanged();
    }
}
auto
profiles::GeneralVars::getSoundsetPath() const -> QString
{
    return soundsetPath;
}
auto
profiles::GeneralVars::getAvailableBgms() const -> QList<QString>
{
    auto bgms = QList<QString>{};
    for (const auto& assetsPath : assetsPaths) {
        const auto bgmFolder = assetsPath + "bgm/";
        const auto dir = QDir(bgmFolder);
        const auto entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& entry : entries) {
            if (!bgms.contains(entry)) {
                bgms.append(entry);
            }
        }
    }
    return bgms;
}
auto
profiles::GeneralVars::getAvailableSoundsets() const -> QList<QString>
{
    auto soundsets = QList<QString>{};
    for (const auto& assetsPath : assetsPaths) {
        const auto soundsetsFolder = assetsPath + "soundsets/";
        const auto dir = QDir(soundsetsFolder);
        const auto entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& entry : entries) {
            if (!soundsets.contains(entry)) {
                soundsets.append(entry);
            }
        }
    }
    return soundsets;
}
auto
profiles::GeneralVars::getTableListUrl() const -> QString
{
    return tableListUrl;
}
void
profiles::GeneralVars::setTableListUrl(const QString& value)
{
    if (tableListUrl == value) {
        return;
    }
    tableListUrl = value;
    emit tableListUrlChanged();
}
void
profiles::GeneralVars::resetTableListUrl()
{
    setTableListUrl(defaultTableListUrl());
}
namespace {
void
writeGeneralVars(profiles::ConfigWriter& writer,
                 const profiles::GeneralVars& generalVars,
                 const std::filesystem::path& profileFolder)
{
    auto json = QJsonObject();
    for (auto i = generalVars.metaObject()->propertyOffset();
         i < generalVars.metaObject()->propertyCount();
         ++i) {
        auto property = generalVars.metaObject()->property(i);
        if (!property.isStored()) {
            continue;
        }
        const auto value = property.isEnumType()
                             ? property.read(&generalVars).toString()
                             : property.read(&generalVars).toJsonValue();
        json[property.name()] = value;
    }
    writer.write(profileFolder / "generalVars.json", std::move(json));
}

void
writeThemeVarsForTheme(
  profiles::ConfigWriter& writer,
  const QHash<QString, QHash<QString, QVariant>>& themeVars,
  const std::filesystem::path& path)
{
    auto json = QJsonObject{};
    for (const auto& [screen, vars] : themeVars.asKeyValueRange()) {
        auto screenObject = QJsonObject();
        for (const auto& [key, value] : vars.asKeyValueRange()) {
            screenObject[key] = QJsonValue::fromVariant(value);
        }
        json[screen] = screenObject;
    }
    writer.write(path, std::move(json), true);
}

void
writeThemeVars(
  profiles::ConfigWriter& writer,
  const QHash<QString, QHash<QString, QHash<QString, QVariant>>>& themeVars,
  const std::filesystem::path& profileFolder)
{
    auto themes = QHash<QString, QHash<QString, QHash<QString, QVariant>>>{};
    for (const auto& [screen, screenVars] : themeVars.asKeyValueRange()) {
        for (const auto& [themeName, themeValues] :
             screenVars.asKeyValueRange()) {
            themes[themeName][screen] = themeValues;
        }
    }
    for (const auto& [name, vars] : themes.asKeyValueRange()) {
        writeThemeVarsForTheme(
          writer,
          vars,
          profileFolder /
            support::qStringToPath(name + QStringLiteral("-vars.json")));
    }
}

void
applyGeneralVars(profiles::GeneralVars& generalVars,
                 const QJsonObject& contents)
{
    const auto* meta = generalVars.metaObject();
    for (auto i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        const auto property = meta->property(i);
        const auto value = contents.value(property.name());
        if (!property.isWritable() || value.isUndefined() || value.isNull()) {
            continue;
        }
        if (property.isEnumType()) {
            bool ok = false;
            const auto key = value.toString().toUtf8();
            const auto number =
              property.enumerator().keyToValue(key.constData(), &ok);
            if (ok) {
                property.write(&generalVars, number);
            }
        } else if (value.type() ==
                   QJsonValue::fromVariant(property.read(&generalVars))
                     .type()) {
            property.write(&generalVars, value.toVariant());
        }
    }
}

auto
readThemeVarsForTheme(const std::filesystem::path& themeVarsPath,
                      const std::filesystem::path& themePath,
                      const themes::ThemeFamily& themeFamily,
                      const QJsonObject* current = nullptr)
  -> QHash<QString, QHash<QString, QVariant>>
{
    QJsonObject contents;
    if (current != nullptr) {
        contents = *current;
    } else {
        try {
            contents = profiles::readJsonConfig(themeVarsPath);
        } catch (const std::exception& error) {
            spdlog::error("{}", error.what());
        }
    }

    QHash<QString, QVariantHash> result;
    for (const auto& [screen, entry] :
         themeFamily.getScreens().asKeyValueRange()) {
        if (entry.isAliased()) {
            continue;
        }
        const auto saved = contents.value(screen).toObject();
        if (!entry.getSettingsDefinition().isEmpty() || !saved.isEmpty()) {
            result.insert(screen,
                          entry.getThemeSettings().values(
                            themePath, screen, saved, current != nullptr));
        }
    }
    return result;
}

auto
readThemeVars(const std::filesystem::path& profileFolder,
              const QMap<QString, themes::ThemeFamily>& themeFamilies)
  -> QHash<QString, QHash<QString, QHash<QString, QVariant>>>
{
    auto vars = QHash<QString, QHash<QString, QHash<QString, QVariant>>>{};
    for (const auto& [name, themeFamily] : themeFamilies.asKeyValueRange()) {
        auto themePath = support::qStringToPath(themeFamily.getPath());
        auto screens = readThemeVarsForTheme(
          profileFolder /
            support::qStringToPath(name + QStringLiteral("-vars.json")),
          themePath,
          themeFamily);
        for (const auto& [screen, screenVars] : screens.asKeyValueRange()) {
            vars[screen][name] = screenVars;
        }
    }
    return vars;
}

void
ensureArenaOverlayThemeVars(
  QHash<QString, QHash<QString, QHash<QString, QVariant>>>& vars,
  const QMap<QString, themes::ThemeFamily>& themeFamilies)
{
    const auto addOverlayState = [](QHash<QString, QVariant>& screenVars,
                                    const QString& variant) {
        const auto prefix = QStringLiteral("arenaOverlay") + variant;
        for (const auto& suffix : { QStringLiteral("XNormalized"),
                                    QStringLiteral("YNormalized"),
                                    QStringLiteral("WidthNormalized"),
                                    QStringLiteral("HeightNormalized") }) {
            const auto key = prefix + suffix;
            if (!screenVars.contains(key)) {
                screenVars.insert(key, -1.0);
            }
        }
        const auto addDefault = [&screenVars, &prefix](const QString& suffix,
                                                       const QVariant& value) {
            const auto key = prefix + suffix;
            if (!screenVars.contains(key)) {
                screenVars.insert(key, value);
            }
        };
        addDefault(QStringLiteral("Visible"), true);
        addDefault(QStringLiteral("Expanded"),
                   variant == QStringLiteral("Result"));
        addDefault(QStringLiteral("ChatSelected"), false);
    };

    for (const auto& [themeName, themeFamily] :
         themeFamilies.asKeyValueRange()) {
        for (const auto& [screenName, screen] :
             themeFamily.getScreens().asKeyValueRange()) {
            if (screen.isAliased()) {
                continue;
            }
            if (screenName != QStringLiteral("k5") &&
                screenName != QStringLiteral("k7") &&
                screenName != QStringLiteral("k10") &&
                screenName != QStringLiteral("k9") &&
                screenName != QStringLiteral("k14") &&
                screenName != QStringLiteral("result") &&
                screenName != QStringLiteral("select")) {
                continue;
            }
            auto& screenVars = vars[screenName][themeName];
            if (screenName == QStringLiteral("k7")) {
                addOverlayState(screenVars, QStringLiteral("K7"));
                const auto k5 =
                  themeFamily.getScreens().constFind(QStringLiteral("k5"));
                if (k5 != themeFamily.getScreens().cend() && k5->isAliased()) {
                    addOverlayState(screenVars, QStringLiteral("K5"));
                }
            } else if (screenName == QStringLiteral("k9")) {
                addOverlayState(screenVars, QStringLiteral("K9"));
            } else if (screenName == QStringLiteral("k14")) {
                addOverlayState(screenVars, QStringLiteral("K14"));
                const auto k10 =
                  themeFamily.getScreens().constFind(QStringLiteral("k10"));
                if (k10 != themeFamily.getScreens().cend() &&
                    k10->isAliased()) {
                    addOverlayState(screenVars, QStringLiteral("K10"));
                }
            } else if (screenName == QStringLiteral("k5")) {
                addOverlayState(screenVars, QStringLiteral("K5"));
            } else if (screenName == QStringLiteral("k10")) {
                addOverlayState(screenVars, QStringLiteral("K10"));
            } else if (screenName == QStringLiteral("result")) {
                addOverlayState(screenVars, QStringLiteral("Result"));
            } else if (screenName == QStringLiteral("select")) {
                addOverlayState(screenVars, QStringLiteral("Select"));
            }
        }
    }
}

// I got this from cppreference
template<class T>
std::enable_if_t<not std::numeric_limits<T>::is_integer, bool>
equalWithinUlps(T x, T y, std::size_t n)
{
    // Since `epsilon()` is the gap size (ULP, unit in the last place)
    // of floating-point numbers in interval [1, 2), we can scale it to
    // the gap size in interval [2^e, 2^{e+1}), where `e` is the exponent
    // of `x` and `y`.

    // If `x` and `y` have different gap sizes (which means they have
    // different exponents), we take the smaller one. Taking the bigger
    // one is also reasonable, I guess.
    const T m = std::min(std::fabs(x), std::fabs(y));

    // Subnormal numbers have fixed exponent, which is `min_exponent - 1`.
    const int exp = m < std::numeric_limits<T>::min()
                      ? std::numeric_limits<T>::min_exponent - 1
                      : std::ilogb(m);

    // We consider `x` and `y` equal if the difference between them is
    // within `n` ULPs.
    return std::fabs(x - y) <=
           static_cast<double>(n) *
             std::ldexp(std::numeric_limits<T>::epsilon(), exp);
}

} // namespace

void
profiles::Vars::populateThemePropertyMap(
  QQmlPropertyMap& newThemeVars,
  QHash<QString, QHash<QString, QHash<QString, QVariant>>> themeVarsData)
{
    for (const auto& [screenName, themes] : themeVarsData.asKeyValueRange()) {
        auto screenPropertyMap = std::unique_ptr<QQmlPropertyMap>(
          support::createQmlPropertyMap(&newThemeVars));
        for (const auto& [themeName, vars] : themes.asKeyValueRange()) {
            auto propertyMap = std::unique_ptr<QQmlPropertyMap>(
              support::createQmlPropertyMap(screenPropertyMap.get()));
            propertyMap->insert(themeVarsData[screenName][themeName]);
            propertyMap->freeze();
            connect(
              propertyMap.get(),
              &QQmlPropertyMap::valueChanged,
              this,
              [this, screen = screenName, themeFamily = themeName](
                const QString& key, const QVariant& value) {
                  auto& ref = loadedThemeVars[screen][themeFamily][key];
                  // Skip write if assigning number to number and they are
                  // very close (ULP-based)
                  if ((ref.typeId() == QMetaType::Double ||
                       ref.typeId() == QMetaType::Float) &&
                      (value.typeId() == QMetaType::Double ||
                       ref.typeId() == QMetaType::Float)) {
                      const double oldVal = ref.toDouble();
                      const double newVal = value.toDouble();
                      constexpr std::size_t ulpsTolerance = 16;
                      if (equalWithinUlps(oldVal, newVal, ulpsTolerance)) {
                          return; // numerically equivalent within tolerance
                      }
                  } else {
                      // For non-numeric, avoid redundant writes
                      if (ref == value) {
                          return;
                      }
                  }
                  // Update cached value before writing
                  ref = value;
                  dirtyThemes.insert(themeFamily);
                  saveTimer.start();
              });
            screenPropertyMap->insert(
              themeName, QVariant::fromValue(propertyMap.release()));
        }
        newThemeVars.insert(screenName,
                            QVariant::fromValue(screenPropertyMap.release()));
    }
    for (const auto& screenName : newThemeVars.keys()) {
        for (const auto screenObj =
               newThemeVars[screenName].value<QQmlPropertyMap*>();
             const auto& themeName : screenObj->keys()) {
            if (screenName == "k7") {
                auto* k5Obj = newThemeVars["k5"].value<QQmlPropertyMap*>();
                if (k5Obj == nullptr) {
                    k5Obj = support::createQmlPropertyMap(&newThemeVars);
                    newThemeVars.insert("k5", QVariant::fromValue(k5Obj));
                }
                if (k5Obj->keys().contains(themeName)) {
                    continue;
                }
                k5Obj->insert(themeName, screenObj->value(themeName));
            } else if (screenName == "k7battle") {
                auto* k5battleObj =
                  newThemeVars["k5battle"].value<QQmlPropertyMap*>();
                if (k5battleObj == nullptr) {
                    k5battleObj = support::createQmlPropertyMap(&newThemeVars);
                    newThemeVars.insert("k5battle",
                                        QVariant::fromValue(k5battleObj));
                }
                if (k5battleObj->keys().contains(themeName)) {
                    continue;
                }
                k5battleObj->insert(themeName, screenObj->value(themeName));
            } else if (screenName == "k14") {
                auto* k10Obj = newThemeVars["k10"].value<QQmlPropertyMap*>();
                if (k10Obj == nullptr) {
                    k10Obj = support::createQmlPropertyMap(&newThemeVars);
                    newThemeVars.insert("k10", QVariant::fromValue(k10Obj));
                }
                if (k10Obj->keys().contains(themeName)) {
                    continue;
                }
                k10Obj->insert(themeName, screenObj->value(themeName));
            }
        }
    }
    for (const auto& screenName : newThemeVars.keys()) {
        newThemeVars[screenName].value<QQmlPropertyMap*>()->freeze();
    }
    newThemeVars.freeze();
}
void
profiles::Vars::reloadThemes(const QMap<QString, themes::ThemeFamily>& families)
{
    // Use current values even if the deferred writer hasn't reached disk.
    // Revalidate file and choice values against the replacement schema.
    decltype(loadedThemeVars) next;
    for (const auto& [name, family] : families.asKeyValueRange()) {
        const auto old = availableThemeFamilies.constFind(name);
        const bool same = old != availableThemeFamilies.cend() &&
                          old->getPath() == family.getPath();
        QJsonObject current;
        if (same) {
            for (const auto& [screen, values] :
                 std::as_const(loadedThemeVars).asKeyValueRange()) {
                if (values.contains(name)) {
                    if (*old == family) {
                        next[screen].insert(name, values.value(name));
                    } else {
                        current.insert(
                          screen,
                          QJsonObject::fromVariantHash(values.value(name)));
                    }
                }
            }
            if (*old == family) {
                continue;
            }
        }
        const auto values =
          readThemeVarsForTheme(profile->getPath().parent_path() /
                                  support::qStringToPath(name + "-vars.json"),
                                support::qStringToPath(family.getPath()),
                                family,
                                same ? &current : nullptr);
        for (const auto& [screen, data] : values.asKeyValueRange()) {
            next[screen].insert(name, data);
        }
    }
    ensureArenaOverlayThemeVars(next, families);
    // An open screen can outlive its catalog entry. Retain its variables
    // until the family is available again, without offering it in selectors.
    for (const auto& [screen, values] :
         std::as_const(loadedThemeVars).asKeyValueRange()) {
        for (const auto& [name, data] : values.asKeyValueRange()) {
            const auto family = families.constFind(name);
            if (family == families.cend() ||
                !family->getScreens().contains(screen)) {
                next[screen].insert(name, data);
            }
        }
    }
    flushWrites();
    availableThemeFamilies = families;
    auto* previous = themeVars;
    for (auto* map : previous->findChildren<QQmlPropertyMap*>()) {
        disconnect(map, nullptr, this, nullptr);
    }
    auto* replacement = support::createQmlPropertyMap(this);
    populateThemePropertyMap(*replacement, next);
    loadedThemeVars = std::move(next);
    themeVars = replacement;
    watchProfileFiles();
    previous->deleteLater();
    emit themeVarsChanged();
}

void
profiles::Vars::watchProfileFiles()
{
    const auto folder =
      support::pathToQString(profile->getPath().parent_path()) + "/";
    QSet<QString> files{ folder + "generalVars.json",
                         folder + "theme_config.json" };
    for (auto it = availableThemeFamilies.cbegin();
         it != availableThemeFamilies.cend();
         ++it) {
        files.insert(folder + it.key() + "-vars.json");
    }
    themes::AssetWatcher::instance().replace(this, files);
}

void
profiles::Vars::reloadProfileFiles(const QSet<QString>& paths)
{
    const auto folder =
      support::pathToQString(profile->getPath().parent_path()) + "/";
    for (const auto& path : paths) {
        if (!path.startsWith(folder) || !QFileInfo::exists(path)) {
            continue;
        }
        const auto file = path.sliced(folder.size());
        const auto suffix = QStringLiteral("-vars.json");
        const auto name =
          file.endsWith(suffix) ? file.chopped(suffix.size()) : QString{};
        if (file != "generalVars.json" && file != "theme_config.json" &&
            !availableThemeFamilies.contains(name)) {
            continue;
        }
        try {
            const auto values = writer.readExternalChange(path);
            if (!values) {
                continue;
            }
            if (file == "generalVars.json") {
                // Preserve binding notifications without scheduling a save.
                const QScopedValueRollback guard(applyingGeneralVars, true);
                applyGeneralVars(generalVars, *values);
            } else if (file == "theme_config.json") {
                applyThemeSelections(
                  *values, *profile->getThemeConfig(), availableThemeFamilies);
            } else {
                reloadThemeValues(name, *values);
            }
        } catch (const std::exception& error) {
            qWarning() << "Keeping previous profile settings" << path
                       << error.what();
        }
    }
}

void
profiles::Vars::reloadThemeValues(const QString& name,
                                  const QJsonObject& contents)
{
    const auto family = availableThemeFamilies.constFind(name);
    const auto next = readThemeVarsForTheme(
      {}, support::qStringToPath(family->getPath()), *family, &contents);
    for (const auto& [screen, values] : next.asKeyValueRange()) {
        auto* themes = themeVars->value(screen).value<QQmlPropertyMap*>();
        auto* map = themes != nullptr
                      ? themes->value(name).value<QQmlPropertyMap*>()
                      : nullptr;
        if (map == nullptr) {
            continue;
        }
        const auto saved = contents.value(screen).toObject();
        auto& current = loadedThemeVars[screen][name];
        for (const auto& [key, value] : values.asKeyValueRange()) {
            // Ignore keys outside the active schema and invalid edits that the
            // settings reader would otherwise replace with defaults.
            if (!map->contains(key) ||
                saved.value(key) != QJsonValue::fromVariant(value) ||
                current.value(key) == value) {
                continue;
            }
            current.insert(key, value);
            map->insert(key, value);
        }
    }
}

void
profiles::Vars::writeGeneralVars()
{
    if (applyingGeneralVars) {
        return;
    }
    generalDirty = true;
    saveTimer.start();
}

void
profiles::Vars::flushWrites()
{
    saveTimer.stop();
    const auto folder = profile->getPath().parent_path();
    if (generalDirty) {
        ::writeGeneralVars(writer, generalVars, folder);
        generalDirty = false;
    }
    for (const auto& name : std::exchange(dirtyThemes, {})) {
        QHash<QString, QHash<QString, QVariant>> values;
        for (auto it = loadedThemeVars.cbegin(); it != loadedThemeVars.cend();
             ++it) {
            if (it.value().contains(name)) {
                values.insert(it.key(), it.value().value(name));
            }
        }
        writeThemeVarsForTheme(
          writer, values, folder / support::qStringToPath(name + "-vars.json"));
    }
}

profiles::Vars::~Vars()
{
    try {
        flushWrites();
    } catch (const std::exception& error) {
        qWarning("Failed to save profile settings: %s", error.what());
    }
}

profiles::Vars::Vars(
  const Profile* initialProfile,
  ConfigWriter& configWriter,
  QMap<QString, themes::ThemeFamily> initialAvailableThemeFamilies,
  QList<QString> assetsPaths,
  QObject* parent)
  : QObject(parent)
  , generalVars(std::move(assetsPaths))
  , profile(initialProfile)
  , availableThemeFamilies(std::move(initialAvailableThemeFamilies))
  , loadedThemeVars(readThemeVars(initialProfile->getPath().parent_path(),
                                  this->availableThemeFamilies))
  , writer(configWriter)
{
    generalVars.setParent(this);
    saveTimer.setSingleShot(true);
    saveTimer.setInterval(200);
    connect(&saveTimer, &QTimer::timeout, this, &Vars::flushWrites);
    ensureArenaOverlayThemeVars(loadedThemeVars, this->availableThemeFamilies);
    writeThemeVars(
      writer, loadedThemeVars, initialProfile->getPath().parent_path());
    populateThemePropertyMap(*themeVars, loadedThemeVars);
    try {
        applyGeneralVars(
          generalVars,
          readJsonConfig(initialProfile->getPath().parent_path() /
                         "generalVars.json"));
    } catch (const std::exception& error) {
        spdlog::error("{}", error.what());
    }
    writeGeneralVars();
    watchProfileFiles();
    connect(&themes::AssetWatcher::instance(),
            &themes::AssetWatcher::changed,
            this,
            &Vars::reloadProfileFiles);
    for (auto i = generalVars.metaObject()->propertyOffset();
         i < generalVars.metaObject()->propertyCount();
         ++i) {
        if (!generalVars.metaObject()->property(i).isStored()) {
            continue;
        }
        connect(&generalVars,
                generalVars.metaObject()->property(i).notifySignal(),
                this,
                metaObject()->method(
                  metaObject()->indexOfMethod("writeGeneralVars()")));
    }
}
auto
profiles::Vars::getGeneralVars() -> GeneralVars*
{
    return &generalVars;
}
auto
profiles::Vars::getThemeVars() const -> QQmlPropertyMap*
{
    return themeVars;
}
