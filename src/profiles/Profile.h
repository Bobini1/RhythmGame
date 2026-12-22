//
// Created by bobini on 27.09.23.
//

#ifndef RHYTHMGAME_PROFILE_H
#define RHYTHMGAME_PROFILE_H

#include "Vars.h"
#include "db/SqliteCppDb.h"
#include "input/InputTranslator.h"
#include "scores/ScoreDb.h"
#include "online/ScoreSyncOperation.h"
#include "scores/importers/ReplayImportOperation.h"

#include <QQmlPropertyMap>
#include "themes/ThemeFamily.h"

#include <QNetworkRequestFactory>
#include <QPointer>
#include <QByteArray>
#include <qt6keychain/keychain.h>
class QNetworkReply;
namespace charts {
class ChartData;
} // namespace charts
namespace library {
class SongAssetStore;
} // namespace library
namespace profiles {
class Profile;

class ArenaTicketOperation final : public QObject
{
    Q_OBJECT
  public:
    enum class Error
    {
        NotLoggedIn,
        Network,
        Rejected,
        MalformedResponse
    };
    Q_ENUM(Error)

    explicit ArenaTicketOperation(QObject* parent = nullptr);
    void cancel();

  signals:
    void succeeded(const QString& ticket);
    void failed(profiles::ArenaTicketOperation::Error error);

  private:
    friend class Profile;
    friend struct ArenaTicketOperationTestAccess;
    static constexpr qint64 MaxResponseBytes = 64LL * 1024;
    QPointer<QNetworkReply> reply;
    QByteArray responseBody;
    bool terminal{};

    void attachReply(QNetworkReply* networkReply);
    [[nodiscard]] auto consumeReplyData() -> bool;
    void releaseReply(bool abort);
    void succeed(QString ticket);
    void fail(Error error);
};

class TachiData
{
    Q_GADGET
    Q_PROPERTY(qint64 userId MEMBER userId CONSTANT)
    Q_PROPERTY(QString username MEMBER username CONSTANT)
    Q_PROPERTY(QString image MEMBER image CONSTANT)
  public:
    qint64 userId{};
    QString username;
    QString image;
    auto operator<=>(const TachiData&) const = default;
};
class OnlineUserData
{
    Q_GADGET
    Q_PROPERTY(qint64 userId MEMBER userId CONSTANT)
    Q_PROPERTY(QString username MEMBER username CONSTANT)
    Q_PROPERTY(QString image MEMBER image CONSTANT)
  public:
    qint64 userId{};
    QString username;
    QString image;
    auto operator<=>(const OnlineUserData&) const = default;
};

class Profile final : public QObject
{
    Q_OBJECT
  public:
    enum class LoginState
    {
        NotLoggedIn,
        LoggingIn,
        LoggedIn,
        LoginFailed
    };
    Q_ENUM(LoginState)
  private:
    Q_PROPERTY(QString path READ getPathQString CONSTANT FINAL)
    /** @brief The themes selected for this profile. */
    Q_PROPERTY(QQmlPropertyMap* themeConfig READ getThemeConfig NOTIFY
                 themeConfigChanged FINAL)
    /** @brief The persistent configuration variables of this profile. */
    Q_PROPERTY(profiles::Vars* vars READ getVars CONSTANT FINAL)
    /**
     * @brief The object used for querying the score database of the profile.
     */
    Q_PROPERTY(scores::ScoreDb* scoreDb READ getScoreDb CONSTANT FINAL)
    /** @brief The unique identifier of the profile. */
    Q_PROPERTY(QString guid READ getGuid CONSTANT FINAL)
    Q_PROPERTY(QVariant onlineUserData READ getOnlineUserData NOTIFY
                 onlineUserDataChanged FINAL)
    Q_PROPERTY(
      QVariant tachiData READ getTachiData NOTIFY tachiDataChanged FINAL)
    Q_PROPERTY(profiles::Profile::LoginState loginState READ getLoginState
                 NOTIFY loginStateChanged FINAL)
    Q_PROPERTY(profiles::Profile::LoginState tachiLoginState READ
                 getTachiLoginState NOTIFY tachiLoginStateChanged FINAL)
    Q_PROPERTY(
      scores::importers::ReplayImportOperation* replayImportOperation READ
        getReplayImportOperation NOTIFY replayImportOperationChanged FINAL)
    Q_PROPERTY(
      scores::importers::ReplayImportOperation* scoreImportOperation READ
        getScoreImportOperation NOTIFY scoreImportOperationChanged FINAL)
    db::SqliteCppDb db;
    db::SqliteCppDb readDb;
    std::filesystem::path dbPath;
    ConfigWriter configWriter;
    QQmlPropertyMap* themeConfig;
    Vars vars;
    void saveThemeConfig();
    scores::ScoreDb scoreDb{ &readDb };
    QString guid;
    QNetworkAccessManager* networkManager;
    QNetworkRequestFactory networkRequestFactory;
    QThreadPool threadPool;
    QThreadPool importPool;
    library::SongAssetStore* songAssetStore;

    scores::importers::ReplayImportOperation* currentImportOp{ nullptr };
    scores::importers::ReplayImportOperation* currentScoreImportOp{ nullptr };

    LoginState loginState{ LoginState::NotLoggedIn };
    LoginState tachiLoginState{ LoginState::NotLoggedIn };
    std::optional<OnlineUserData> userData;
    std::optional<TachiData> tachiData;
    friend struct ProfileTestAccess;
    quint64 sessionGeneration{};
    QSet<QNetworkReply*> accountReplies;
    void invalidateSession();
    void ownAccountReply(QNetworkReply* reply);
    void loadBearerToken();
    void fetchOnlineData();
    void setLoginState(LoginState state);
    void setTachiLoginState(LoginState state);
    void setOnlineUserData(const std::optional<OnlineUserData>& newUserData);
    void setTachiData(const std::optional<TachiData>& newTachiData);
    void fetchTachiData(int tachiId);
    struct Payload
    {
        QString guid;
        QJsonObject json;
    };

    auto buildUploadPayload(const QString& newGuid) -> std::optional<Payload>;
    void dispatchUpload(online::ScoreSyncOperation* op, const QString& newGuid);
    void dispatchDownload(online::ScoreSyncOperation* op,
                          const QString& newGuid);

  public:
    static auto keychainService() -> QString
    {
        return QStringLiteral("RhythmGame");
    }
    static auto credentialKey(const QString& guid) -> QString;
    /**
     * @brief Creates a profile object living in the given database.
     * @details If the profile doesn't exist, it will be created.
     * @param mainDbPath Path to the main song database file. Has to exist.
     * @param dbPath Path to the profile's database file. Doesn't have to exist.
     * @param themeFamilies The available theme families.
     * @param assetsPaths Paths to the avatar folders.
     * @param networkManager The network manager to use for online operations.
     * @param parent QObject parent.
     */
    explicit Profile(const std::filesystem::path& mainDbPath,
                     const std::filesystem::path& initialDbPath,
                     const QMap<QString, themes::ThemeFamily>& themeFamilies,
                     QList<QString> assetsPaths,
                     QNetworkAccessManager* initialNetworkManager,
                     library::SongAssetStore* initialSongAssetStore,
                     QObject* parent = nullptr);
    ~Profile() override;

    auto getPath() const -> std::filesystem::path;
    auto getPathQString() const -> QString;
    auto getDb() -> db::SqliteCppDb&;
    auto getScoreDb() -> scores::ScoreDb*;
    void reloadThemes(const QMap<QString, themes::ThemeFamily>& families);
    Q_SIGNAL void themeConfigChanged();
    auto getThemeConfig() const -> QQmlPropertyMap*;
    auto getVars() -> Vars*;
    auto getGuid() const -> QString;
    Q_INVOKABLE void login(const QString& email, const QString& password);
    Q_INVOKABLE void logout();
    auto getLoginState() const -> LoginState;
    auto getTachiLoginState() const -> LoginState;
    auto getOnlineUserData() const -> QVariant;
    [[nodiscard]] auto getOnlineUserDataValue() const
      -> std::optional<OnlineUserData>;
    auto getTachiData() const -> QVariant;
    [[nodiscard]] auto requestArenaTicket() -> ArenaTicketOperation*;
    /**
     * @brief Upload local scores to the server.
     * @details Compares local GUIDs to the server and uploads each missing
     * score individually. Returns a ScoreSyncOperation that reports progress
     * and per-score errors.
     */
    Q_INVOKABLE online::ScoreSyncOperation* uploadScores();
    /**
     * @brief Download scores from the server that are missing locally.
     * @details Compares server GUIDs to local storage and downloads each
     * missing score individually. Returns a ScoreSyncOperation that reports
     * progress and per-score errors.
     */
    Q_INVOKABLE online::ScoreSyncOperation* downloadScores();
    Q_INVOKABLE online::ScoreSyncOperation* importBokutachiScores();

    /**
     * @brief Start importing replay files from a folder.
     * @details Runs in the background. Progress is tracked via the
     * replayImportOperation property.
     */
    Q_INVOKABLE void importReplays(const QString& folderPath);
    auto getReplayImportOperation() const
      -> scores::importers::ReplayImportOperation*;

    /** Import best scores from an LR2 or beatoraja score database. */
    Q_INVOKABLE void importScores(const QString& databasePath);
    auto getScoreImportOperation() const
      -> scores::importers::ReplayImportOperation*;

    /**
     * @brief Create and publish a new import operation.
     * @details Must only be called on the main thread, before starting the
     * worker.
     */
    auto beginImportOp() -> scores::importers::ReplayImportOperation*;
    auto beginScoreImportOp() -> scores::importers::ReplayImportOperation*;

    auto submitScore(const scores::BmsScore& score,
                     const charts::ChartData& chartData) const
      -> QNetworkReply*;

  signals:
    void loginStateChanged();
    void tachiLoginStateChanged();
    void onlineUserDataChanged();
    void tachiDataChanged();
    void replayImportOperationChanged();
    void scoreImportOperationChanged();
};

} // namespace profiles

#endif // RHYTHMGAME_PROFILE_H
