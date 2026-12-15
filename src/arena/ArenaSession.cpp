#include "ArenaSession.h"

#include "ArenaBinaryProtocol.h"
#include "ArenaProtocol.h"
#include "scores/BmsResult.h"
#include "scores/BmsScore.h"
#include "gameplay/ChartRunner.h"

#include <QByteArray>
#include <QCryptographicHash>

#include <algorithm>
#include <limits>
#include <type_traits>
#include <utility>

namespace arena {
namespace {

template<class... Ts>
struct Overloaded : Ts...
{
    using Ts::operator()...;
};
template<class... Ts>
Overloaded(Ts...) -> Overloaded<Ts...>;

auto
commandCode(CommandErrorCode code) -> QString
{
    switch (code) {
        case CommandErrorCode::AuthRequired:
            return QStringLiteral("auth_required");
        case CommandErrorCode::AlreadyInRoom:
            return QStringLiteral("already_in_room");
        case CommandErrorCode::NotInRoom:
            return QStringLiteral("not_in_room");
        case CommandErrorCode::RoomNotFound:
            return QStringLiteral("room_not_found");
        case CommandErrorCode::RoomPasswordInvalid:
            return QStringLiteral("room_password_invalid");
        case CommandErrorCode::RoomFull:
            return QStringLiteral("room_full");
        case CommandErrorCode::RoomBanned:
            return QStringLiteral("room_banned");
        case CommandErrorCode::RoomDuplicateIdentity:
            return QStringLiteral("room_duplicate_identity");
        case CommandErrorCode::RoomGenerationStale:
            return QStringLiteral("room_generation_stale");
        case CommandErrorCode::ConnectionGenerationStale:
            return QStringLiteral("connection_generation_stale");
        case CommandErrorCode::PermissionDenied:
            return QStringLiteral("permission_denied");
        case CommandErrorCode::TargetNotFound:
            return QStringLiteral("target_not_found");
        case CommandErrorCode::CannotKickSelf:
            return QStringLiteral("cannot_kick_self");
        case CommandErrorCode::ChatEmpty:
            return QStringLiteral("chat_empty");
        case CommandErrorCode::ChatTooLong:
            return QStringLiteral("chat_too_long");
        case CommandErrorCode::RateLimited:
            return QStringLiteral("rate_limited");
        case CommandErrorCode::RoundsCapabilityRequired:
            return QStringLiteral("rounds_capability_required");
        case CommandErrorCode::CompetitionCapabilityRequired:
            return QStringLiteral("competition_capability_required");
        case CommandErrorCode::InventoryInvalid:
            return QStringLiteral("inventory_invalid");
        case CommandErrorCode::InventoryStale:
            return QStringLiteral("inventory_stale");
        case CommandErrorCode::InventoryCapacityExceeded:
            return QStringLiteral("inventory_capacity_exceeded");
        case CommandErrorCode::AvailabilityStale:
            return QStringLiteral("availability_stale");
        case CommandErrorCode::SelectionNotCommon:
            return QStringLiteral("selection_not_common");
        case CommandErrorCode::SelectionStale:
            return QStringLiteral("selection_stale");
        case CommandErrorCode::ReadyNotAllowed:
            return QStringLiteral("ready_not_allowed");
        case CommandErrorCode::RoundStale:
            return QStringLiteral("round_stale");
        case CommandErrorCode::LaunchStageStale:
            return QStringLiteral("launch_stage_stale");
        case CommandErrorCode::ResultInvalid:
            return QStringLiteral("result_invalid");
        case CommandErrorCode::RoundAlreadyTerminal:
            return QStringLiteral("round_already_terminal");
        case CommandErrorCode::ServerCapacity:
            return QStringLiteral("server_capacity");
    }
    return {};
}

auto
fatalCode(FatalErrorCode code) -> QString
{
    switch (code) {
        case FatalErrorCode::MalformedMessage:
            return QStringLiteral("malformed_message");
        case FatalErrorCode::FrameTooLarge:
            return QStringLiteral("frame_too_large");
        case FatalErrorCode::UnexpectedBinary:
            return QStringLiteral("unexpected_binary");
        case FatalErrorCode::HelloRequired:
            return QStringLiteral("hello_required");
        case FatalErrorCode::HelloRepeated:
            return QStringLiteral("hello_repeated");
        case FatalErrorCode::ProtocolIncompatible:
            return QStringLiteral("protocol_incompatible");
        case FatalErrorCode::CapabilityRequired:
            return QStringLiteral("capability_required");
        case FatalErrorCode::InvalidTicket:
            return QStringLiteral("invalid_ticket");
        case FatalErrorCode::TicketReplayed:
            return QStringLiteral("ticket_replayed");
        case FatalErrorCode::MalformedInventory:
            return QStringLiteral("malformed_inventory");
    }
    return {};
}

auto
protocolCode(ProtocolFailureCode code) -> QString
{
    switch (code) {
        case ProtocolFailureCode::MalformedMessage:
            return QStringLiteral("malformed_message");
        case ProtocolFailureCode::FrameTooLarge:
            return QStringLiteral("frame_too_large");
        case ProtocolFailureCode::ProtocolIncompatible:
            return QStringLiteral("protocol_incompatible");
        case ProtocolFailureCode::CapabilityRequired:
            return QStringLiteral("capability_required");
    }
    return {};
}

auto
ticketFailureCode(ArenaIdentityProvider::TicketFailure failure)
  -> std::pair<QString, QString>
{
    switch (failure) {
        case ArenaIdentityProvider::TicketFailure::NotLoggedIn:
            return { QStringLiteral("ticket_not_logged_in"),
                     QStringLiteral("arena.error.authRequired") };
        case ArenaIdentityProvider::TicketFailure::Network:
            return { QStringLiteral("ticket_network"),
                     QStringLiteral("arena.error.ticketNetwork") };
        case ArenaIdentityProvider::TicketFailure::Rejected:
            return { QStringLiteral("ticket_rejected"),
                     QStringLiteral("arena.error.invalidTicket") };
        case ArenaIdentityProvider::TicketFailure::MalformedResponse:
            return { QStringLiteral("ticket_malformed_response"),
                     QStringLiteral("arena.error.ticketMalformedResponse") };
    }
    return {};
}

auto
transportFailureCode(ArenaTransport::Error error) -> std::pair<QString, QString>
{
    switch (error) {
        case ArenaTransport::Error::ConnectionFailed:
            return { QStringLiteral("transport_connection_failed"),
                     QStringLiteral("arena.error.connectionFailed") };
        case ArenaTransport::Error::RemoteClosed:
            return { QStringLiteral("transport_remote_closed"),
                     QStringLiteral("arena.error.remoteClosed") };
        case ArenaTransport::Error::TlsFailed:
            return { QStringLiteral("transport_tls_failed"),
                     QStringLiteral("arena.error.tlsFailed") };
        case ArenaTransport::Error::Other:
            return { QStringLiteral("transport_error"),
                     QStringLiteral("arena.error.transport") };
    }
    return {};
}

auto
packedDigest(const QByteArray& packed) -> QString
{
    return QString::fromLatin1(
      QCryptographicHash::hash(packed, QCryptographicHash::Sha256).toHex());
}

auto
decodeTransferId(QStringView encoded) -> QByteArray
{
    const auto result = QByteArray::fromBase64(
      encoded.toLatin1(),
      QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    return result.size() == ArenaTransferIdBytes ? result : QByteArray{};
}

auto
probeFailureReason(ArenaProbeFailure failure)
  -> std::optional<RoundProbeFailureReason>
{
    switch (failure) {
        case ArenaProbeFailure::None:
            return std::nullopt;
        case ArenaProbeFailure::MissingFile:
            return RoundProbeFailureReason::MissingFile;
        case ArenaProbeFailure::HashMismatch:
            return RoundProbeFailureReason::HashMismatch;
        case ArenaProbeFailure::ReadFailed:
            return RoundProbeFailureReason::ReadFailed;
        case ArenaProbeFailure::Cancelled:
            return RoundProbeFailureReason::Cancelled;
    }
    return RoundProbeFailureReason::Cancelled;
}

auto
loadFailureReason(ArenaLoadFailure failure) -> RoundLoadFailureReason
{
    switch (failure) {
        case ArenaLoadFailure::MissingFile:
            return RoundLoadFailureReason::MissingFile;
        case ArenaLoadFailure::HashMismatch:
            return RoundLoadFailureReason::HashMismatch;
        case ArenaLoadFailure::ParseFailed:
            return RoundLoadFailureReason::ParseFailed;
        case ArenaLoadFailure::UnsupportedConfig:
            return RoundLoadFailureReason::UnsupportedConfig;
        case ArenaLoadFailure::ResourceFailed:
            return RoundLoadFailureReason::ResourceFailed;
        case ArenaLoadFailure::Cancelled:
            return RoundLoadFailureReason::Cancelled;
    }
    return RoundLoadFailureReason::Cancelled;
}

auto
roundLaunchCancellationStatusKey(RoundLaunchCancellationReason reason)
  -> QString
{
    switch (reason) {
        case RoundLaunchCancellationReason::MissingFile:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.missingFile");
        case RoundLaunchCancellationReason::HashMismatch:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.hashMismatch");
        case RoundLaunchCancellationReason::ReadFailed:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.readFailed");
        case RoundLaunchCancellationReason::ParseFailed:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.parseFailed");
        case RoundLaunchCancellationReason::UnsupportedConfig:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.unsupportedConfig");
        case RoundLaunchCancellationReason::ResourceFailed:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.resourceFailed");
        case RoundLaunchCancellationReason::ProbeTimeout:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.probeTimeout");
        case RoundLaunchCancellationReason::LoadTimeout:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.loadTimeout");
        case RoundLaunchCancellationReason::ParticipantLeft:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.participantLeft");
        case RoundLaunchCancellationReason::ParticipantKicked:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.participantKicked");
        case RoundLaunchCancellationReason::ChartLengthMismatch:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.chartLengthMismatch");
        case RoundLaunchCancellationReason::ServerShutdown:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.serverShutdown");
        case RoundLaunchCancellationReason::Cancelled:
            return QStringLiteral(
              "arena.status.roundLaunchCancelled.cancelled");
    }
    return {};
}

auto
sameFrozenRound(const FrozenRound& left, const FrozenRound& right) -> bool
{
    return left.roundId == right.roundId &&
           left.launchAttemptId == right.launchAttemptId &&
           left.selectionRevision == right.selectionRevision &&
           left.availabilityRevision == right.availabilityRevision &&
           left.selection == right.selection &&
           left.participants == right.participants;
}

auto
hasCompetitionRoundShape(const FrozenRound& round) -> bool
{
    return std::ranges::all_of(round.participants,
                               [](const FrozenParticipant& participant) {
                                   return participant.identity.has_value();
                               });
}

auto
frozenInventoryRevision(const FrozenRound& round, QStringView memberId)
  -> std::optional<qint64>
{
    const auto participant = std::ranges::find_if(
      round.participants, [memberId](const FrozenParticipant& candidate) {
          return candidate.memberId == memberId;
      });
    return participant == round.participants.cend()
             ? std::nullopt
             : std::optional<qint64>{ participant->inventoryRevision };
}

auto
noteOrderName(NoteOrder value) -> QString
{
    switch (value) {
        case NoteOrder::NormalOrMirror:
            return QStringLiteral("Normal/Mirror");
        case NoteOrder::Random:
            return QStringLiteral("Random");
        case NoteOrder::SRandom:
            return QStringLiteral("S-Random");
        case NoteOrder::RRandom:
            return QStringLiteral("R-Random");
        case NoteOrder::RandomPlus:
            return QStringLiteral("Random+");
        case NoteOrder::SRandomPlus:
            return QStringLiteral("S-Random+");
        case NoteOrder::BeatorajaRandom:
            return QStringLiteral("Beatoraja Random");
        case NoteOrder::BeatorajaRandomEx:
            return QStringLiteral("Beatoraja Random EX");
        case NoteOrder::Lr2Random:
            return QStringLiteral("LR2 Random");
        case NoteOrder::Lr2RandomEx:
            return QStringLiteral("LR2 Random EX");
    }
    return {};
}

auto
dpModeName(DpMode value) -> QString
{
    switch (value) {
        case DpMode::Off:
            return QStringLiteral("Off");
        case DpMode::Flip:
            return QStringLiteral("Flip");
        case DpMode::Lr2Flip:
            return QStringLiteral("LR2 Flip");
        case DpMode::Battle:
            return QStringLiteral("Battle");
    }
    return {};
}

auto
optionsSummary(const SelectionSnapshot& selection) -> QString
{
    const auto nativeDouble =
      selection.keyMode == 10 || selection.keyMode == 14;
    const auto battle = selection.dpMode == DpMode::Battle && !nativeDouble &&
                        (selection.keyMode == 5 || selection.keyMode == 7);
    const auto showP2 = nativeDouble || battle;
    const auto showDp =
      (nativeDouble && (selection.dpMode == DpMode::Flip ||
                        selection.dpMode == DpMode::Lr2Flip)) ||
      battle;
    if (!showP2 && !showDp) {
        return noteOrderName(selection.noteOrderP1);
    }

    auto parts = QStringList{ QStringLiteral("P1 %1").arg(
      noteOrderName(selection.noteOrderP1)) };
    if (showP2) {
        parts.append(
          QStringLiteral("P2 %1").arg(noteOrderName(selection.noteOrderP2)));
    }
    if (showDp) {
        parts.append(QStringLiteral("DP %1").arg(dpModeName(selection.dpMode)));
    }
    return parts.join(QStringLiteral(" | "));
}

auto
terminalRequestId(const std::variant<RoundResultSubmit, RoundAbandon>& message)
  -> QString
{
    return std::visit([](const auto& value) { return value.requestId; },
                      message);
}

auto
terminalKind(const std::variant<RoundResultSubmit, RoundAbandon>& message)
  -> TerminalKind
{
    return std::holds_alternative<RoundResultSubmit>(message)
             ? TerminalKind::Finished
             : TerminalKind::Dnf;
}

auto
standingIsTerminal(const LiveStandingEntry& entry) -> bool
{
    return std::holds_alternative<LiveFinishedStanding>(entry.state) ||
           std::holds_alternative<LiveDnfStanding>(entry.state);
}

} // namespace

ArenaSession::ArenaSession(ArenaTransport* transport,
                           ArenaIdentityProvider* identityProvider,
                           ArenaScheduler* scheduler,
                           QUrl endpoint,
                           QString clientVersion,
                           ArenaInventorySource* inventorySource,
                           ArenaRoundLoader* roundLoader,
                           ArenaGameplaySource* gameplaySource,
                           QObject* parent)
  : QObject(parent)
  , transportValue(transport)
  , identityProviderValue(identityProvider)
  , schedulerValue(scheduler)
  , inventorySourceValue(inventorySource)
  , roundLoaderValue(roundLoader)
  , gameplaySourceValue(gameplaySource)
  , endpointValue(std::move(endpoint))
  , clientVersionValue(std::move(clientVersion))
  , rooms(this)
  , currentMembers(this)
  , chat(this)
  , availabilityValue(this)
  , currentLiveStandings(this)
  , lastResultValue(this)
  , presentedResultValue(this)
  , opponentTargetValue(this)
  , lastLoggedIn(identityProvider != nullptr && identityProvider->loggedIn())
{
    Q_ASSERT(transportValue != nullptr);
    Q_ASSERT(identityProviderValue != nullptr);
    Q_ASSERT(schedulerValue != nullptr);
    Q_ASSERT(endpointValue.isValid());
    Q_ASSERT(endpointValue.scheme() == QStringLiteral("ws") ||
             endpointValue.scheme() == QStringLiteral("wss"));

    connect(transportValue,
            &ArenaTransport::connected,
            this,
            &ArenaSession::handleConnected);
    connect(transportValue,
            &ArenaTransport::disconnected,
            this,
            &ArenaSession::handleDisconnected);
    connect(transportValue,
            &ArenaTransport::transportError,
            this,
            &ArenaSession::handleTransportError);
    connect(transportValue,
            &ArenaTransport::textReceived,
            this,
            &ArenaSession::handleText);
    connect(transportValue,
            &ArenaTransport::binaryReceived,
            this,
            &ArenaSession::handleBinary);
    connect(identityProviderValue,
            &ArenaIdentityProvider::ticketReady,
            this,
            &ArenaSession::handleTicketReady);
    connect(identityProviderValue,
            &ArenaIdentityProvider::ticketFailed,
            this,
            &ArenaSession::handleTicketFailure);
    connect(identityProviderValue,
            &ArenaIdentityProvider::activeProfileChanged,
            this,
            &ArenaSession::handleActiveProfileChanged);
    connect(identityProviderValue,
            &ArenaIdentityProvider::loginStateChanged,
            this,
            &ArenaSession::handleLoginStateChanged);
    connect(&availabilityValue, &ArenaAvailabilityIndex::changed, this, [this] {
        emit availabilityChanged();
        emit selectionChanged();
        emit readyChanged();
    });
    connect(this,
            &ArenaSession::selectionChanged,
            this,
            &ArenaSession::selectedByDisplayNameChanged);
    const auto notifySelectedByDisplayName = [this] {
        if (!selectedByMemberIdValue.isEmpty()) {
            emit selectedByDisplayNameChanged();
        }
    };
    connect(&currentMembers,
            &QAbstractItemModel::modelReset,
            this,
            notifySelectedByDisplayName);
    connect(&currentMembers,
            &QAbstractItemModel::rowsInserted,
            this,
            notifySelectedByDisplayName);
    connect(&currentMembers,
            &QAbstractItemModel::rowsRemoved,
            this,
            notifySelectedByDisplayName);
    connect(
      &currentMembers,
      &QAbstractItemModel::dataChanged,
      this,
      [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
          if (!selectedByMemberIdValue.isEmpty() &&
              (roles.isEmpty() ||
               roles.contains(ArenaMemberListModel::DisplayNameRole))) {
              emit selectedByDisplayNameChanged();
          }
      });
    if (inventorySourceValue != nullptr) {
        connect(inventorySourceValue,
                &ArenaInventorySource::generationChanged,
                this,
                &ArenaSession::handleInventoryGenerationChanged);
        connect(inventorySourceValue,
                &ArenaInventorySource::snapshotReady,
                this,
                &ArenaSession::handleInventorySnapshotReady);
        connect(inventorySourceValue,
                &ArenaInventorySource::snapshotFailed,
                this,
                &ArenaSession::handleInventorySnapshotFailed);
    }
    if (roundLoaderValue != nullptr) {
        connect(roundLoaderValue,
                &ArenaRoundLoader::probeFinished,
                this,
                &ArenaSession::handleProbeFinished);
        connect(roundLoaderValue,
                &ArenaRoundLoader::loadFinished,
                this,
                &ArenaSession::handleLoadFinished);
        connect(roundLoaderValue,
                &ArenaRoundLoader::loadFailed,
                this,
                &ArenaSession::handleLoadFailed);
    }
}

ArenaSession::~ArenaSession()
{
    ++lifecycleGenerationValue;
    cancelReconnectTasks();
    cancelAnonymousBrowseTasks();
    currentTicketRequestId = 0;
    roundValue.reset();
    clearRoundTransfers();
    invalidateTransport();
}

auto
ArenaSession::getState() const -> State
{
    return stateValue;
}
auto
ArenaSession::getActive() const -> bool
{
    return activeValue;
}
auto
ArenaSession::getAuthenticated() const -> bool
{
    return authenticatedValue;
}
auto
ArenaSession::getLoginRequired() const -> bool
{
    return loginRequiredValue;
}
auto
ArenaSession::getDirectoryReady() const -> bool
{
    return directoryReadyValue;
}
auto
ArenaSession::getAdmissionPending() const -> bool
{
    return !std::holds_alternative<std::monostate>(pendingAdmission);
}
auto
ArenaSession::getErrorCode() const -> QString
{
    return errorCode;
}
auto
ArenaSession::getErrorMessageKey() const -> QString
{
    return errorMessageKeyValue;
}
auto
ArenaSession::getRoundLaunchCancellationStatusKey() const -> QString
{
    return roundLaunchCancellationStatusKeyValue;
}
auto
ArenaSession::getRoomId() const -> QString
{
    return roomIdValue;
}
auto
ArenaSession::getRoomName() const -> QString
{
    return roomNameValue;
}
auto
ArenaSession::getRoomGeneration() const -> qint64
{
    return roomGenerationValue;
}
auto
ArenaSession::getSelfMemberId() const -> QString
{
    return selfMemberIdValue;
}
auto
ArenaSession::getOwnerMemberId() const -> QString
{
    return ownerMemberIdValue.value_or(QString{});
}
auto
ArenaSession::getIsOwner() const -> bool
{
    return !selfMemberIdValue.isEmpty() && ownerMemberIdValue &&
           selfMemberIdValue == *ownerMemberIdValue;
}
auto
ArenaSession::getRoundsAvailable() const -> bool
{
    return roundsAvailableValue;
}
auto
ArenaSession::competitionAvailable() const -> bool
{
    return competitionAvailableValue;
}
auto
ArenaSession::getAvailabilitySyncing() const -> bool
{
    return availabilityValue.state() == ArenaAvailabilityIndex::State::Syncing;
}
auto
ArenaSession::getAvailability() -> ArenaAvailabilityIndex*
{
    return &availabilityValue;
}
auto
ArenaSession::getRoomPhase() const -> RoomPhase
{
    return roomPhase;
}
auto
ArenaSession::canParticipateInSelection() const -> bool
{
    return stateValue == State::InRoom && roundsAvailableValue &&
           roomPhase == RoomPhase::Selecting && !roundValue &&
           !pendingInventoryUpload &&
           selfInventoryState == InventoryState::Ready &&
           selfInventoryRevision > 0 && roomAvailabilityRevision > 0 &&
           availabilityValue.state() == ArenaAvailabilityIndex::State::Ready &&
           availabilityValue.revision() == roomAvailabilityRevision &&
           selfAvailabilityAppliedRevision == roomAvailabilityRevision;
}
auto
ArenaSession::getCanSelect() const -> bool
{
    return canParticipateInSelection();
}
auto
ArenaSession::getCanReady() const -> bool
{
    return canParticipateInSelection() && selectionValue.has_value() &&
           !selfReady;
}
auto
ArenaSession::getReady() const -> bool
{
    return selfReady;
}
auto
ArenaSession::getSelectedTitle() const -> QString
{
    return selectionValue ? selectionValue->title : QString{};
}
auto
ArenaSession::getSelectedSubtitle() const -> QString
{
    return selectionValue ? selectionValue->subtitle : QString{};
}
auto
ArenaSession::getSelectedMd5() const -> QString
{
    return selectionValue && selectionValue->md5 ? *selectionValue->md5
                                                 : QString{};
}
auto
ArenaSession::getSelectedByMemberId() const -> QString
{
    return selectedByMemberIdValue;
}
auto
ArenaSession::getSelectedByDisplayName() const -> QString
{
    return currentMembers.displayNameForMemberId(selectedByMemberIdValue);
}
auto
ArenaSession::getSelectionRevision() const -> qint64
{
    return selectionRevisionValue;
}
auto
ArenaSession::getCurrentRoundId() const -> QString
{
    return roundValue ? roundValue->roundId : QString{};
}
auto
ArenaSession::getRooms() -> ArenaRoomListModel*
{
    return &rooms;
}
auto
ArenaSession::getMembers() -> ArenaMemberListModel*
{
    return &currentMembers;
}
auto
ArenaSession::getChat() -> ArenaChatModel*
{
    return &chat;
}
auto
ArenaSession::liveStandings() -> ArenaStandingsModel*
{
    return &currentLiveStandings;
}
auto
ArenaSession::lastResult() -> ArenaResultModel*
{
    return &lastResultValue;
}
auto
ArenaSession::presentedResult() -> ArenaResultModel*
{
    return &presentedResultValue;
}
auto
ArenaSession::opponentTarget() -> ArenaOpponentTarget*
{
    return &opponentTargetValue;
}
auto
ArenaSession::arenaRunner() const -> gameplay::ChartRunner*
{
    return arenaRunnerValue.data();
}
auto
ArenaSession::arenaGameplayActive() const -> bool
{
    return arenaGameplayActiveValue;
}
auto
ArenaSession::resultPresentationActive() const -> bool
{
    return resultPresentationActiveValue;
}
auto
ArenaSession::chatOpen() const -> bool
{
    return chatOpenValue;
}

auto
ArenaSession::unreadChatCount() const -> int
{
    return unreadChatCountValue;
}

auto
ArenaSession::latestUnreadChatDisplayName() const -> QString
{
    return latestUnreadChatDisplayNameValue;
}

auto
ArenaSession::latestUnreadChatText() const -> QString
{
    return latestUnreadChatTextValue;
}

auto
ArenaSession::arenaOptionsSummary() const -> QString
{
    return arenaOptionsSummaryValue;
}

void
ArenaSession::setState(State state)
{
    if (stateValue == state) {
        return;
    }
    stateValue = state;
    emit stateChanged();
}

void
ArenaSession::setActive(bool active)
{
    if (activeValue == active) {
        return;
    }
    activeValue = active;
    emit activeChanged();
}

void
ArenaSession::setAuthenticated(bool authenticated)
{
    if (authenticatedValue == authenticated) {
        return;
    }
    authenticatedValue = authenticated;
    emit authenticatedChanged();
}

void
ArenaSession::setLoginRequired(bool required)
{
    if (loginRequiredValue == required) {
        return;
    }
    loginRequiredValue = required;
    emit loginRequiredChanged();
}

void
ArenaSession::setDirectoryReady(bool ready)
{
    if (directoryReadyValue == ready) {
        return;
    }
    directoryReadyValue = ready;
    emit directoryReadyChanged();
}

void
ArenaSession::setRoundsAvailable(bool available)
{
    if (roundsAvailableValue == available) {
        return;
    }
    roundsAvailableValue = available;
    emit capabilitiesChanged();
    emit selectionChanged();
    emit readyChanged();
}

void
ArenaSession::setCompetitionAvailable(bool available)
{
    if (competitionAvailableValue == available) {
        return;
    }
    competitionAvailableValue = available;
    emit capabilitiesChanged();
    emit selectionChanged();
    emit readyChanged();
}

void
ArenaSession::clearError()
{
    if (errorCode.isEmpty() && errorMessageKeyValue.isEmpty()) {
        return;
    }
    errorCode.clear();
    errorMessageKeyValue.clear();
    emit errorChanged();
}

void
ArenaSession::setError(QString code, QString messageKey)
{
    if (errorCode == code && errorMessageKeyValue == messageKey) {
        return;
    }
    errorCode = std::move(code);
    errorMessageKeyValue = std::move(messageKey);
    emit errorChanged();
}

void
ArenaSession::setRoundLaunchCancellationStatusKey(QString statusKey)
{
    if (roundLaunchCancellationStatusKeyValue == statusKey) {
        return;
    }
    roundLaunchCancellationStatusKeyValue = std::move(statusKey);
    emit roundLaunchCancellationStatusKeyChanged();
}

void
ArenaSession::setPendingAdmission(PendingAdmission admission)
{
    const auto wasPending = getAdmissionPending();
    pendingAdmission = std::move(admission);
    if (wasPending != getAdmissionPending()) {
        emit admissionPendingChanged();
    }
}

void
ArenaSession::clearPendingAdmission()
{
    setPendingAdmission(std::monostate{});
    pendingAdmissionRequestId.clear();
    setLoginRequired(false);
}

void
ArenaSession::restoreAnonymousAfterAdmissionFailure(QString code,
                                                    QString messageKey)
{
    invalidateAsyncWork();
    clearPendingAdmission();
    invalidateTransport();
    clearRoom();
    setAuthenticated(false);
    setError(std::move(code), std::move(messageKey));
    openAnonymousBrowsing();
}

void
ArenaSession::connectForBrowsing()
{
    if (activeValue) {
        return;
    }
    setActive(true);
    legacyFallbackAvailable = true;
    legacyBrowseOnly = false;
    clearError();
    openAnonymousBrowsing();
}

void
ArenaSession::startTransport(HandshakeKind kind)
{
    invalidateTransport();
    setRoundsAvailable(false);
    setCompetitionAvailable(false);
    protocolReady = false;
    handshakeKind = kind;
    directoryRevision.reset();
    directoryResyncPending = false;
    setDirectoryReady(false);
    auto generation = nextTransportGeneration++;
    if (generation == ArenaTransport::InvalidGeneration) {
        generation = nextTransportGeneration++;
    }
    currentTransportGeneration = generation;
    transportValue->connectTo(generation, endpointValue);
}

void
ArenaSession::invalidateTransport()
{
    const auto generation = std::exchange(currentTransportGeneration,
                                          ArenaTransport::InvalidGeneration);
    protocolReady = false;
    handshakeKind = HandshakeKind::None;
    setRoundsAvailable(false);
    setCompetitionAvailable(false);
    if (generation != ArenaTransport::InvalidGeneration) {
        transportValue->close(generation);
    }
}

void
ArenaSession::openAnonymousBrowsing()
{
    if (!activeValue) {
        return;
    }
    cancelAnonymousBrowseTasks();
    nextBrowseBackoffMs = InitialBackoffMs;
    setAuthenticated(false);
    setState(State::Disconnected);
    startAnonymousBrowseAttempt();
}

void
ArenaSession::startAnonymousBrowseAttempt()
{
    if (!isAnonymousBrowsing()) {
        return;
    }
    cancelTask(browseRetryTask);
    cancelTask(browseAttemptTimeoutTask);
    startTransport(HandshakeKind::AnonymousBrowse);
    const auto lifecycle = lifecycleGenerationValue;
    const auto generation = currentTransportGeneration;
    browseAttemptTimeoutTask = schedulerValue->scheduleOnce(
      AttemptTimeoutMs, this, [this, lifecycle, generation] {
          browseAttemptTimeoutTask = ArenaScheduler::InvalidTaskId;
          if (lifecycle == lifecycleGenerationValue &&
              generation == currentTransportGeneration &&
              isAnonymousBrowsing() && !directoryReadyValue) {
              scheduleAnonymousBrowseRetry();
          }
      });
}

void
ArenaSession::scheduleAnonymousBrowseRetry()
{
    if (!isAnonymousBrowsing()) {
        return;
    }
    cancelTask(browseAttemptTimeoutTask);
    invalidateTransport();
    setDirectoryReady(false);
    setAuthenticated(false);
    setState(State::Disconnected);
    clearError();
    if (browseRetryTask != ArenaScheduler::InvalidTaskId) {
        return;
    }
    const auto delay = nextBrowseBackoffMs;
    nextBrowseBackoffMs = (std::min)(MaximumBackoffMs, nextBrowseBackoffMs * 2);
    const auto lifecycle = lifecycleGenerationValue;
    browseRetryTask =
      schedulerValue->scheduleOnce(delay, this, [this, lifecycle] {
          browseRetryTask = ArenaScheduler::InvalidTaskId;
          if (lifecycle == lifecycleGenerationValue && isAnonymousBrowsing()) {
              startAnonymousBrowseAttempt();
          }
      });
}

void
ArenaSession::cancelAnonymousBrowseTasks()
{
    cancelTask(browseAttemptTimeoutTask);
    cancelTask(browseRetryTask);
}

auto
ArenaSession::isAnonymousBrowsing() const -> bool
{
    return activeValue && !authenticatedValue && !getAdmissionPending() &&
           roomIdValue.isEmpty() &&
           (stateValue == State::Disconnected || stateValue == State::Browsing);
}

auto
ArenaSession::sendMessage(const ClientMessage& message) -> bool
{
    if (currentTransportGeneration == ArenaTransport::InvalidGeneration) {
        return false;
    }
    const auto encoded = encodeClientMessage(message);
    if (const auto* failure = std::get_if<ProtocolFailure>(&encoded)) {
        failProtocol(failure->code);
        return false;
    }
    transportValue->sendText(currentTransportGeneration,
                             std::get<QString>(encoded));
    return true;
}

void
ArenaSession::sendDirectorySubscribe()
{
    if (protocolReady) {
        (void)sendMessage(DirectorySubscribe{});
    }
}

auto
ArenaSession::nextRequestId() -> QString
{
    return QStringLiteral("rg-%1").arg(nextRequestIdValue++);
}

void
ArenaSession::handleConnected(ArenaTransport::Generation generation)
{
    if (!activeValue || generation != currentTransportGeneration) {
        return;
    }
    if (handshakeKind == HandshakeKind::Resume && resumeDeadlineReached()) {
        failResumeAtDeadline();
        return;
    }
    ClientHello hello{ .clientVersion = clientVersionValue };
    if (legacyBrowseOnly && handshakeKind == HandshakeKind::AnonymousBrowse) {
        hello.capabilities = { QString::fromLatin1(RoomsCapability) };
    }
    if (handshakeKind == HandshakeKind::AuthenticatedAdmission ||
        handshakeKind == HandshakeKind::Resume) {
        if (pendingTicket.isEmpty()) {
            failProtocol(QStringLiteral("invalid_ticket"),
                         QStringLiteral("arena.error.invalidTicket"));
            return;
        }
        hello.ticket = pendingTicket;
    }
    if (handshakeKind == HandshakeKind::Resume) {
        if (roomIdValue.isEmpty() || resumeToken.isEmpty()) {
            failResumeAtDeadline();
            return;
        }
        hello.resume =
          ResumeRequest{ .roomId = roomIdValue, .seatToken = resumeToken };
    }
    (void)sendMessage(hello);
    pendingTicket.clear();
    pendingTicket.squeeze();
}

void
ArenaSession::handleText(ArenaTransport::Generation generation,
                         const QString& text)
{
    if (!activeValue || generation != currentTransportGeneration) {
        return;
    }
    const auto decoded = decodeServerMessage(text);
    if (const auto* failure = std::get_if<ProtocolFailure>(&decoded)) {
        failProtocol(failure->code);
        return;
    }
    handleServerMessage(std::get<ServerMessage>(decoded));
}

void
ArenaSession::handleBinary(ArenaTransport::Generation generation,
                           const QByteArray& bytes)
{
    if (!activeValue || generation != currentTransportGeneration) {
        return;
    }
    if (!pendingAvailabilityTransfer) {
        if (!availabilityResyncRequestId.isEmpty()) {
            return;
        }
        failProtocol(QStringLiteral("unexpected_binary"),
                     QStringLiteral("arena.error.unexpectedBinary"));
        return;
    }
    const auto decoded = decodeArenaBinaryChunk(bytes);
    const auto* chunk = std::get_if<ArenaBinaryChunk>(&decoded);
    if (chunk == nullptr) {
        requestAvailabilityResync();
        return;
    }
    auto& transfer = *pendingAvailabilityTransfer;
    if (chunk->transferId != transfer.transferId) {
        return;
    }
    auto append = [&](QByteArray& destination,
                      quint32& receivedChunks,
                      qint64 declaredCount) {
        if (chunk->chunkIndex != receivedChunks ||
            destination.size() + chunk->packedHashes.size() >
              declaredCount * ArenaSha256Bytes) {
            return false;
        }
        destination.append(chunk->packedHashes);
        ++receivedChunks;
        return true;
    };
    const auto& declaration = transfer.declaration;
    const auto accepted = [&] {
        switch (chunk->kind) {
            case ArenaBinaryKind::InventoryUpload:
                return false;
            case ArenaBinaryKind::AvailabilityReset:
                return declaration.mode == AvailabilityTransferMode::Reset &&
                       append(transfer.reset,
                              transfer.resetChunks,
                              declaration.resetCount);
            case ArenaBinaryKind::AvailabilityAdd:
                return declaration.mode == AvailabilityTransferMode::Delta &&
                       append(transfer.added,
                              transfer.addedChunks,
                              declaration.addedCount);
            case ArenaBinaryKind::AvailabilityRemove:
                return declaration.mode == AvailabilityTransferMode::Delta &&
                       append(transfer.removed,
                              transfer.removedChunks,
                              declaration.removedCount);
        }
        return false;
    }();
    if (!accepted) {
        requestAvailabilityResync();
    }
}

void
ArenaSession::handleServerHello(const ServerHello& hello)
{
    if (protocolReady) {
        failProtocol(QStringLiteral("hello_repeated"),
                     QStringLiteral("arena.error.helloRepeated"));
        return;
    }
    const auto kind = handshakeKind;
    setRoundsAvailable(
      hello.capabilities.contains(QString::fromLatin1(RoundsCapability)));
    setCompetitionAvailable(
      hello.capabilities.contains(QString::fromLatin1(CompetitionCapability)));
    if (kind == HandshakeKind::Resume && resumeDeadlineReached()) {
        failResumeAtDeadline();
        return;
    }
    cancelTask(attemptTimeoutTask);
    if (kind == HandshakeKind::AnonymousBrowse) {
        if (hello.identity ||
            !std::holds_alternative<ResumeNotRequested>(hello.resume)) {
            failProtocol(ProtocolFailureCode::MalformedMessage);
            return;
        }
        protocolReady = true;
        legacyFallbackAvailable = false;
        handshakeKind = HandshakeKind::None;
        setAuthenticated(false);
        setState(State::Browsing);
        sendDirectorySubscribe();
        return;
    }
    if (kind == HandshakeKind::AuthenticatedAdmission) {
        if (!hello.identity ||
            !std::holds_alternative<ResumeNotRequested>(hello.resume)) {
            failProtocol(ProtocolFailureCode::MalformedMessage);
            return;
        }
        protocolReady = true;
        handshakeKind = HandshakeKind::None;
        setAuthenticated(true);
        setLoginRequired(false);
        setState(State::Browsing);
        sendDirectorySubscribe();
        if (!competitionAvailableValue) {
            clearPendingAdmission();
            setError(QStringLiteral("competition_capability_required"),
                     QStringLiteral("arena.error.updateRequired"));
            return;
        }
        sendPendingAdmission();
        return;
    }
    if (kind != HandshakeKind::Resume || !hello.identity) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    protocolReady = true;
    handshakeKind = HandshakeKind::None;
    setAuthenticated(true);
    if (!competitionAvailableValue) {
        cancelReconnectTasks();
        clearRoom();
        setError(QStringLiteral("competition_capability_required"),
                 QStringLiteral("arena.error.updateRequired"));
        setState(State::Browsing);
        sendDirectorySubscribe();
        return;
    }
    if (const auto* succeeded = std::get_if<ResumeSucceeded>(&hello.resume)) {
        applyRoomSnapshot(succeeded->room);
        sendDirectorySubscribe();
        return;
    }
    if (std::holds_alternative<ResumeFailed>(hello.resume)) {
        cancelReconnectTasks();
        clearRoom();
        setError(QStringLiteral("resume_failed"),
                 QStringLiteral("arena.error.resumeFailed"));
        setState(State::Browsing);
        sendDirectorySubscribe();
        return;
    }
    failProtocol(ProtocolFailureCode::MalformedMessage);
}

void
ArenaSession::handleDirectorySnapshot(const DirectorySnapshot& snapshot)
{
    if (directoryRevision && snapshot.revision < *directoryRevision) {
        return;
    }
    if (!rooms.replace(snapshot.rooms)) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    directoryRevision = snapshot.revision;
    directoryResyncPending = false;
    cancelAnonymousBrowseTasks();
    nextBrowseBackoffMs = InitialBackoffMs;
    setDirectoryReady(true);
}

void
ArenaSession::handleDirectoryDelta(const RoomDirectoryUpdated& delta)
{
    if (!directoryRevision || delta.revision > *directoryRevision + 1) {
        if (!directoryResyncPending) {
            directoryResyncPending = true;
            sendDirectorySubscribe();
        }
        return;
    }
    if (delta.revision <= *directoryRevision) {
        return;
    }
    if (!rooms.applyDelta(delta.upserts, delta.removedRoomIds)) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    directoryRevision = delta.revision;
}

void
ArenaSession::createRoom(const QString& name, const QString& password)
{
    if (!activeValue || stateValue != State::Browsing) {
        return;
    }
    if (!competitionAvailableValue) {
        setError(QStringLiteral("competition_capability_required"),
                 QStringLiteral("arena.error.updateRequired"));
        return;
    }
    clearError();
    if (getAdmissionPending() && !pendingAdmissionRequestId.isEmpty()) {
        setError(QStringLiteral("busy"), QStringLiteral("arena.error.busy"));
        return;
    }
    clearPendingAdmission();
    setPendingAdmission(PendingCreate{
      .name = name,
      .password =
        password.isEmpty() ? std::nullopt : std::optional<QString>{ password },
    });
    if (!identityProviderValue->loggedIn()) {
        setLoginRequired(true);
        return;
    }
    if (authenticatedValue && protocolReady) {
        sendPendingAdmission();
    } else {
        beginAuthenticatedAdmission();
    }
}

void
ArenaSession::cancelAdmissionAwaitingLogin()
{
    if (loginRequiredValue) {
        clearPendingAdmission();
    }
}

void
ArenaSession::joinInvitedRoom(const QString& roomId)
{
    if (!activeValue || stateValue != State::Browsing || !directoryReadyValue ||
        getAdmissionPending()) {
        return;
    }
    const auto* room = rooms.findRoom(roomId);
    if (room == nullptr) {
        setError(QStringLiteral("room_not_found"),
                 QStringLiteral("arena.error.roomNotFound"));
    } else if (room->connectedCount + room->reservedCount >= room->maxCount) {
        setError(QStringLiteral("room_full"),
                 QStringLiteral("arena.error.roomFull"));
    } else if (room->hasPassword) {
        emit invitePasswordRequired(roomId, room->name);
    } else {
        joinRoom(roomId, {});
    }
}

void
ArenaSession::joinRoom(const QString& roomId, const QString& password)
{
    if (!activeValue || stateValue != State::Browsing) {
        return;
    }
    if (!competitionAvailableValue) {
        setError(QStringLiteral("competition_capability_required"),
                 QStringLiteral("arena.error.updateRequired"));
        return;
    }
    clearError();
    if (getAdmissionPending() && !pendingAdmissionRequestId.isEmpty()) {
        setError(QStringLiteral("busy"), QStringLiteral("arena.error.busy"));
        return;
    }
    clearPendingAdmission();
    setPendingAdmission(PendingJoin{
      .roomId = roomId,
      .password =
        password.isEmpty() ? std::nullopt : std::optional<QString>{ password },
    });
    if (!identityProviderValue->loggedIn()) {
        setLoginRequired(true);
        return;
    }
    if (authenticatedValue && protocolReady) {
        sendPendingAdmission();
    } else {
        beginAuthenticatedAdmission();
    }
}

void
ArenaSession::beginAuthenticatedAdmission()
{
    if (!activeValue || !getAdmissionPending() ||
        !identityProviderValue->loggedIn()) {
        return;
    }
    cancelAnonymousBrowseTasks();
    setLoginRequired(false);
    setAuthenticated(false);
    setState(State::ConnectingAuthenticated);
    invalidateTransport();
    requestTicket();
}

void
ArenaSession::requestTicket()
{
    currentTicketRequestId = nextTicketRequestId++;
    identityProviderValue->requestTicket(currentTicketRequestId);
}

void
ArenaSession::handleTicketReady(quint64 requestId, const QString& ticket)
{
    if (!activeValue || requestId == 0 || requestId != currentTicketRequestId) {
        return;
    }
    currentTicketRequestId = 0;
    if (stateValue == State::Reconnecting && resumeDeadlineReached()) {
        failResumeAtDeadline();
        return;
    }
    pendingTicket = ticket;
    if (stateValue == State::ConnectingAuthenticated) {
        startTransport(HandshakeKind::AuthenticatedAdmission);
    } else if (stateValue == State::Reconnecting) {
        startTransport(HandshakeKind::Resume);
    } else {
        pendingTicket.clear();
    }
}

void
ArenaSession::handleTicketFailure(quint64 requestId,
                                  ArenaIdentityProvider::TicketFailure failure)
{
    if (!activeValue || requestId == 0 || requestId != currentTicketRequestId) {
        return;
    }
    currentTicketRequestId = 0;
    pendingTicket.clear();
    if (stateValue == State::Reconnecting && resumeDeadlineReached()) {
        failResumeAtDeadline();
        return;
    }
    const auto [code, key] = ticketFailureCode(failure);
    if (stateValue == State::Reconnecting &&
        failure == ArenaIdentityProvider::TicketFailure::Network) {
        scheduleReconnect();
        return;
    }
    if (stateValue == State::Reconnecting) {
        cancelReconnectTasks();
        clearRoom();
    }
    clearPendingAdmission();
    setError(code, key);
    openAnonymousBrowsing();
}

void
ArenaSession::sendPendingAdmission()
{
    if (!protocolReady || !authenticatedValue || !getAdmissionPending() ||
        !pendingAdmissionRequestId.isEmpty() || !competitionAvailableValue) {
        return;
    }
    const auto requestId = nextRequestId();
    ClientMessage message =
      std::visit(Overloaded{
                   [](const std::monostate&) -> ClientMessage {
                       return DirectorySubscribe{};
                   },
                   [&](const PendingCreate& pending) -> ClientMessage {
                       return RoomCreate{ .requestId = requestId,
                                          .name = pending.name,
                                          .password = pending.password };
                   },
                   [&](const PendingJoin& pending) -> ClientMessage {
                       return RoomJoin{ .requestId = requestId,
                                        .roomId = pending.roomId,
                                        .password = pending.password };
                   },
                 },
                 pendingAdmission);
    if (!sendMessage(message)) {
        return;
    }
    pendingAdmissionRequestId = requestId;
    pendingCommands.insert(
      requestId,
      PendingCommand{ .kind = PendingCommandKind::Admission,
                      .lifecycleGeneration = lifecycleGenerationValue });
}

void
ArenaSession::handleServerMessage(const ServerMessage& message)
{
    if (const auto* hello = std::get_if<ServerHello>(&message)) {
        handleServerHello(*hello);
        return;
    }
    if (const auto* fatal = std::get_if<FatalError>(&message)) {
        if (!protocolReady && handshakeKind == HandshakeKind::AnonymousBrowse &&
            legacyFallbackAvailable && !legacyBrowseOnly &&
            fatal->code == FatalErrorCode::ProtocolIncompatible) {
            legacyFallbackAvailable = false;
            legacyBrowseOnly = true;
            startAnonymousBrowseAttempt();
            return;
        }
        failProtocol(fatalCode(fatal->code), fatal->displayMessageKey);
        return;
    }
    if (!protocolReady) {
        failProtocol(QStringLiteral("hello_required"),
                     QStringLiteral("arena.error.helloRequired"));
        return;
    }

    std::visit(
      Overloaded{
        [](const ServerHello&) {},
        [](const FatalError&) {},
        [this](const DirectorySnapshot& snapshot) {
            handleDirectorySnapshot(snapshot);
        },
        [this](const RoomDirectoryUpdated& delta) {
            handleDirectoryDelta(delta);
        },
        [this](const RoomSnapshotEvent& event) {
            const auto found = pendingCommands.constFind(event.requestId);
            if (found == pendingCommands.cend() ||
                found->kind != PendingCommandKind::Admission ||
                found->lifecycleGeneration != lifecycleGenerationValue ||
                event.requestId != pendingAdmissionRequestId) {
                return;
            }
            applyRoomSnapshot(event.room);
        },
        [this](const RoomMemberJoined& event) {
            if (acceptsRoomEvent(event.roomId, event.roomGeneration)) {
                currentMembers.upsert(event.member);
            }
        },
        [this](const RoomMemberUpdated& event) {
            if (acceptsRoomEvent(event.roomId, event.roomGeneration)) {
                currentMembers.upsert(event.member);
                if (event.member.memberId == selfMemberIdValue) {
                    applySelfMember(event.member);
                }
            }
        },
        [this](const RoomMemberLeft& event) {
            if (!acceptsRoomEvent(event.roomId, event.roomGeneration)) {
                return;
            }
            if (event.memberId == selfMemberIdValue) {
                const auto kicked = event.reason == MemberLeftReason::Kicked;
                returnToAuthenticatedBrowser();
                if (kicked) {
                    setError(QStringLiteral("kicked"),
                             QStringLiteral("arena.error.kicked"));
                }
                return;
            }
            (void)currentMembers.remove(event.memberId);
            for (auto it = pendingCommands.begin();
                 it != pendingCommands.end();) {
                if (it->kind == PendingCommandKind::Kick &&
                    it->relatedMemberId == event.memberId) {
                    it = pendingCommands.erase(it);
                } else {
                    ++it;
                }
            }
        },
        [this](const RoomOwnerChanged& event) {
            if (!acceptsRoomEvent(event.roomId, event.roomGeneration)) {
                return;
            }
            const auto oldIsOwner = getIsOwner();
            const auto oldOwner = ownerMemberIdValue;
            ownerMemberIdValue = event.ownerMemberId;
            currentMembers.setOwnerMemberId(ownerMemberIdValue);
            if (oldOwner != ownerMemberIdValue || oldIsOwner != getIsOwner()) {
                emit ownerChanged();
            }
        },
        [this](const ChatMessageEvent& event) {
            if (!acceptsRoomEvent(event.roomId, event.roomGeneration)) {
                return;
            }
            const auto inserted = chat.upsert(event.message);
            if (inserted && !chatOpenValue &&
                event.message.authorMemberId != selfMemberIdValue) {
                unreadChatCountValue =
                  std::min(unreadChatCountValue + 1, MaxWireChatBacklog);
                latestUnreadChatDisplayNameValue =
                  event.message.authorDisplayName;
                latestUnreadChatTextValue = event.message.text;
                emit chatActivityChanged();
            }
            if (event.message.authorMemberId == selfMemberIdValue &&
                !pendingChatCommandIds.isEmpty()) {
                const auto requestId = pendingChatCommandIds.takeFirst();
                pendingCommands.remove(requestId);
            }
        },
        [this](const ServerHeartbeat& heartbeat) {
            (void)sendMessage(HeartbeatReply{ .nonce = heartbeat.nonce });
        },
        [this](const ServerGoingAway&) {
            cancelReconnectTasks();
            cancelAnonymousBrowseTasks();
            invalidateTransport();
            clearPendingAdmission();
            clearRoom();
            setAuthenticated(false);
            setError(QStringLiteral("server_going_away"),
                     QStringLiteral("arena.serverGoingAway"));
            setState(State::Error);
        },
        [this](const CommandError& error) { handleCommandError(error); },
        [this](const InventoryUploadReady& ready) {
            handleInventoryUploadReady(ready);
        },
        [this](const InventoryCommitted& committed) {
            handleInventoryCommitted(committed);
        },
        [this](const AvailabilityTransferBegin& begin) {
            handleAvailabilityTransferBegin(begin);
        },
        [this](const AvailabilityTransferCommit& commit) {
            handleAvailabilityTransferCommit(commit);
        },
        [this](const SelectionChanged& changed) {
            if (!acceptsRoomEvent(changed.roomId, changed.roomGeneration) ||
                changed.selectionRevision < selectionRevisionValue) {
                return;
            }
            const auto completesRequest =
              !selectionRequestId.isEmpty() && requestedSelection &&
              changed.selection == requestedSelection;
            applySelection(changed.selection,
                           changed.selectionRevision,
                           changed.availabilityRevision,
                           changed.selectedByMemberId);
            if (completesRequest) {
                pendingCommands.remove(selectionRequestId);
                selectionRequestId.clear();
                requestedSelection.reset();
                auto queued = std::exchange(queuedSelection, std::nullopt);
                if (queued && changed.selection != queued) {
                    sendSelection(std::move(*queued));
                }
            }
        },
        [this](const SelectionRejected& rejected) {
            if (rejected.requestId != selectionRequestId) {
                return;
            }
            pendingCommands.remove(selectionRequestId);
            selectionRequestId.clear();
            requestedSelection.reset();
            queuedSelection.reset();
            setError(rejected.reason == SelectionRejectionReason::NotCommon
                       ? QStringLiteral("selection_not_common")
                       : QStringLiteral("selection_stale"),
                     rejected.reason == SelectionRejectionReason::NotCommon
                       ? QStringLiteral("arena.error.notCommon")
                       : QStringLiteral("arena.error.roomLibraryChanged"));
        },
        [this](const RoundLoadingStarted& started) {
            if (!acceptsRoomEvent(started.roomId, started.roomGeneration)) {
                return;
            }
            if (competitionAvailableValue &&
                !hasCompetitionRoundShape(started.round)) {
                failProtocol(ProtocolFailureCode::MalformedMessage);
                return;
            }
            if (started.round.stage != FrozenRoundStage::Probing) {
                return;
            }
            if (roundValue && roundValue->roundId == started.round.roundId &&
                roundValue->launchAttemptId == started.round.launchAttemptId) {
                return;
            }
            if (roomPhase != RoomPhase::Selecting || roundValue ||
                started.round.selectionRevision < selectionRevisionValue ||
                started.round.availabilityRevision < roomAvailabilityRevision ||
                (started.round.selectionRevision == selectionRevisionValue &&
                 (!selectionValue ||
                  started.round.selection != *selectionValue))) {
                return;
            }
            const auto lifecycle = lifecycleGenerationValue;
            roomPhase = RoomPhase::Loading;
            selectionValue = started.round.selection;
            selectionRevisionValue = started.round.selectionRevision;
            roomAvailabilityRevision = started.round.availabilityRevision;
            selectedByMemberIdValue.clear();
            if (!selectionRequestId.isEmpty()) {
                pendingCommands.remove(selectionRequestId);
                selectionRequestId.clear();
                requestedSelection.reset();
                queuedSelection.reset();
            }
            if (!readyRequestId.isEmpty()) {
                pendingCommands.remove(readyRequestId);
                readyRequestId.clear();
                requestedReady.reset();
            }
            roundValue = started.round;
            setRoundLaunchCancellationStatusKey({});
            if (lifecycle != lifecycleGenerationValue || !roundValue ||
                roundValue->roundId != started.round.roundId ||
                roundValue->launchAttemptId != started.round.launchAttemptId) {
                return;
            }
            beginCompetitionRound(started.round);
            // Any impossible stale local operation is discarded only after
            // the authoritative new state is visible to synchronous UI code.
            cancelPreparedRound(false);
            if (lifecycle != lifecycleGenerationValue || !roundValue ||
                roundValue->roundId != started.round.roundId ||
                roundValue->launchAttemptId != started.round.launchAttemptId) {
                return;
            }
            emit roundChanged();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            emit selectionChanged();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            emit readyChanged();
        },
        [this](const RoundProbeRequested& requested) {
            handleProbeRequested(requested);
        },
        [this](const RoundLoadRequested& requested) {
            handleLoadRequested(requested);
        },
        [this](const RoundStartScheduled& scheduled) {
            handleRoundStartScheduled(scheduled);
        },
        [this](const RoundStarted& started) {
            if (!acceptsRoomEvent(started.roomId, started.roomGeneration)) {
                return;
            }
            if (competitionAvailableValue &&
                !started.playDeadlineAtServerMs.has_value()) {
                failProtocol(ProtocolFailureCode::MalformedMessage);
                return;
            }
            if (roomPhase != RoomPhase::Loading || !roundValue ||
                roundValue->roundId != started.roundId ||
                roundValue->launchAttemptId != started.launchAttemptId) {
                return;
            }
            const auto isFrozenParticipant =
              frozenInventoryRevision(*roundValue, selfMemberIdValue)
                .has_value();
            if ((isFrozenParticipant &&
                 roundValue->stage != FrozenRoundStage::Scheduled) ||
                (!isFrozenParticipant &&
                 roundValue->stage == FrozenRoundStage::Playing)) {
                return;
            }
            roomPhase = RoomPhase::Playing;
            roundValue->stage = FrozenRoundStage::Playing;
            roundValue->playDeadlineAtServerMs = started.playDeadlineAtServerMs;
            emit roundChanged();
            flushCompetitionMessages();
        },
        [this](const LiveStandingsSnapshot& snapshot) {
            handleStandings(snapshot);
        },
        [this](const RoundTerminalAccepted& accepted) {
            handleTerminalAccepted(accepted);
        },
        [this](const RoundFinalized& finalized) {
            handleRoundFinalized(finalized);
        },
        [this](const RoundLaunchCancelled& cancelled) {
            if (!acceptsRoomEvent(cancelled.roomId, cancelled.roomGeneration) ||
                roomPhase != RoomPhase::Loading || !roundValue ||
                roundValue->stage == FrozenRoundStage::Playing ||
                roundValue->roundId != cancelled.roundId ||
                roundValue->launchAttemptId != cancelled.launchAttemptId) {
                return;
            }
            const auto lifecycle = lifecycleGenerationValue;
            roomPhase = RoomPhase::Selecting;
            roundValue.reset();
            clearActiveCompetitionRound();
            applySelection(cancelled.selection,
                           cancelled.selectionRevision,
                           cancelled.availabilityRevision,
                           std::nullopt);
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            setRoundLaunchCancellationStatusKey(
              roundLaunchCancellationStatusKey(cancelled.reason));
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            emit roundChanged();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            emit selectionChanged();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            emit readyChanged();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
            cancelPreparedRound(true);
        },
      },
      message);
}

void
ArenaSession::handleCommandError(const CommandError& error)
{
    if (pendingTerminal &&
        terminalRequestId(pendingTerminal->message) == error.requestId) {
        setError(commandCode(error.code), error.displayMessageKey);
        if (error.code == CommandErrorCode::RoomGenerationStale ||
            error.code == CommandErrorCode::ConnectionGenerationStale ||
            error.code == CommandErrorCode::RoundStale ||
            error.code == CommandErrorCode::LaunchStageStale ||
            error.code == CommandErrorCode::RoundAlreadyTerminal) {
            beginReconnect();
        } else {
            pendingTerminal.reset();
        }
        return;
    }
    const auto found = pendingCommands.find(error.requestId);
    if (found == pendingCommands.end() ||
        found->lifecycleGeneration != lifecycleGenerationValue) {
        return;
    }
    const auto kind = found->kind;
    pendingCommands.erase(found);
    pendingChatCommandIds.removeAll(error.requestId);
    setError(commandCode(error.code), error.displayMessageKey);
    if (kind == PendingCommandKind::Admission) {
        clearPendingAdmission();
        setState(State::Browsing);
    }
    std::optional<qint64> failedInventoryGeneration;
    if ((kind == PendingCommandKind::InventoryBegin ||
         kind == PendingCommandKind::InventoryCommit) &&
        pendingInventoryUpload) {
        failedInventoryGeneration =
          pendingInventoryUpload->snapshot.libraryGeneration;
        if (uncertainCommittedGeneration == *failedInventoryGeneration) {
            uncertainCommittedGeneration = 0;
            uncertainBaseInventoryRevision = 0;
        }
        pendingInventoryUpload.reset();
        emit selectionChanged();
        emit readyChanged();
    }
    if (kind == PendingCommandKind::AvailabilityResync) {
        availabilityResyncRequestId.clear();
    }
    if (kind == PendingCommandKind::AvailabilityApplied &&
        error.code == CommandErrorCode::AvailabilityStale) {
        availabilityAppliedRequestId.clear();
        requestAvailabilityResync();
    }
    if (kind == PendingCommandKind::Ready) {
        readyRequestId.clear();
        requestedReady.reset();
    }
    if (kind == PendingCommandKind::Selection) {
        selectionRequestId.clear();
        requestedSelection.reset();
        queuedSelection.reset();
    }
    if (kind == PendingCommandKind::ProbeResult) {
        probeResultRequestId.clear();
    }
    if (kind == PendingCommandKind::LoadResult) {
        loadResultRequestId.clear();
    }
    if ((error.code == CommandErrorCode::RoomGenerationStale ||
         error.code == CommandErrorCode::ConnectionGenerationStale) &&
        !roomIdValue.isEmpty()) {
        beginReconnect();
        return;
    }
    if (failedInventoryGeneration && inventorySourceValue != nullptr &&
        inventorySourceValue->generation() > *failedInventoryGeneration) {
        requestInventorySnapshot();
    }
}

void
ArenaSession::applyRoomSnapshot(const RoomSnapshot& snapshot)
{
    if (competitionAvailableValue && !snapshot.competitionShape) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto resumesSameSeat = !roomIdValue.isEmpty() &&
                                 roomIdValue == snapshot.roomId &&
                                 selfMemberIdValue == snapshot.self.memberId;
    const auto resumesSamePreparedRound =
      resumesSameSeat && preparedRunner != nullptr && roundValue &&
      snapshot.round && sameFrozenRound(*roundValue, *snapshot.round);
    const auto resumesSameCompetitionRound =
      resumesSameSeat && roundValue && snapshot.round &&
      sameFrozenRound(*roundValue, *snapshot.round);
    const auto resumesFinalizedPresentedRound =
      resumesSameSeat && snapshot.lastRoundResult &&
      resultPresentationActiveValue &&
      presentedResultValue.roundId() == snapshot.lastRoundResult->roundId;
    if (!resumesSameCompetitionRound) {
        roundValue.reset();
    }
    clearRoundTransfers(
      !resumesSameSeat, resumesSamePreparedRound, resumesSameCompetitionRound);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    if (!resumesSameCompetitionRound) {
        clearActiveCompetitionRound(resumesFinalizedPresentedRound);
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
    }
    const auto membersReplaced = currentMembers.replace(
      snapshot.members, snapshot.ownerMemberId, snapshot.self.memberId);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    auto restoredUnreadCount = 0;
    const ChatMessage* latestRestoredUnread = nullptr;
    if (resumesSameSeat && !chatOpenValue) {
        for (const auto& message : snapshot.chat) {
            if (message.authorMemberId != snapshot.self.memberId &&
                !chat.containsMessage(message.messageId)) {
                ++restoredUnreadCount;
                latestRestoredUnread = &message;
            }
        }
    }
    const auto chatReplaced =
      membersReplaced &&
      chat.replace(snapshot.chat, snapshot.self.memberId, snapshot.roomId);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    if (!membersReplaced || !chatReplaced) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    if (latestRestoredUnread != nullptr) {
        unreadChatCountValue = std::min(
          unreadChatCountValue + restoredUnreadCount, MaxWireChatBacklog);
        latestUnreadChatDisplayNameValue =
          latestRestoredUnread->authorDisplayName;
        latestUnreadChatTextValue = latestRestoredUnread->text;
        emit chatActivityChanged();
    }
    cancelReconnectTasks();
    pendingCommands.clear();
    pendingChatCommandIds.clear();
    clearPendingAdmission();

    const auto oldOwner = ownerMemberIdValue;
    const auto oldIsOwner = getIsOwner();
    roomIdValue = snapshot.roomId;
    roomNameValue = snapshot.name;
    roomCapacityValue = snapshot.maxCount;
    roomGenerationValue = snapshot.roomGeneration;
    connectionGenerationValue = snapshot.self.connectionGeneration;
    selfMemberIdValue = snapshot.self.memberId;
    ownerMemberIdValue = snapshot.ownerMemberId;
    resumeToken = snapshot.self.resumeToken;
    roomPhase = snapshot.phase;
    roundValue = snapshot.round;
    if (roundValue) {
        cacheCompetitionIdentities(*roundValue);
        const auto summary = optionsSummary(roundValue->selection);
        if (summary != arenaOptionsSummaryValue) {
            arenaOptionsSummaryValue = summary;
            emit competitionChanged();
        }
    }
    applySelection(snapshot.selection,
                   snapshot.selectionRevision,
                   snapshot.availabilityRevision,
                   std::nullopt);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    const auto self =
      std::ranges::find_if(snapshot.members, [&](const Member& row) {
          return row.memberId == snapshot.self.memberId;
      });
    if (self == snapshot.members.end()) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    applySelfMember(*self);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    if (snapshot.lastRoundResult) {
        if (!lastResultValue.roundId().isEmpty() &&
            lastResultValue.roundId() != snapshot.lastRoundResult->roundId) {
            lastResultValue.clear();
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
        }
        (void)lastResultValue.replaceFinal(
          *snapshot.lastRoundResult,
          selfMemberIdValue,
          optionsSummary(snapshot.lastRoundResult->selection));
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
        if (presentedResultValue.roundId() ==
            snapshot.lastRoundResult->roundId) {
            (void)presentedResultValue.replaceFinal(
              *snapshot.lastRoundResult,
              selfMemberIdValue,
              optionsSummary(snapshot.lastRoundResult->selection));
            if (lifecycle != lifecycleGenerationValue) {
                return;
            }
        }
    } else if (!resumesSameSeat) {
        lastResultValue.clear();
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
    }
    if (snapshot.liveStandings) {
        handleStandings(*snapshot.liveStandings);
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
    }
    if (uncertainCommittedGeneration > 0) {
        if (selfInventoryRevision > uncertainBaseInventoryRevision) {
            lastPublishedLibraryGeneration =
              (std::max)(lastPublishedLibraryGeneration,
                         uncertainCommittedGeneration);
        }
        uncertainCommittedGeneration = 0;
        uncertainBaseInventoryRevision = 0;
    }
    emit roomChanged();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    emit roundChanged();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    if (oldOwner != ownerMemberIdValue || oldIsOwner != getIsOwner()) {
        emit ownerChanged();
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
    }
    setAuthenticated(true);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    clearError();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    setState(State::InRoom);
    if (lifecycle != lifecycleGenerationValue || stateValue != State::InRoom) {
        return;
    }
    requestInventorySnapshot();
    flushCompetitionMessages();
    reportPreparedRound();

    const auto guardedRunner = preparedRunner;
    const auto* resumed = guardedRunner.data();
    if (!resumesSamePreparedRound || !roundValue ||
        roundValue->stage != FrozenRoundStage::Playing || resumed == nullptr) {
        return;
    }
    const auto roundId = roundValue->roundId;
    const auto launchAttemptId = roundValue->launchAttemptId;
    if (!preparedGameplayExposed ||
        resumed->getStatus() < gameplay::ChartRunner::Running) {
        // A missed shared start cannot be recovered by starting at chart time
        // zero after reconnecting.
        abandonCurrentRound();
        return;
    }
    if (resumed->getStatus() == gameplay::ChartRunner::Finished &&
        !gameplaySourceAttached) {
        return;
    }
    if (!attachGameplaySource(guardedRunner)) {
        sendAbandon(DnfReason::ResultUnavailable);
        cancelPreparedRound(false, true);
        return;
    }
    if (lifecycle != lifecycleGenerationValue || stateValue != State::InRoom ||
        !roundValue || roundValue->roundId != roundId ||
        roundValue->launchAttemptId != launchAttemptId ||
        guardedRunner == nullptr || guardedRunner != preparedRunner) {
        return;
    }
    if (auto* running = guardedRunner.data();
        !roundRunnerStartedEmitted && running != nullptr &&
        running->getStatus() == gameplay::ChartRunner::Running) {
        startTelemetrySampling();
        roundRunnerStartedEmitted = true;
        emit roundRunnerStarted(roundId, guardedRunner);
    }
}

void
ArenaSession::clearRoom()
{
    roundValue.reset();
    clearRoundTransfers();
    clearCompetitionState();
    const auto hadRoom = !roomIdValue.isEmpty() || !roomNameValue.isEmpty() ||
                         roomGenerationValue != 0 ||
                         !selfMemberIdValue.isEmpty();
    const auto hadOwner = ownerMemberIdValue.has_value();
    roomIdValue.clear();
    roomNameValue.clear();
    roomCapacityValue = 0;
    roomGenerationValue = 0;
    connectionGenerationValue = 0;
    selfMemberIdValue.clear();
    ownerMemberIdValue.reset();
    resumeToken.clear();
    resumeToken.squeeze();
    roomPhase = RoomPhase::Selecting;
    selectionValue.reset();
    selectedByMemberIdValue.clear();
    selectionRevisionValue = 0;
    roomAvailabilityRevision = 0;
    selfReady = false;
    selfInventoryState = InventoryState::Missing;
    selfInventoryRevision = 0;
    selfAvailabilityAppliedRevision = 0;
    readyRequestId.clear();
    requestedReady.reset();
    selectionRequestId.clear();
    requestedSelection.reset();
    queuedSelection.reset();
    currentMembers.clear();
    chat.clear();
    clearChatActivity();
    pendingCommands.clear();
    pendingChatCommandIds.clear();
    setRoundLaunchCancellationStatusKey({});
    if (hadRoom) {
        emit roomChanged();
        emit selectionChanged();
        emit readyChanged();
        emit roundChanged();
    }
    if (hadOwner) {
        emit ownerChanged();
    }
}

auto
ArenaSession::acceptsRoomEvent(QStringView roomId, qint64 generation) -> bool
{
    if (roomIdValue.isEmpty() || roomId != roomIdValue) {
        return false;
    }
    if (generation == roomGenerationValue) {
        return true;
    }
    if (generation > roomGenerationValue) {
        beginReconnect();
    }
    return false;
}

void
ArenaSession::returnToAuthenticatedBrowser()
{
    clearRoom();
    clearPendingAdmission();
    clearError();
    setState(State::Browsing);
}

void
ArenaSession::applySelfMember(const Member& member)
{
    if (member.memberId != selfMemberIdValue) {
        return;
    }
    const auto changed =
      selfReady != member.ready ||
      selfInventoryState != member.inventoryState ||
      selfInventoryRevision != member.inventoryRevision ||
      selfAvailabilityAppliedRevision != member.availabilityAppliedRevision;
    selfReady = member.ready;
    selfInventoryState = member.inventoryState;
    selfInventoryRevision = member.inventoryRevision;
    selfAvailabilityAppliedRevision = member.availabilityAppliedRevision;
    if (!readyRequestId.isEmpty() && requestedReady &&
        member.ready == *requestedReady) {
        pendingCommands.remove(readyRequestId);
        readyRequestId.clear();
        requestedReady.reset();
    }
    if (!availabilityAppliedRequestId.isEmpty() &&
        member.availabilityAppliedRevision >= roomAvailabilityRevision) {
        pendingCommands.remove(availabilityAppliedRequestId);
        availabilityAppliedRequestId.clear();
    }
    if (changed) {
        emit selectionChanged();
        emit readyChanged();
    }
}

void
ArenaSession::applySelection(std::optional<SelectionSnapshot> selection,
                             qint64 selectionRevision,
                             qint64 availabilityRevision,
                             const std::optional<QString>& selectedByMemberId)
{
    const auto summary = selection ? optionsSummary(*selection) : QString{};
    const auto summaryChanged = summary != arenaOptionsSummaryValue;
    const auto changed =
      selectionValue != selection ||
      selectionRevisionValue != selectionRevision ||
      roomAvailabilityRevision != availabilityRevision ||
      selectedByMemberIdValue != selectedByMemberId.value_or(QString{});
    selectionValue = std::move(selection);
    selectionRevisionValue = selectionRevision;
    roomAvailabilityRevision = availabilityRevision;
    selectedByMemberIdValue = selectedByMemberId.value_or(QString{});
    arenaOptionsSummaryValue = summary;
    if (changed) {
        emit selectionChanged();
        emit readyChanged();
    }
    if (summaryChanged) {
        emit competitionChanged();
    }
}

void
ArenaSession::requestInventorySnapshot()
{
    if (!roundsAvailableValue || inventorySourceValue == nullptr ||
        roomIdValue.isEmpty() || inventorySourceRequestId != 0 ||
        pendingInventoryUpload.has_value()) {
        return;
    }
    const auto generation = inventorySourceValue->generation();
    if (generation <= lastPublishedLibraryGeneration) {
        return;
    }
    inventorySourceRequestId = nextInventorySourceRequestId++;
    inventorySourceRequestGeneration = generation;
    inventorySourceValue->requestSnapshot(inventorySourceRequestId);
}

void
ArenaSession::cancelInventorySnapshot()
{
    if (inventorySourceValue == nullptr || inventorySourceRequestId == 0) {
        return;
    }
    inventorySourceValue->cancel(inventorySourceRequestId);
    inventorySourceRequestId = 0;
    inventorySourceRequestGeneration = 0;
}

void
ArenaSession::handleInventoryGenerationChanged(qint64 generation)
{
    if (generation <= lastPublishedLibraryGeneration || roomIdValue.isEmpty() ||
        !roundsAvailableValue) {
        return;
    }
    if (inventorySourceRequestId != 0) {
        cancelInventorySnapshot();
    }
    requestInventorySnapshot();
}

void
ArenaSession::handleInventorySnapshotReady(quint64 requestId,
                                           ArenaInventorySnapshot snapshot)
{
    if (requestId == 0 || requestId != inventorySourceRequestId ||
        roomIdValue.isEmpty() || !roundsAvailableValue) {
        return;
    }
    const auto requestedGeneration = inventorySourceRequestGeneration;
    inventorySourceRequestId = 0;
    inventorySourceRequestGeneration = 0;
    if (snapshot.libraryGeneration != requestedGeneration ||
        snapshot.libraryGeneration <= lastPublishedLibraryGeneration ||
        snapshot.packedSha256.size() % ArenaSha256Bytes != 0 ||
        snapshot.packedSha256.size() > ArenaMaxInventoryBytes) {
        setError(QStringLiteral("inventory_invalid"),
                 QStringLiteral("arena.error.inventoryInvalid"));
        requestInventorySnapshot();
        return;
    }

    const auto hashCount = snapshot.packedSha256.size() / ArenaSha256Bytes;
    const auto chunkCount =
      (hashCount + ArenaMaxHashesPerChunk - 1) / ArenaMaxHashesPerChunk;
    auto upload = PendingInventoryUpload{
        .snapshot = std::move(snapshot),
        .beginRequestId = nextRequestId(),
    };
    upload.digest = packedDigest(upload.snapshot.packedSha256);
    const auto command = InventoryUploadBegin{
        .requestId = upload.beginRequestId,
        .roomId = roomIdValue,
        .roomGeneration = roomGenerationValue,
        .connectionGeneration = connectionGenerationValue,
        .libraryGeneration = upload.snapshot.libraryGeneration,
        .hashCount = hashCount,
        .byteCount = upload.snapshot.packedSha256.size(),
        .chunkCount = chunkCount,
        .vectorDigest = upload.digest,
    };
    if (!sendMessage(command)) {
        return;
    }
    pendingCommands.insert(
      upload.beginRequestId,
      PendingCommand{ .kind = PendingCommandKind::InventoryBegin,
                      .lifecycleGeneration = lifecycleGenerationValue });
    pendingInventoryUpload = std::move(upload);
    emit selectionChanged();
    emit readyChanged();
}

void
ArenaSession::handleInventorySnapshotFailed(quint64 requestId,
                                            ArenaInventoryFailure failure)
{
    if (requestId == 0 || requestId != inventorySourceRequestId) {
        return;
    }
    inventorySourceRequestId = 0;
    inventorySourceRequestGeneration = 0;
    if (failure != ArenaInventoryFailure::Cancelled) {
        setError(QStringLiteral("inventory_build_failed"),
                 QStringLiteral("arena.error.inventoryBuildFailed"));
    }
}

void
ArenaSession::handleInventoryUploadReady(const InventoryUploadReady& ready)
{
    if (!pendingInventoryUpload ||
        ready.requestId != pendingInventoryUpload->beginRequestId ||
        !pendingInventoryUpload->commitRequestId.isEmpty()) {
        return;
    }
    auto& upload = *pendingInventoryUpload;
    const auto hashCount =
      upload.snapshot.packedSha256.size() / ArenaSha256Bytes;
    const auto chunkCount =
      (hashCount + ArenaMaxHashesPerChunk - 1) / ArenaMaxHashesPerChunk;
    if (!acceptsRoomEvent(ready.roomId, ready.roomGeneration)) {
        return;
    }
    if (ready.connectionGeneration != connectionGenerationValue ||
        ready.libraryGeneration != upload.snapshot.libraryGeneration ||
        ready.hashCount != hashCount ||
        ready.byteCount != upload.snapshot.packedSha256.size() ||
        ready.chunkCount != chunkCount || ready.vectorDigest != upload.digest) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    const auto transferId = decodeTransferId(ready.uploadId);
    if (transferId.isEmpty()) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    pendingCommands.remove(upload.beginRequestId);
    upload.uploadId = ready.uploadId;
    for (qint64 chunkIndex = 0; chunkIndex < chunkCount; ++chunkIndex) {
        const auto firstHash = chunkIndex * ArenaMaxHashesPerChunk;
        const auto hashesInChunk =
          std::min<qint64>(ArenaMaxHashesPerChunk, hashCount - firstHash);
        const auto encoded = encodeArenaBinaryChunk(ArenaBinaryChunk{
          .kind = ArenaBinaryKind::InventoryUpload,
          .transferId = transferId,
          .chunkIndex = static_cast<quint32>(chunkIndex),
          .packedHashes = upload.snapshot.packedSha256.mid(
            firstHash * ArenaSha256Bytes, hashesInChunk * ArenaSha256Bytes),
        });
        const auto* bytes = std::get_if<QByteArray>(&encoded);
        if (bytes == nullptr) {
            failProtocol(ProtocolFailureCode::MalformedMessage);
            return;
        }
        transportValue->sendBinary(currentTransportGeneration, *bytes);
    }
    upload.commitRequestId = nextRequestId();
    const auto command = InventoryUploadCommit{
        .requestId = upload.commitRequestId,
        .roomId = roomIdValue,
        .roomGeneration = roomGenerationValue,
        .connectionGeneration = connectionGenerationValue,
        .uploadId = upload.uploadId,
        .libraryGeneration = upload.snapshot.libraryGeneration,
        .hashCount = hashCount,
        .byteCount = upload.snapshot.packedSha256.size(),
        .chunkCount = chunkCount,
        .vectorDigest = upload.digest,
    };
    if (!sendMessage(command)) {
        return;
    }
    pendingCommands.insert(
      upload.commitRequestId,
      PendingCommand{ .kind = PendingCommandKind::InventoryCommit,
                      .lifecycleGeneration = lifecycleGenerationValue });
    uncertainCommittedGeneration = upload.snapshot.libraryGeneration;
    uncertainBaseInventoryRevision = selfInventoryRevision;
}

void
ArenaSession::handleInventoryCommitted(const InventoryCommitted& committed)
{
    if (!pendingInventoryUpload ||
        committed.requestId != pendingInventoryUpload->commitRequestId) {
        return;
    }
    const auto& upload = *pendingInventoryUpload;
    if (!acceptsRoomEvent(committed.roomId, committed.roomGeneration)) {
        return;
    }
    if (committed.connectionGeneration != connectionGenerationValue ||
        committed.libraryGeneration != upload.snapshot.libraryGeneration ||
        committed.inventoryRevision <= 0 ||
        committed.inventoryState != InventoryState::Ready) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    pendingCommands.remove(upload.commitRequestId);
    lastPublishedLibraryGeneration = committed.libraryGeneration;
    uncertainCommittedGeneration = 0;
    uncertainBaseInventoryRevision = 0;
    pendingInventoryUpload.reset();
    emit selectionChanged();
    emit readyChanged();
    clearError();
    requestInventorySnapshot();
}

void
ArenaSession::handleAvailabilityTransferBegin(
  const AvailabilityTransferBegin& begin)
{
    if (!acceptsRoomEvent(begin.roomId, begin.roomGeneration)) {
        return;
    }
    const auto transferId = decodeTransferId(begin.transferId);
    if (transferId.isEmpty()) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    if (begin.targetRevision < availabilityValue.revision() ||
        (pendingAvailabilityTransfer &&
         begin.targetRevision <=
           pendingAvailabilityTransfer->declaration.targetRevision &&
         begin.transferId !=
           pendingAvailabilityTransfer->declaration.transferId)) {
        return;
    }
    if (pendingAvailabilityTransfer &&
        begin.transferId ==
          pendingAvailabilityTransfer->declaration.transferId) {
        return;
    }
    if (!availabilityResyncRequestId.isEmpty()) {
        pendingCommands.remove(availabilityResyncRequestId);
        availabilityResyncRequestId.clear();
    }
    pendingAvailabilityTransfer = PendingAvailabilityTransfer{
        .declaration = begin,
        .transferId = transferId,
    };
    availabilityValue.setSyncing();
}

void
ArenaSession::handleAvailabilityTransferCommit(
  const AvailabilityTransferCommit& commit)
{
    if (!pendingAvailabilityTransfer ||
        !acceptsRoomEvent(commit.roomId, commit.roomGeneration)) {
        return;
    }
    if (commit.transferId !=
        pendingAvailabilityTransfer->declaration.transferId) {
        return;
    }
    auto transfer = std::move(*pendingAvailabilityTransfer);
    pendingAvailabilityTransfer.reset();
    const auto& declaration = transfer.declaration;
    if (commit.targetRevision != declaration.targetRevision) {
        requestAvailabilityResync();
        return;
    }
    const auto validVector = [](const QByteArray& packed,
                                qint64 count,
                                quint32 chunks,
                                qint64 declaredChunks,
                                QStringView digest) {
        return packed.size() == count * ArenaSha256Bytes &&
               chunks == declaredChunks && packedDigest(packed) == digest;
    };
    bool applied = false;
    if (declaration.mode == AvailabilityTransferMode::Reset) {
        applied = validVector(transfer.reset,
                              declaration.resetCount,
                              transfer.resetChunks,
                              declaration.resetChunkCount,
                              declaration.resetDigest) &&
                  availabilityValue.applyReset(declaration.targetRevision,
                                               std::move(transfer.reset));
    } else {
        applied = validVector(transfer.added,
                              declaration.addedCount,
                              transfer.addedChunks,
                              declaration.addedChunkCount,
                              declaration.addedDigest) &&
                  validVector(transfer.removed,
                              declaration.removedCount,
                              transfer.removedChunks,
                              declaration.removedChunkCount,
                              declaration.removedDigest) &&
                  availabilityValue.applyDelta(declaration.baseRevision,
                                               declaration.targetRevision,
                                               transfer.added,
                                               transfer.removed);
    }
    if (!applied) {
        requestAvailabilityResync();
        return;
    }
    if (roomAvailabilityRevision != declaration.targetRevision) {
        roomAvailabilityRevision = declaration.targetRevision;
        emit selectionChanged();
        emit readyChanged();
    }
    const auto requestId = nextRequestId();
    if (!availabilityAppliedRequestId.isEmpty()) {
        pendingCommands.remove(availabilityAppliedRequestId);
    }
    if (sendMessage(AvailabilityApplied{
          .requestId = requestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .availabilityRevision = declaration.targetRevision,
        })) {
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::AvailabilityApplied,
                          .lifecycleGeneration = lifecycleGenerationValue });
        availabilityAppliedRequestId = requestId;
    }
}

void
ArenaSession::requestAvailabilityResync()
{
    pendingAvailabilityTransfer.reset();
    availabilityValue.setSyncing();
    if (roomIdValue.isEmpty() || !roundsAvailableValue ||
        !availabilityResyncRequestId.isEmpty()) {
        return;
    }
    availabilityResyncRequestId = nextRequestId();
    if (sendMessage(AvailabilityResync{
          .requestId = availabilityResyncRequestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .currentRevision = availabilityValue.revision(),
        })) {
        pendingCommands.insert(
          availabilityResyncRequestId,
          PendingCommand{ .kind = PendingCommandKind::AvailabilityResync,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::cancelRoundLoader()
{
    const auto requestId = std::exchange(roundLoaderRequestId, quint64{});
    roundLoaderOperation = RoundLoaderOperation::None;
    probeRequest.reset();
    loadRequestRound.reset();
    if (requestId != 0 && roundLoaderValue != nullptr) {
        roundLoaderValue->cancel(requestId);
    }
}

void
ArenaSession::handleProbeRequested(const RoundProbeRequested& requested)
{
    if (!acceptsRoomEvent(requested.roomId, requested.roomGeneration) ||
        requested.connectionGeneration != connectionGenerationValue ||
        roomPhase != RoomPhase::Loading || roundLoaderValue == nullptr ||
        !roundValue || roundValue->stage != FrozenRoundStage::Probing ||
        requested.roundId != roundValue->roundId ||
        requested.launchAttemptId != roundValue->launchAttemptId ||
        requested.selectionRevision != roundValue->selectionRevision ||
        requested.availabilityRevision != roundValue->availabilityRevision ||
        requested.sha256 != roundValue->selection.sha256) {
        return;
    }
    const auto frozenRevision =
      frozenInventoryRevision(*roundValue, selfMemberIdValue);
    if (!frozenRevision || requested.inventoryRevision != *frozenRevision) {
        return;
    }
    cancelRoundLoader();
    auto requestId = nextRoundLoaderRequestId++;
    if (requestId == 0) {
        requestId = nextRoundLoaderRequestId++;
    }
    roundLoaderRequestId = requestId;
    roundLoaderOperation = RoundLoaderOperation::Probe;
    probeRequest = requested;
    roundValue->stage = FrozenRoundStage::Probing;
    emit roundChanged();
    roundLoaderValue->probe(requestId,
                            QByteArray::fromHex(requested.sha256.toLatin1()));
}

void
ArenaSession::handleLoadRequested(const RoundLoadRequested& requested)
{
    if (!acceptsRoomEvent(requested.roomId, requested.roomGeneration)) {
        return;
    }
    if (competitionAvailableValue &&
        !hasCompetitionRoundShape(requested.round)) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    if (requested.connectionGeneration != connectionGenerationValue ||
        roomPhase != RoomPhase::Loading || roundLoaderValue == nullptr ||
        localRoundAbandoned || !roundValue ||
        requested.round.stage != FrozenRoundStage::Loading ||
        (roundValue->stage != FrozenRoundStage::Probing &&
         roundValue->stage != FrozenRoundStage::Loading) ||
        !sameFrozenRound(requested.round, *roundValue)) {
        return;
    }
    if (!frozenInventoryRevision(requested.round, selfMemberIdValue)) {
        return;
    }
    if (!probeResultRequestId.isEmpty()) {
        pendingCommands.remove(probeResultRequestId);
        probeResultRequestId.clear();
    }
    if (loadRequestRound &&
        sameFrozenRound(requested.round, *loadRequestRound) &&
        roundLoaderOperation == RoundLoaderOperation::Load) {
        reportPreparedRound();
        return;
    }
    cancelPreparedRound(false);
    const auto& selection = requested.round.selection;
    bool seedOk = false;
    const auto laneSeed = selection.laneSeed.toULongLong(&seedOk, 16);
    const auto sha256 = QByteArray::fromHex(selection.sha256.toLatin1());
    if (!seedOk || sha256.size() != ArenaSha256Bytes) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    auto requestId = nextRoundLoaderRequestId++;
    if (requestId == 0) {
        requestId = nextRoundLoaderRequestId++;
    }
    auto randomSequence = QList<qint64>{};
    randomSequence.reserve(selection.randomSequence.size());
    for (const auto value : selection.randomSequence) {
        randomSequence.push_back(value);
    }
    const auto request = ArenaRoundLoadRequest{
        .sha256 = sha256,
        .playConfig =
          ArenaRoundPlayConfig{
            .randomSequence = std::move(randomSequence),
            .noteOrderP1 = selection.noteOrderP1,
            .noteOrderP2 = selection.noteOrderP2,
            .dpMode = selection.dpMode,
            .laneSeed = laneSeed,
            .randomizationVersion = selection.randomizationVersion,
          },
    };
    roundLoaderRequestId = requestId;
    roundLoaderOperation = RoundLoaderOperation::Load;
    loadRequestRound = requested.round;
    roundValue = requested.round;
    roundValue->stage = FrozenRoundStage::Loading;
    emit roundChanged();
    roundLoaderValue->load(requestId, request);
}

void
ArenaSession::handleProbeFinished(quint64 requestId,
                                  const ArenaProbeResult& result)
{
    if (requestId == 0 || requestId != roundLoaderRequestId ||
        roundLoaderOperation != RoundLoaderOperation::Probe || !probeRequest) {
        return;
    }
    auto requested = std::move(*probeRequest);
    probeRequest.reset();
    roundLoaderRequestId = 0;
    roundLoaderOperation = RoundLoaderOperation::None;
    auto failure = probeFailureReason(result.failure);
    const auto expectedSha256 =
      QByteArray::fromHex(requested.sha256.toLatin1());
    if (!failure && result.observedSha256 != expectedSha256) {
        failure = result.observedSha256.size() == ArenaSha256Bytes
                    ? RoundProbeFailureReason::HashMismatch
                    : RoundProbeFailureReason::ReadFailed;
    }
    const auto ok = !failure;
    const auto protocolRequestId = nextRequestId();
    if (sendMessage(RoundProbeResult{
          .requestId = protocolRequestId,
          .roomId = requested.roomId,
          .roomGeneration = requested.roomGeneration,
          .connectionGeneration = requested.connectionGeneration,
          .roundId = requested.roundId,
          .launchAttemptId = requested.launchAttemptId,
          .selectionRevision = requested.selectionRevision,
          .availabilityRevision = requested.availabilityRevision,
          .inventoryRevision = requested.inventoryRevision,
          .nonce = requested.nonce,
          .ok = ok,
          .sha256 = ok ? std::optional<QString>{ QString::fromLatin1(
                           result.observedSha256.toHex()) }
                       : std::nullopt,
          .failureReason = failure,
        })) {
        if (!probeResultRequestId.isEmpty()) {
            pendingCommands.remove(probeResultRequestId);
        }
        probeResultRequestId = protocolRequestId;
        pendingCommands.insert(
          protocolRequestId,
          PendingCommand{ .kind = PendingCommandKind::ProbeResult,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::handleLoadFinished(quint64 requestId,
                                 gameplay::ChartRunner* runner)
{
    if (requestId == 0 || requestId != roundLoaderRequestId ||
        roundLoaderOperation != RoundLoaderOperation::Load ||
        !loadRequestRound || preparedRunner != nullptr || runner == nullptr ||
        runner->getStatus() != gameplay::ChartRunner::Ready) {
        return;
    }
    constexpr qint64 NanosecondsPerMillisecond = 1'000'000;
    const auto* player = runner->getPlayer1();
    const auto chartLengthNs =
      player != nullptr ? player->getChartLength() : qint64{ -1 };
    if (chartLengthNs < 0 ||
        chartLengthNs > MaxChartLengthMs * NanosecondsPerMillisecond) {
        handleLoadFailed(requestId, ArenaLoadFailure::ResourceFailed);
        if (roundLoaderValue != nullptr) {
            roundLoaderValue->cancel(requestId);
        }
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    preparedRunner = runner;
    preparedStartConnection =
      connect(runner,
              &gameplay::ChartRunner::startPendingChanged,
              this,
              &ArenaSession::reportPreparedRound);
    preparedGameplayExposed = true;
    emit preparedGameplayChanged(runner);
    if (lifecycle == lifecycleGenerationValue && preparedRunner == runner) {
        reportPreparedRound();
    }
}

void
ArenaSession::reportPreparedRound()
{
    auto* runner = preparedRunner.data();
    if (stateValue != State::InRoom || !protocolReady || !roundValue ||
        roundValue->stage != FrozenRoundStage::Loading || !loadRequestRound ||
        runner == nullptr || !preparedGameplayExposed || localRoundAbandoned ||
        !loadResultRequestId.isEmpty() ||
        !sameFrozenRound(*roundValue, *loadRequestRound) ||
        runner->getStatus() != gameplay::ChartRunner::Ready ||
        !runner->startPending()) {
        return;
    }
    constexpr qint64 NanosecondsPerMillisecond = 1'000'000;
    const auto chartLengthNs = runner->getPlayer1()->getChartLength();
    const auto chartLengthMs =
      chartLengthNs / NanosecondsPerMillisecond +
      (chartLengthNs % NanosecondsPerMillisecond == 0 ? 0 : 1);
    const auto& round = *loadRequestRound;
    const auto inventoryRevision =
      frozenInventoryRevision(round, selfMemberIdValue);
    if (!inventoryRevision) {
        cancelPreparedRound(false);
        return;
    }
    const auto protocolRequestId = nextRequestId();
    if (sendMessage(RoundLoadResult{
          .requestId = protocolRequestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .roundId = round.roundId,
          .launchAttemptId = round.launchAttemptId,
          .selectionRevision = round.selectionRevision,
          .availabilityRevision = round.availabilityRevision,
          .inventoryRevision = *inventoryRevision,
          .ok = true,
          .chartLengthMs = chartLengthMs,
        })) {
        if (!loadResultRequestId.isEmpty()) {
            pendingCommands.remove(loadResultRequestId);
        }
        loadResultRequestId = protocolRequestId;
        pendingCommands.insert(
          protocolRequestId,
          PendingCommand{ .kind = PendingCommandKind::LoadResult,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::handleLoadFailed(quint64 requestId, ArenaLoadFailure failure)
{
    if (requestId == 0 || requestId != roundLoaderRequestId ||
        roundLoaderOperation != RoundLoaderOperation::Load ||
        !loadRequestRound) {
        return;
    }
    auto round = std::move(*loadRequestRound);
    loadRequestRound.reset();
    roundLoaderRequestId = 0;
    roundLoaderOperation = RoundLoaderOperation::None;
    preparedRunner = nullptr;
    const auto inventoryRevision =
      frozenInventoryRevision(round, selfMemberIdValue);
    if (!inventoryRevision) {
        return;
    }
    const auto reason = loadFailureReason(failure);
    const auto protocolRequestId = nextRequestId();
    if (sendMessage(RoundLoadResult{
          .requestId = protocolRequestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .roundId = round.roundId,
          .launchAttemptId = round.launchAttemptId,
          .selectionRevision = round.selectionRevision,
          .availabilityRevision = round.availabilityRevision,
          .inventoryRevision = *inventoryRevision,
          .ok = false,
          .failureReason = reason,
        })) {
        if (!loadResultRequestId.isEmpty()) {
            pendingCommands.remove(loadResultRequestId);
        }
        loadResultRequestId = protocolRequestId;
        pendingCommands.insert(
          protocolRequestId,
          PendingCommand{ .kind = PendingCommandKind::LoadResult,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::handleRoundStartScheduled(const RoundStartScheduled& scheduled)
{
    const auto receivedAtMs = schedulerValue->monotonicNowMs();
    if (!acceptsRoomEvent(scheduled.roomId, scheduled.roomGeneration)) {
        return;
    }
    if (competitionAvailableValue &&
        !scheduled.playDeadlineAtServerMs.has_value()) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    auto* readyRunner = preparedRunner.data();
    if (scheduled.connectionGeneration != connectionGenerationValue ||
        roomPhase != RoomPhase::Loading || !roundValue ||
        (roundValue->stage != FrozenRoundStage::Loading &&
         roundValue->stage != FrozenRoundStage::Scheduled) ||
        !loadRequestRound || readyRunner == nullptr ||
        scheduled.roundId != roundValue->roundId ||
        scheduled.launchAttemptId != roundValue->launchAttemptId ||
        readyRunner->getStatus() != gameplay::ChartRunner::Ready ||
        !preparedGameplayExposed || !readyRunner->startPending() ||
        localRoundAbandoned) {
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    if (!loadResultRequestId.isEmpty()) {
        pendingCommands.remove(loadResultRequestId);
        loadResultRequestId.clear();
    }
    cancelTask(roundStartTask);
    roundValue->stage = FrozenRoundStage::Scheduled;
    roundValue->playDeadlineAtServerMs = scheduled.playDeadlineAtServerMs;
    emit roundChanged();
    if (lifecycle != lifecycleGenerationValue || stateValue != State::InRoom ||
        !roundValue || roundValue->roundId != scheduled.roundId ||
        roundValue->launchAttemptId != scheduled.launchAttemptId ||
        preparedRunner == nullptr) {
        return;
    }
    const auto guardedRunner = preparedRunner;
    if (!attachGameplaySource(guardedRunner)) {
        sendAbandon(DnfReason::ResultUnavailable);
        cancelPreparedRound(false, true);
        return;
    }
    if (lifecycle != lifecycleGenerationValue || stateValue != State::InRoom ||
        !roundValue || roundValue->roundId != scheduled.roundId ||
        roundValue->launchAttemptId != scheduled.launchAttemptId ||
        guardedRunner == nullptr || guardedRunner != preparedRunner) {
        return;
    }
    const auto roundId = scheduled.roundId;
    const auto launchAttemptId = scheduled.launchAttemptId;
    const auto releaseAtMs =
      scheduled.startAfterMs <=
          (std::numeric_limits<qint64>::max)() - receivedAtMs
        ? receivedAtMs + scheduled.startAfterMs
        : (std::numeric_limits<qint64>::max)();
    const auto nowMs = schedulerValue->monotonicNowMs();
    const auto remainingMs = nowMs >= releaseAtMs ? 0 : releaseAtMs - nowMs;
    roundStartTask = schedulerValue->scheduleOnce(
      remainingMs,
      this,
      [this, lifecycle, roundId, launchAttemptId, guardedRunner] {
          roundStartTask = ArenaScheduler::InvalidTaskId;
          auto* runner = guardedRunner.data();
          if (lifecycle != lifecycleGenerationValue || !roundValue ||
              roundValue->roundId != roundId ||
              roundValue->launchAttemptId != launchAttemptId ||
              runner == nullptr || runner != preparedRunner ||
              !runner->startPending()) {
              return;
          }
          runner->releaseStart();
          if (lifecycle != lifecycleGenerationValue || !roundValue ||
              roundValue->roundId != roundId ||
              roundValue->launchAttemptId != launchAttemptId ||
              guardedRunner == nullptr || guardedRunner != preparedRunner) {
              return;
          }
          startTelemetrySampling();
          roundRunnerStartedEmitted = true;
          emit roundRunnerStarted(roundId, guardedRunner);
      });
}

void
ArenaSession::cancelPreparedRound(bool notify, bool preserveScoreGuid)
{
    const auto lifecycle = lifecycleGenerationValue;
    const auto hadExposedGameplay = preparedGameplayExposed;
    QObject::disconnect(preparedStartConnection);
    preparedStartConnection = {};
    cancelTask(roundStartTask);
    stopTelemetrySampling();
    detachGameplaySource(preserveScoreGuid);
    setChatOpen(false);
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    preparedRunner = nullptr;
    preparedGameplayExposed = false;
    roundRunnerStartedEmitted = false;
    if (hadExposedGameplay) {
        emit preparedGameplayChanged(nullptr);
        if (lifecycle != lifecycleGenerationValue) {
            return;
        }
    }
    if (notify && hadExposedGameplay) {
        emit roundLaunchCancelled();
    }
    // The UI observes the synchronous signals above before the loader is
    // allowed to destroy its owned runner.
    cancelRoundLoader();
    if (!probeResultRequestId.isEmpty()) {
        pendingCommands.remove(probeResultRequestId);
        probeResultRequestId.clear();
    }
    if (!loadResultRequestId.isEmpty()) {
        pendingCommands.remove(loadResultRequestId);
        loadResultRequestId.clear();
    }
}

void
ArenaSession::retainPreparedGameplayUntilReleased()
{
    const auto hadExposedGameplay = preparedGameplayExposed;
    QObject::disconnect(preparedStartConnection);
    preparedStartConnection = {};
    cancelTask(roundStartTask);
    stopTelemetrySampling();
    detachGameplaySource();
    setChatOpen(false);

    Q_ASSERT(retainedGameplayRunner == nullptr ||
             retainedGameplayRunner == preparedRunner);
    retainedGameplayRunner = preparedRunner;
    retainedGameplayLoadRequestId =
      std::exchange(roundLoaderRequestId, quint64{});
    roundLoaderOperation = RoundLoaderOperation::None;
    probeRequest.reset();
    loadRequestRound.reset();
    preparedRunner = nullptr;
    preparedGameplayExposed = false;
    roundRunnerStartedEmitted = false;
    if (!probeResultRequestId.isEmpty()) {
        pendingCommands.remove(probeResultRequestId);
        probeResultRequestId.clear();
    }
    if (!loadResultRequestId.isEmpty()) {
        pendingCommands.remove(loadResultRequestId);
        loadResultRequestId.clear();
    }
    if (hadExposedGameplay) {
        emit preparedGameplayChanged(nullptr);
    }
}

void
ArenaSession::clearRoundTransfers(bool abandonSeat,
                                  bool preservePreparedRound,
                                  bool preserveCompetitionScore)
{
    if (preservePreparedRound) {
        cancelTask(roundStartTask);
        if (!probeResultRequestId.isEmpty()) {
            pendingCommands.remove(probeResultRequestId);
            probeResultRequestId.clear();
        }
        if (!loadResultRequestId.isEmpty()) {
            pendingCommands.remove(loadResultRequestId);
            loadResultRequestId.clear();
        }
    } else {
        cancelPreparedRound(false, preserveCompetitionScore);
    }
    const auto hadPendingUpload = pendingInventoryUpload.has_value();
    cancelInventorySnapshot();
    pendingInventoryUpload.reset();
    pendingAvailabilityTransfer.reset();
    availabilityResyncRequestId.clear();
    availabilityAppliedRequestId.clear();
    readyRequestId.clear();
    requestedReady.reset();
    selectionRequestId.clear();
    requestedSelection.reset();
    queuedSelection.reset();
    if (abandonSeat) {
        lastPublishedLibraryGeneration = 0;
        uncertainCommittedGeneration = 0;
        uncertainBaseInventoryRevision = 0;
    }
    availabilityValue.clear();
    if (hadPendingUpload) {
        emit selectionChanged();
        emit readyChanged();
    }
}

void
ArenaSession::cacheCompetitionIdentities(const FrozenRound& round)
{
    for (const auto& participant : round.participants) {
        if (participant.identity) {
            competitionIdentities.insert(participant.memberId,
                                         *participant.identity);
        }
    }
}

void
ArenaSession::beginCompetitionRound(const FrozenRound& round)
{
    const auto lifecycle = lifecycleGenerationValue;
    stopTelemetrySampling();
    pendingTelemetry.reset();
    pendingTerminal.reset();
    nextTelemetrySequence = 1;
    localRoundAbandoned = false;
    localTerminalSubmitted = false;
    currentLiveStandings.clear();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    opponentTargetValue.clear();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    competitionIdentities.clear();
    cacheCompetitionIdentities(round);
    const auto hadPresentation = resultPresentationActiveValue;
    resultPresentationActiveValue = false;
    presentedResultValue.clear();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    const auto summary = optionsSummary(round.selection);
    const auto summaryChanged = summary != arenaOptionsSummaryValue;
    arenaOptionsSummaryValue = summary;
    if (hadPresentation || summaryChanged) {
        emit competitionChanged();
    }
}

void
ArenaSession::clearActiveCompetitionRound(bool preservePresentedResult)
{
    stopTelemetrySampling();
    pendingTelemetry.reset();
    pendingTerminal.reset();
    nextTelemetrySequence = 1;
    nextTelemetryDueMs = 0;
    localRoundAbandoned = false;
    localTerminalSubmitted = false;
    detachGameplaySource();
    setChatOpen(false);
    currentLiveStandings.clear();
    opponentTargetValue.clear();
    competitionIdentities.clear();
    auto visibleChanged = false;
    if (!preservePresentedResult) {
        visibleChanged = resultPresentationActiveValue;
        resultPresentationActiveValue = false;
        presentedResultValue.clear();
    }
    if (!arenaOptionsSummaryValue.isEmpty()) {
        arenaOptionsSummaryValue.clear();
        visibleChanged = true;
    }
    if (visibleChanged) {
        emit competitionChanged();
    }
}

void
ArenaSession::clearCompetitionState(bool clearLastResult)
{
    clearActiveCompetitionRound();
    if (clearLastResult) {
        lastResultValue.clear();
    }
}

auto
ArenaSession::attachGameplaySource(gameplay::ChartRunner* runner) -> bool
{
    if (runner == nullptr || gameplaySourceValue == nullptr) {
        return false;
    }
    if (arenaRunnerValue == runner) {
        return true;
    }
    const auto lifecycle = lifecycleGenerationValue;
    detachGameplaySource();
    if (lifecycle != lifecycleGenerationValue) {
        return false;
    }
    const auto attached = gameplaySourceValue->attach(runner);
    if (lifecycle != lifecycleGenerationValue || !attached ||
        attached->isEmpty()) {
        gameplaySourceValue->detach();
        return false;
    }
    expectedScoreGuid = *attached;
    gameplaySourceAttached = true;
    arenaRunnerValue = runner;
    arenaGameplayActiveValue =
      runner->getStatus() != gameplay::ChartRunner::Finished;
    arenaRunnerStatusConnection =
      connect(runner,
              &gameplay::ChartRunner::statusChanged,
              this,
              &ArenaSession::handleArenaRunnerStatusChanged);
    emit competitionChanged();
    return true;
}

void
ArenaSession::detachGameplaySource(bool preserveScoreGuid)
{
    const auto visibleChanged =
      arenaRunnerValue != nullptr || arenaGameplayActiveValue;
    QObject::disconnect(arenaRunnerStatusConnection);
    arenaRunnerStatusConnection = {};
    if (gameplaySourceAttached && gameplaySourceValue != nullptr) {
        gameplaySourceValue->detach();
    }
    gameplaySourceAttached = false;
    arenaRunnerValue = nullptr;
    arenaGameplayActiveValue = false;
    if (!preserveScoreGuid) {
        expectedScoreGuid.clear();
    }
    if (visibleChanged) {
        emit competitionChanged();
    }
}

void
ArenaSession::handleArenaRunnerStatusChanged()
{
    const auto* runner = arenaRunnerValue.data();
    if (runner == nullptr ||
        runner->getStatus() != gameplay::ChartRunner::Finished) {
        return;
    }
    stopTelemetrySampling();
    setChatOpen(false);
    if (arenaGameplayActiveValue) {
        arenaGameplayActiveValue = false;
        emit competitionChanged();
    }
}

void
ArenaSession::startTelemetrySampling()
{
    const auto* runner = arenaRunnerValue.data();
    if (gameplaySourceValue == nullptr || !gameplaySourceAttached ||
        runner == nullptr ||
        runner->getStatus() != gameplay::ChartRunner::Running ||
        pendingTerminal || localTerminalSubmitted || localRoundAbandoned ||
        !roundValue) {
        return;
    }
    if (telemetryTask != ArenaScheduler::InvalidTaskId) {
        return;
    }
    constexpr qint64 IntervalMs = 200;
    const auto now = schedulerValue->monotonicNowMs();
    nextTelemetryDueMs =
      now <= (std::numeric_limits<qint64>::max)() - IntervalMs
        ? now + IntervalMs
        : (std::numeric_limits<qint64>::max)();
    scheduleTelemetryTick();
}

void
ArenaSession::scheduleTelemetryTick()
{
    if (nextTelemetryDueMs <= 0 ||
        telemetryTask != ArenaScheduler::InvalidTaskId) {
        return;
    }
    const auto now = schedulerValue->monotonicNowMs();
    const auto delay =
      now >= nextTelemetryDueMs ? qint64{ 0 } : nextTelemetryDueMs - now;
    telemetryTask = schedulerValue->scheduleOnce(delay, this, [this] {
        telemetryTask = ArenaScheduler::InvalidTaskId;
        sampleTelemetry();
    });
}

void
ArenaSession::stopTelemetrySampling()
{
    cancelTask(telemetryTask);
    nextTelemetryDueMs = 0;
}

void
ArenaSession::sampleTelemetry()
{
    constexpr qint64 IntervalMs = 200;
    const auto* runner = arenaRunnerValue.data();
    if (gameplaySourceValue == nullptr || !gameplaySourceAttached ||
        runner == nullptr ||
        runner->getStatus() != gameplay::ChartRunner::Running ||
        pendingTerminal || localTerminalSubmitted || localRoundAbandoned ||
        !roundValue) {
        stopTelemetrySampling();
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto roundId = roundValue->roundId;
    const auto launchAttemptId = roundValue->launchAttemptId;
    const auto guardedRunner = arenaRunnerValue;
    const auto requestedSequence = nextTelemetrySequence;
    const auto sample = gameplaySourceValue->sample(requestedSequence);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId) ||
        guardedRunner == nullptr || guardedRunner != arenaRunnerValue) {
        return;
    }
    if (sample && sample->sequence == requestedSequence) {
        sendOrQueueTelemetry(*sample);
        if (lifecycle != lifecycleGenerationValue ||
            !currentCompetitionRound(roundId, launchAttemptId)) {
            return;
        }
        if (nextTelemetrySequence == (std::numeric_limits<quint32>::max)()) {
            stopTelemetrySampling();
            return;
        }
        ++nextTelemetrySequence;
    }

    const auto now = schedulerValue->monotonicNowMs();
    if (nextTelemetryDueMs > now) {
        nextTelemetryDueMs += IntervalMs;
    } else {
        const auto elapsed = now - nextTelemetryDueMs;
        const auto quanta = elapsed / IntervalMs + 1;
        if (quanta >
            ((std::numeric_limits<qint64>::max)() - nextTelemetryDueMs) /
              IntervalMs) {
            stopTelemetrySampling();
            return;
        }
        nextTelemetryDueMs += quanta * IntervalMs;
    }
    scheduleTelemetryTick();
}

void
ArenaSession::sendOrQueueTelemetry(TelemetrySnapshot telemetry)
{
    if (!roundValue) {
        return;
    }
    pendingTelemetry = RoundTelemetry{
        .roomId = roomIdValue,
        .roomGeneration = roomGenerationValue,
        .connectionGeneration = connectionGenerationValue,
        .roundId = roundValue->roundId,
        .launchAttemptId = roundValue->launchAttemptId,
        .telemetry = telemetry,
    };
    if (stateValue == State::InRoom && protocolReady &&
        sendMessage(*pendingTelemetry)) {
        pendingTelemetry.reset();
    }
}

void
ArenaSession::flushCompetitionMessages()
{
    if (stateValue != State::InRoom || !protocolReady || !roundValue) {
        return;
    }
    if (pendingTerminal &&
        (roundValue->stage == FrozenRoundStage::Playing ||
         std::holds_alternative<RoundAbandon>(pendingTerminal->message))) {
        std::visit(
          [&](auto& message) {
              message.connectionGeneration = connectionGenerationValue;
          },
          pendingTerminal->message);
        const auto outbound = pendingTerminal->message;
        std::visit([this](const auto& message) { (void)sendMessage(message); },
                   outbound);
    }
    if (roundValue->stage == FrozenRoundStage::Playing && pendingTelemetry &&
        pendingTelemetry->roundId == roundValue->roundId &&
        pendingTelemetry->launchAttemptId == roundValue->launchAttemptId) {
        pendingTelemetry->connectionGeneration = connectionGenerationValue;
        if (sendMessage(*pendingTelemetry)) {
            pendingTelemetry.reset();
        }
    }
}

void
ArenaSession::sendTerminal(
  std::variant<RoundResultSubmit, RoundAbandon> message)
{
    if (pendingTerminal || localTerminalSubmitted) {
        return;
    }
    localTerminalSubmitted = true;
    pendingTerminal = PendingTerminal{ .message = std::move(message) };
    flushCompetitionMessages();
}

void
ArenaSession::showPendingResult(bool localDnf)
{
    if (!roundValue) {
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto roundId = roundValue->roundId;
    const auto launchAttemptId = roundValue->launchAttemptId;
    const auto participantCount =
      static_cast<int>(roundValue->participants.size());
    (void)presentedResultValue.setPending(roundId,
                                          participantCount,
                                          roundValue->selection.title,
                                          arenaOptionsSummaryValue,
                                          localDnf);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return;
    }
    if (!resultPresentationActiveValue) {
        resultPresentationActiveValue = true;
        emit competitionChanged();
    }
}

void
ArenaSession::sendAbandon(DnfReason reason)
{
    if (!roundValue || pendingTerminal || localTerminalSubmitted) {
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto roomId = roomIdValue;
    const auto roomGeneration = roomGenerationValue;
    const auto connectionGeneration = connectionGenerationValue;
    const auto roundId = roundValue->roundId;
    const auto launchAttemptId = roundValue->launchAttemptId;
    localRoundAbandoned = true;
    sendTerminal(RoundAbandon{
      .requestId = nextRequestId(),
      .roomId = roomId,
      .roomGeneration = roomGeneration,
      .connectionGeneration = connectionGeneration,
      .roundId = roundId,
      .launchAttemptId = launchAttemptId,
      .reason = reason,
    });
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return;
    }
    if (roundValue->stage == FrozenRoundStage::Playing) {
        showPendingResult(true);
    }
}

auto
ArenaSession::currentCompetitionRound(QStringView roundId,
                                      QStringView launchAttemptId) const -> bool
{
    return roundValue && roundValue->roundId == roundId &&
           roundValue->launchAttemptId == launchAttemptId;
}

void
ArenaSession::handleStandings(const LiveStandingsSnapshot& snapshot)
{
    if (!acceptsRoomEvent(snapshot.roomId, snapshot.roomGeneration) ||
        !currentCompetitionRound(snapshot.roundId, snapshot.launchAttemptId) ||
        (currentLiveStandings.roundId() == snapshot.roundId &&
         snapshot.standingsRevision <= currentLiveStandings.revision())) {
        return;
    }
    ArenaStandingsModel validatedStandings;
    if (!validatedStandings.replace(snapshot, competitionIdentities)) {
        return;
    }
    const auto self = std::ranges::find_if(
      snapshot.entries, [this](const LiveStandingEntry& entry) {
          return entry.memberId == selfMemberIdValue;
      });
    if (self != snapshot.entries.cend() && standingIsTerminal(*self)) {
        stopTelemetrySampling();
        pendingTelemetry.reset();
        pendingTerminal.reset();
        localTerminalSubmitted = true;
        localRoundAbandoned =
          std::holds_alternative<LiveDnfStanding>(self->state);
    }
    const auto lifecycle = lifecycleGenerationValue;
    if (!currentLiveStandings.replace(snapshot, competitionIdentities)) {
        return;
    }
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(snapshot.roundId, snapshot.launchAttemptId)) {
        return;
    }
    opponentTargetValue.update(
      snapshot, selfMemberIdValue, competitionIdentities);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(snapshot.roundId, snapshot.launchAttemptId)) {
        return;
    }
}

void
ArenaSession::handleTerminalAccepted(const RoundTerminalAccepted& accepted)
{
    if (!acceptsRoomEvent(accepted.roomId, accepted.roomGeneration) ||
        !currentCompetitionRound(accepted.roundId, accepted.launchAttemptId) ||
        !pendingTerminal ||
        terminalRequestId(pendingTerminal->message) != accepted.requestId ||
        terminalKind(pendingTerminal->message) != accepted.terminal) {
        return;
    }
    pendingTerminal.reset();
}

void
ArenaSession::handleRoundFinalized(const RoundFinalized& finalized)
{
    if (!acceptsRoomEvent(finalized.roomId, finalized.roomGeneration) ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId) ||
        finalized.result.roundId != finalized.roundId) {
        return;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto selfMemberId = selfMemberIdValue;
    const auto resultSelf = std::ranges::find_if(
      finalized.result.entries, [&](const FinalStandingEntry& entry) {
          return entry.memberId == selfMemberId;
      });
    if (resultSelf != finalized.result.entries.cend()) {
        stopTelemetrySampling();
        pendingTelemetry.reset();
        pendingTerminal.reset();
        localTerminalSubmitted = true;
        localRoundAbandoned =
          std::holds_alternative<FinalDnfStanding>(resultSelf->state);
    }
    const auto membersReplaced = currentMembers.replace(
      finalized.members, ownerMemberIdValue, selfMemberId);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId)) {
        return;
    }
    if (!membersReplaced) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    const auto self =
      std::ranges::find_if(finalized.members, [&](const Member& member) {
          return member.memberId == selfMemberId;
      });
    if (self == finalized.members.cend()) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    applySelfMember(*self);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId)) {
        return;
    }
    const auto summary = optionsSummary(finalized.result.selection);
    const auto standingsReplaced =
      currentLiveStandings.replaceFinal(finalized.result);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId)) {
        return;
    }
    if (!standingsReplaced) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    if (!lastResultValue.roundId().isEmpty() &&
        lastResultValue.roundId() != finalized.result.roundId) {
        lastResultValue.clear();
        if (lifecycle != lifecycleGenerationValue ||
            !currentCompetitionRound(finalized.roundId,
                                     finalized.launchAttemptId)) {
            return;
        }
    }
    const auto lastResultReplaced =
      lastResultValue.replaceFinal(finalized.result, selfMemberId, summary);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId)) {
        return;
    }
    if (!lastResultReplaced) {
        failProtocol(ProtocolFailureCode::MalformedMessage);
        return;
    }
    if (presentedResultValue.roundId() == finalized.result.roundId) {
        (void)presentedResultValue.replaceFinal(
          finalized.result, selfMemberId, summary);
        if (lifecycle != lifecycleGenerationValue ||
            !currentCompetitionRound(finalized.roundId,
                                     finalized.launchAttemptId)) {
            return;
        }
    }
    pendingTerminal.reset();
    pendingTelemetry.reset();
    opponentTargetValue.clear();
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(finalized.roundId,
                                 finalized.launchAttemptId)) {
        return;
    }
    competitionIdentities.clear();
    roomPhase = RoomPhase::Selecting;
    roundValue.reset();
    localRoundAbandoned = false;
    localTerminalSubmitted = false;
    retainPreparedGameplayUntilReleased();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    emit roundChanged();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    emit selectionChanged();
    if (lifecycle != lifecycleGenerationValue) {
        return;
    }
    emit readyChanged();
}

void
ArenaSession::leaveRoom()
{
    clearError();
    if (stateValue == State::Reconnecting) {
        ++lifecycleGenerationValue;
        cancelReconnectTasks();
        currentTicketRequestId = 0;
        invalidateTransport();
        clearRoom();
        openAnonymousBrowsing();
        return;
    }
    if (stateValue != State::InRoom || !protocolReady) {
        return;
    }
    const auto requestId = nextRequestId();
    if (sendMessage(
          RoomLeave{ .requestId = requestId,
                     .roomId = roomIdValue,
                     .roomGeneration = roomGenerationValue,
                     .connectionGeneration = connectionGenerationValue })) {
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::Leave,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::kickMember(const QString& memberId)
{
    clearError();
    if (stateValue != State::InRoom || !protocolReady) {
        return;
    }
    const auto requestId = nextRequestId();
    if (sendMessage(RoomKick{ .requestId = requestId,
                              .roomId = roomIdValue,
                              .roomGeneration = roomGenerationValue,
                              .connectionGeneration = connectionGenerationValue,
                              .targetMemberId = memberId })) {
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::Kick,
                          .lifecycleGeneration = lifecycleGenerationValue,
                          .relatedMemberId = memberId });
    }
}

void
ArenaSession::sendChat(const QString& text)
{
    clearError();
    if (stateValue != State::InRoom || !protocolReady) {
        return;
    }
    const auto requestId = nextRequestId();
    if (sendMessage(ChatSend{ .requestId = requestId,
                              .roomId = roomIdValue,
                              .roomGeneration = roomGenerationValue,
                              .connectionGeneration = connectionGenerationValue,
                              .text = text })) {
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::Chat,
                          .lifecycleGeneration = lifecycleGenerationValue });
        pendingChatCommandIds.push_back(requestId);
    }
}

void
ArenaSession::selectChart(charts::ChartData* chart)
{
    clearError();
    if (!getCanSelect() || roundLoaderValue == nullptr || chart == nullptr) {
        return;
    }
    auto built = roundLoaderValue->buildSelection(chart);
    if (!built) {
        const auto unsupported =
          built.error() == ArenaSelectionBuildFailure::UnsupportedConfig;
        setError(unsupported ? QStringLiteral("unsupported_config")
                             : QStringLiteral("selection_invalid"),
                 unsupported ? QStringLiteral("arena.error.unsupportedConfig")
                             : QStringLiteral("arena.error.selectionInvalid"));
        return;
    }
    auto selection = std::move(*built);
    if (availabilityValue.availability(selection.sha256) !=
        ArenaAvailabilityIndex::Availability::AvailableToAll) {
        setError(QStringLiteral("selection_not_common"),
                 QStringLiteral("arena.error.notCommon"));
        return;
    }
    if (!selectionRequestId.isEmpty()) {
        queuedSelection = std::move(selection);
        return;
    }
    sendSelection(std::move(selection));
}

void
ArenaSession::sendSelection(SelectionSnapshot selection)
{
    if (!getCanSelect() || !selectionRequestId.isEmpty()) {
        return;
    }
    if (availabilityValue.availability(selection.sha256) !=
        ArenaAvailabilityIndex::Availability::AvailableToAll) {
        setError(QStringLiteral("selection_not_common"),
                 QStringLiteral("arena.error.notCommon"));
        return;
    }
    const auto requestId = nextRequestId();
    if (sendMessage(SelectionSet{
          .requestId = requestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .availabilityRevision = roomAvailabilityRevision,
          .inventoryRevision = selfInventoryRevision,
          .selection = selection,
        })) {
        selectionRequestId = requestId;
        requestedSelection = std::move(selection);
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::Selection,
                          .lifecycleGeneration = lifecycleGenerationValue });
    }
}

void
ArenaSession::setReady(bool ready)
{
    clearError();
    if (!readyRequestId.isEmpty() || (ready && !getCanReady()) ||
        (!ready && (!selfReady || stateValue != State::InRoom ||
                    roomPhase != RoomPhase::Selecting))) {
        return;
    }
    const auto requestId = nextRequestId();
    if (sendMessage(ReadySet{
          .requestId = requestId,
          .roomId = roomIdValue,
          .roomGeneration = roomGenerationValue,
          .connectionGeneration = connectionGenerationValue,
          .ready = ready,
          .selectionRevision = selectionRevisionValue,
          .availabilityRevision = roomAvailabilityRevision,
          .inventoryRevision = selfInventoryRevision,
        })) {
        pendingCommands.insert(
          requestId,
          PendingCommand{ .kind = PendingCommandKind::Ready,
                          .lifecycleGeneration = lifecycleGenerationValue });
        readyRequestId = requestId;
        requestedReady = ready;
    }
}

auto
ArenaSession::submitLocalResult(scores::BmsScore* score) -> bool
{
    if (!roundValue || score == nullptr || score->getResult() == nullptr ||
        expectedScoreGuid.isEmpty() ||
        score->getResult()->getGuid() != expectedScoreGuid) {
        return false;
    }
    if (localRoundAbandoned) {
        const auto lifecycle = lifecycleGenerationValue;
        const auto roundId = roundValue->roundId;
        const auto launchAttemptId = roundValue->launchAttemptId;
        detachGameplaySource(true);
        if (lifecycle != lifecycleGenerationValue ||
            !currentCompetitionRound(roundId, launchAttemptId)) {
            return true;
        }
        showPendingResult(true);
        return true;
    }
    if (localTerminalSubmitted) {
        return true;
    }
    if (pendingTerminal) {
        return std::holds_alternative<RoundResultSubmit>(
          pendingTerminal->message);
    }
    const auto* runner = arenaRunnerValue.data();
    if (gameplaySourceValue == nullptr || !gameplaySourceAttached ||
        runner == nullptr ||
        runner->getStatus() != gameplay::ChartRunner::Finished) {
        return false;
    }
    const auto lifecycle = lifecycleGenerationValue;
    const auto roomId = roomIdValue;
    const auto roomGeneration = roomGenerationValue;
    const auto connectionGeneration = connectionGenerationValue;
    const auto roundId = roundValue->roundId;
    const auto launchAttemptId = roundValue->launchAttemptId;
    stopTelemetrySampling();
    setChatOpen(false);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return true;
    }
    const auto result = gameplaySourceValue->captureFinal(score);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return true;
    }
    if (!result) {
        localRoundAbandoned = true;
        sendAbandon(DnfReason::ResultUnavailable);
        if (lifecycle != lifecycleGenerationValue ||
            !currentCompetitionRound(roundId, launchAttemptId)) {
            return true;
        }
        detachGameplaySource(true);
        return true;
    }
    sendTerminal(RoundResultSubmit{
      .requestId = nextRequestId(),
      .roomId = roomId,
      .roomGeneration = roomGeneration,
      .connectionGeneration = connectionGeneration,
      .roundId = roundId,
      .launchAttemptId = launchAttemptId,
      .result = *result,
    });
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return true;
    }
    detachGameplaySource(true);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return true;
    }
    showPendingResult(false);
    if (lifecycle != lifecycleGenerationValue ||
        !currentCompetitionRound(roundId, launchAttemptId)) {
        return true;
    }
    return true;
}

void
ArenaSession::releasePreparedGameplay(gameplay::ChartRunner* runner)
{
    if (runner == nullptr) {
        return;
    }
    if (retainedGameplayRunner == runner) {
        retainedGameplayRunner = nullptr;
        const auto requestId =
          std::exchange(retainedGameplayLoadRequestId, quint64{});
        if (requestId != 0 && roundLoaderValue != nullptr) {
            roundLoaderValue->cancel(requestId);
        }
        return;
    }
    if (preparedRunner != runner) {
        return;
    }

    // The gameplay item is already being removed, so no close notification is
    // necessary. The loader uses deleteLater(), keeping the runner valid for
    // the remainder of QML component destruction.
    preparedGameplayExposed = false;
    if (runner->getStatus() < gameplay::ChartRunner::Running) {
        abandonCurrentRound();
        return;
    }
    cancelPreparedRound(false);
}

void
ArenaSession::abandonCurrentRound()
{
    if (!roundValue ||
        !frozenInventoryRevision(*roundValue, selfMemberIdValue).has_value() ||
        localTerminalSubmitted) {
        return;
    }
    localRoundAbandoned = true;
    stopTelemetrySampling();
    setChatOpen(false);
    const auto* runner = preparedRunner.data();
    const auto preparing =
      runner != nullptr && runner->getStatus() < gameplay::ChartRunner::Running;
    sendAbandon(DnfReason::Aborted);
    cancelPreparedRound(preparing, true);
}

void
ArenaSession::setChatOpen(bool open)
{
    const auto accepted =
      open && !roomIdValue.isEmpty() &&
      (stateValue == State::InRoom || stateValue == State::Reconnecting);
    if (chatOpenValue != accepted) {
        chatOpenValue = accepted;
        emit chatOpenChanged();
    }
    if (accepted) {
        clearChatActivity();
    }
}

void
ArenaSession::toggleChat()
{
    setChatOpen(!chatOpenValue);
}

void
ArenaSession::clearChatActivity()
{
    if (unreadChatCountValue == 0 &&
        latestUnreadChatDisplayNameValue.isEmpty() &&
        latestUnreadChatTextValue.isEmpty()) {
        return;
    }
    unreadChatCountValue = 0;
    latestUnreadChatDisplayNameValue.clear();
    latestUnreadChatTextValue.clear();
    emit chatActivityChanged();
}

void
ArenaSession::endResultPresentation(const QString& roundId)
{
    if (!resultPresentationActiveValue || roundId.isEmpty() ||
        presentedResultValue.roundId() != roundId) {
        return;
    }
    setChatOpen(false);
    resultPresentationActiveValue = false;
    presentedResultValue.clear();
    emit competitionChanged();
}

void
ArenaSession::handleDisconnected(ArenaTransport::Generation generation)
{
    if (!activeValue || generation != currentTransportGeneration) {
        return;
    }
    currentTransportGeneration = ArenaTransport::InvalidGeneration;
    protocolReady = false;
    handshakeKind = HandshakeKind::None;
    if (stateValue == State::InRoom) {
        beginReconnect();
        return;
    }
    if (stateValue == State::Reconnecting) {
        scheduleReconnect();
        return;
    }
    if (stateValue == State::ConnectingAuthenticated || getAdmissionPending()) {
        restoreAnonymousAfterAdmissionFailure(
          QStringLiteral("transport_remote_closed"),
          QStringLiteral("arena.error.remoteClosed"));
        return;
    }
    if (isAnonymousBrowsing()) {
        scheduleAnonymousBrowseRetry();
        return;
    }
    setAuthenticated(false);
    clearPendingAdmission();
    setError(QStringLiteral("transport_remote_closed"),
             QStringLiteral("arena.error.remoteClosed"));
    setState(State::Error);
}

void
ArenaSession::handleTransportError(ArenaTransport::Generation generation,
                                   ArenaTransport::Error error)
{
    if (!activeValue || generation != currentTransportGeneration) {
        return;
    }
    if (stateValue == State::InRoom) {
        beginReconnect();
        return;
    }
    if (stateValue == State::Reconnecting) {
        scheduleReconnect();
        return;
    }
    const auto [code, key] = transportFailureCode(error);
    if (stateValue == State::ConnectingAuthenticated || getAdmissionPending()) {
        restoreAnonymousAfterAdmissionFailure(code, key);
        return;
    }
    if (isAnonymousBrowsing()) {
        scheduleAnonymousBrowseRetry();
        return;
    }
    invalidateTransport();
    setAuthenticated(false);
    clearPendingAdmission();
    setError(code, key);
    setState(State::Error);
}

void
ArenaSession::beginReconnect()
{
    if (!activeValue || roomIdValue.isEmpty() || resumeToken.isEmpty()) {
        return;
    }
    ++lifecycleGenerationValue;
    setRoundLaunchCancellationStatusKey({});
    cancelReconnectTasks();
    currentTicketRequestId = 0;
    pendingTicket.clear();
    pendingCommands.clear();
    pendingChatCommandIds.clear();
    const auto preservePreparedRound =
      preparedRunner != nullptr && roundValue && loadRequestRound &&
      sameFrozenRound(*roundValue, *loadRequestRound);
    const auto preserveCompetitionScore =
      roundValue.has_value() && !expectedScoreGuid.isEmpty();
    clearRoundTransfers(false, preservePreparedRound, preserveCompetitionScore);
    clearPendingAdmission();
    invalidateTransport();
    setAuthenticated(false);
    setState(State::Reconnecting);
    nextBackoffMs = InitialBackoffMs;
    const auto now = schedulerValue->monotonicNowMs();
    reconnectDeadlineMs =
      now <= (std::numeric_limits<qint64>::max)() - ReconnectGraceMs
        ? now + ReconnectGraceMs
        : (std::numeric_limits<qint64>::max)();
    const auto lifecycle = lifecycleGenerationValue;
    graceTask = schedulerValue->scheduleOnce(
      reconnectDeadlineMs - now, this, [this, lifecycle] {
          if (activeValue && lifecycle == lifecycleGenerationValue &&
              stateValue == State::Reconnecting) {
              failResumeAtDeadline();
          }
      });
    startResumeAttempt();
}

void
ArenaSession::startResumeAttempt()
{
    if (!activeValue || stateValue != State::Reconnecting) {
        return;
    }
    const auto now = schedulerValue->monotonicNowMs();
    if (now >= reconnectDeadlineMs) {
        failResumeAtDeadline();
        return;
    }
    cancelTask(retryTask);
    cancelTask(attemptTimeoutTask);
    invalidateTransport();
    currentTicketRequestId = nextTicketRequestId++;
    const auto lifecycle = lifecycleGenerationValue;
    const auto timeout =
      (std::min)(AttemptTimeoutMs, reconnectDeadlineMs - now);
    attemptTimeoutTask =
      schedulerValue->scheduleOnce(timeout, this, [this, lifecycle] {
          if (activeValue && lifecycle == lifecycleGenerationValue &&
              stateValue == State::Reconnecting) {
              scheduleReconnect();
          }
      });
    identityProviderValue->requestTicket(currentTicketRequestId);
}

void
ArenaSession::scheduleReconnect()
{
    if (!activeValue || stateValue != State::Reconnecting) {
        return;
    }
    cancelTask(attemptTimeoutTask);
    currentTicketRequestId = 0;
    pendingTicket.clear();
    invalidateTransport();
    if (retryTask != ArenaScheduler::InvalidTaskId) {
        return;
    }
    const auto now = schedulerValue->monotonicNowMs();
    if (now >= reconnectDeadlineMs) {
        failResumeAtDeadline();
        return;
    }
    if (nextBackoffMs >= reconnectDeadlineMs - now) {
        return;
    }
    const auto delay = nextBackoffMs;
    nextBackoffMs = (std::min)(MaximumBackoffMs, nextBackoffMs * 2);
    const auto lifecycle = lifecycleGenerationValue;
    retryTask = schedulerValue->scheduleOnce(delay, this, [this, lifecycle] {
        retryTask = ArenaScheduler::InvalidTaskId;
        if (activeValue && lifecycle == lifecycleGenerationValue &&
            stateValue == State::Reconnecting) {
            startResumeAttempt();
        }
    });
}

auto
ArenaSession::resumeDeadlineReached() const -> bool
{
    return stateValue == State::Reconnecting && reconnectDeadlineMs > 0 &&
           schedulerValue->monotonicNowMs() >= reconnectDeadlineMs;
}

void
ArenaSession::failResumeAtDeadline()
{
    if (!activeValue) {
        return;
    }
    ++lifecycleGenerationValue;
    cancelReconnectTasks();
    currentTicketRequestId = 0;
    pendingTicket.clear();
    invalidateTransport();
    clearPendingAdmission();
    clearRoom();
    setAuthenticated(false);
    setError(QStringLiteral("resume_failed"),
             QStringLiteral("arena.error.resumeFailed"));
    openAnonymousBrowsing();
}

void
ArenaSession::cancelTask(ArenaScheduler::TaskId& taskId)
{
    if (taskId == ArenaScheduler::InvalidTaskId) {
        return;
    }
    const auto old = std::exchange(taskId, ArenaScheduler::InvalidTaskId);
    schedulerValue->cancel(old);
}

void
ArenaSession::cancelReconnectTasks()
{
    cancelTask(graceTask);
    cancelTask(attemptTimeoutTask);
    cancelTask(retryTask);
    reconnectDeadlineMs = 0;
}

void
ArenaSession::retry()
{
    if (!activeValue) {
        return;
    }
    if (stateValue == State::InRoom) {
        clearError();
        requestInventorySnapshot();
        if (availabilityValue.state() ==
            ArenaAvailabilityIndex::State::Syncing) {
            requestAvailabilityResync();
        }
        return;
    }
    if (stateValue == State::Reconnecting) {
        clearError();
        cancelTask(retryTask);
        startResumeAttempt();
        return;
    }
    if (stateValue == State::Error) {
        clearError();
        invalidateTransport();
        openAnonymousBrowsing();
    }
}

void
ArenaSession::bestEffortLeave()
{
    if (stateValue != State::InRoom || !protocolReady ||
        currentTransportGeneration == ArenaTransport::InvalidGeneration ||
        roomIdValue.isEmpty()) {
        return;
    }
    (void)sendMessage(RoomLeave{
      .requestId = nextRequestId(),
      .roomId = roomIdValue,
      .roomGeneration = roomGenerationValue,
      .connectionGeneration = connectionGenerationValue,
    });
}

void
ArenaSession::invalidateAsyncWork()
{
    ++lifecycleGenerationValue;
    cancelReconnectTasks();
    cancelAnonymousBrowseTasks();
    currentTicketRequestId = 0;
    pendingTicket.clear();
    pendingTicket.squeeze();
    pendingCommands.clear();
    pendingChatCommandIds.clear();
}

void
ArenaSession::cleanupForIdentityChange()
{
    if (!activeValue) {
        return;
    }
    const auto keepAnonymous = stateValue == State::Browsing &&
                               !authenticatedValue && roomIdValue.isEmpty() &&
                               protocolReady && directoryReadyValue;
    bestEffortLeave();
    invalidateAsyncWork();
    clearPendingAdmission();
    clearRoom();
    setAuthenticated(false);
    setLoginRequired(false);
    if (keepAnonymous) {
        clearError();
        return;
    }
    invalidateTransport();
    openAnonymousBrowsing();
}

void
ArenaSession::handleActiveProfileChanged()
{
    lastLoggedIn = identityProviderValue->loggedIn();
    chat.resetSelfMemberIds();
    cleanupForIdentityChange();
}

void
ArenaSession::handleLoginStateChanged()
{
    const auto loggedIn = identityProviderValue->loggedIn();
    const auto wasLoggedIn = std::exchange(lastLoggedIn, loggedIn);
    if (wasLoggedIn && !loggedIn) {
        chat.resetSelfMemberIds();
    }
    if (!activeValue) {
        return;
    }
    if (!wasLoggedIn && loggedIn && getAdmissionPending()) {
        beginAuthenticatedAdmission();
        return;
    }
    if (wasLoggedIn && !loggedIn) {
        cleanupForIdentityChange();
    }
}

void
ArenaSession::exitArena()
{
    if (!activeValue) {
        return;
    }
    bestEffortLeave();
    invalidateAsyncWork();
    clearPendingAdmission();
    invalidateTransport();
    clearRoom();
    rooms.clear();
    directoryRevision.reset();
    directoryResyncPending = false;
    legacyFallbackAvailable = false;
    legacyBrowseOnly = false;
    setDirectoryReady(false);
    setAuthenticated(false);
    setLoginRequired(false);
    clearError();
    setActive(false);
    setState(State::Disconnected);
}

void
ArenaSession::failProtocol(ProtocolFailureCode code)
{
    failProtocol(protocolCode(code), displayMessageKey(code));
}

void
ArenaSession::failProtocol(QString code, QString messageKey)
{
    cancelReconnectTasks();
    cancelAnonymousBrowseTasks();
    currentTicketRequestId = 0;
    pendingTicket.clear();
    clearPendingAdmission();
    invalidateTransport();
    clearRoom();
    setAuthenticated(false);
    setError(std::move(code), std::move(messageKey));
    setState(State::Error);
}

} // namespace arena
