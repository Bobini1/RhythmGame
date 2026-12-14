//
// Created by bobini on 30.09.23.
//

#include "BmsScore.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <magic_enum/magic_enum.hpp>
#include <stdexcept>

auto
scores::BmsScore::fromRemoteJson(const QByteArray& data,
                                 const QString& expectedGuid)
  -> std::unique_ptr<BmsScore>
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        throw std::runtime_error("Score response is not a JSON object");
    }
    auto object = document.object();
    const auto guid = object["guid"].toString();
    if (guid.isEmpty() || guid != expectedGuid) {
        throw std::runtime_error(
          "Score response has a missing or mismatched GUID");
    }
    for (const auto* key : { "sha256", "md5", "clearType" }) {
        if (object[key].toString().isEmpty()) {
            throw std::runtime_error(std::string("Score response is missing ") +
                                     key);
        }
    }
    for (const auto* key : { "points", "maxPoints", "maxHits" }) {
        if (!object[key].isDouble() || object[key].toDouble() < 0) {
            throw std::runtime_error(std::string("Invalid score field: ") +
                                     key);
        }
    }
    auto counts = object["judgementCounts"].toArray();
    constexpr qsizetype count =
      static_cast<qsizetype>(magic_enum::enum_count<gameplay::Judgement>());
    // Older responses may contain only the six scoring judgements.
    if (counts.size() < 6 || counts.size() > count) {
        throw std::runtime_error("Invalid score judgement counts");
    }
    for (const auto& value : counts) {
        if (!value.isDouble() || value.toInt(-1) < 0 ||
            value.toDouble() != value.toInt(-1)) {
            throw std::runtime_error("Invalid score judgement count");
        }
    }
    while (counts.size() < count) {
        counts.append(0);
    }
    object["judgementCounts"] = counts;
    for (const auto* key : { "replayData", "gaugeHistory" }) {
        if (!object[key].isArray()) {
            throw std::runtime_error(std::string("Invalid score field: ") +
                                     key);
        }
        for (const auto& value : object[key].toArray()) {
            if (!value.isObject()) {
                throw std::runtime_error(std::string("Invalid entry in ") +
                                         key);
            }
        }
    }
    auto result = BmsResult::fromJson(object);
    auto replay = std::make_unique<BmsReplayData>(
      BmsReplayData::fromJsonArray(object["replayData"].toArray()), guid);
    auto gauges = std::make_unique<BmsGaugeHistory>(
      BmsGaugeHistory::fromJsonArray(object["gaugeHistory"].toArray()), guid);
    return std::make_unique<BmsScore>(
      std::move(result), std::move(replay), std::move(gauges));
}

scores::BmsScore::BmsScore(std::unique_ptr<BmsResult> resultArg,
                           std::unique_ptr<BmsReplayData> initialReplayData,
                           std::unique_ptr<BmsGaugeHistory> initialGaugeHistory,
                           QObject* parent)
  : BmsScore(std::move(resultArg),
             std::move(initialReplayData),
             std::move(initialGaugeHistory),
             parent,
             Source::RhythmGame,
             LongNoteMode::Ln)
{
}
scores::BmsScore::BmsScore(std::unique_ptr<BmsResult> resultArg,
                           std::unique_ptr<BmsReplayData> initialReplayData,
                           std::unique_ptr<BmsGaugeHistory> initialGaugeHistory,
                           QObject* parent,
                           Source sourceArg,
                           LongNoteMode initialLongNoteMode)
  : QObject(parent)
  , result(resultArg.release())
  , replayData(initialReplayData.release())
  , gaugeHistory(initialGaugeHistory.release())
  , source(sourceArg)
  , longNoteMode(initialLongNoteMode)
{
    this->result->setStoredData(this->replayData != nullptr,
                                this->gaugeHistory != nullptr,
                                sourceArg != Source::RhythmGame,
                                getSourceName());
    this->result->setParent(this);
    if (this->replayData != nullptr) {
        this->replayData->setParent(this);
    }
    if (this->gaugeHistory != nullptr) {
        this->gaugeHistory->setParent(this);
    }
}
auto
scores::BmsScore::fromImportedResult(std::unique_ptr<BmsResult> result,
                                     Source source,
                                     LongNoteMode longNoteMode,
                                     QObject* parent)
  -> std::unique_ptr<BmsScore>
{
    Q_ASSERT(source != Source::RhythmGame);
    return std::make_unique<BmsScore>(
      std::move(result), nullptr, nullptr, parent, source, longNoteMode);
}
auto
scores::BmsScore::getResult() const -> BmsResult*
{
    return result;
}

auto
scores::BmsScore::clone(QObject* parent) const -> std::unique_ptr<BmsScore>
{
    auto copy = std::make_unique<BmsScore>(
      result->clone(),
      (replayData != nullptr) ? replayData->clone() : nullptr,
      (gaugeHistory != nullptr)
        ? std::make_unique<BmsGaugeHistory>(gaugeHistory->getGaugeInfo(),
                                            gaugeHistory->getGuid())
        : nullptr,
      parent,
      source,
      longNoteMode);
    copy->submissionState = submissionState;
    return copy;
}
auto
scores::BmsScore::getReplayData() const -> BmsReplayData*
{
    return replayData;
}
auto
scores::BmsScore::getGaugeHistory() const -> BmsGaugeHistory*
{
    return gaugeHistory;
}
auto
scores::BmsScore::getSource() const -> Source
{
    return source;
}
auto
scores::BmsScore::getLongNoteMode() const -> LongNoteMode
{
    return longNoteMode;
}
auto
scores::BmsScore::getSourceName() const -> QString
{
    return sourceName(source);
}
auto
scores::BmsScore::sourceName(Source source) -> QString
{
    switch (source) {
        case Source::Lr2:
            return QStringLiteral("LR2");
        case Source::Beatoraja:
            return QStringLiteral("beatoraja");
        case Source::Bokutachi:
            return QStringLiteral("Bokutachi");
        case Source::RhythmGame:
            return QStringLiteral("RhythmGame");
    }
    return {};
}
auto
scores::BmsScore::isImported() const -> bool
{
    return source != Source::RhythmGame;
}
void
scores::BmsScore::setSubmissionState(SubmissionState newState)
{
    if (submissionState != newState) {
        submissionState = newState;
        emit submissionStateChanged();
    }
}
auto
scores::BmsScore::getSubmissionState() const -> SubmissionState
{
    return submissionState;
}
auto
scores::BmsScore::prepareSave() const -> PreparedData
{
    if (result->getGuid().isEmpty()) {
        return {};
    }
    return { result->serializeRandomSequence(),
             (replayData != nullptr) ? replayData->serialize() : QByteArray{},
             (gaugeHistory != nullptr) ? gaugeHistory->serialize()
                                       : QByteArray{} };
}

void
scores::BmsScore::save(db::SqliteCppDb& db) const
{
    save(db, prepareSave());
}

void
scores::BmsScore::save(db::SqliteCppDb& db, const PreparedData& prepared) const
{
    if (result->getGuid().isEmpty()) {
        return;
    }
    auto transaction = db.transaction();
    result->save(db,
                 prepared.randomSequence,
                 static_cast<int>(source),
                 static_cast<int>(longNoteMode));
    if (replayData != nullptr) {
        replayData->save(db, prepared.replay);
    }
    if (gaugeHistory != nullptr) {
        gaugeHistory->save(db, prepared.gauges);
    }
    transaction.commit();
}
