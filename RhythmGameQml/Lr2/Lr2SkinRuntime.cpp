#include "Lr2SkinRuntime.h"

#include "Lr2SkinElementActiveOptionsState.h"
#include "Lr2SkinElementNumberState.h"
#include "Lr2SkinElementTimerState.h"
#include "Lr2SkinTimerState.h"
#include "themes/lr2/Lr2SkinModel.h"
#include "themes/lr2/Lr2SkinParser.h"

#include <QVariantMap>

#include <cmath>
#include <limits>
#include <utility>

namespace qml::lr2 {
namespace rt = qml::lr2::runtime;

namespace {

bool
sameReal(qreal lhs, qreal rhs)
{
    return std::abs(lhs - rhs) <= 0.0001;
}

bool
sourceHasBarDistributionGraphAnimation(const rt::Source& source)
{
    const int segmentCount = source.graphType == 0 ? 11 : 28;
    const int frameCount = std::max(1, source.divX) * std::max(1, source.divY);
    return source.valid && source.cycle > 0 &&
           std::max(1, frameCount / segmentCount) > 1;
}

bool
chartSourceHasRevealDelay(int type, const QVariant& sourceValue)
{
    using themes::lr2::Lr2SrcBpmChart;
    using themes::lr2::Lr2SrcNoteChart;

    if (type == 11 && sourceValue.canConvert<Lr2SrcNoteChart>()) {
        return sourceValue.value<Lr2SrcNoteChart>().delay > 0;
    }
    if (type == 12 && sourceValue.canConvert<Lr2SrcBpmChart>()) {
        return sourceValue.value<Lr2SrcBpmChart>().delay > 0;
    }
    return false;
}

QVector<int>
activeOptionIdsForDst(const rt::Dst& dst)
{
    QVector<int> result;
    const int ops[3] = { dst.op1, dst.op2, dst.op3 };
    for (int op : ops) {
        const int id = std::abs(op);
        if (id == 0 || result.contains(id)) {
            continue;
        }
        result.append(id);
    }
    return result;
}

QVariantList
activeOptionsForMatchedDst(const rt::Dst& dst)
{
    int ids[3] = { 0, 0, 0 };
    int count = 0;
    const int ops[3] = { dst.op1, dst.op2, dst.op3 };
    for (int op : ops) {
        if (op <= 0) {
            continue;
        }
        const int id = std::abs(op);
        bool duplicate = false;
        for (int i = 0; i < count; ++i) {
            duplicate = duplicate || ids[i] == id;
        }
        if (!duplicate && count < 3) {
            ids[count++] = id;
        }
    }

    if (count == 0) {
        return {};
    }

    std::ranges::sort(ids);
    QVariantList result;
    result.reserve(count);
    for (int id : ids) {
        if (id != 0) {
            result.append(id);
        }
    }
    return result;
}

bool
selectNumberUsesFocusedState(int num)
{
    return num == 42 || num == 96 || (num >= 45 && num <= 49) ||
           (num >= 70 && num <= 116) || num == 128 || num == 150 ||
           num == 152 || num == 154 || (num >= 179 && num <= 182) ||
           (num >= 200 && num <= 242) || num == 290 || num == 291 ||
           num == 300 || (num >= 320 && num <= 330) ||
           (num >= 350 && num <= 368) || (num >= 410 && num <= 427) ||
           num == 1163 || num == 1164 || (num >= 1312 && num <= 1327);
}

} // namespace

Lr2SkinRuntime::Lr2SkinRuntime(QObject* parent)
  : QObject(parent)
{
}

QObject*
Lr2SkinRuntime::skinModel() const
{
    return skinModelValue;
}

void
Lr2SkinRuntime::setSkinModel(QObject* model)
{
    auto* typedModel = qobject_cast<QAbstractItemModel*>(model);
    if (skinModelValue == typedModel) {
        return;
    }
    skinModelValue = typedModel;
    reconnectSkinModel();
    emit skinModelChanged();
    rebuildDescriptors();
}

QList<int>
Lr2SkinRuntime::runtimeActiveOptions() const
{
    return currentRuntimeActiveOptions;
}

void
Lr2SkinRuntime::setRuntimeActiveOptions(const QList<int>& value)
{
    if (currentRuntimeActiveOptions == value) {
        return;
    }
    const QSet<int> nextActiveOptionSet = rt::activeOptionSet(value);
    QVector<int> changedOptionIds;
    changedOptionIds.reserve(activeOptionSetValue.size() +
                             nextActiveOptionSet.size());
    for (int optionId : std::as_const(activeOptionSetValue)) {
        if (!nextActiveOptionSet.contains(optionId)) {
            changedOptionIds.append(optionId);
        }
    }
    for (int optionId : nextActiveOptionSet) {
        if (!activeOptionSetValue.contains(optionId)) {
            changedOptionIds.append(optionId);
        }
    }

    currentRuntimeActiveOptions = value;
    activeOptionSetValue = nextActiveOptionSet;
    if (!changedOptionIds.isEmpty()) {
        refreshActiveOptions(changedOptionIds);
    }
    emit runtimeActiveOptionsChanged();
}

Lr2SkinTimerState*
Lr2SkinRuntime::timerState() const
{
    return timerStateValue;
}

void
Lr2SkinRuntime::setTimerState(Lr2SkinTimerState* value)
{
    if (timerStateValue == value) {
        return;
    }
    timerStateValue = value;
    reconnectTimerState();
    emit timerStateChanged();
    rebuildDescriptors();
}

QString
Lr2SkinRuntime::screenKey() const
{
    return screenKeyValue;
}

void
Lr2SkinRuntime::setScreenKey(const QString& value)
{
    if (screenKeyValue == value) {
        return;
    }
    screenKeyValue = value;
    emit screenKeyChanged();
    rebuildDescriptors();
}

bool
Lr2SkinRuntime::gameplayScreen() const
{
    return gameplayScreenValue;
}

void
Lr2SkinRuntime::setGameplayScreen(bool value)
{
    if (gameplayScreenValue == value) {
        return;
    }
    gameplayScreenValue = value;
    emit gameplayScreenChanged();
    rebuildDescriptors();
}

qreal
Lr2SkinRuntime::selectBarElementSortBase() const
{
    return selectBarElementSortBaseValue;
}

void
Lr2SkinRuntime::setSelectBarElementSortBase(qreal value)
{
    if (!std::isfinite(value)) {
        value = 0.0;
    }
    if (sameReal(selectBarElementSortBaseValue, value)) {
        return;
    }
    selectBarElementSortBaseValue = value;
    emit selectBarElementSortBaseChanged();
    updateSelectBarElementSortZ();
}

QVariantList
Lr2SkinRuntime::elementDescriptors() const
{
    QVariantList result;
    result.reserve(descriptors.size());
    for (const ElementDescriptor& descriptor : descriptors) {
        result.append(QVariant::fromValue(
          static_cast<const Lr2SkinElementDescriptorValue&>(descriptor)));
    }
    return result;
}

int
Lr2SkinRuntime::descriptorRevision() const
{
    return descriptorRevisionValue;
}

QVariantList
Lr2SkinRuntime::elementTimerStates() const
{
    QVariantList result;
    result.reserve(currentElementTimerStates.size());
    for (Lr2SkinElementTimerState* state : currentElementTimerStates) {
        result.append(QVariant::fromValue(static_cast<QObject*>(state)));
    }
    return result;
}

QVariantList
Lr2SkinRuntime::noteDstTimerFires() const
{
    return currentNoteDstTimerFires;
}

QVariantList
Lr2SkinRuntime::lineDstTimerFires() const
{
    return currentLineDstTimerFires;
}

Lr2SkinElementDescriptorValue
Lr2SkinRuntime::descriptor(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr)
             ? static_cast<const Lr2SkinElementDescriptorValue&>(*descriptor)
             : Lr2SkinElementDescriptorValue{};
}

QVariantList
Lr2SkinRuntime::elementActiveOptionsForElement(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr) ? descriptor->elementActiveOptions
                                   : QVariantList{};
}

Lr2SkinElementActiveOptionsState*
Lr2SkinRuntime::elementActiveOptionsState(int index) const
{
    return index >= 0 && index < elementActiveOptionsStates.size()
             ? elementActiveOptionsStates.at(index)
             : nullptr;
}

Lr2TimelineStateValue
Lr2SkinRuntime::staticStateForElement(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    if ((descriptor == nullptr) || !descriptor->staticState.valid ||
        descriptor->dsts.isEmpty()) {
        return {};
    }
    if (descriptor->dstAnalysis.usesActiveOptions &&
        !rt::allOpsMatch(descriptor->dsts.front(), activeOptionSetValue)) {
        return {};
    }
    return descriptor->staticState;
}

Lr2TimelineStateValue
Lr2SkinRuntime::stateForElement(int index, int skinTime) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    if (descriptor == nullptr) {
        return {};
    }
    return rt::currentState(descriptor->dsts,
                            skinTime,
                            descriptor->timers.dstTimerFire,
                            activeOptionSetValue);
}

Lr2TimelineStateValue
Lr2SkinRuntime::sliderTrackStateForElement(int index, int skinTime) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    if (descriptor == nullptr) {
        return {};
    }
    const rt::State base = rt::currentState(descriptor->dsts,
                                            skinTime,
                                            descriptor->timers.dstTimerFire,
                                            activeOptionSetValue);
    return rt::sliderTrackState(descriptor->source, base);
}

Lr2TimelineStateValue
Lr2SkinRuntime::noteDstState(int index, int skinTime) const
{
    return stateForLane(
      noteLaneDescriptors, currentNoteDstTimerFires, index, skinTime);
}

Lr2TimelineStateValue
Lr2SkinRuntime::lineDstState(int index, int skinTime) const
{
    return stateForLane(
      lineLaneDescriptors, currentLineDstTimerFires, index, skinTime);
}

Lr2TimelineStateValue
Lr2SkinRuntime::noteDstStateForTimerFire(int index,
                                         int skinTime,
                                         int timerFire) const
{
    return stateForLaneWithTimerFire(
      noteLaneDescriptors, index, skinTime, timerFire);
}

Lr2TimelineStateValue
Lr2SkinRuntime::lineDstStateForTimerFire(int index,
                                         int skinTime,
                                         int timerFire) const
{
    return stateForLaneWithTimerFire(
      lineLaneDescriptors, index, skinTime, timerFire);
}

bool
Lr2SkinRuntime::noteDstStateUsesSkinTime(int index) const
{
    return laneStateUsesSkinTime(noteLaneDescriptors, index);
}

bool
Lr2SkinRuntime::lineDstStateUsesSkinTime(int index) const
{
    return laneStateUsesSkinTime(lineLaneDescriptors, index);
}

int
Lr2SkinRuntime::dstTimerFire(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr) ? descriptor->timers.dstTimerFire : -1;
}

int
Lr2SkinRuntime::srcTimerFire(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr) ? descriptor->timers.srcTimerFire : -1;
}

bool
Lr2SkinRuntime::dstTimerCanFire(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr) ? descriptor->timers.dstTimerCanFire : false;
}

bool
Lr2SkinRuntime::srcTimerCanFire(int index) const
{
    const ElementDescriptor* descriptor = descriptorAt(index);
    return (descriptor != nullptr) ? descriptor->timers.srcTimerCanFire : false;
}

QObject*
Lr2SkinRuntime::elementTimerState(int index) const
{
    return index >= 0 && index < currentElementTimerStates.size()
             ? currentElementTimerStates.at(index)
             : nullptr;
}

Lr2SkinElementNumberState*
Lr2SkinRuntime::elementNumberState(int index) const
{
    return index >= 0 && index < elementNumberStates.size()
             ? elementNumberStates.at(index)
             : nullptr;
}

void
Lr2SkinRuntime::refreshGameplayNumbers(int dirtyMask)
{
    dirtyMask &= 0xff;
    if (dirtyMask == 0 || elementNumberStates.isEmpty()) {
        return;
    }

    if (numberRefreshIndexMarks.size() < elementNumberStates.size()) {
        numberRefreshIndexMarks.fill(0, elementNumberStates.size());
    }
    if (numberRefreshMark == std::numeric_limits<int>::max()) {
        numberRefreshIndexMarks.fill(0);
        numberRefreshMark = 1;
    } else {
        ++numberRefreshMark;
    }

    for (int bit = 0;
         bit < static_cast<int>(numberDescriptorIndexesByDependency.size());
         ++bit) {
        if ((dirtyMask & (1 << bit)) == 0) {
            continue;
        }
        for (int index :
             numberDescriptorIndexesByDependency[static_cast<std::size_t>(
               bit)]) {
            if (index < 0 || index >= elementNumberStates.size() ||
                index >= descriptors.size() ||
                !descriptors[index].elementActive ||
                numberRefreshIndexMarks[index] == numberRefreshMark) {
                continue;
            }
            numberRefreshIndexMarks[index] = numberRefreshMark;
            elementNumberStates[index]->refresh();
        }
    }
}

bool
Lr2SkinRuntime::noteFieldUsesActiveOptions() const
{
    return currentNoteFieldUsesActiveOptions;
}

bool
Lr2SkinRuntime::usesGameplayHitEvents() const
{
    return currentUsesGameplayHitEvents;
}

void
Lr2SkinRuntime::rebuildDescriptors()
{
    const bool previousNoteFieldUsesActiveOptions =
      currentNoteFieldUsesActiveOptions;
    const bool previousUsesGameplayHitEvents = currentUsesGameplayHitEvents;
    descriptors.clear();
    activeOptionDescriptorIndexes.clear();
    activeOptionDescriptorIndexesByOption.clear();
    activeOptionRefreshIndexMarks.clear();
    activeOptionRefreshMark = 0;
    timerDescriptorIndexes.clear();
    selectInfoTimerDescriptorIndexes.clear();
    timerDescriptorIndexesByTimer.clear();
    noteFieldTimerIds.clear();
    noteLaneDescriptors.clear();
    lineLaneDescriptors.clear();
    currentNoteFieldUsesActiveOptions = false;
    currentUsesGameplayHitEvents = false;
    for (QVector<int>& indexes : numberDescriptorIndexesByDependency) {
        indexes.clear();
    }
    numberRefreshIndexMarks.clear();
    numberRefreshMark = 0;

    const auto* model = skinModelValue.data();
    if (model == nullptr) {
        resetElementTimerStates();
        resetElementNumberStates();
        resetElementActiveOptionsStates();
        if (currentNoteFieldUsesActiveOptions !=
            previousNoteFieldUsesActiveOptions) {
            emit noteFieldUsesActiveOptionsChanged();
        }
        if (currentUsesGameplayHitEvents != previousUsesGameplayHitEvents) {
            emit usesGameplayHitEventsChanged();
        }
        notifyElementDataChanged();
        updateNoteFieldTimerFires();
        return;
    }

    const QVariantList noteDsts = modelListProperty("noteDsts");
    const QVariantList lineDsts = modelListProperty("lineDsts");
    noteLaneDescriptors.reserve(noteDsts.size());
    for (const QVariant& dsts : noteDsts) {
        LaneDescriptor descriptor = buildLaneDescriptor(dsts);
        if (descriptor.analysis.usesDynamicTimer &&
            descriptor.analysis.firstTimer != 0) {
            noteFieldTimerIds.insert(descriptor.analysis.firstTimer);
        }
        noteLaneDescriptors.append(std::move(descriptor));
    }
    lineLaneDescriptors.reserve(lineDsts.size());
    for (const QVariant& dsts : lineDsts) {
        LaneDescriptor descriptor = buildLaneDescriptor(dsts);
        if (descriptor.analysis.usesDynamicTimer &&
            descriptor.analysis.firstTimer != 0) {
            noteFieldTimerIds.insert(descriptor.analysis.firstTimer);
        }
        lineLaneDescriptors.append(std::move(descriptor));
    }

    const int rows = model->rowCount();
    descriptors.reserve(rows);
    ensureElementTimerStateCount(rows);
    ensureElementNumberStateCount(rows);
    ensureElementActiveOptionsStateCount(rows);
    for (int row = 0; row < rows; ++row) {
        const int type = modelData(row, "type").toInt();
        const QVariant source = modelData(row, "src");
        const QVariantList dsts = rt::readVariantList(modelData(row, "dsts"));
        ElementDescriptor descriptor =
          buildDescriptor(row, type, source, dsts, noteDsts);
        const int numberDependencyMask =
          gameplayScreenValue && type == 1
            ? rt::gameplayNumberDependencyMask(descriptor.source)
            : 0;
        elementNumberStates[row]->setDependencyMask(numberDependencyMask);
        for (int bit = 0;
             bit < static_cast<int>(numberDescriptorIndexesByDependency.size());
             ++bit) {
            if ((numberDependencyMask & (1 << bit)) != 0) {
                numberDescriptorIndexesByDependency[static_cast<std::size_t>(
                                                      bit)]
                  .append(row);
            }
        }
        currentUsesGameplayHitEvents =
          currentUsesGameplayHitEvents ||
          (gameplayScreenValue && rt::elementTypeUsesGameplayHitEvents(type));
        const bool usesGeneralTimer =
          (descriptor.usesDynamicDstTimer && descriptor.dstTimer != 11) ||
          (descriptor.usesDynamicSrcTimer && descriptor.srcTimer != 11);
        const bool usesSelectInfoTimer =
          descriptor.dstTimer == 11 || descriptor.srcTimer == 11;
        if (descriptor.dstAnalysis.usesActiveOptions &&
            !descriptor.dsts.isEmpty()) {
            activeOptionDescriptorIndexes.append(row);
            for (int optionId :
                 activeOptionIdsForDst(descriptor.dsts.front())) {
                activeOptionDescriptorIndexesByOption[optionId].append(row);
            }
        }
        if (usesGeneralTimer) {
            timerDescriptorIndexes.append(row);
            if (descriptor.usesDynamicDstTimer && descriptor.dstTimer != 11) {
                timerDescriptorIndexesByTimer[descriptor.dstTimer].append(row);
            }
            if (descriptor.usesDynamicSrcTimer && descriptor.srcTimer != 11) {
                timerDescriptorIndexesByTimer[descriptor.srcTimer].append(row);
            }
        }
        if (usesSelectInfoTimer) {
            selectInfoTimerDescriptorIndexes.append(row);
        }
        descriptors.append(std::move(descriptor));
        updateElementTimerState(row, descriptors.constLast().timers);
        updateElementActiveOptionsState(
          row,
          descriptors.constLast().elementActiveOptions,
          descriptors.constLast().elementActive);
    }
    for (int row = rows; row < currentElementTimerStates.size(); ++row) {
        updateElementTimerState(row, TimerSnapshot{});
    }
    for (int row = rows; row < elementNumberStates.size(); ++row) {
        elementNumberStates[row]->setDependencyMask(0);
    }
    for (int row = rows; row < elementActiveOptionsStates.size(); ++row) {
        updateElementActiveOptionsState(row, QVariantList{}, false);
    }

    const QVector<LaneDescriptor>* laneCollections[] = {
        &noteLaneDescriptors,
        &lineLaneDescriptors,
    };
    for (const QVector<LaneDescriptor>* collection : laneCollections) {
        for (const LaneDescriptor& descriptor : *collection) {
            currentNoteFieldUsesActiveOptions =
              currentNoteFieldUsesActiveOptions ||
              descriptor.analysis.usesActiveOptions;
        }
    }

    if (currentNoteFieldUsesActiveOptions !=
        previousNoteFieldUsesActiveOptions) {
        emit noteFieldUsesActiveOptionsChanged();
    }
    if (currentUsesGameplayHitEvents != previousUsesGameplayHitEvents) {
        emit usesGameplayHitEventsChanged();
    }
    notifyElementDataChanged();
    updateNoteFieldTimerFires();
}

void
Lr2SkinRuntime::updateTimerFires()
{
    updateTimerFiresForIndexes(timerDescriptorIndexes);
    updateNoteFieldTimerFires();
}

void
Lr2SkinRuntime::updateGameplayTimerFires()
{
    auto* timers = timerStateValue.data();
    if (timers == nullptr) {
        updateTimerFires();
        return;
    }

    bool fullRefresh = false;
    const QSet<int> changedTimers =
      timers->takeCommittedGameplayTimerChanges(&fullRefresh);
    if (fullRefresh || changedTimers.isEmpty()) {
        updateTimerFires();
        return;
    }

    QSet<int> seenIndexes;
    QVector<int> indexes;
    bool noteFieldChanged = false;
    for (int timer : changedTimers) {
        noteFieldChanged =
          noteFieldChanged || noteFieldTimerIds.contains(timer);
        const QVector<int> timerIndexes =
          timerDescriptorIndexesByTimer.value(timer);
        for (int index : timerIndexes) {
            if (seenIndexes.contains(index)) {
                continue;
            }
            seenIndexes.insert(index);
            indexes.append(index);
        }
    }
    updateTimerFiresForIndexes(indexes);
    if (noteFieldChanged) {
        updateNoteFieldTimerFires();
    }
}

void
Lr2SkinRuntime::updateSelectInfoTimerFires()
{
    updateTimerFiresForIndexes(selectInfoTimerDescriptorIndexes);
    if (noteFieldTimerIds.contains(11)) {
        updateNoteFieldTimerFires();
    }
}

void
Lr2SkinRuntime::updateTimerFiresForIndexes(const QVector<int>& indexes)
{
    for (int index : indexes) {
        if (index < 0 || index >= descriptors.size()) {
            continue;
        }
        ElementDescriptor& descriptor = descriptors[index];
        const TimerSnapshot next = timerSnapshotFor(descriptor);
        const bool dstChanged =
          descriptor.timers.dstTimerCanFire != next.dstTimerCanFire ||
          descriptor.timers.dstTimerFire != next.dstTimerFire;
        const bool srcChanged =
          descriptor.timers.srcTimerCanFire != next.srcTimerCanFire ||
          descriptor.timers.srcTimerFire != next.srcTimerFire;
        if (dstChanged || srcChanged) {
            descriptor.timers = next;
            updateElementTimerState(index, descriptor.timers);
        }
    }
}

void
Lr2SkinRuntime::ensureElementTimerStateCount(int count)
{
    while (currentElementTimerStates.size() < count) {
        currentElementTimerStates.append(new Lr2SkinElementTimerState(this));
    }
}

void
Lr2SkinRuntime::ensureElementNumberStateCount(int count)
{
    while (elementNumberStates.size() < count) {
        elementNumberStates.append(new Lr2SkinElementNumberState(this));
    }
}

void
Lr2SkinRuntime::ensureElementActiveOptionsStateCount(int count)
{
    while (elementActiveOptionsStates.size() < count) {
        elementActiveOptionsStates.append(
          new Lr2SkinElementActiveOptionsState(this));
    }
}

void
Lr2SkinRuntime::updateElementTimerState(int index,
                                        const TimerSnapshot& snapshot)
{
    if (index < 0) {
        return;
    }
    ensureElementTimerStateCount(index + 1);
    currentElementTimerStates[index]->setSnapshot(snapshot.dstTimerCanFire,
                                                  snapshot.dstTimerFire,
                                                  snapshot.srcTimerCanFire,
                                                  snapshot.srcTimerFire);
}

bool
Lr2SkinRuntime::updateElementActiveOptionsState(
  int index,
  const QVariantList& activeOptions,
  bool active)
{
    if (index < 0) {
        return false;
    }
    ensureElementActiveOptionsStateCount(index + 1);
    return elementActiveOptionsStates[index]->setActiveOptions(activeOptions,
                                                               active);
}

void
Lr2SkinRuntime::updateSelectBarElementSortZ()
{
    bool changed = false;
    for (ElementDescriptor& descriptor : descriptors) {
        if (!rt::isSelectBarElement(descriptor.type, descriptor.source)) {
            continue;
        }
        const qreal nextZ =
          selectBarElementSortBaseValue +
          rt::selectBarElementLayer(descriptor.type, descriptor.source) *
            0.001 +
          descriptor.index * 0.000000001;
        if (!sameReal(descriptor.z, nextZ)) {
            descriptor.z = nextZ;
            changed = true;
        }
    }
    if (changed) {
        notifyElementDataChanged();
    }
}

void
Lr2SkinRuntime::resetElementTimerStates()
{
    for (auto* timerState : std::as_const(currentElementTimerStates)) {
        if (timerState != nullptr) {
            timerState->setSnapshot(false, -1, false, -1);
        }
    }
}

void
Lr2SkinRuntime::resetElementNumberStates()
{
    for (auto* numberState : std::as_const(elementNumberStates)) {
        if (numberState != nullptr) {
            numberState->setDependencyMask(0);
        }
    }
}

void
Lr2SkinRuntime::resetElementActiveOptionsStates()
{
    for (auto* activeOptionsState : std::as_const(elementActiveOptionsStates)) {
        if (activeOptionsState != nullptr) {
            activeOptionsState->setActiveOptions(QVariantList{}, false);
        }
    }
}

QVariant
Lr2SkinRuntime::modelData(int row, const char* roleName) const
{
    const auto* model = skinModelValue.data();
    if (model == nullptr || row < 0 || row >= model->rowCount()) {
        return {};
    }

    const QHash<int, QByteArray> roles = model->roleNames();
    int role = -1;
    for (auto it = roles.constBegin(); it != roles.constEnd(); ++it) {
        if (it.value() == roleName) {
            role = it.key();
            break;
        }
    }
    if (role < 0) {
        return {};
    }
    return model->data(model->index(row, 0), role);
}

QVariantList
Lr2SkinRuntime::modelListProperty(const char* name) const
{
    return skinModelValue ? skinModelValue->property(name).toList()
                          : QVariantList{};
}

Lr2SkinRuntime::LaneDescriptor
Lr2SkinRuntime::buildLaneDescriptor(const QVariant& dsts) const
{
    LaneDescriptor descriptor;
    descriptor.dsts = rt::readDsts(dsts);
    descriptor.analysis = rt::analyzeDsts(descriptor.dsts);
    descriptor.staticState =
      descriptor.analysis.canUseStaticState && !descriptor.dsts.isEmpty()
        ? rt::copyDstAsState(descriptor.dsts.front(), descriptor.dsts.front())
        : Lr2TimelineStateValue{};
    return descriptor;
}

Lr2SkinRuntime::ElementDescriptor
Lr2SkinRuntime::buildDescriptor(int index,
                                int type,
                                const QVariant& sourceValue,
                                const QVariantList& dstValues,
                                const QVariantList& noteDsts) const
{
    ElementDescriptor descriptor;
    descriptor.valid = true;
    descriptor.index = index;
    descriptor.type = type;
    rt::readSource(sourceValue, descriptor.source);
    descriptor.dsts = rt::readDsts(dstValues);
    descriptor.dstAnalysis = rt::analyzeDsts(descriptor.dsts);
    descriptor.usesActiveOptions = descriptor.dstAnalysis.usesActiveOptions;

    const bool selectScreen = screenKeyValue == QStringLiteral("select");
    const bool sourceCycles = rt::sourceCyclesContinuously(descriptor.source);
    const bool selectInfoDstTimer =
      selectScreen && descriptor.dstAnalysis.firstTimer == 11;
    const bool selectInfoSrcTimer =
      selectScreen && descriptor.source.valid && descriptor.source.timer == 11;
    const bool selectPanelTimer = (descriptor.dstAnalysis.firstTimer >= 21 &&
                                   descriptor.dstAnalysis.firstTimer <= 26) ||
                                  (descriptor.dstAnalysis.firstTimer >= 31 &&
                                   descriptor.dstAnalysis.firstTimer <= 36);
    const bool selectHeldDstTimer = selectScreen && timerStateValue &&
                                    timerStateValue->isSelectHeldButtonTimer(
                                      descriptor.dstAnalysis.firstTimer);
    const bool selectHeldSrcTimer =
      selectScreen && timerStateValue && descriptor.source.valid &&
      timerStateValue->isSelectHeldButtonTimer(descriptor.source.timer);
    constexpr int selectIntroClockLimit = 3200;
    const bool selectDelayedPersistentDst =
      selectScreen && !descriptor.dsts.isEmpty() &&
      descriptor.dsts.front().valid && descriptor.dstAnalysis.firstTimer == 0 &&
      descriptor.dsts.front().loop >= 0 &&
      descriptor.dsts.front().loop >= descriptor.dsts.back().time &&
      descriptor.dsts.back().time > selectIntroClockLimit;

    const bool usesElementActiveOptions =
      descriptor.dstAnalysis.usesActiveOptions && !descriptor.dsts.isEmpty();
    descriptor.elementActive =
      !usesElementActiveOptions ||
      rt::allOpsMatch(descriptor.dsts.front(), activeOptionSetValue);
    descriptor.elementActiveOptions =
      usesElementActiveOptions && descriptor.elementActive
        ? activeOptionsForMatchedDst(descriptor.dsts.front())
        : QVariantList{};
    descriptor.staticState =
      descriptor.dstAnalysis.canUseStaticState && !descriptor.dsts.isEmpty()
        ? rt::copyDstAsState(descriptor.dsts.front(), descriptor.dsts.front())
        : Lr2TimelineStateValue{};
    descriptor.sourceHasFrameAnimation = sourceCycles;
    descriptor.sourceTreeHasFrameAnimation =
      rt::sourceTreeCyclesContinuously(sourceValue);
    descriptor.sourceTreeUsesChartAsset =
      rt::sourceTreeUsesChartAsset(sourceValue);
    descriptor.directChartAssetSourceType =
      rt::chartAssetSourceType(descriptor.source);
    descriptor.barDistributionGraphSourceHasFrameAnimation =
      sourceHasBarDistributionGraphAnimation(descriptor.source);
    descriptor.usesLiveDstClock =
      selectScreen &&
      (selectPanelTimer || selectHeldDstTimer ||
       descriptor.dstAnalysis.loopsContinuously || selectDelayedPersistentDst);
    descriptor.usesLiveSourceClock =
      selectScreen && (sourceCycles || selectHeldSrcTimer);
    descriptor.usesLiveSelectClock =
      descriptor.usesLiveDstClock || descriptor.usesLiveSourceClock;
    descriptor.usesSelectHeldButtonTimer =
      selectHeldDstTimer || selectHeldSrcTimer;
    descriptor.usesDstSkinTime = !descriptor.dstAnalysis.canUseStaticState;
    descriptor.usesSkinTime = descriptor.usesDstSkinTime || sourceCycles ||
                              descriptor.source.resultChartType > 0 ||
                              chartSourceHasRevealDelay(type, sourceValue);
    descriptor.usesElementSkinTime = descriptor.usesSkinTime && type != 0 &&
                                     type != 3 && type != 4 && type != 5 &&
                                     type != 8 && type != 9;
    descriptor.useDirectElementSkinClock = descriptor.usesElementSkinTime;
    descriptor.needsManualElementSkinTime =
      descriptor.usesElementSkinTime &&
      (type == 7 || type == 10 || type == 11 || type == 12 ||
       (type == 1 && sourceCycles));
    const int dstClockMode =
      selectInfoDstTimer ? rt::SelectInfoClock
                         : (descriptor.usesLiveDstClock ? rt::SelectSourceClock
                                                        : rt::RenderClock);
    const int sourceClockMode =
      selectInfoSrcTimer
        ? rt::SelectInfoClock
        : (descriptor.usesLiveSourceClock ? rt::SelectSourceClock
                                          : rt::RenderClock);
    descriptor.elementSkinClockMode =
      descriptor.usesElementSkinTime
        ? ((selectInfoDstTimer || (sourceCycles && selectInfoSrcTimer))
             ? rt::SelectInfoClock
             : (descriptor.usesLiveSelectClock ? rt::SelectSourceClock
                                               : rt::RenderClock))
        : rt::ManualClock;
    descriptor.spriteUsesDirectSkinClock = descriptor.usesSkinTime;
    descriptor.spriteSkinClockMode =
      descriptor.spriteUsesDirectSkinClock ? dstClockMode : rt::ManualClock;
    descriptor.spriteSourceSkinClockMode =
      descriptor.spriteUsesDirectSkinClock && sourceCycles ? sourceClockMode
                                                           : rt::ManualClock;
    descriptor.spriteStateOverrideKind = rt::spriteStateOverrideKind(
      screenKeyValue, gameplayScreenValue, descriptor.source);
    descriptor.usesSpriteStateOverride =
      descriptor.spriteStateOverrideKind != rt::NoSpriteStateOverride;
    descriptor.usesSpriteForceHidden = descriptor.source.onMouse;
    const bool gameplayGaugeButton =
      gameplayScreenValue &&
      (descriptor.source.buttonId == 40 || descriptor.source.buttonId == 41);
    descriptor.usesButtonFrameOverride =
      descriptor.source.button && (selectScreen || gameplayGaugeButton);
    descriptor.sourceMouseCursor = descriptor.source.mouseCursor;
    descriptor.dstOffsetsEnabled = gameplayScreenValue &&
                                   !descriptor.dsts.isEmpty() &&
                                   !descriptor.dsts.front().offsets.isEmpty();
    descriptor.dstOffsetSide = descriptor.source.side == 2 ? 2 : 1;
    descriptor.scratchRotationSide = descriptor.dstAnalysis.scratchRotationSide;
    descriptor.dstTimer = descriptor.dstAnalysis.firstTimer;
    descriptor.srcTimer = descriptor.source.valid ? descriptor.source.timer : 0;
    descriptor.sourceTextId =
      descriptor.source.valid ? descriptor.source.st : -1;
    descriptor.usesDynamicDstTimer = descriptor.dstTimer != 0;
    descriptor.usesDynamicSrcTimer = descriptor.srcTimer != 0;
    descriptor.selectScrollSlider =
      descriptor.spriteStateOverrideKind == rt::SelectScrollSpriteStateOverride;
    descriptor.genericSlider = descriptor.spriteStateOverrideKind ==
                               rt::GenericSliderSpriteStateOverride;
    descriptor.gameplayProgressSlider = descriptor.spriteStateOverrideKind ==
                                        rt::GameplayProgressSpriteStateOverride;
    descriptor.gameplayLaneCoverSlider =
      descriptor.spriteStateOverrideKind ==
      rt::GameplayLaneCoverSpriteStateOverride;
    descriptor.numberRefSlider =
      descriptor.spriteStateOverrideKind == rt::NumberRefSpriteStateOverride;
    descriptor.buttonId = descriptor.source.buttonId;
    descriptor.numberUsesFocusedSelectState =
      selectNumberUsesFocusedState(descriptor.source.num);

    if (rt::isSelectBarElement(type, descriptor.source)) {
        descriptor.z =
          selectBarElementSortBaseValue +
          rt::selectBarElementLayer(type, descriptor.source) * 0.001 +
          index * 0.000000001;
    } else if (type == 8) {
        descriptor.z = rt::staticNoteElementSortId(noteDsts) + index * 0.000001;
    } else {
        descriptor.z = descriptor.dstAnalysis.firstSortId + index * 0.000001;
    }

    descriptor.timers = timerSnapshotFor(descriptor);
    return descriptor;
}

Lr2SkinRuntime::TimerSnapshot
Lr2SkinRuntime::timerSnapshotFor(const ElementDescriptor& descriptor) const
{
    TimerSnapshot snapshot;
    auto* timers = timerStateValue.data();
    if (timers == nullptr) {
        snapshot.dstTimerFire = descriptor.dstTimer == 0 ? 0 : -1;
        snapshot.srcTimerFire = descriptor.srcTimer == 0 ? 0 : -1;
        return snapshot;
    }

    snapshot.dstTimerCanFire = timers->skinTimerCanFire(descriptor.dstTimer);
    snapshot.srcTimerCanFire = timers->skinTimerCanFire(descriptor.srcTimer);
    const bool dstUsesSelectInfoClock =
      descriptor.dstTimer == 11 &&
      (descriptor.elementSkinClockMode == rt::SelectInfoClock ||
       descriptor.spriteSkinClockMode == rt::SelectInfoClock);
    const bool srcUsesSelectInfoClock =
      descriptor.srcTimer == 11 &&
      (descriptor.elementSkinClockMode == rt::SelectInfoClock ||
       descriptor.spriteSourceSkinClockMode == rt::SelectInfoClock);

    if (descriptor.dstTimer == 0 || dstUsesSelectInfoClock) {
        snapshot.dstTimerFire = 0;
    } else {
        snapshot.dstTimerFire =
          snapshot.dstTimerCanFire
            ? timers->skinTimerFireTime(descriptor.dstTimer,
                                        descriptor.usesLiveDstClock)
            : -1;
    }

    if (descriptor.srcTimer == 0 || srcUsesSelectInfoClock) {
        snapshot.srcTimerFire = 0;
    } else {
        snapshot.srcTimerFire =
          snapshot.srcTimerCanFire
            ? timers->skinTimerFireTime(descriptor.srcTimer,
                                        descriptor.usesLiveSourceClock)
            : -1;
    }
    return snapshot;
}

Lr2TimelineStateValue
Lr2SkinRuntime::stateForLane(const QVector<LaneDescriptor>& lanes,
                             const QVariantList& timerFires,
                             int index,
                             int skinTime) const
{
    const int timerFire = index >= 0 && index < timerFires.size()
                            ? timerFires.at(index).toInt()
                            : -1;
    return stateForLaneWithTimerFire(lanes, index, skinTime, timerFire);
}

Lr2TimelineStateValue
Lr2SkinRuntime::stateForLaneWithTimerFire(const QVector<LaneDescriptor>& lanes,
                                          int index,
                                          int skinTime,
                                          int timerFire) const
{
    if (index < 0 || index >= lanes.size()) {
        return {};
    }

    const LaneDescriptor& lane = lanes.at(index);
    if (lane.staticState.valid &&
        (!lane.analysis.usesActiveOptions ||
         rt::allOpsMatch(lane.dsts.front(), activeOptionSetValue))) {
        return lane.staticState;
    }

    if (timerFire < 0 && lane.analysis.firstTimer == 0) {
        timerFire = 0;
    }

    return rt::currentState(
      lane.dsts, skinTime, timerFire, activeOptionSetValue);
}

bool
Lr2SkinRuntime::laneStateUsesSkinTime(const QVector<LaneDescriptor>& lanes,
                                      int index) const
{
    if (index < 0 || index >= lanes.size()) {
        return false;
    }

    const LaneDescriptor& lane = lanes.at(index);
    return !(lane.staticState.valid &&
             (!lane.analysis.usesActiveOptions ||
              rt::allOpsMatch(lane.dsts.front(), activeOptionSetValue)));
}

int
Lr2SkinRuntime::laneTimerFire(const LaneDescriptor& lane) const
{
    const int timer = lane.analysis.firstTimer;
    if (timer == 0) {
        return 0;
    }
    auto* timers = timerStateValue.data();
    if (timers == nullptr || !timers->skinTimerCanFire(timer)) {
        return -1;
    }
    return timers->skinTimerFireTime(timer, false);
}

QVariantList
Lr2SkinRuntime::timerFiresForLanes(const QVector<LaneDescriptor>& lanes) const
{
    QVariantList result;
    result.reserve(lanes.size());
    for (const LaneDescriptor& lane : lanes) {
        result.append(laneTimerFire(lane));
    }
    return result;
}

void
Lr2SkinRuntime::updateNoteFieldTimerFires()
{
    const QVariantList nextNoteTimerFires =
      timerFiresForLanes(noteLaneDescriptors);
    if (currentNoteDstTimerFires != nextNoteTimerFires) {
        currentNoteDstTimerFires = nextNoteTimerFires;
        emit noteDstTimerFiresChanged();
    }

    const QVariantList nextLineTimerFires =
      timerFiresForLanes(lineLaneDescriptors);
    if (currentLineDstTimerFires != nextLineTimerFires) {
        currentLineDstTimerFires = nextLineTimerFires;
        emit lineDstTimerFiresChanged();
    }
}

const Lr2SkinRuntime::ElementDescriptor*
Lr2SkinRuntime::descriptorAt(int index) const
{
    if (index < 0 || index >= descriptors.size()) {
        return nullptr;
    }
    const ElementDescriptor& descriptor = descriptors.at(index);
    return descriptor.index == index ? &descriptor : nullptr;
}

void
Lr2SkinRuntime::reconnectSkinModel()
{
    for (const QMetaObject::Connection& connection : skinModelConnections) {
        QObject::disconnect(connection);
    }
    skinModelConnections.clear();

    if (!skinModelValue) {
        return;
    }

    if (auto* model =
          qobject_cast<themes::lr2::Lr2SkinModel*>(skinModelValue.data())) {
        // Several row ranges and metadata can change in one materialization.
        // Rebuild only once, when all new descriptors can see the final model.
        skinModelConnections.append(
          QObject::connect(model,
                           &themes::lr2::Lr2SkinModel::skinContentsChanged,
                           this,
                           &Lr2SkinRuntime::rebuildDescriptors));
    } else {
        skinModelConnections.append(
          QObject::connect(skinModelValue,
                           &QAbstractItemModel::modelReset,
                           this,
                           &Lr2SkinRuntime::rebuildDescriptors));
        skinModelConnections.append(
          QObject::connect(skinModelValue,
                           &QAbstractItemModel::rowsInserted,
                           this,
                           &Lr2SkinRuntime::rebuildDescriptors));
        skinModelConnections.append(
          QObject::connect(skinModelValue,
                           &QAbstractItemModel::rowsRemoved,
                           this,
                           &Lr2SkinRuntime::rebuildDescriptors));
        skinModelConnections.append(
          QObject::connect(skinModelValue,
                           &QAbstractItemModel::dataChanged,
                           this,
                           &Lr2SkinRuntime::rebuildDescriptors));
        skinModelConnections.append(
          QObject::connect(skinModelValue,
                           SIGNAL(skinMetadataChanged()),
                           this,
                           SLOT(rebuildDescriptors())));
    }
    skinModelConnections.append(
      QObject::connect(skinModelValue, &QObject::destroyed, this, [this]() {
          skinModelValue = nullptr;
          rebuildDescriptors();
      }));
}

void
Lr2SkinRuntime::reconnectTimerState()
{
    for (const QMetaObject::Connection& connection : timerStateConnections) {
        QObject::disconnect(connection);
    }
    timerStateConnections.clear();

    if (!timerStateValue) {
        return;
    }

    timerStateConnections.append(
      QObject::connect(timerStateValue,
                       &Lr2SkinTimerState::timerFireTimesChanged,
                       this,
                       &Lr2SkinRuntime::updateTimerFires));
    timerStateConnections.append(
      QObject::connect(timerStateValue,
                       &Lr2SkinTimerState::gameplayTimerValuesCommitted,
                       this,
                       &Lr2SkinRuntime::updateGameplayTimerFires));
    timerStateConnections.append(
      QObject::connect(timerStateValue,
                       &Lr2SkinTimerState::selectInfoTimerFireTimesChanged,
                       this,
                       &Lr2SkinRuntime::updateSelectInfoTimerFires));
}

void
Lr2SkinRuntime::refreshActiveOptions(const QVector<int>& changedOptionIds)
{
    bool anyChanged = false;
    QVector<int> indexes;
    if (changedOptionIds.isEmpty()) {
        indexes = activeOptionDescriptorIndexes;
    } else {
        if (activeOptionRefreshIndexMarks.size() < descriptors.size()) {
            activeOptionRefreshIndexMarks.fill(0, descriptors.size());
        }
        if (activeOptionRefreshMark == std::numeric_limits<int>::max()) {
            activeOptionRefreshIndexMarks.fill(0);
            activeOptionRefreshMark = 0;
        }
        ++activeOptionRefreshMark;
        for (int optionId : changedOptionIds) {
            const auto optionIt =
              activeOptionDescriptorIndexesByOption.constFind(optionId);
            if (optionIt == activeOptionDescriptorIndexesByOption.constEnd()) {
                continue;
            }
            for (int index : *optionIt) {
                if (index < 0 ||
                    index >= activeOptionRefreshIndexMarks.size() ||
                    activeOptionRefreshIndexMarks[index] ==
                      activeOptionRefreshMark) {
                    continue;
                }
                activeOptionRefreshIndexMarks[index] = activeOptionRefreshMark;
                indexes.append(index);
            }
        }
    }

    for (int index : std::as_const(indexes)) {
        if (index < 0 || index >= descriptors.size()) {
            continue;
        }
        ElementDescriptor& descriptor = descriptors[index];
        const bool usesElementActiveOptions =
          descriptor.dstAnalysis.usesActiveOptions &&
          !descriptor.dsts.isEmpty();
        const bool nextElementActive =
          !usesElementActiveOptions ||
          rt::allOpsMatch(descriptor.dsts.front(), activeOptionSetValue);
        if (!changedOptionIds.isEmpty() &&
            descriptor.elementActive == nextElementActive) {
            continue;
        }
        const bool becameActive =
          !descriptor.elementActive && nextElementActive;
        descriptor.elementActive = nextElementActive;
        descriptor.elementActiveOptions =
          usesElementActiveOptions && descriptor.elementActive
            ? activeOptionsForMatchedDst(descriptor.dsts.front())
            : QVariantList{};
        anyChanged =
          updateElementActiveOptionsState(descriptor.index,
                                          descriptor.elementActiveOptions,
                                          descriptor.elementActive) ||
          anyChanged;
        if (becameActive && descriptor.index >= 0 &&
            descriptor.index < elementNumberStates.size() &&
            elementNumberStates[descriptor.index]->dependencyMask() != 0) {
            elementNumberStates[descriptor.index]->refresh();
        }
    }
    if (!anyChanged) {
        return;
    }
}

void
Lr2SkinRuntime::notifyElementDataChanged()
{
    ++descriptorRevisionValue;
    emit elementDescriptorsChanged();
    emit elementTimerStatesChanged();
}
} // namespace qml::lr2
