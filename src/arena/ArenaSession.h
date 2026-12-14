#pragma once

#include "ArenaChatModel.h"
#include "ArenaAvailabilityIndex.h"
#include "ArenaGameplaySource.h"
#include "ArenaIdentityProvider.h"
#include "ArenaInventorySource.h"
#include "ArenaMemberListModel.h"
#include "ArenaOpponentTarget.h"
#include "ArenaProtocol.h"
#include "ArenaResultModel.h"
#include "ArenaRoomListModel.h"
#include "ArenaRoundLoader.h"
#include "ArenaScheduler.h"
#include "ArenaStandingsModel.h"
#include "ArenaTransport.h"
#include "ArenaTypes.h"
#include "gameplay/ChartRunner.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>
#include <QVector>
#include <QtTypes>

#include <optional>
#include <variant>

namespace arena {

class ArenaSession final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(
      arena::ArenaSession::State state READ getState NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool active READ getActive NOTIFY activeChanged FINAL)
    Q_PROPERTY(bool authenticated READ getAuthenticated NOTIFY
                 authenticatedChanged FINAL)
    Q_PROPERTY(bool loginRequired READ getLoginRequired NOTIFY
                 loginRequiredChanged FINAL)
    Q_PROPERTY(bool directoryReady READ getDirectoryReady NOTIFY
                 directoryReadyChanged FINAL)
    Q_PROPERTY(bool admissionPending READ getAdmissionPending NOTIFY
                 admissionPendingChanged FINAL)
    Q_PROPERTY(QString errorCode READ getErrorCode NOTIFY errorChanged FINAL)
    Q_PROPERTY(
      QString errorMessageKey READ getErrorMessageKey NOTIFY errorChanged FINAL)
    Q_PROPERTY(QString roundLaunchCancellationStatusKey READ
                 getRoundLaunchCancellationStatusKey NOTIFY
                   roundLaunchCancellationStatusKeyChanged FINAL)

    Q_PROPERTY(QString roomId READ getRoomId NOTIFY roomChanged FINAL)
    Q_PROPERTY(int roomCapacity READ roomCapacity NOTIFY roomChanged FINAL)
    Q_PROPERTY(QString roomName READ getRoomName NOTIFY roomChanged FINAL)
    Q_PROPERTY(
      qint64 roomGeneration READ getRoomGeneration NOTIFY roomChanged FINAL)
    Q_PROPERTY(
      QString selfMemberId READ getSelfMemberId NOTIFY roomChanged FINAL)
    Q_PROPERTY(
      QString ownerMemberId READ getOwnerMemberId NOTIFY ownerChanged FINAL)
    Q_PROPERTY(bool isOwner READ getIsOwner NOTIFY ownerChanged FINAL)
    Q_PROPERTY(bool roundsAvailable READ getRoundsAvailable NOTIFY
                 capabilitiesChanged FINAL)
    Q_PROPERTY(bool competitionAvailable READ competitionAvailable NOTIFY
                 capabilitiesChanged FINAL)
    Q_PROPERTY(bool availabilitySyncing READ getAvailabilitySyncing NOTIFY
                 availabilityChanged FINAL)
    Q_PROPERTY(arena::ArenaAvailabilityIndex* availability READ getAvailability
                 CONSTANT FINAL)
    Q_PROPERTY(bool canSelect READ getCanSelect NOTIFY selectionChanged FINAL)
    Q_PROPERTY(bool canReady READ getCanReady NOTIFY readyChanged FINAL)
    Q_PROPERTY(bool ready READ getReady NOTIFY readyChanged FINAL)
    Q_PROPERTY(
      QString selectedTitle READ getSelectedTitle NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QString selectedSubtitle READ getSelectedSubtitle NOTIFY
                 selectionChanged FINAL)
    Q_PROPERTY(
      QString selectedMd5 READ getSelectedMd5 NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QString selectedByMemberId READ getSelectedByMemberId NOTIFY
                 selectionChanged FINAL)
    Q_PROPERTY(QString selectedByDisplayName READ getSelectedByDisplayName
                 NOTIFY selectedByDisplayNameChanged FINAL)
    Q_PROPERTY(qint64 selectionRevision READ getSelectionRevision NOTIFY
                 selectionChanged FINAL)
    Q_PROPERTY(
      QString currentRoundId READ getCurrentRoundId NOTIFY roundChanged FINAL)

    Q_PROPERTY(arena::ArenaRoomListModel* rooms READ getRooms CONSTANT FINAL)
    Q_PROPERTY(
      arena::ArenaMemberListModel* members READ getMembers CONSTANT FINAL)
    Q_PROPERTY(arena::ArenaChatModel* chat READ getChat CONSTANT FINAL)
    Q_PROPERTY(arena::ArenaStandingsModel* liveStandings READ liveStandings
                 CONSTANT FINAL)
    Q_PROPERTY(
      arena::ArenaResultModel* lastResult READ lastResult CONSTANT FINAL)
    Q_PROPERTY(arena::ArenaResultModel* presentedResult READ presentedResult
                 CONSTANT FINAL)
    Q_PROPERTY(arena::ArenaOpponentTarget* opponentTarget READ opponentTarget
                 CONSTANT FINAL)
    Q_PROPERTY(gameplay::ChartRunner* arenaRunner READ arenaRunner NOTIFY
                 competitionChanged FINAL)
    Q_PROPERTY(bool arenaGameplayActive READ arenaGameplayActive NOTIFY
                 competitionChanged FINAL)
    Q_PROPERTY(bool resultPresentationActive READ resultPresentationActive
                 NOTIFY competitionChanged FINAL)
    Q_PROPERTY(bool chatOpen READ chatOpen WRITE setChatOpen NOTIFY
                 chatOpenChanged FINAL)
    Q_PROPERTY(
      int unreadChatCount READ unreadChatCount NOTIFY chatActivityChanged FINAL)
    Q_PROPERTY(QString latestUnreadChatDisplayName READ
                 latestUnreadChatDisplayName NOTIFY chatActivityChanged FINAL)
    Q_PROPERTY(QString latestUnreadChatText READ latestUnreadChatText NOTIFY
                 chatActivityChanged FINAL)
    Q_PROPERTY(QString arenaOptionsSummary READ arenaOptionsSummary NOTIFY
                 competitionChanged FINAL)

  public:
    enum class State
    {
        Disconnected,
        Browsing,
        ConnectingAuthenticated,
        InRoom,
        Reconnecting,
        Error,
    };
    Q_ENUM(State)

    explicit ArenaSession(ArenaTransport* transport,
                          ArenaIdentityProvider* identityProvider,
                          ArenaScheduler* scheduler,
                          QUrl endpoint,
                          QString clientVersion,
                          ArenaInventorySource* inventorySource = nullptr,
                          ArenaRoundLoader* roundLoader = nullptr,
                          ArenaGameplaySource* gameplaySource = nullptr,
                          QObject* parent = nullptr);
    ~ArenaSession() override;

    [[nodiscard]] auto getState() const -> State;
    [[nodiscard]] auto getActive() const -> bool;
    [[nodiscard]] auto getAuthenticated() const -> bool;
    [[nodiscard]] auto getLoginRequired() const -> bool;
    [[nodiscard]] auto getDirectoryReady() const -> bool;
    [[nodiscard]] auto getAdmissionPending() const -> bool;
    [[nodiscard]] auto getErrorCode() const -> QString;
    [[nodiscard]] auto getErrorMessageKey() const -> QString;
    [[nodiscard]] auto getRoundLaunchCancellationStatusKey() const -> QString;

    [[nodiscard]] auto getRoomId() const -> QString;
    [[nodiscard]] auto roomCapacity() const -> int { return roomCapacityValue; }
    [[nodiscard]] auto getRoomName() const -> QString;
    [[nodiscard]] auto getRoomGeneration() const -> qint64;
    [[nodiscard]] auto getSelfMemberId() const -> QString;
    [[nodiscard]] auto getOwnerMemberId() const -> QString;
    [[nodiscard]] auto getIsOwner() const -> bool;
    [[nodiscard]] auto getRoundsAvailable() const -> bool;
    [[nodiscard]] auto competitionAvailable() const -> bool;
    [[nodiscard]] auto getAvailabilitySyncing() const -> bool;
    [[nodiscard]] auto getAvailability() -> ArenaAvailabilityIndex*;
    [[nodiscard]] auto getRoomPhase() const -> RoomPhase;
    [[nodiscard]] auto getCanSelect() const -> bool;
    [[nodiscard]] auto getCanReady() const -> bool;
    [[nodiscard]] auto getReady() const -> bool;
    [[nodiscard]] auto getSelectedTitle() const -> QString;
    [[nodiscard]] auto getSelectedSubtitle() const -> QString;
    [[nodiscard]] auto getSelectedMd5() const -> QString;
    [[nodiscard]] auto getSelectedByMemberId() const -> QString;
    [[nodiscard]] auto getSelectedByDisplayName() const -> QString;
    [[nodiscard]] auto getSelectionRevision() const -> qint64;
    [[nodiscard]] auto getCurrentRoundId() const -> QString;

    [[nodiscard]] auto getRooms() -> ArenaRoomListModel*;
    [[nodiscard]] auto getMembers() -> ArenaMemberListModel*;
    [[nodiscard]] auto getChat() -> ArenaChatModel*;
    [[nodiscard]] auto liveStandings() -> ArenaStandingsModel*;
    [[nodiscard]] auto lastResult() -> ArenaResultModel*;
    [[nodiscard]] auto presentedResult() -> ArenaResultModel*;
    [[nodiscard]] auto opponentTarget() -> ArenaOpponentTarget*;
    [[nodiscard]] auto arenaRunner() const -> gameplay::ChartRunner*;
    [[nodiscard]] auto arenaGameplayActive() const -> bool;
    [[nodiscard]] auto resultPresentationActive() const -> bool;
    [[nodiscard]] auto chatOpen() const -> bool;
    [[nodiscard]] auto unreadChatCount() const -> int;
    [[nodiscard]] auto latestUnreadChatDisplayName() const -> QString;
    [[nodiscard]] auto latestUnreadChatText() const -> QString;
    [[nodiscard]] auto arenaOptionsSummary() const -> QString;

    Q_INVOKABLE void connectForBrowsing();
    Q_INVOKABLE void exitArena();
    Q_INVOKABLE void createRoom(const QString& name, const QString& password);
    Q_INVOKABLE void cancelAdmissionAwaitingLogin();
    Q_INVOKABLE void joinInvitedRoom(const QString& roomId);
    Q_INVOKABLE void joinRoom(const QString& roomId, const QString& password);
    Q_INVOKABLE void leaveRoom();
    Q_INVOKABLE void kickMember(const QString& memberId);
    Q_INVOKABLE void sendChat(const QString& text);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void selectChart(charts::ChartData* chart);
    Q_INVOKABLE void setReady(bool ready);
    Q_INVOKABLE bool submitLocalResult(scores::BmsScore* score);
    Q_INVOKABLE void releasePreparedGameplay(gameplay::ChartRunner* runner);
    Q_INVOKABLE void abandonCurrentRound();
    Q_INVOKABLE void setChatOpen(bool open);
    Q_INVOKABLE void toggleChat();
    Q_INVOKABLE void endResultPresentation(const QString& roundId);

  signals:
    void stateChanged();
    void activeChanged();
    void authenticatedChanged();
    void loginRequiredChanged();
    void directoryReadyChanged();
    void admissionPendingChanged();
    void errorChanged();
    void roundLaunchCancellationStatusKeyChanged();
    void roomChanged();
    void invitePasswordRequired(const QString& roomId, const QString& roomName);
    void ownerChanged();
    void capabilitiesChanged();
    void availabilityChanged();
    void selectionChanged();
    void selectedByDisplayNameChanged();
    void readyChanged();
    void roundChanged();
    void preparedGameplayChanged(gameplay::ChartRunner* runner);
    void roundRunnerStarted(const QString& roundId,
                            gameplay::ChartRunner* runner);
    void roundLaunchCancelled();
    void competitionChanged();
    void chatOpenChanged();
    void chatActivityChanged();

  private:
    enum class HandshakeKind
    {
        None,
        AnonymousBrowse,
        AuthenticatedAdmission,
        Resume
    };
    enum class PendingCommandKind
    {
        Admission,
        Leave,
        Kick,
        Chat,
        InventoryBegin,
        InventoryCommit,
        AvailabilityApplied,
        AvailabilityResync,
        Selection,
        Ready,
        ProbeResult,
        LoadResult,
    };

    struct PendingCreate
    {
        QString name;
        std::optional<QString> password{ std::nullopt };
    };
    struct PendingJoin
    {
        QString roomId;
        std::optional<QString> password{ std::nullopt };
    };
    using PendingAdmission =
      std::variant<std::monostate, PendingCreate, PendingJoin>;

    struct PendingCommand
    {
        PendingCommandKind kind;
        quint64 lifecycleGeneration{};
        QString relatedMemberId{};
    };

    static constexpr qint64 ReconnectGraceMs = 60'000;
    static constexpr qint64 AttemptTimeoutMs = 10'000;
    static constexpr qint64 InitialBackoffMs = 500;
    static constexpr qint64 MaximumBackoffMs = 8'000;

    ArenaTransport* transportValue;
    ArenaIdentityProvider* identityProviderValue;
    ArenaScheduler* schedulerValue;
    ArenaInventorySource* inventorySourceValue;
    ArenaRoundLoader* roundLoaderValue;
    ArenaGameplaySource* gameplaySourceValue;
    QUrl endpointValue;
    QString clientVersionValue;

    ArenaRoomListModel rooms;
    ArenaMemberListModel currentMembers;
    ArenaChatModel chat;
    ArenaAvailabilityIndex availabilityValue;
    ArenaStandingsModel currentLiveStandings;
    ArenaResultModel lastResultValue;
    ArenaResultModel presentedResultValue;
    ArenaOpponentTarget opponentTargetValue;

    State stateValue{ State::Disconnected };
    [[nodiscard]] auto canParticipateInSelection() const -> bool;
    bool activeValue{};
    bool authenticatedValue{};
    bool loginRequiredValue{};
    bool directoryReadyValue{};
    bool roundsAvailableValue{};
    bool competitionAvailableValue{};
    QString errorCode;
    QString errorMessageKeyValue;
    QString roundLaunchCancellationStatusKeyValue;

    QString roomIdValue;
    QString roomNameValue;
    int roomCapacityValue{};
    qint64 roomGenerationValue{};
    qint64 connectionGenerationValue{};
    QString selfMemberIdValue;
    std::optional<QString> ownerMemberIdValue{ std::nullopt };
    QString resumeToken;
    RoomPhase roomPhase{ RoomPhase::Selecting };
    std::optional<SelectionSnapshot> selectionValue;
    QString selectedByMemberIdValue;
    qint64 selectionRevisionValue{};
    qint64 roomAvailabilityRevision{};
    std::optional<FrozenRound> roundValue;
    bool selfReady{};
    InventoryState selfInventoryState{ InventoryState::Missing };
    qint64 selfInventoryRevision{};
    qint64 selfAvailabilityAppliedRevision{};

    PendingAdmission pendingAdmission{};
    QString pendingAdmissionRequestId;
    QHash<QString, PendingCommand> pendingCommands;
    QVector<QString> pendingChatCommandIds;
    std::optional<qint64> directoryRevision{ std::nullopt };
    bool directoryResyncPending{};
    bool legacyFallbackAvailable{};
    bool legacyBrowseOnly{};

    HandshakeKind handshakeKind{ HandshakeKind::None };
    bool protocolReady{};
    quint64 lifecycleGenerationValue{ 1 };
    ArenaTransport::Generation currentTransportGeneration{};
    ArenaTransport::Generation nextTransportGeneration{ 1 };
    quint64 nextRequestIdValue{ 1 };
    quint64 nextTicketRequestId{ 1 };
    quint64 currentTicketRequestId{};
    QString pendingTicket;
    bool lastLoggedIn{};

    ArenaScheduler::TaskId graceTask{};
    ArenaScheduler::TaskId attemptTimeoutTask{};
    ArenaScheduler::TaskId retryTask{};
    qint64 reconnectDeadlineMs{};
    qint64 nextBackoffMs{ InitialBackoffMs };
    ArenaScheduler::TaskId browseAttemptTimeoutTask{};
    ArenaScheduler::TaskId browseRetryTask{};
    qint64 nextBrowseBackoffMs{ InitialBackoffMs };

    struct PendingInventoryUpload
    {
        ArenaInventorySnapshot snapshot;
        QString beginRequestId;
        QString commitRequestId{};
        QString uploadId{};
        QString digest{};
    };

    struct PendingAvailabilityTransfer
    {
        AvailabilityTransferBegin declaration;
        QByteArray transferId;
        QByteArray reset{};
        QByteArray added{};
        QByteArray removed{};
        quint32 resetChunks{};
        quint32 addedChunks{};
        quint32 removedChunks{};
    };

    quint64 nextInventorySourceRequestId{ 1 };
    quint64 inventorySourceRequestId{};
    qint64 inventorySourceRequestGeneration{};
    qint64 lastPublishedLibraryGeneration{};
    qint64 uncertainCommittedGeneration{};
    qint64 uncertainBaseInventoryRevision{};
    QString availabilityResyncRequestId;
    QString availabilityAppliedRequestId;
    QString readyRequestId;
    std::optional<bool> requestedReady;
    QString selectionRequestId;
    std::optional<SelectionSnapshot> requestedSelection;
    std::optional<SelectionSnapshot> queuedSelection;

    enum class RoundLoaderOperation
    {
        None,
        Probe,
        Load,
    };
    quint64 nextRoundLoaderRequestId{ 1 };
    quint64 roundLoaderRequestId{};
    RoundLoaderOperation roundLoaderOperation{ RoundLoaderOperation::None };
    std::optional<RoundProbeRequested> probeRequest;
    std::optional<FrozenRound> loadRequestRound;
    QPointer<gameplay::ChartRunner> preparedRunner;
    QMetaObject::Connection preparedStartConnection;
    QPointer<gameplay::ChartRunner> retainedGameplayRunner;
    quint64 retainedGameplayLoadRequestId{};
    bool preparedGameplayExposed{};
    bool roundRunnerStartedEmitted{};
    ArenaScheduler::TaskId roundStartTask{};
    QString probeResultRequestId;
    QString loadResultRequestId;
    std::optional<PendingInventoryUpload> pendingInventoryUpload;
    std::optional<PendingAvailabilityTransfer> pendingAvailabilityTransfer;

    struct PendingTerminal
    {
        std::variant<RoundResultSubmit, RoundAbandon> message;
    };

    QHash<QString, PublicIdentity> competitionIdentities;
    QPointer<gameplay::ChartRunner> arenaRunnerValue;
    QMetaObject::Connection arenaRunnerStatusConnection;
    bool gameplaySourceAttached{};
    bool arenaGameplayActiveValue{};
    bool resultPresentationActiveValue{};
    bool chatOpenValue{};
    int unreadChatCountValue{};
    QString latestUnreadChatDisplayNameValue;
    QString latestUnreadChatTextValue;
    bool localRoundAbandoned{};
    bool localTerminalSubmitted{};
    QString arenaOptionsSummaryValue;
    QString expectedScoreGuid;
    ArenaScheduler::TaskId telemetryTask{};
    qint64 nextTelemetryDueMs{};
    quint32 nextTelemetrySequence{ 1 };
    std::optional<RoundTelemetry> pendingTelemetry;
    std::optional<PendingTerminal> pendingTerminal;

    void setState(State state);
    void setActive(bool active);
    void setAuthenticated(bool authenticated);
    void setLoginRequired(bool required);
    void setDirectoryReady(bool ready);
    void setRoundsAvailable(bool available);
    void setCompetitionAvailable(bool available);
    void clearError();
    void setError(QString code, QString messageKey);
    void setRoundLaunchCancellationStatusKey(QString statusKey);
    void setPendingAdmission(PendingAdmission admission);
    void clearPendingAdmission();
    void restoreAnonymousAfterAdmissionFailure(QString code,
                                               QString messageKey);

    void startTransport(HandshakeKind kind);
    void invalidateTransport();
    void openAnonymousBrowsing();
    void startAnonymousBrowseAttempt();
    void scheduleAnonymousBrowseRetry();
    void cancelAnonymousBrowseTasks();
    [[nodiscard]] auto isAnonymousBrowsing() const -> bool;
    [[nodiscard]] auto sendMessage(const ClientMessage& message) -> bool;
    void sendDirectorySubscribe();
    [[nodiscard]] auto nextRequestId() -> QString;

    void handleConnected(ArenaTransport::Generation generation);
    void handleDisconnected(ArenaTransport::Generation generation);
    void handleTransportError(ArenaTransport::Generation generation,
                              ArenaTransport::Error error);
    void handleText(ArenaTransport::Generation generation, const QString& text);
    void handleBinary(ArenaTransport::Generation generation,
                      const QByteArray& bytes);
    void handleServerMessage(const ServerMessage& message);
    void handleServerHello(const ServerHello& hello);
    void handleDirectorySnapshot(const DirectorySnapshot& snapshot);
    void handleDirectoryDelta(const RoomDirectoryUpdated& delta);
    void handleCommandError(const CommandError& error);

    void beginAuthenticatedAdmission();
    void requestTicket();
    void handleTicketReady(quint64 requestId, const QString& ticket);
    void handleTicketFailure(quint64 requestId,
                             ArenaIdentityProvider::TicketFailure failure);
    void sendPendingAdmission();

    void applyRoomSnapshot(const RoomSnapshot& snapshot);
    void clearRoom();
    [[nodiscard]] auto acceptsRoomEvent(QStringView roomId, qint64 generation)
      -> bool;
    void returnToAuthenticatedBrowser();

    void beginReconnect();
    void startResumeAttempt();
    void scheduleReconnect();
    [[nodiscard]] auto resumeDeadlineReached() const -> bool;
    void failResumeAtDeadline();
    void cancelReconnectTasks();
    void cancelTask(ArenaScheduler::TaskId& taskId);

    void handleActiveProfileChanged();
    void handleLoginStateChanged();
    void cleanupForIdentityChange();
    void bestEffortLeave();
    void invalidateAsyncWork();
    void requestInventorySnapshot();
    void cancelInventorySnapshot();
    void handleInventoryGenerationChanged(qint64 generation);
    void handleInventorySnapshotReady(quint64 requestId,
                                      ArenaInventorySnapshot snapshot);
    void handleInventorySnapshotFailed(quint64 requestId,
                                       ArenaInventoryFailure failure);
    void handleInventoryUploadReady(const InventoryUploadReady& ready);
    void handleInventoryCommitted(const InventoryCommitted& committed);
    void handleAvailabilityTransferBegin(
      const AvailabilityTransferBegin& begin);
    void handleAvailabilityTransferCommit(
      const AvailabilityTransferCommit& commit);
    void applySelfMember(const Member& member);
    void applySelection(std::optional<SelectionSnapshot> selection,
                        qint64 selectionRevision,
                        qint64 availabilityRevision,
                        const std::optional<QString>& selectedByMemberId);
    void sendSelection(SelectionSnapshot selection);
    void requestAvailabilityResync();
    void clearRoundTransfers(bool abandonSeat = true,
                             bool preservePreparedRound = false,
                             bool preserveCompetitionScore = false);
    void cancelRoundLoader();
    void handleProbeRequested(const RoundProbeRequested& requested);
    void handleLoadRequested(const RoundLoadRequested& requested);
    void handleProbeFinished(quint64 requestId, const ArenaProbeResult& result);
    void handleLoadFinished(quint64 requestId, gameplay::ChartRunner* runner);
    void reportPreparedRound();
    void handleLoadFailed(quint64 requestId, ArenaLoadFailure failure);
    void handleRoundStartScheduled(const RoundStartScheduled& scheduled);
    void cancelPreparedRound(bool notify, bool preserveScoreGuid = false);
    void retainPreparedGameplayUntilReleased();
    void cacheCompetitionIdentities(const FrozenRound& round);
    void beginCompetitionRound(const FrozenRound& round);
    void clearCompetitionState(bool clearLastResult = true);
    void clearChatActivity();
    void clearActiveCompetitionRound(bool preservePresentedResult = false);
    [[nodiscard]] auto attachGameplaySource(gameplay::ChartRunner* runner)
      -> bool;
    void detachGameplaySource(bool preserveScoreGuid = false);
    void handleArenaRunnerStatusChanged();
    void startTelemetrySampling();
    void scheduleTelemetryTick();
    void stopTelemetrySampling();
    void sampleTelemetry();
    void sendOrQueueTelemetry(TelemetrySnapshot telemetry);
    void flushCompetitionMessages();
    void sendTerminal(std::variant<RoundResultSubmit, RoundAbandon> message);
    void sendAbandon(DnfReason reason);
    void showPendingResult(bool localDnf);
    void handleStandings(const LiveStandingsSnapshot& snapshot);
    void handleTerminalAccepted(const RoundTerminalAccepted& accepted);
    void handleRoundFinalized(const RoundFinalized& finalized);
    [[nodiscard]] auto currentCompetitionRound(
      QStringView roundId,
      QStringView launchAttemptId) const -> bool;
    void failProtocol(ProtocolFailureCode code);
    void failProtocol(QString code, QString messageKey);
};

} // namespace arena
