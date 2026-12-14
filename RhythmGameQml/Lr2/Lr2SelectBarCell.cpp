#include "Lr2SelectBarCell.h"

#include <algorithm>

namespace qml::lr2 {
namespace {

qreal toReal(const QVariant& value, qreal fallback = 0.0) {
    if (!value.isValid() || value.isNull()) {
        return fallback;
    }
    bool ok = false;
    const qreal result = value.toReal(&ok);
    return ok ? result : fallback;
}

QVariant listValueAt(const QVariant& values, int index) {
    if (index < 0) {
        return {};
    }

    const QVariantList list = values.toList();
    if (!list.isEmpty()) {
        return index < list.size() ? list.at(index) : QVariant {};
    }

	return {};
}

} // namespace

Lr2SelectBarCell::Lr2SelectBarCell(QObject* parent) : QObject(parent) {}

int Lr2SelectBarCell::row() const { return rowValue; }
void Lr2SelectBarCell::setRow(int value) {
    if (rowValue == value) {
        return;
    }
    rowValue = value;
    emit rowChanged();
}

QVariant Lr2SelectBarCell::entry() const { return entryValue; }
void Lr2SelectBarCell::setEntry(const QVariant& value) {
    if (entryValue == value) {
        return;
    }
    entryValue = value;
    emit entryChanged();
}

bool Lr2SelectBarCell::isValid() const { return validValue; }
void Lr2SelectBarCell::setValid(bool value) {
    if (validValue == value) {
        return;
    }
    validValue = value;
    emit validChanged();
}

QString Lr2SelectBarCell::text() const { return textValue; }
void Lr2SelectBarCell::setText(const QString& value) {
    if (textValue == value) {
        return;
    }
    textValue = value;
    emit textChanged();
}

int Lr2SelectBarCell::titleType() const { return titleTypeValue; }
void Lr2SelectBarCell::setTitleType(int value) {
    if (titleTypeValue == value) {
        return;
    }
    titleTypeValue = value;
    emit titleTypeChanged();
}

int Lr2SelectBarCell::bodyType() const { return currentBodyType; }
void Lr2SelectBarCell::setBodyType(int value) {
    if (currentBodyType == value) {
        return;
    }
    currentBodyType = value;
    emit bodyTypeChanged();
}

int Lr2SelectBarCell::playLevel() const { return playLevelValue; }
void Lr2SelectBarCell::setPlayLevel(int value) {
    if (playLevelValue == value) {
        return;
    }
    playLevelValue = value;
    emit playLevelChanged();
}

int Lr2SelectBarCell::difficulty() const { return difficultyValue; }
void Lr2SelectBarCell::setDifficulty(int value) {
    if (difficultyValue == value) {
        return;
    }
    difficultyValue = value;
    emit difficultyChanged();
}

int Lr2SelectBarCell::keymode() const { return keymodeValue; }
void Lr2SelectBarCell::setKeymode(int value) {
    if (keymodeValue == value) {
        return;
    }
    keymodeValue = value;
    emit keymodeChanged();
}

bool Lr2SelectBarCell::isRanking() const { return rankingValue; }
void Lr2SelectBarCell::setRanking(bool value) {
    if (rankingValue == value) {
        return;
    }
    rankingValue = value;
    emit rankingChanged();
}

bool Lr2SelectBarCell::isChartLike() const { return chartLikeValue; }
void Lr2SelectBarCell::setChartLike(bool value) {
    if (chartLikeValue == value) {
        return;
    }
    chartLikeValue = value;
    emit chartLikeChanged();
}

bool Lr2SelectBarCell::isEntryLike() const { return entryLikeValue; }
void Lr2SelectBarCell::setEntryLike(bool value) {
    if (entryLikeValue == value) {
        return;
    }
    entryLikeValue = value;
    emit entryLikeChanged();
}

bool Lr2SelectBarCell::isFolderLike() const { return folderLikeValue; }
void Lr2SelectBarCell::setFolderLike(bool value) {
    if (folderLikeValue == value) {
        return;
    }
    folderLikeValue = value;
    emit folderLikeChanged();
}

int Lr2SelectBarCell::lamp() const { return lampValue; }
void Lr2SelectBarCell::setLamp(int value) {
    if (lampValue == value) {
        return;
    }
    lampValue = value;
    emit lampChanged();
}

int Lr2SelectBarCell::rank() const { return rankValue; }
void Lr2SelectBarCell::setRank(int value) {
    if (rankValue == value) {
        return;
    }
    rankValue = value;
    emit rankChanged();
}

int Lr2SelectBarCell::labelMask() const { return labelMaskValue; }
void Lr2SelectBarCell::setLabelMask(int value) {
    if (labelMaskValue == value) {
        return;
    }
    labelMaskValue = value;
    emit labelMaskChanged();
}

QVariantList Lr2SelectBarCell::graphLamps() const { return currentGraphLamps; }
void Lr2SelectBarCell::setGraphLamps(const QVariantList& value) {
    if (currentGraphLamps == value) {
        return;
    }
    currentGraphLamps = value;
    emit graphLampsChanged();
}

QVariantList Lr2SelectBarCell::graphRanks() const { return currentGraphRanks; }
void Lr2SelectBarCell::setGraphRanks(const QVariantList& value) {
    if (currentGraphRanks == value) {
        return;
    }
    currentGraphRanks = value;
    emit graphRanksChanged();
}

int Lr2SelectBarCell::bodyTypeValue() const { return currentBodyType; }

QVariant Lr2SelectBarCell::bodySource(const QVariant& sources, const QVariant& fallback) const {
    QVariant source = listValueAt(sources, currentBodyType);
    if (!source.isValid() || source.isNull()) {
        source = listValueAt(sources, 0);
    }
    return source.isValid() && !source.isNull() ? source : fallback;
}

bool Lr2SelectBarCell::textVisible(int titleType) const {
    return validValue && titleTypeValue == titleType;
}

QString Lr2SelectBarCell::textForTitleType(int titleType) const {
    return textVisible(titleType) ? textValue : QString();
}

bool Lr2SelectBarCell::numberVisible(int variant) const {
    if (!validValue) {
        return false;
    }
    if (rankingValue) {
        return variant == 6;
    }
    if (!chartLikeValue && !entryLikeValue) {
        return false;
    }
    if (keymodeValue <= 0 || playLevelValue < 0) {
        return false;
    }
    return difficultyValue <= 0 ? variant == 0 : variant == difficultyValue;
}

int Lr2SelectBarCell::numberValueForVariant(int variant) const {
    return numberVisible(variant) ? playLevelValue : 0;
}

int Lr2SelectBarCell::numberValueOrInvisibleForVariant(int variant) const {
    return numberVisible(variant) ? playLevelValue : -2147483648;
}

bool Lr2SelectBarCell::lampVisibleForKind(int kind) const {
    return validValue && kind == 3 && lampValue > 0;
}

int Lr2SelectBarCell::lampForKind(int kind) const {
    return kind == 3 ? lampValue : 0;
}

bool Lr2SelectBarCell::rankingForKind(int kind) const {
    return validValue && kind == 6 && rankingValue;
}

bool Lr2SelectBarCell::rankVisibleForKind(int kind) const {
    return validValue && kind == 6 && rankingValue && rankValue > 0;
}

int Lr2SelectBarCell::rankForKind(int kind) const {
    return kind == 6 && rankingValue ? rankValue : 0;
}

bool Lr2SelectBarCell::overlayVisibleForKind(int kind, int variant) const {
    if (!validValue) {
        return false;
    }
    if (kind == 3) {
        return lampValue == variant;
    }
    if (kind == 6) {
        return rankingValue && rankValue == variant;
    }
    if (kind == 8) {
        return variant >= 0 && variant < 31 && (labelMaskValue & (1 << variant)) != 0;
    }
    return false;
}

qreal Lr2SelectBarCell::graphValueForType(int graphType, int segment) const {
    if (segment < 0) {
        return 0.0;
    }
    const QVariantList& values = graphType == 0 ? currentGraphLamps : currentGraphRanks;
    return segment < values.size() ? std::max<qreal>(0.0, toReal(values.at(segment))) : 0.0;
}

void Lr2SelectBarCell::setCore(int row,
                               bool valid,
                               const QString& text,
                               int titleType,
                               int bodyType,
                               int playLevel,
                               int difficulty,
                               int keymode,
                               bool ranking,
                               bool chartLike,
                               bool entryLike,
                               bool folderLike,
                               int lamp,
                               int rank,
                               int labelMask,
                               const QVariantList& graphLamps,
                               const QVariantList& graphRanks) {
    const bool rowDidChange = rowValue != row;
    const bool validDidChange = validValue != valid;
    const bool textDidChange = textValue != text;
    const bool titleTypeDidChange = titleTypeValue != titleType;
    const bool bodyTypeDidChange = currentBodyType != bodyType;
    const bool playLevelDidChange = playLevelValue != playLevel;
    const bool difficultyDidChange = difficultyValue != difficulty;
    const bool keymodeDidChange = keymodeValue != keymode;
    const bool rankingDidChange = rankingValue != ranking;
    const bool chartLikeDidChange = chartLikeValue != chartLike;
    const bool entryLikeDidChange = entryLikeValue != entryLike;
    const bool folderLikeDidChange = folderLikeValue != folderLike;
    const bool lampDidChange = lampValue != lamp;
    const bool rankDidChange = rankValue != rank;
    const bool labelMaskDidChange = labelMaskValue != labelMask;
    const bool graphLampsDidChange = currentGraphLamps != graphLamps;
    const bool graphRanksDidChange = currentGraphRanks != graphRanks;

    if (!rowDidChange
            && !validDidChange
            && !textDidChange
            && !titleTypeDidChange
            && !bodyTypeDidChange
            && !playLevelDidChange
            && !difficultyDidChange
            && !keymodeDidChange
            && !rankingDidChange
            && !chartLikeDidChange
            && !entryLikeDidChange
            && !folderLikeDidChange
            && !lampDidChange
            && !rankDidChange
            && !labelMaskDidChange
            && !graphLampsDidChange
            && !graphRanksDidChange) {
        return;
    }

    rowValue = row;
    validValue = valid;
    textValue = text;
    titleTypeValue = titleType;
    currentBodyType = bodyType;
    playLevelValue = playLevel;
    difficultyValue = difficulty;
    keymodeValue = keymode;
    rankingValue = ranking;
    chartLikeValue = chartLike;
    entryLikeValue = entryLike;
    folderLikeValue = folderLike;
    lampValue = lamp;
    rankValue = rank;
    labelMaskValue = labelMask;
    currentGraphLamps = graphLamps;
    currentGraphRanks = graphRanks;

    if (rowDidChange) {
        emit rowChanged();
    }
    if (validDidChange) {
        emit validChanged();
    }
    if (textDidChange) {
        emit textChanged();
    }
    if (titleTypeDidChange) {
        emit titleTypeChanged();
    }
    if (bodyTypeDidChange) {
        emit bodyTypeChanged();
    }
    if (playLevelDidChange) {
        emit playLevelChanged();
    }
    if (difficultyDidChange) {
        emit difficultyChanged();
    }
    if (keymodeDidChange) {
        emit keymodeChanged();
    }
    if (rankingDidChange) {
        emit rankingChanged();
    }
    if (chartLikeDidChange) {
        emit chartLikeChanged();
    }
    if (entryLikeDidChange) {
        emit entryLikeChanged();
    }
    if (folderLikeDidChange) {
        emit folderLikeChanged();
    }
    if (lampDidChange) {
        emit lampChanged();
    }
    if (rankDidChange) {
        emit rankChanged();
    }
    if (labelMaskDidChange) {
        emit labelMaskChanged();
    }
    if (graphLampsDidChange) {
        emit graphLampsChanged();
    }
    if (graphRanksDidChange) {
        emit graphRanksChanged();
    }
    emit coreChanged();
}
} // namespace qml::lr2
