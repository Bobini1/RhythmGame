//
// Created by bobini on 18.08.23.
//

#include <algorithm>
#include <spdlog/spdlog.h>
#include <fmt/ranges.h>
#include "ChartRunner.h"

using namespace std::chrono_literals;
namespace gameplay {

namespace {

constexpr auto inputMappingSize = 16;

auto
mappingKeyFor(const input::BmsKey key) -> input::BmsKey
{
    switch (key) {
        case input::BmsKey::Col1sDown:
            return input::BmsKey::Col1sUp;
        case input::BmsKey::Col2sDown:
            return input::BmsKey::Col2sUp;
        default:
            return key;
    }
}

auto
restoreScratchDirection(input::BmsKey mapped, const input::BmsKey original)
  -> input::BmsKey
{
    if (original == input::BmsKey::Col1sDown &&
        mapped == input::BmsKey::Col1sUp) {
        return input::BmsKey::Col1sDown;
    }
    if (original == input::BmsKey::Col2sDown &&
        mapped == input::BmsKey::Col2sUp) {
        return input::BmsKey::Col2sDown;
    }
    return mapped;
}

auto
logicalColumnFor(const input::BmsKey key) -> int
{
    if (key == input::BmsKey::Col1sDown) {
        return static_cast<int>(input::BmsKey::Col1sUp);
    }
    if (key == input::BmsKey::Col2sDown) {
        return static_cast<int>(input::BmsKey::Col2sUp);
    }
    return static_cast<int>(key);
}

} // namespace

ChartRunner::ChartRunner(
  charts::ChartData* initialChartData,
  QFuture<std::unique_ptr<gameplay::BgaContainer>> initialBgaFuture,
  charts::ChartData::Keymode initialKeymode,
  Player* initialPlayer1,
  Player* initialPlayer2,
  QObject* parent)
  : QObject(parent)
  , player1(initialPlayer1)
  , player2(initialPlayer2)
  , chartData(initialChartData)
  , bgaFuture(std::move(initialBgaFuture))
  , keymode(initialKeymode)
{
    initialPlayer1->setParent(this);
    if (initialPlayer2 != nullptr) {
        initialPlayer2->setParent(this);
    }
    auto p1keymode = initialPlayer1->getScore()->getKeymode();
    if (p1keymode == charts::ChartData::Keymode::K10) {
        inputMapping = { 0, 1, 2, 3, 4, 5, 6, 7, 14, 13, 8, 9, 10, 11, 12, 15 };
    } else {
        inputMapping = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
    }
    initialChartData->setParent(this);
    connect(&bgaFutureWatcher,
            &QFutureWatcher<gameplay::Bga*>::finished,
            this,
            &ChartRunner::setup);
    bgaFutureWatcher.setFuture(this->bgaFuture);
    connect(
      initialPlayer1, &Player::statusChanged, this, [initialPlayer1, this] {
          if (initialPlayer1->getStatus() == Ready) {
              setup();
          }
      });
    if (initialPlayer2 != nullptr) {
        connect(
          initialPlayer2, &Player::statusChanged, this, [initialPlayer2, this] {
              if (initialPlayer2->getStatus() == Ready) {
                  setup();
              }
          });
    }
}

void
ChartRunner::start()
{
    if (status == Running || status == Finished) {
        return;
    }
    const auto wasPending = startPending();
    if (startGate.requestStart(status == Ready)) {
        startNow();
    }
    if (wasPending != startPending()) {
        emit startPendingChanged();
    }
}

auto
ChartRunner::startPending() const -> bool
{
    return startGate.hasPendingStart();
}

void
ChartRunner::holdStart()
{
    if (status == Loading || status == Ready) {
        startGate.hold();
    }
}

void
ChartRunner::releaseStart()
{
    if (startGate.release(status == Ready)) {
        startNow();
        emit startPendingChanged();
    }
}

void
ChartRunner::startNow()
{
    startTimepoint = std::chrono::steady_clock::now();
    setStatus(Running);
    propertyUpdateTimer.setTimerType(Qt::PreciseTimer);
    connect(&propertyUpdateTimer,
            &QTimer::timeout,
            this,
            &ChartRunner::updateElapsed,
            Qt::UniqueConnection);
    propertyUpdateTimer.start(1);
}

void
ChartRunner::updateElapsed()
{
    const auto now = std::chrono::steady_clock::now();
    const auto offset = now - startTimepoint;
    player1->update(offset,
                    /*lastUpdate=*/false);
    if (player2 != nullptr) {
        player2->update(offset,
                        /*lastUpdate=*/false);
    }
    bga->update(offset);
    if (player1->getStatus() == Finished &&
        (player2 == nullptr || player2->getStatus() == Finished)) {
        propertyUpdateTimer.stop();
        setStatus(Finished);
    }
}

void
ChartRunner::passKey(input::BmsKey key,
                     const EventType eventType,
                     const int64_t time)
{
    if (key == input::BmsKey::Start1 || key == input::BmsKey::Select1 ||
        key == input::BmsKey::Start2 || key == input::BmsKey::Select2) {
        return;
    }
    if (inputSuppressedValue) {
        return;
    }
    const auto keyIndex = static_cast<int>(mappingKeyFor(key));
    if (keyIndex < 0 || keyIndex >= inputMapping.size()) {
        spdlog::error("Input key {} is outside input mapping bounds {}",
                      keyIndex,
                      inputMapping.size());
        return;
    }
    const auto mappedIndex = inputMapping[keyIndex];
    if (mappedIndex < 0 || mappedIndex >= inputMappingSize) {
        spdlog::error("Mapped input key {} is outside valid range",
                      mappedIndex);
        return;
    }
    auto mapped =
      restoreScratchDirection(static_cast<input::BmsKey>(mappedIndex), key);
    const auto index = playerIndexFromKey(mapped);
    const bool popn = keymode == charts::ChartData::Keymode::K9;
    if (popn && (mappedIndex == 7 || mappedIndex > 9)) {
        return;
    }
    const auto doublePlay = charts::isDp(keymode) || popn;
    // key pressed for a player side that is not present
    if (!doublePlay && index == 1 && player2 == nullptr) {
        return;
    }
    auto* player = doublePlay || index == 0 ? player1 : player2;
    if (!doublePlay) {
        mapped = convertToP1Key(mapped);
    }
    const auto physicalKeyIndex = static_cast<std::size_t>(key);
    if (physicalKeyIndex >= pressedInputKeys.size()) {
        return;
    }
    auto& keyState = pressedInputKeys[physicalKeyIndex];
    // The referee never saw presses made before playback started.
    const bool visualOnly =
      status != Running ||
      (eventType == EventType::KeyRelease && keyState == KeyState::VisualOnly);
    if (eventType == EventType::KeyRelease) {
        keyState = KeyState::Released;
    } else if (status != Finished) {
        keyState = visualOnly ? KeyState::VisualOnly : KeyState::Gameplay;
    }
    if (visualOnly) {
        constexpr auto visualOffset = std::chrono::nanoseconds{ 0 };
        const auto logicalColumn = logicalColumnFor(mapped);
        if (eventType == ChartRunner::EventType::KeyPress) {
            player->getScore()->sendVisualOnlyTap(
              { logicalColumn,
                mapped,
                std::nullopt,
                visualOffset.count(),
                std::nullopt,
                HitEvent::Action::Press,
                /*initialNoteRemoved=*/false });
        } else {
            player->getScore()->sendVisualOnlyRelease(
              HitEvent{ logicalColumn,
                        mapped,
                        std::nullopt,
                        visualOffset.count(),
                        std::nullopt,
                        HitEvent::Action::Release,
                        /*initialNoteRemoved=*/false });
        }
        return;
    }
    auto offset =
      std::chrono::milliseconds{ time } - startTimepoint.time_since_epoch();
    player->passKey(mapped, eventType, offset);
}

void
ChartRunner::clearPressedInputKeys()
{
    pressedInputKeys.fill(KeyState::Released);
}

auto
ChartRunner::inputSuppressed() const -> bool
{
    return inputSuppressedValue;
}

void
ChartRunner::setInputSuppressed(bool suppressed)
{
    if (inputSuppressedValue == suppressed) {
        return;
    }
    if (suppressed) {
        auto pressedKeys = QList<input::BmsKey>{};
        pressedKeys.reserve(static_cast<qsizetype>(pressedInputKeys.size()));
        for (std::size_t index = 0; index < pressedInputKeys.size(); ++index) {
            if (pressedInputKeys[index] != KeyState::Released) {
                pressedKeys.push_back(static_cast<input::BmsKey>(index));
            }
        }
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count();
        for (const auto key : pressedKeys) {
            passKey(key, EventType::KeyRelease, now);
        }
        clearPressedInputKeys();
    }
    inputSuppressedValue = suppressed;
}

auto
ChartRunner::getChartData() const -> charts::ChartData*
{
    return chartData;
}
auto
ChartRunner::getKeymode() const -> charts::ChartData::Keymode
{
    return keymode;
}
auto
ChartRunner::getStatus() const -> Status
{
    return status;
}

void
ChartRunner::setStatus(const Status newStatus)
{
    if (this->status != newStatus) {
        this->status = newStatus;
        if (newStatus == Finished) {
            clearPressedInputKeys();
        }
        player1->setStatus(newStatus);
        if (player2 != nullptr) {
            player2->setStatus(newStatus);
        }
        emit statusChanged();
    }
}
void
ChartRunner::setup()
{
    if (++numberOfSetupCalls != (player2 != nullptr ? 3 : 2) ||
        status != Loading) {
        return;
    }
    if (bgaFuture.isCanceled()) {
        return;
    }
    bga = bgaFuture.takeResult().release();
    if (bga == nullptr) {
        return;
    }
    bga->setParent(this);
    emit bgaLoaded();
    setStatus(Ready);
    if (startGate.onReady()) {
        startNow();
        emit startPendingChanged();
    }
}
auto
ChartRunner::finish() -> QList<scores::BmsScore*>
{
    const auto wasPending = startPending();
    startGate.reset();
    propertyUpdateTimer.stop();
    clearPressedInputKeys();

    // if we didn't get bga yet, cancel
    if (bga == nullptr) {
        bgaFutureWatcher.cancel();
        bgaFuture.cancel();
    }

    auto ret = QList<scores::BmsScore*>{};
    if (player1->getStatus() == Running) {
        player1->update(std::chrono::nanoseconds{ player1->getChartLength() } +
                          10s,
                        /*lastUpdate=*/true);
    }
    if (player2 != nullptr && player2->getStatus() == Running) {
        player2->update(std::chrono::nanoseconds{ player2->getChartLength() } +
                          10s,
                        /*lastUpdate=*/true);
    }
    ret.push_back(player1->finish(*chartData));
    if (player2 != nullptr) {
        ret.push_back(player2->finish(*chartData));
    }
    setStatus(Finished);
    if (wasPending) {
        emit startPendingChanged();
    }
    return ret;
}
void
Player::setElapsed(const int64_t newElapsed)
{
    if (newElapsed != elapsed) {
        const auto delta = newElapsed - elapsed;
        elapsed = newElapsed;
        emit elapsedChanged(delta);
    }
}
auto
ChartRunner::getBga() const -> gameplay::BgaContainer*
{
    return bga;
}
auto
ChartRunner::getPlayer1() const -> Player*
{
    return player1;
}
auto
ChartRunner::getPlayer2() const -> Player*
{
    return player2;
}
auto
ChartRunner::getInputMapping() const -> QList<int>
{
    return inputMapping;
}
void
ChartRunner::setInputMapping(QList<int> newInputMapping)
{
    if (this->inputMapping == newInputMapping) {
        return;
    }
    if (newInputMapping.size() != inputMappingSize) {
        spdlog::error("Invalid input mapping size: {}", newInputMapping.size());
        return;
    }
    // validate input mapping
    auto sortedInputMapping = newInputMapping;
    std::ranges::sort(sortedInputMapping);
    auto expectedInputMapping = QList<int>{};
    expectedInputMapping.reserve(inputMappingSize);
    for (auto i = 0; i < inputMappingSize; ++i) {
        expectedInputMapping.append(i);
    }
    if (sortedInputMapping != expectedInputMapping) {
        spdlog::error("Invalid input mapping: {}",
                      fmt::join(newInputMapping, ","));
        return;
    }
    this->inputMapping = newInputMapping;
    emit inputMappingChanged();
}
auto
ChartRunner::currentOffsetFromStart() const -> std::chrono::nanoseconds
{
    if (status != Running) {
        return {};
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now() - startTimepoint);
}
Player::Player(charts::BmsNotes* initialNotes,
               BmsLiveScore* initialScore,
               GameplayState* initialState,
               profiles::Profile* initialProfile,
               QFuture<BmsGameReferee> initialReferee,
               std::chrono::nanoseconds initialChartLength,
               double initialBpm,
               QObject* parent)
  : QObject(parent)
  , notes(initialNotes)
  , state(initialState)
  , profile(initialProfile)
  , chartLength(initialChartLength)
  , bpm(initialBpm)
  , refereeFuture(std::move(initialReferee))
  , score(initialScore)
{
    initialNotes->setParent(this);
    initialScore->setParent(this);
    initialState->setParent(this);
    connect(&refereeWatcher,
            &QFutureWatcher<BmsGameReferee>::finished,
            this,
            &Player::setup);
    refereeWatcher.setFuture(refereeFuture);
    const auto columnStates = initialState->getColumnStates();
    for (qsizetype index = 0; index < columnStates.size(); ++index) {
        auto* column = columnStates[index];
        connect(initialScore,
                &BmsLiveScore::hit,
                column,
                [column, index](const HitEvent& event) {
                    if (index == event.getColumn()) {
                        column->onHitEvent(event);
                    }
                });
    }
}
void
Player::setBpm(double newBpm)
{
    if (newBpm != bpm) {
        bpm = newBpm;
        emit bpmChanged();
    }
}
void
Player::setScroll(double second)
{
    if (second != scroll) {
        scroll = second;
        emit scrollChanged();
    }
}
void
Player::setPosition(BmsGameReferee::Position newPosition)
{
    if (newPosition != position) {
        const auto delta = newPosition - position;
        position = newPosition;
        state->setPosition(position);
        emit positionChanged(delta);
    }
}
void
Player::setBeatPosition(BmsGameReferee::Position newBeatPosition)
{
    if (newBeatPosition != this->beatPosition) {
        const auto delta = newBeatPosition - this->beatPosition;
        this->beatPosition = newBeatPosition;
        emit beatPositionChanged(delta);
    }
}
void
Player::update(std::chrono::nanoseconds offsetFromStart, bool lastUpdate)
{
    setElapsed(offsetFromStart.count());
    if (referee) {
        referee->update(offsetFromStart, lastUpdate);
        const auto visualOffset =
          std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::duration<double, std::milli>(
              profile ? profile->getVars()->getGeneralVars()->getOffset()
                      : 0.0));
        const auto bpmChange = referee->getBpm(offsetFromStart + visualOffset);
        setBpm(bpmChange.bpm);
        setScroll(bpmChange.scroll);
        const auto newSpeed =
          referee->getSpeedMultiplier(offsetFromStart + visualOffset);
        if (speedMultiplier != newSpeed) {
            speedMultiplier = newSpeed;
            emit speedMultiplierChanged();
        }
        auto localPosition =
          referee->getPosition(bpmChange, offsetFromStart + visualOffset);
        setPosition(localPosition.position);
        setBeatPosition(localPosition.beatPosition);
        if (lastUpdate) {
            for (auto i = static_cast<int>(input::BmsKey::Col11);
                 i <= static_cast<int>(input::BmsKey::Col2sDown);
                 ++i) {
                referee->passReleased(
                  std::chrono::nanoseconds{ getChartLength() } + 10s,
                  static_cast<input::BmsKey>(i));
            }
        }
        if (offsetFromStart >= chartLength + 5s) {
            setStatus(ChartRunner::Finished);
        }
    }
}
void
Player::passKey(input::BmsKey key,
                ChartRunner::EventType eventType,
                std::chrono::nanoseconds offset)
{
    const auto logicalColumn = logicalColumnFor(key);
    if (!referee || status == ChartRunner::Status::Finished) {
        if (eventType == ChartRunner::EventType::KeyPress) {
            score->sendVisualOnlyTap({ logicalColumn,
                                       key,
                                       std::nullopt,
                                       offset.count(),
                                       std::nullopt,
                                       HitEvent::Action::Press,
                                       /*initialNoteRemoved=*/false });
        } else {
            score->sendVisualOnlyRelease(
              HitEvent{ logicalColumn,
                        key,
                        std::nullopt,
                        offset.count(),
                        std::nullopt,
                        HitEvent::Action::Release,
                        /*initialNoteRemoved=*/false });
        }
    } else {
        if (eventType == ChartRunner::EventType::KeyPress) {
            referee->passPressed(offset, key);
        } else {
            referee->passReleased(offset, key);
        }
    }
}
void
Player::setup()
{
    referee = refereeFuture.takeResult();
    speedMultiplier = speedMultiplierAt(std::chrono::nanoseconds::zero());
    emit speedMultiplierChanged();
    setStatus(ChartRunner::Status::Ready);
}
auto
Player::getNotes() const -> charts::BmsNotes*
{
    return notes;
}
auto
Player::getScore() const -> BmsLiveScore*
{
    return score;
}
auto
Player::getState() const -> GameplayState*
{
    return state;
}
auto
Player::getColumns() const -> QList<int>
{
    const auto keymode = score->getKeymode();
    const auto fiveKeys = keymode == charts::ChartData::Keymode::K5 ||
                          keymode == charts::ChartData::Keymode::K10;
    if (keymode == charts::ChartData::Keymode::K9) {
        return { 0, 1, 2, 3, 4, 5, 6, 8, 9 };
    }
    auto columns = fiveKeys ? QList<int>{ 7, 0, 1, 2, 3, 4 }
                            : QList<int>{ 7, 0, 1, 2, 3, 4, 5, 6 };
    if (keymode == charts::ChartData::Keymode::K10) {
        columns.append({ 8, 9, 10, 11, 12, 15 });
    } else if (keymode == charts::ChartData::Keymode::K14) {
        columns.append({ 8, 9, 10, 11, 12, 13, 14, 15 });
    }
    return columns;
}
bool
Player::isScratchColumn(int column) const
{
    return column == 7 || column == 15;
}
auto
Player::getProfile() const -> profiles::Profile*
{
    return profile;
}
auto
Player::getPosition() const -> double
{
    return position;
}
auto
Player::getBeatPosition() const -> double
{
    return beatPosition;
}
auto
Player::positionInfoAt(const std::chrono::nanoseconds offsetFromStart) const
  -> BmsGameReferee::PositionInfo
{
    if (!referee) {
        return { .position = position, .beatPosition = beatPosition };
    }

    const auto visualOffset =
      std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double, std::milli>(
          profile ? profile->getVars()->getGeneralVars()->getOffset() : 0.0));
    const auto visualOffsetFromStart = offsetFromStart + visualOffset;
    const auto bpmChange = referee->getBpm(visualOffsetFromStart);
    return BmsGameReferee::getPosition(bpmChange, visualOffsetFromStart);
}
auto
Player::speedMultiplierAt(const std::chrono::nanoseconds offsetFromStart) const
  -> double
{
    if (!referee) {
        return speedMultiplier;
    }
    const auto visualOffset =
      std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double, std::milli>(
          profile ? profile->getVars()->getGeneralVars()->getOffset() : 0.0));
    return referee->getSpeedMultiplier(offsetFromStart + visualOffset);
}

auto
Player::hasSpeedChanges() const -> bool
{
    return referee && referee->hasSpeedChanges();
}

auto
Player::positionAt(const std::chrono::nanoseconds offsetFromStart) const
  -> double
{
    return positionInfoAt(offsetFromStart).position;
}
auto
Player::beatPositionAt(const std::chrono::nanoseconds offsetFromStart) const
  -> double
{
    return positionInfoAt(offsetFromStart).beatPosition;
}
auto
Player::getElapsed() const -> int64_t
{
    return elapsed;
}
auto
Player::getStatus() const -> ChartRunner::Status
{
    return status;
}
void
Player::setStatus(const ChartRunner::Status newStatus)
{
    if (this->status != newStatus) {
        this->status = newStatus;
        emit statusChanged();
    }
}
auto
Player::getChartLength() const -> int64_t
{
    return chartLength.count();
}
double
Player::getBpm() const
{
    return bpm;
}
double
Player::getScroll() const
{
    return scroll;
}
auto
Player::finish(const charts::ChartData& chartData) -> scores::BmsScore*
{
    if (refereeFuture.isRunning()) {
        refereeFuture.cancel();
    }
    if (status == ChartRunner::Status::Loading) {
        return nullptr;
    }
    auto result = score->getResult();
    auto replayData = score->getReplayData();
    auto gaugeHistory = score->getGaugeHistory();
    auto currentScore = std::make_unique<scores::BmsScore>(
      std::move(result), std::move(replayData), std::move(gaugeHistory));
    if (auto* profilePtr = profile.get()) {
        try {
            currentScore->save(profilePtr->getDb());
            profilePtr->getScoreDb()->rememberScore(currentScore.get());
        } catch (const std::exception& e) {
            spdlog::error("Failed to save score: {}", e.what());
        }
        if (profilePtr->getLoginState() ==
              profiles::Profile::LoginState::LoggedIn &&
            !currentScore->getResult()->getGuid().isEmpty() &&
            currentScore->getSubmissionState() !=
              scores::BmsScore::SubmissionState::Submitted) {
            currentScore->setSubmissionState(
              scores::BmsScore::SubmissionState::Submitting);
            auto* submission =
              profilePtr->submitScore(*currentScore, chartData);
            connect(
              submission,
              &QNetworkReply::finished,
              currentScore.get(),
              [score = currentScore.get(), submission]() {
                  if (submission->error() != QNetworkReply::NoError) {
                      const auto qtError = submission->error();
                      const auto httpStatus =
                        submission
                          ->attribute(QNetworkRequest::HttpStatusCodeAttribute)
                          .toInt();
                      const auto contentTypeHeader =
                        submission->header(QNetworkRequest::ContentTypeHeader)
                          .toString();
                      const QByteArray respBody = submission->readAll();
                      submission->deleteLater();
                      spdlog::error(
                        "Score upload failed: qtError={} httpStatus={} "
                        "qtErrorStr={} contentType={} respBody={}",
                        static_cast<int>(qtError),
                        httpStatus,
                        submission->errorString().toStdString(),
                        contentTypeHeader.toStdString(),
                        std::string(respBody.constData(),
                                    static_cast<std::size_t>(respBody.size())));
                      if (submission
                            ->attribute(
                              QNetworkRequest::HttpStatusCodeAttribute)
                            .toInt() == 409) {
                          score->setSubmissionState(
                            scores::BmsScore::SubmissionState::Duplicate);
                      } else {
                          score->setSubmissionState(
                            scores::BmsScore::SubmissionState::Failed);
                      }
                  } else {
                      score->setSubmissionState(
                        scores::BmsScore::SubmissionState::Submitted);
                  }
                  submission->deleteLater();
              });
        } else if (profilePtr->getLoginState() !=
                     profiles::Profile::LoginState::LoggedIn ||
                   currentScore->getResult()->getGuid().isEmpty()) {
            currentScore->setSubmissionState(
              scores::BmsScore::SubmissionState::NotSubmitting);
        }
    } else {
        spdlog::warn("Profile was deleted before saving score");
    }
    return currentScore.release();
}
RePlayer::RePlayer(charts::BmsNotes* newNotes,
                   BmsLiveScore* newScore,
                   GameplayState* newState,
                   profiles::Profile* newProfile,
                   QFuture<BmsGameReferee> newReferee,
                   std::chrono::nanoseconds newChartLength,
                   double initialBpm,
                   scores::BmsScore* initialReplayedScore,
                   QObject* parent)
  : Player(newNotes,
           newScore,
           newState,
           newProfile,
           std::move(newReferee),
           newChartLength,
           initialBpm,
           parent)
  , replayedScore(initialReplayedScore->clone(this).release())
  , events(this->replayedScore->getReplayData()->getHitEvents())
{
}
void
RePlayer::passKey(input::BmsKey /*key*/,
                  ChartRunner::EventType /*eventType*/,
                  std::chrono::nanoseconds /*offset*/)
{
}
void
RePlayer::update(const std::chrono::nanoseconds offsetFromStart,
                 const bool lastUpdate)
{
    while (!events.empty() &&
           events.front().getOffsetFromStart() <= offsetFromStart.count()) {
        const auto event = events.front();
        events = events.subspan(1);
        const auto hitOffset =
          std::chrono::nanoseconds{ event.getOffsetFromStart() };
        if (event.getAction() == HitEvent::Action::Press) {
            referee->update(hitOffset, lastUpdate);
            referee->passPressed(
              hitOffset,
              event.getKeyOptional().value_or(
                static_cast<input::BmsKey>(event.getColumn())));
        } else if (event.getAction() == HitEvent::Action::Release) {
            referee->update(hitOffset, lastUpdate);
            referee->passReleased(
              hitOffset,
              event.getKeyOptional().value_or(
                static_cast<input::BmsKey>(event.getColumn())));
        }
    }
    Player::update(offsetFromStart, lastUpdate);
}
auto
RePlayer::getReplayedScore() const -> scores::BmsScore*
{
    return replayedScore;
}
AutoPlayer::AutoPlayer(charts::BmsNotes* newNotes,
                       BmsLiveScore* newScore,
                       GameplayState* newState,
                       profiles::Profile* newProfile,
                       QFuture<BmsGameReferee> newReferee,
                       std::chrono::nanoseconds newChartLength,
                       double initialBpm,
                       std::vector<HitEvent> initialEvents,
                       QObject* parent)
  : Player(newNotes,
           newScore,
           newState,
           newProfile,
           std::move(newReferee),
           newChartLength,
           initialBpm,
           parent)
  , eventsVec(std::move(initialEvents))
  , events(eventsVec)
{
}
void
AutoPlayer::passKey(input::BmsKey /*key*/,
                    ChartRunner::EventType /*eventType*/,
                    std::chrono::nanoseconds /*offset*/)
{
}
void
AutoPlayer::update(std::chrono::nanoseconds offsetFromStart, bool lastUpdate)
{
    while (!events.empty() &&
           events.front().getOffsetFromStart() <= offsetFromStart.count()) {
        const auto event = events.front();
        events = events.subspan(1);
        const auto hitOffset =
          std::chrono::nanoseconds{ event.getOffsetFromStart() };
        if (event.getAction() == HitEvent::Action::Press) {
            referee->update(hitOffset, lastUpdate);
            referee->passPressed(
              hitOffset,
              event.getKeyOptional().value_or(
                static_cast<input::BmsKey>(event.getColumn())));
        } else if (event.getAction() == HitEvent::Action::Release) {
            referee->update(hitOffset, lastUpdate);
            referee->passReleased(
              hitOffset,
              event.getKeyOptional().value_or(
                static_cast<input::BmsKey>(event.getColumn())));
        }
    }
    Player::update(offsetFromStart, lastUpdate);
}
} // namespace gameplay
