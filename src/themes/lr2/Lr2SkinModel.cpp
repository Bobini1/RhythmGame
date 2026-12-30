#include "Lr2SkinModel.h"
#include "themes/AssetWatcher.h"
#include "Lr2FontCache.h"

#include <QImageReader>
#include <QSet>
#include <QtConcurrentRun>
#include <algorithm>
#include <limits>
#include <utility>
#include <cstdlib>

namespace themes::lr2 {

namespace {

struct ChartAssetSourceUsage
{
    bool stageFile = false;
    bool backBmp = false;
    bool banner = false;

    [[nodiscard]] bool allKnown() const
    {
        return stageFile && backBmp && banner;
    }
};

void
includeChartAssetSpecialType(ChartAssetSourceUsage& usage, int specialType)
{
    switch (specialType) {
        case Lr2SrcImage::StageFile:
            usage.stageFile = true;
            break;
        case Lr2SrcImage::BackBmp:
            usage.backBmp = true;
            break;
        case Lr2SrcImage::Banner:
            usage.banner = true;
            break;
        default:
            break;
    }
}

void
includeChartAssetSourceUsage(ChartAssetSourceUsage& usage,
                             const QVariant& source,
                             int depth = 0);

void
includeChartAssetListUsage(ChartAssetSourceUsage& usage,
                           const QVariantList& sources,
                           int depth)
{
    for (const QVariant& child : sources) {
        includeChartAssetSourceUsage(usage, child, depth + 1);
        if (usage.allKnown()) {
            return;
        }
    }
}

void
includeChartAssetMapUsage(ChartAssetSourceUsage& usage,
                          const QVariantMap& source,
                          int depth)
{
    includeChartAssetSpecialType(
      usage, source.value(QStringLiteral("specialType")).toInt());
    includeChartAssetSourceUsage(
      usage, source.value(QStringLiteral("source")), depth + 1);
    includeChartAssetSourceUsage(
      usage, source.value(QStringLiteral("sources")), depth + 1);
    includeChartAssetSourceUsage(
      usage, source.value(QStringLiteral("imageSetSources")), depth + 1);
}

void
includeChartAssetSourceUsage(ChartAssetSourceUsage& usage,
                             const QVariant& source,
                             int depth)
{
    if (!source.isValid() || usage.allKnown() || depth > 4) {
        return;
    }

    if (source.canConvert<Lr2SrcImage>()) {
        const Lr2SrcImage image = source.value<Lr2SrcImage>();
        includeChartAssetSpecialType(usage, image.specialType);
        includeChartAssetListUsage(usage, image.imageSetSources, depth + 1);
        return;
    }
    if (source.canConvert<Lr2SrcBarGraph>()) {
        includeChartAssetSpecialType(
          usage, source.value<Lr2SrcBarGraph>().specialType);
        return;
    }
    if (source.canConvert<Lr2SrcBarImage>()) {
        const Lr2SrcBarImage barImage = source.value<Lr2SrcBarImage>();
        includeChartAssetSourceUsage(usage, barImage.source, depth + 1);
        includeChartAssetListUsage(usage, barImage.sources, depth + 1);
        return;
    }
    if (source.canConvert<Lr2SrcBarNumber>()) {
        includeChartAssetSourceUsage(
          usage, source.value<Lr2SrcBarNumber>().source, depth + 1);
        return;
    }
    if (source.canConvert<QVariantList>()) {
        includeChartAssetListUsage(usage, source.toList(), depth + 1);
        return;
    }
    if (source.canConvert<QVariantMap>()) {
        includeChartAssetMapUsage(usage, source.toMap(), depth + 1);
    }
}

ChartAssetSourceUsage
chartAssetSourceUsageForElements(const QList<Lr2Element>& elements)
{
    ChartAssetSourceUsage usage;
    for (const Lr2Element& element : elements) {
        includeChartAssetSourceUsage(usage, element.src);
        if (usage.allKnown()) {
            break;
        }
    }
    return usage;
}

bool
isFirstUseGameplayTimer(const int timer)
{
    return (timer >= 42 && timer <= 137) || timer == 247 ||
           (timer >= 446 && timer <= 448);
}

bool
hasFirstUseGameplayDestination(const QVariantList& destinations)
{
    return std::ranges::any_of(destinations, [](const QVariant& destination) {
        return destination.canConvert<Lr2Dst>() &&
               isFirstUseGameplayTimer(destination.value<Lr2Dst>().timer);
    });
}

void
appendUniquePreloadSource(QVariantList& result,
                          QSet<QString>& seen,
                          const QString& source)
{
    if (source.isEmpty() || seen.contains(source)) {
        return;
    }
    seen.insert(source);
    result.append(source);
}

void
appendPreloadImageSources(QVariantList& result,
                          QSet<QString>& seen,
                          const QVariant& source,
                          const int depth = 0)
{
    if (!source.isValid() || depth > 4) {
        return;
    }
    if (source.canConvert<Lr2SrcImage>()) {
        const auto image = source.value<Lr2SrcImage>();
        if (image.specialType == Lr2SrcImage::None) {
            appendUniquePreloadSource(result, seen, image.source);
        }
        for (const auto& child : image.imageSetSources) {
            appendPreloadImageSources(result, seen, child, depth + 1);
        }
        return;
    }
    if (source.canConvert<QVariantList>()) {
        for (const auto& child : source.toList()) {
            appendPreloadImageSources(result, seen, child, depth + 1);
        }
        return;
    }
    if (source.canConvert<QVariantMap>()) {
        const auto sourceMap = source.toMap();
        appendUniquePreloadSource(
          result, seen, sourceMap.value(QStringLiteral("source")).toString());
        appendPreloadImageSources(
          result,
          seen,
          sourceMap.value(QStringLiteral("imageSetSources")),
          depth + 1);
    }
}

QVariantList
gameplayPreloadSourcesForElements(const QList<Lr2Element>& elements)
{
    QVariantList result;
    QSet<QString> seen;
    for (const auto& element : elements) {
        const bool destinationTriggersOnGameplayEvent =
          hasFirstUseGameplayDestination(element.dsts);
        if (element.type == 0 && element.src.canConvert<Lr2SrcImage>()) {
            const auto source = element.src.value<Lr2SrcImage>();
            if (source.specialType == Lr2SrcImage::None &&
                (isFirstUseGameplayTimer(source.timer) ||
                 destinationTriggersOnGameplayEvent)) {
                appendPreloadImageSources(result, seen, element.src);
            }
            continue;
        }
        if (element.type == 1 && element.src.canConvert<Lr2SrcNumber>()) {
            const auto source = element.src.value<Lr2SrcNumber>();
            if (isFirstUseGameplayTimer(source.timer) ||
                destinationTriggersOnGameplayEvent) {
                appendUniquePreloadSource(result, seen, source.source);
            }
        }
    }
    return result;
}

bool
hasSelectChartRendererElement(const QList<Lr2Element>& elements)
{
    return std::ranges::any_of(
      std::as_const(elements), [](const Lr2Element& element) {
          return element.type == 11 || element.type == 12;
      });
}

bool
selectNumberUsesDifficultyState(int num)
{
    return num >= 45 && num <= 49;
}

bool
selectBarGraphUsesDifficultyState(int graphType)
{
    return graphType >= 5 && graphType <= 9;
}

bool
selectButtonUsesDifficultyState(bool button, int buttonId)
{
    return button && buttonId >= 91 && buttonId <= 96;
}

bool
sourceUsesSelectDifficultyState(const QVariant& source, int depth = 0);

bool
sourceListUsesSelectDifficultyState(const QVariantList& sources, int depth)
{
    for (const QVariant& child : sources) {
        if (sourceUsesSelectDifficultyState(child, depth + 1)) {
            return true;
        }
    }
    return false;
}

bool
sourceMapUsesSelectDifficultyState(const QVariantMap& source, int depth)
{
    if (selectNumberUsesDifficultyState(
          source.value(QStringLiteral("num")).toInt())) {
        return true;
    }
    if (selectBarGraphUsesDifficultyState(
          source.value(QStringLiteral("graphType")).toInt())) {
        return true;
    }
    if (selectButtonUsesDifficultyState(
          source.value(QStringLiteral("button")).toBool(),
          source.value(QStringLiteral("buttonId")).toInt())) {
        return true;
    }
    return sourceUsesSelectDifficultyState(
             source.value(QStringLiteral("source")), depth + 1) ||
           sourceUsesSelectDifficultyState(
             source.value(QStringLiteral("sources")), depth + 1) ||
           sourceUsesSelectDifficultyState(
             source.value(QStringLiteral("imageSetSources")), depth + 1);
}

bool
sourceUsesSelectDifficultyState(const QVariant& source, int depth)
{
    if (!source.isValid() || depth > 4) {
        return false;
    }

    if (source.canConvert<Lr2SrcNumber>()) {
        return selectNumberUsesDifficultyState(
          source.value<Lr2SrcNumber>().num);
    }
    if (source.canConvert<Lr2SrcBarGraph>()) {
        return selectBarGraphUsesDifficultyState(
          source.value<Lr2SrcBarGraph>().graphType);
    }
    if (source.canConvert<Lr2SrcImage>()) {
        const Lr2SrcImage image = source.value<Lr2SrcImage>();
        return selectButtonUsesDifficultyState(image.button, image.buttonId) ||
               sourceListUsesSelectDifficultyState(image.imageSetSources,
                                                   depth + 1);
    }
    if (source.canConvert<Lr2SrcBarImage>()) {
        const Lr2SrcBarImage barImage = source.value<Lr2SrcBarImage>();
        return sourceUsesSelectDifficultyState(barImage.source, depth + 1) ||
               sourceListUsesSelectDifficultyState(barImage.sources, depth + 1);
    }
    if (source.canConvert<Lr2SrcBarNumber>()) {
        return sourceUsesSelectDifficultyState(
          source.value<Lr2SrcBarNumber>().source, depth + 1);
    }
    if (source.canConvert<QVariantList>()) {
        return sourceListUsesSelectDifficultyState(source.toList(), depth + 1);
    }
    if (source.canConvert<QVariantMap>()) {
        return sourceMapUsesSelectDifficultyState(source.toMap(), depth + 1);
    }
    return false;
}

bool
hasSelectDifficultySourceElement(const QList<Lr2Element>& elements)
{
    return std::ranges::any_of(
      std::as_const(elements), [](const Lr2Element& element) {
          return sourceUsesSelectDifficultyState(element.src);
      });
}

bool
hasNowJudgeMaxGaugeVariant(const QList<Lr2Element>& elements, const int side)
{
    return std::ranges::any_of(elements, [side](const Lr2Element& element) {
        if (element.type != 0 || !element.src.canConvert<Lr2SrcImage>()) {
            return false;
        }
        const auto source = element.src.value<Lr2SrcImage>();
        return !element.dsts.isEmpty() && source.nowJudge &&
               source.side == side && source.judgementIndex == 6;
    });
}

QSet<int>
optionIdSet(const QVariantList& options)
{
    QSet<int> result;
    for (const QVariant& option : options) {
        bool ok = false;
        const int optionId = option.toInt(&ok);
        if (ok && optionId != 0) {
            result.insert(std::abs(optionId));
        }
    }
    return result;
}

bool
activeOptionChangeAffectsStructure(const QVariantList& before,
                                   const QVariantList& after,
                                   const QVariantList& conditionOptions)
{
    if (conditionOptions.isEmpty()) {
        return false;
    }

    const QSet<int> beforeIds = optionIdSet(before);
    const QSet<int> afterIds = optionIdSet(after);
    for (const int optionId : optionIdSet(conditionOptions)) {
        if (beforeIds.contains(optionId) != afterIds.contains(optionId)) {
            return true;
        }
    }
    return false;
}

int
firstSortId(const QVariantList& dsts)
{
    if (dsts.isEmpty()) {
        return 0;
    }

    const QVariant& first = dsts.first();
    return first.canConvert<Lr2Dst>() ? first.value<Lr2Dst>().sortId : 0;
}

int
staticNoteElementSortId(const QVariantList& noteDsts)
{
    int result = -1;
    for (const QVariant& laneDstsValue : noteDsts) {
        const auto laneDsts = laneDstsValue.toList();
        if (laneDsts.isEmpty()) {
            continue;
        }
        const int sortId = firstSortId(laneDsts);
        result = result < 0 || sortId < result ? sortId : result;
    }
    return result >= 0 ? result : 0;
}

bool
isSelectBarElement(const Lr2Element& element)
{
    return element.type == 4 || element.type == 5 || element.type == 13 ||
           (element.type == 3 && element.src.canConvert<Lr2SrcBarImage>());
}

double
selectBarElementLayer(const Lr2Element& element)
{
    if (element.type == 13) {
        return 0.20;
    }
    if (element.type == 4) {
        return 0.30;
    }
    if (element.type == 5) {
        return 0.60;
    }
    if (element.type != 3 || !element.src.canConvert<Lr2SrcBarImage>()) {
        return 0.0;
    }

    switch (element.src.value<Lr2SrcBarImage>().kind) {
        case Lr2SrcBarImage::BodyOff:
        case Lr2SrcBarImage::BodyOn:
            return 0.0;
        case Lr2SrcBarImage::Flash:
            return 0.10;
        case Lr2SrcBarImage::Lamp:
        case Lr2SrcBarImage::MyLamp:
        case Lr2SrcBarImage::RivalLamp:
            return 0.50;
        case Lr2SrcBarImage::Rank:
        case Lr2SrcBarImage::Rival:
            return 0.65;
        case Lr2SrcBarImage::Label:
            return 0.70;
        default:
            return 0.40;
    }
}

double
elementSortKey(const Lr2Element& element, int noteElementSortId)
{
    if (element.type == 8) {
        return noteElementSortId;
    }
    // A save between #SRC and #DST must not shift every existing delegate
    // twice. Unpositioned sources have no draw order yet.
    if (element.dsts.isEmpty()) {
        return std::numeric_limits<double>::infinity();
    }
    if (isSelectBarElement(element)) {
        return firstSortId(element.dsts) +
               selectBarElementLayer(element) * 0.001;
    }

    return firstSortId(element.dsts);
}

void
sortElementsByDrawOrder(QList<Lr2Element>& elements,
                        const QVariantList& noteDsts)
{
    const int noteElementSortId = staticNoteElementSortId(noteDsts);
    std::ranges::stable_sort(
      elements,
      [noteElementSortId](const Lr2Element& lhs, const Lr2Element& rhs) {
          return elementSortKey(lhs, noteElementSortId) <
                 elementSortKey(rhs, noteElementSortId);
      });
}

QVariantMap
findMouseCursorElement(const QList<Lr2Element>& elements)
{
    for (const auto& element : elements) {
        if (element.type != 0 || !element.src.canConvert<Lr2SrcImage>()) {
            continue;
        }

        const auto src = element.src.value<Lr2SrcImage>();
        if (!src.mouseCursor) {
            continue;
        }

        return { { "src", QVariant::fromValue(src) },
                 { "dsts", element.dsts } };
    }

    return {};
}

bool
hasMouseHoverElement(const QList<Lr2Element>& elements)
{
    for (const auto& element : elements) {
        if (element.type != 0 || !element.src.canConvert<Lr2SrcImage>()) {
            continue;
        }

        const auto src = element.src.value<Lr2SrcImage>();
        if (src.onMouse) {
            return true;
        }
    }

    return false;
}

int
scratchRotationSidesForElements(const QList<Lr2Element>& elements)
{
    int result = 0;
    for (const auto& element : elements) {
        if (element.type != 0 || element.dsts.isEmpty()) {
            continue;
        }
        const auto& dstValue = element.dsts.first();
        if (!dstValue.canConvert<Lr2Dst>()) {
            continue;
        }
        const auto dst = dstValue.value<Lr2Dst>();
        if (dst.op4 == 1 || dst.op4 == 2) {
            result |= dst.op4;
            if (result == 3) {
                return result;
            }
        }
    }
    return result;
}

void
prepareAssets(const Lr2SkinData& skinData,
              QThreadPool& assetPool,
              bool includeSheets)
{
    // Warm the same caches the delegates use. Keep the scene graph's first-hit
    // texture preload intact, as decoding alone doesn't upload a texture.
    QSet<QString> sheets;
    QStringList paths;
    for (const auto& element : skinData.elements) {
        if (element.type == 2) {
            const auto text = element.src.value<Lr2SrcText>();
            if (text.bitmapFont) {
                Lr2FontCache::instance().prefetch(text.fontPath, assetPool);
            }
        } else if (element.type == 4) {
            const auto bar = element.src.value<Lr2SrcBarText>();
            if (bar.bitmapFont) {
                Lr2FontCache::instance().prefetch(bar.fontPath, assetPool);
            }
        } else if (includeSheets && (element.type == 0 || element.type == 1)) {
            const auto path = element.type == 0
                                ? element.src.value<Lr2SrcImage>().source
                                : element.src.value<Lr2SrcNumber>().source;
            if (path.endsWith(".dds", Qt::CaseInsensitive) &&
                !sheets.contains(path)) {
                sheets.insert(path);
                paths.append(path);
            }
        }
    }
    if (!paths.isEmpty()) {
        assetPool.start([paths = std::move(paths)] {
            for (const auto& path : paths) {
                QImageReader reader(path, "dds");
                (void)reader.read();
            }
        });
    }
}

}

Lr2SkinModel::Lr2SkinModel(QObject* parent)
  : QAbstractListModel(parent)
{
    assetPool.setMaxThreadCount(2);
    connect(&themes::AssetWatcher::instance(),
            &themes::AssetWatcher::changed,
            this,
            [this](const QSet<QString>& paths) {
                if (dependencies.intersects(paths) ||
                    repairPaths.intersects(paths)) {
                    recompile = true;
                    requestAsyncLoad();
                }
            });
    connect(&loadWatcher,
            &QFutureWatcher<PreparedSkin>::finished,
            this,
            &Lr2SkinModel::handleAsyncLoadFinished);
}

int
Lr2SkinModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(currentElements.size());
}

QVariant
Lr2SkinModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= currentElements.size()) {
        return QVariant();
    }

    const auto& item = currentElements[index.row()];
    switch (role) {
        case TypeRole:
            return item.type;
        case SrcRole:
            return item.src;
        case DstsRole:
            return item.dsts;
        default:
            return QVariant();
    }
}

QHash<int, QByteArray>
Lr2SkinModel::roleNames() const
{
    return { { TypeRole, "type" }, { SrcRole, "src" }, { DstsRole, "dsts" } };
}

QString
Lr2SkinModel::csvPath() const
{
    return csvPathValue;
}

QVariantMap
Lr2SkinModel::settingValues() const
{
    return currentSettingValues;
}

QVariantList
Lr2SkinModel::activeOptions() const
{
    return currentActiveOptions;
}

int
Lr2SkinModel::startInput() const
{
    return startInputValue;
}

int
Lr2SkinModel::sceneTime() const
{
    return sceneTimeValue;
}

int
Lr2SkinModel::loadStart() const
{
    return loadStartValue;
}

int
Lr2SkinModel::loadEnd() const
{
    return loadEndValue;
}

int
Lr2SkinModel::playStart() const
{
    return playStartValue;
}

int
Lr2SkinModel::fadeOut() const
{
    return fadeOutValue;
}

int
Lr2SkinModel::finishMargin() const
{
    return finishMarginValue;
}

int
Lr2SkinModel::skip() const
{
    return skipValue;
}

int
Lr2SkinModel::skinWidth() const
{
    return skinWidthValue;
}

int
Lr2SkinModel::skinHeight() const
{
    return skinHeightValue;
}

QVariantList
Lr2SkinModel::effectiveActiveOptions() const
{
    return currentEffectiveActiveOptions;
}

QVariantList
Lr2SkinModel::usedOptions() const
{
    return currentUsedOptions;
}

QVariantList
Lr2SkinModel::usedElementOptions() const
{
    return currentUsedElementOptions;
}

QVariantList
Lr2SkinModel::conditionOptions() const
{
    return currentConditionOptions;
}

QVariantList
Lr2SkinModel::barLampVariants() const
{
    return currentBarLampVariants;
}

QVariantList
Lr2SkinModel::barLevelVariants() const
{
    return currentBarLevelVariants;
}

QVariantList
Lr2SkinModel::barRows() const
{
    return currentBarRows;
}

QVariantList
Lr2SkinModel::barBodyTypes() const
{
    return currentBarBodyTypes;
}

QVariantList
Lr2SkinModel::barTitleTypes() const
{
    return currentBarTitleTypes;
}

QVariantList
Lr2SkinModel::helpFiles() const
{
    return currentHelpFiles;
}

QVariantMap
Lr2SkinModel::mouseCursor() const
{
    return mouseCursorValue;
}

bool
Lr2SkinModel::hasMouseHover() const
{
    return hasMouseHoverValue;
}

int
Lr2SkinModel::scratchRotationSides() const
{
    return currentScratchRotationSides;
}

QString
Lr2SkinModel::transColor() const
{
    return transColorValue;
}

bool
Lr2SkinModel::hasTransColor() const
{
    return hasTransColorValue;
}

QString
Lr2SkinModel::laneCoverSource() const
{
    return laneCoverSourceValue;
}

bool
Lr2SkinModel::reloadBanner() const
{
    return reloadBannerValue;
}

bool
Lr2SkinModel::usesStageFileSource() const
{
    return usesStageFileSourceValue;
}

bool
Lr2SkinModel::usesBackBmpSource() const
{
    return usesBackBmpSourceValue;
}

bool
Lr2SkinModel::usesBannerSource() const
{
    return usesBannerSourceValue;
}

bool
Lr2SkinModel::usesSelectChartRenderer() const
{
    return usesSelectChartRendererValue;
}

bool
Lr2SkinModel::usesSelectDifficultySource() const
{
    return usesSelectDifficultySourceValue;
}

bool
Lr2SkinModel::hasNowJudgeMaxGaugeVariant1() const
{
    return hasNowJudgeMaxGaugeVariant1Value;
}

bool
Lr2SkinModel::hasNowJudgeMaxGaugeVariant2() const
{
    return hasNowJudgeMaxGaugeVariant2Value;
}

int
Lr2SkinModel::barCenter() const
{
    return barCenterValue;
}

int
Lr2SkinModel::barAvailableStart() const
{
    return barAvailableStartValue;
}

int
Lr2SkinModel::barAvailableEnd() const
{
    return barAvailableEndValue;
}

QVariantList
Lr2SkinModel::noteSources() const
{
    return currentNoteSources;
}

QVariantList
Lr2SkinModel::mineSources() const
{
    return currentMineSources;
}

QVariantList
Lr2SkinModel::lnStartSources() const
{
    return currentLnStartSources;
}

QVariantList
Lr2SkinModel::lnEndSources() const
{
    return currentLnEndSources;
}

QVariantList
Lr2SkinModel::lnBodySources() const
{
    return currentLnBodySources;
}

QVariantList
Lr2SkinModel::lnBodyActiveSources() const
{
    return currentLnBodyActiveSources;
}

QVariantList
Lr2SkinModel::autoNoteSources() const
{
    return currentAutoNoteSources;
}

QVariantList
Lr2SkinModel::autoMineSources() const
{
    return currentAutoMineSources;
}

QVariantList
Lr2SkinModel::autoLnStartSources() const
{
    return currentAutoLnStartSources;
}

QVariantList
Lr2SkinModel::autoLnEndSources() const
{
    return currentAutoLnEndSources;
}

QVariantList
Lr2SkinModel::autoLnBodySources() const
{
    return currentAutoLnBodySources;
}

QVariantList
Lr2SkinModel::autoLnBodyActiveSources() const
{
    return currentAutoLnBodyActiveSources;
}

QVariantList
Lr2SkinModel::noteDsts() const
{
    return currentNoteDsts;
}

QVariantList
Lr2SkinModel::lineSources() const
{
    return currentLineSources;
}

QVariantList
Lr2SkinModel::lineDsts() const
{
    return currentLineDsts;
}

QVariantList
Lr2SkinModel::gameplayPreloadSources() const
{
    return currentGameplayPreloadSources;
}

void
Lr2SkinModel::setCsvPath(const QString& path)
{
    if (csvPathValue == path) {
        return;
    }
    csvPathValue = path;
    emit csvPathChanged();
    loadSkin();
}

void
Lr2SkinModel::setSettingValues(const QVariantMap& values)
{
    if (currentSettingValues == values) {
        return;
    }
    currentSettingValues = values;
    emit settingValuesChanged();
    if (hasLoadedSkin) {
        optionsPending = true;
        requestAsyncLoad();
    } else {
        loadSkin();
    }
}

void
Lr2SkinModel::setActiveOptions(const QVariantList& options)
{
    if (currentActiveOptions == options) {
        return;
    }
    const bool needsReload =
      !hasLoadedSkin ||
      activeOptionChangeAffectsStructure(
        currentActiveOptions, options, currentConditionOptions);
    currentActiveOptions = options;
    emit activeOptionsChanged();
    if (needsReload || loadActive) {
        if (hasLoadedSkin) {
            optionsPending = true;
            requestAsyncLoad();
        } else {
            loadSkin();
        }
    }
}

void
Lr2SkinModel::loadSkin()
{
    ++requestedLoadGeneration;
    reloadPending = false;
    optionsPending = false;
    recompile = false;
    keepSceneTiming = false;
    randomChoices.clear();
    dependencies.clear();
    repairPaths.clear();
    themes::AssetWatcher::instance().clear(this);
    definitionValue = {};

    if (csvPathValue.isEmpty()) {
        beginResetModel();
        currentElements.clear();
        hasLoadedSkin = false;
        const bool metadataChanged =
          !currentEffectiveActiveOptions.isEmpty() ||
          !currentUsedOptions.isEmpty() ||
          !currentUsedElementOptions.isEmpty() ||
          !currentConditionOptions.isEmpty() ||
          !currentBarLampVariants.isEmpty() ||
          !currentBarLevelVariants.isEmpty() || !currentBarRows.isEmpty() ||
          !currentBarBodyTypes.isEmpty() || !currentBarTitleTypes.isEmpty() ||
          startInputValue != 0 || sceneTimeValue != 0 || loadStartValue != 0 ||
          loadEndValue != 0 || playStartValue != 2000 ||
          playOptions != Lr2PlayOptions{} || fadeOutValue != 0 ||
          finishMarginValue != 0 || skipValue != 0 || skinWidthValue != 640 ||
          skinHeightValue != 480 || !currentHelpFiles.isEmpty() ||
          !mouseCursorValue.isEmpty() || hasMouseHoverValue ||
          currentScratchRotationSides != 0 || transColorValue != "#000000" ||
          hasTransColorValue || reloadBannerValue || usesStageFileSourceValue ||
          usesBackBmpSourceValue || usesBannerSourceValue ||
          usesSelectChartRendererValue || usesSelectDifficultySourceValue ||
          hasNowJudgeMaxGaugeVariant1Value ||
          hasNowJudgeMaxGaugeVariant2Value || barCenterValue != 0 ||
          barAvailableStartValue != 0 || barAvailableEndValue != -1 ||
          !currentNoteSources.isEmpty() || !currentMineSources.isEmpty() ||
          !currentLnStartSources.isEmpty() || !currentLnEndSources.isEmpty() ||
          !currentLnBodySources.isEmpty() ||
          !currentLnBodyActiveSources.isEmpty() ||
          !currentAutoNoteSources.isEmpty() ||
          !currentAutoMineSources.isEmpty() ||
          !currentAutoLnStartSources.isEmpty() ||
          !currentAutoLnEndSources.isEmpty() ||
          !currentAutoLnBodySources.isEmpty() ||
          !currentAutoLnBodyActiveSources.isEmpty() ||
          !currentNoteDsts.isEmpty() || !currentLineSources.isEmpty() ||
          !currentLineDsts.isEmpty() ||
          !currentGameplayPreloadSources.isEmpty();
        currentEffectiveActiveOptions.clear();
        currentUsedOptions.clear();
        currentUsedElementOptions.clear();
        currentConditionOptions.clear();
        currentBarLampVariants.clear();
        currentBarLevelVariants.clear();
        currentBarRows.clear();
        currentBarBodyTypes.clear();
        currentBarTitleTypes.clear();
        currentHelpFiles.clear();
        mouseCursorValue.clear();
        hasMouseHoverValue = false;
        currentScratchRotationSides = 0;
        transColorValue = "#000000";
        hasTransColorValue = false;
        laneCoverSourceValue.clear();
        reloadBannerValue = false;
        usesStageFileSourceValue = false;
        usesBackBmpSourceValue = false;
        usesBannerSourceValue = false;
        usesSelectChartRendererValue = false;
        usesSelectDifficultySourceValue = false;
        hasNowJudgeMaxGaugeVariant1Value = false;
        hasNowJudgeMaxGaugeVariant2Value = false;
        startInputValue = 0;
        sceneTimeValue = 0;
        loadStartValue = 0;
        loadEndValue = 0;
        playStartValue = 2000;
        fadeOutValue = 0;
        playOptions = {};
        finishMarginValue = 0;
        skipValue = 0;
        skinWidthValue = 640;
        skinHeightValue = 480;
        barCenterValue = 0;
        barAvailableStartValue = 0;
        barAvailableEndValue = -1;
        currentNoteSources.clear();
        currentMineSources.clear();
        currentLnStartSources.clear();
        currentLnEndSources.clear();
        currentLnBodySources.clear();
        currentLnBodyActiveSources.clear();
        currentAutoNoteSources.clear();
        currentAutoMineSources.clear();
        currentAutoLnStartSources.clear();
        currentAutoLnEndSources.clear();
        currentAutoLnBodySources.clear();
        currentAutoLnBodyActiveSources.clear();
        currentNoteDsts.clear();
        currentLineSources.clear();
        currentLineDsts.clear();
        currentGameplayPreloadSources.clear();
        endResetModel();
        emit skinContentsChanged();
        if (metadataChanged) {
            emit skinMetadataChanged();
        }
        return;
    }

    definitionValue = Lr2SkinParser::compile(csvPathValue);
    const auto skinData = Lr2SkinParser::materialize(
      definitionValue, currentSettingValues, currentActiveOptions);
    prepareAssets(skinData, assetPool, !hasLoadedSkin);
    applySkinData(skinData);
}

void
Lr2SkinModel::requestAsyncLoad()
{
    ++requestedLoadGeneration;
    if (!definitionValue.isValid()) {
        loadSkin();
        return;
    }
    if (loadActive) {
        reloadPending = true;
        return;
    }
    startAsyncLoad();
}

void
Lr2SkinModel::startAsyncLoad()
{
    if (!definitionValue.isValid()) {
        return;
    }

    reloadPending = false;
    runningLoadGeneration = requestedLoadGeneration;
    loadActive = true;
    const auto definition = definitionValue;
    auto settingValues = currentSettingValues;
    if (recompile) {
        for (const auto& [key, choice] :
             std::as_const(randomChoices).asKeyValueRange()) {
            if (settingValues.value(key).toString() == "Random") {
                settingValues.insert(key, choice);
            }
        }
    }
    const auto activeOptions = currentActiveOptions;
    const auto path = recompile ? csvPathValue : QString{};
    loadWatcher.setFuture(
      QtConcurrent::run([definition, settingValues, activeOptions, path] {
          auto next =
            path.isEmpty() ? definition : Lr2SkinParser::compile(path);
          auto data =
            Lr2SkinParser::materialize(next, settingValues, activeOptions);
          // Keep the current skin responsive while a new option's bitmap
          // fonts are unpacked. Only publish the prepared generation.
          QThreadPool fonts;
          fonts.setMaxThreadCount(2);
          prepareAssets(data, fonts, false);
          fonts.waitForDone();
          return PreparedSkin{ std::move(next), std::move(data) };
      }));
}

void
Lr2SkinModel::handleAsyncLoadFinished()
{
    loadActive = false;
    if (runningLoadGeneration == requestedLoadGeneration) {
        const bool fromDisk = std::exchange(recompile, false);
        PreparedSkin prepared;
        try {
            prepared = loadWatcher.result();
        } catch (const std::exception& error) {
            qWarning() << "Keeping previous skin after load error"
                       << csvPathValue << error.what();
            if (fromDisk && optionsPending) {
                startAsyncLoad();
            }
            return;
        }
        auto& data = prepared.data;
        if (fromDisk &&
            (!prepared.definition.isValid() ||
             !(data.missingInputs - missingInputs).isEmpty() ||
             (!currentElements.isEmpty() && data.elements.isEmpty() &&
              data.noteSources.isEmpty()))) {
            // Keep watching newly introduced dependencies so creating a
            // missing include can repair this edit without another root save.
            repairPaths = data.dependencies;
            themes::AssetWatcher::instance().replace(
              this, dependencies | repairPaths);
            // Options may have changed during the compile. Apply those to
            // the last valid definition while the editor repairs the file.
            reloadPending = optionsPending;
            qWarning() << "Keeping previous skin after incomplete edit"
                       << csvPathValue;
        } else {
            definitionValue = std::move(prepared.definition);
            optionsPending = false;
            keepSceneTiming |= fromDisk;
            if (fromDisk) {
                repairPaths.clear();
                data.randomChoices.insert(randomChoices);
            }
            if (keepSceneTiming) {
                data.startInput = startInputValue;
                data.sceneTime = sceneTimeValue;
                data.loadStart = loadStartValue;
                data.loadEnd = loadEndValue;
                data.playStart = playStartValue;
                data.fadeOut = fadeOutValue;
                data.finishMargin = finishMarginValue;
                data.skip = skipValue;
            }
            applySkinData(data);
        }
    }
    if (reloadPending) {
        startAsyncLoad();
    }
}

void
Lr2SkinModel::applySkinData(const Lr2SkinData& skinData)
{
    dependencies = skinData.dependencies;
    missingInputs = skinData.missingInputs;
    randomChoices = skinData.randomChoices;
    themes::AssetWatcher::instance().replace(this, dependencies | repairPaths);
    auto elements = skinData.elements;
    sortElementsByDrawOrder(elements, skinData.noteDsts);
    const auto mouseCursor = findMouseCursorElement(skinData.elements);
    const bool hasMouseHover = hasMouseHoverElement(skinData.elements);
    const int scratchRotationSides =
      scratchRotationSidesForElements(skinData.elements);
    const ChartAssetSourceUsage chartAssetUsage =
      chartAssetSourceUsageForElements(skinData.elements);
    const bool usesSelectChartRenderer =
      hasSelectChartRendererElement(skinData.elements);
    const bool usesSelectDifficultySource =
      hasSelectDifficultySourceElement(skinData.elements);
    const bool hasNowJudgeMaxGaugeVariant1 =
      hasNowJudgeMaxGaugeVariant(skinData.elements, 1);
    const bool hasNowJudgeMaxGaugeVariant2 =
      hasNowJudgeMaxGaugeVariant(skinData.elements, 2);
    const auto gameplayPreloadSources =
      gameplayPreloadSourcesForElements(skinData.elements);
    const bool metadataChanged =
      startInputValue != skinData.startInput ||
      sceneTimeValue != skinData.sceneTime ||
      loadStartValue != skinData.loadStart ||
      loadEndValue != skinData.loadEnd ||
      playStartValue != skinData.playStart ||
      fadeOutValue != skinData.fadeOut || playOptions != skinData.playOptions ||
      finishMarginValue != skinData.finishMargin ||
      skipValue != skinData.skip || skinWidthValue != skinData.skinWidth ||
      skinHeightValue != skinData.skinHeight ||
      currentEffectiveActiveOptions != skinData.activeOptions ||
      currentUsedOptions != skinData.usedOptions ||
      currentUsedElementOptions != skinData.usedElementOptions ||
      currentConditionOptions != skinData.conditionOptions ||
      currentBarLampVariants != skinData.barLampVariants ||
      currentBarLevelVariants != skinData.barLevelVariants ||
      currentBarRows != skinData.barRows ||
      currentBarBodyTypes != skinData.barBodyTypes ||
      currentBarTitleTypes != skinData.barTitleTypes ||
      currentHelpFiles != skinData.helpFiles ||
      mouseCursorValue != mouseCursor || hasMouseHoverValue != hasMouseHover ||
      currentScratchRotationSides != scratchRotationSides ||
      transColorValue != skinData.transColor ||
      hasTransColorValue != skinData.hasTransColor ||
      laneCoverSourceValue != skinData.laneCoverSource ||
      reloadBannerValue != skinData.reloadBanner ||
      usesStageFileSourceValue != chartAssetUsage.stageFile ||
      usesBackBmpSourceValue != chartAssetUsage.backBmp ||
      usesBannerSourceValue != chartAssetUsage.banner ||
      usesSelectChartRendererValue != usesSelectChartRenderer ||
      usesSelectDifficultySourceValue != usesSelectDifficultySource ||
      hasNowJudgeMaxGaugeVariant1Value != hasNowJudgeMaxGaugeVariant1 ||
      hasNowJudgeMaxGaugeVariant2Value != hasNowJudgeMaxGaugeVariant2 ||
      barCenterValue != skinData.barCenter ||
      barAvailableStartValue != skinData.barAvailableStart ||
      barAvailableEndValue != skinData.barAvailableEnd ||
      currentNoteSources != skinData.noteSources ||
      currentMineSources != skinData.mineSources ||
      currentLnStartSources != skinData.lnStartSources ||
      currentLnEndSources != skinData.lnEndSources ||
      currentLnBodySources != skinData.lnBodySources ||
      currentLnBodyActiveSources != skinData.lnBodyActiveSources ||
      currentAutoNoteSources != skinData.autoNoteSources ||
      currentAutoMineSources != skinData.autoMineSources ||
      currentAutoLnStartSources != skinData.autoLnStartSources ||
      currentAutoLnEndSources != skinData.autoLnEndSources ||
      currentAutoLnBodySources != skinData.autoLnBodySources ||
      currentAutoLnBodyActiveSources != skinData.autoLnBodyActiveSources ||
      currentNoteDsts != skinData.noteDsts ||
      currentLineSources != skinData.lineSources ||
      currentLineDsts != skinData.lineDsts ||
      currentGameplayPreloadSources != gameplayPreloadSources;
    startInputValue = skinData.startInput;
    sceneTimeValue = skinData.sceneTime;
    loadStartValue = skinData.loadStart;
    loadEndValue = skinData.loadEnd;
    playStartValue = skinData.playStart;
    fadeOutValue = skinData.fadeOut;
    playOptions = skinData.playOptions;
    finishMarginValue = skinData.finishMargin;
    skipValue = skinData.skip;
    skinWidthValue = skinData.skinWidth;
    skinHeightValue = skinData.skinHeight;
    currentEffectiveActiveOptions = skinData.activeOptions;
    currentUsedOptions = skinData.usedOptions;
    currentUsedElementOptions = skinData.usedElementOptions;
    currentConditionOptions = skinData.conditionOptions;
    currentBarLampVariants = skinData.barLampVariants;
    currentBarLevelVariants = skinData.barLevelVariants;
    currentBarRows = skinData.barRows;
    currentBarBodyTypes = skinData.barBodyTypes;
    currentBarTitleTypes = skinData.barTitleTypes;
    currentHelpFiles = skinData.helpFiles;
    mouseCursorValue = mouseCursor;
    hasMouseHoverValue = hasMouseHover;
    currentScratchRotationSides = scratchRotationSides;
    transColorValue = skinData.transColor;
    hasTransColorValue = skinData.hasTransColor;
    laneCoverSourceValue = skinData.laneCoverSource;
    reloadBannerValue = skinData.reloadBanner;
    usesStageFileSourceValue = chartAssetUsage.stageFile;
    usesBackBmpSourceValue = chartAssetUsage.backBmp;
    usesBannerSourceValue = chartAssetUsage.banner;
    usesSelectChartRendererValue = usesSelectChartRenderer;
    usesSelectDifficultySourceValue = usesSelectDifficultySource;
    hasNowJudgeMaxGaugeVariant1Value = hasNowJudgeMaxGaugeVariant1;
    hasNowJudgeMaxGaugeVariant2Value = hasNowJudgeMaxGaugeVariant2;
    barCenterValue = skinData.barCenter;
    barAvailableStartValue = skinData.barAvailableStart;
    barAvailableEndValue = skinData.barAvailableEnd;
    currentNoteSources = skinData.noteSources;
    currentMineSources = skinData.mineSources;
    currentLnStartSources = skinData.lnStartSources;
    currentLnEndSources = skinData.lnEndSources;
    currentLnBodySources = skinData.lnBodySources;
    currentLnBodyActiveSources = skinData.lnBodyActiveSources;
    currentAutoNoteSources = skinData.autoNoteSources;
    currentAutoMineSources = skinData.autoMineSources;
    currentAutoLnStartSources = skinData.autoLnStartSources;
    currentAutoLnEndSources = skinData.autoLnEndSources;
    currentAutoLnBodySources = skinData.autoLnBodySources;
    currentAutoLnBodyActiveSources = skinData.autoLnBodyActiveSources;
    currentNoteDsts = skinData.noteDsts;
    currentLineSources = skinData.lineSources;
    currentLineDsts = skinData.lineDsts;
    currentGameplayPreloadSources = gameplayPreloadSources;
    const bool elementsChanged = applyElements(std::move(elements));
    if (elementsChanged || metadataChanged) {
        emit skinContentsChanged();
    }
    if (metadataChanged) {
        emit skinMetadataChanged();
    }
    hasLoadedSkin = true;
    emit skinLoaded();
}

bool
Lr2SkinModel::applyElements(QList<Lr2Element> elements)
{
    const int oldSize = static_cast<int>(currentElements.size());
    const int newSize = static_cast<int>(elements.size());
    const int commonSize = std::min(oldSize, newSize);
    bool changed = oldSize != newSize;
    for (int row = 0; row < commonSize;) {
        if (currentElements[row] == elements[row]) {
            ++row;
            continue;
        }
        changed = true;
        const int first = row;
        do {
            currentElements[row] = std::move(elements[row]);
            ++row;
        } while (row < commonSize && currentElements[row] != elements[row]);
        emit dataChanged(
          index(first), index(row - 1), { TypeRole, SrcRole, DstsRole });
    }

    if (newSize < oldSize) {
        beginRemoveRows({}, newSize, oldSize - 1);
        currentElements.erase(currentElements.begin() + newSize,
                              currentElements.end());
        endRemoveRows();
    } else if (newSize > oldSize) {
        beginInsertRows({}, oldSize, newSize - 1);
        currentElements.reserve(newSize);
        for (int row = oldSize; row < newSize; ++row) {
            currentElements.append(std::move(elements[row]));
        }
        endInsertRows();
    }
    return changed;
}

} // namespace themes::lr2
