//
// Created by bobini on 27.09.23.
//

#include "Profile.h"

#include "themes/ScanThemes.h"
#include "SerializeConfig.h"
#include "arena/ArenaTypes.h"
#include "charts/ChartData.h"
#include "support/Compress.h"
#include "support/CreateQmlPropertyMap.h"
#include "support/NullVariant.h"
#include "support/PathToQString.h"
#include "input/GamepadManager.h"
#include "support/PathToUtfString.h"
#include "online/ScoreSyncOperation.h"
#include "scores/importers/BeatorajaReplayImporter.h"
#include "scores/importers/ImportedScoreImporter.h"
#include <qt6keychain/keychain.h>

#include <QNetworkCookie>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <spdlog/spdlog.h>
#include "scores/BmsResult.h"
#include "scores/BmsReplayData.h"
#include "scores/BmsGaugeHistory.h"
#include "scores/BmsScore.h"
#include <QJsonArray>
#include <qnetworkcookiejar.h>

#include <array>

namespace profiles {

namespace {
constexpr auto replayDataMigrationVersion = std::tuple{ 1U, 3U, 1U };
constexpr auto tableListUrlMigrationVersion = std::tuple{ 1U, 4U, 0U };

auto
createDb(const std::filesystem::path& dbPath) -> db::SqliteCppDb
{
    create_directories(dbPath.parent_path());
    return db::SqliteCppDb(dbPath,
                           std::chrono::milliseconds{ 0 },
                           db::SqliteCppDb::Durability::Full);
}

auto
createConfig(const QMap<QString, themes::ThemeFamily>& availableThemes,
             const std::optional<std::filesystem::path>& themeConfig,
             const QQmlPropertyMap* previous = nullptr)
  -> std::unique_ptr<QQmlPropertyMap>
{
    auto config =
      std::unique_ptr<QQmlPropertyMap>(support::createQmlPropertyMap());
    themes::fillWithDefaults(*config, availableThemes);
    // A rescan can overlap a partial editor save. Retain the current
    // selections that still exist, then restore valid choices from disk.
    if (previous != nullptr) {
        for (const auto& screen : config->keys()) {
            const auto name = previous->value(screen).toString();
            const auto family = availableThemes.constFind(name);
            if (family != availableThemes.cend() &&
                family->getScreens().contains(screen)) {
                config->insert(screen, name);
            }
        }
    }
    if (themeConfig) {
        readConfig(*themeConfig, *config, availableThemes);
    }
    config->freeze();
    return config;
}

// Fetches all local score GUIDs from the DB on a background thread,
// then calls onResult on the main thread.
void
fetchLocalGuids(db::SqliteCppDb& db,
                QThreadPool& threadPool,
                QObject* context,
                const std::function<void(QSet<QString>)>& onResult,
                const std::function<void(QString)>& onError)
{
    threadPool.start([&db, context, onResult, onError]() mutable {
        try {
            auto stmt = db.createStatement(
              "SELECT score.guid FROM score "
              "JOIN replay_data ON score.guid = replay_data.score_guid "
              "JOIN gauge_history ON score.guid = gauge_history.score_guid "
              "WHERE score.source = 0");
            auto rows = stmt.executeAndGetAll<std::string>();
            QSet<QString> localGuids;
            for (const auto& r : rows) {
                localGuids.insert(QString::fromStdString(r));
            }

            QMetaObject::invokeMethod(
              context,
              [onResult, localGuids]() mutable {
                  onResult(std::move(localGuids));
              },
              Qt::QueuedConnection);
        } catch (const std::exception& e) {
            QMetaObject::invokeMethod(
              context,
              [onError, msg = std::string(e.what())]() mutable {
                  onError(QString::fromStdString(msg));
              },
              Qt::QueuedConnection);
        }
    });
}

// Fetches server-side GUIDs for a given userId,
// then calls onResult on the main thread.
void
fetchServerGuids(QNetworkAccessManager* networkManager,
                 QNetworkRequestFactory& factory,
                 int userId,
                 online::ScoreSyncOperation* op,
                 const std::function<void(QSet<QString>)>& onResult,
                 const std::function<void(QString)>& onError)
{
    auto request = factory.createRequest(
      QStringLiteral("scores?fields=guid&user=%1").arg(userId));
    request.setTransferTimeout(30000);
    auto* reply = networkManager->get(request);
    op->ownReply(reply);

    QObject::connect(
      reply,
      &QNetworkReply::finished,
      op,
      [reply, op, onResult, onError]() mutable {
          reply->deleteLater();
          if (op->isFinished()) {
              return;
          }
          if (reply->error() != QNetworkReply::NoError) {
              onError(reply->errorString());
              return;
          }
          auto doc = QJsonDocument::fromJson(reply->readAll());
          if (!doc.isArray()) {
              onError(QStringLiteral("Unexpected server response"));
              return;
          }
          QSet<QString> guids;
          for (const auto& v : doc.array()) {
              if (v.isObject() && v.toObject().contains("guid")) {
                  guids.insert(v.toObject()["guid"].toString());
              } else {
                  spdlog::warn("Skipping invalid score guid entry");
              }
          }
          onResult(std::move(guids));
      });
}
} // namespace

ArenaTicketOperation::ArenaTicketOperation(QObject* parent)
  : QObject(parent)
{
}

void
ArenaTicketOperation::cancel()
{
    if (terminal) {
        return;
    }
    terminal = true;
    releaseReply(true);
    responseBody.clear();
    responseBody.squeeze();
    deleteLater();
}

void
ArenaTicketOperation::attachReply(QNetworkReply* networkReply)
{
    if (networkReply == nullptr) {
        fail(Error::Network);
        return;
    }
    if (terminal) {
        networkReply->abort();
        networkReply->deleteLater();
        return;
    }
    networkReply->setParent(this);
    networkReply->setReadBufferSize(MaxResponseBytes + 1);
    reply = networkReply;
    connect(
      networkReply, &QNetworkReply::readyRead, this, [this, networkReply] {
          if (!terminal && reply == networkReply) {
              (void)consumeReplyData();
          }
      });
    connect(networkReply, &QNetworkReply::finished, this, [this, networkReply] {
        if (terminal || reply != networkReply) {
            return;
        }
        if (!consumeReplyData()) {
            return;
        }
        const auto redirect =
          networkReply->attribute(QNetworkRequest::RedirectionTargetAttribute);
        const auto status =
          networkReply->attribute(QNetworkRequest::HttpStatusCodeAttribute)
            .toInt();
        if (redirect.isValid() || status == 401 || status == 403) {
            fail(Error::Rejected);
            return;
        }
        if (networkReply->error() != QNetworkReply::NoError || status < 200 ||
            status >= 300) {
            fail(Error::Network);
            return;
        }
        QJsonParseError parseError;
        const auto document =
          QJsonDocument::fromJson(responseBody, &parseError);
        if (parseError.error != QJsonParseError::NoError ||
            !document.isObject()) {
            fail(Error::MalformedResponse);
            return;
        }
        const auto object = document.object();
        const auto tokenValue = object.value(QStringLiteral("token"));
        if (object.size() != 1 || !tokenValue.isString()) {
            fail(Error::MalformedResponse);
            return;
        }
        auto ticket = tokenValue.toString();
        if (ticket.isEmpty() || ticket.size() > arena::MaxTicketCharacters) {
            fail(Error::MalformedResponse);
            return;
        }
        succeed(std::move(ticket));
    });
}

auto
ArenaTicketOperation::consumeReplyData() -> bool
{
    auto* networkReply = reply.data();
    if (terminal || networkReply == nullptr) {
        return false;
    }
    const auto remaining =
      MaxResponseBytes + 1 - static_cast<qint64>(responseBody.size());
    if (remaining <= 0) {
        fail(Error::MalformedResponse);
        return false;
    }
    responseBody.append(networkReply->read(remaining));
    if (terminal || reply != networkReply) {
        return false;
    }
    if (responseBody.size() > MaxResponseBytes ||
        networkReply->bytesAvailable() > 0) {
        fail(Error::MalformedResponse);
        return false;
    }
    return true;
}

void
ArenaTicketOperation::releaseReply(bool abort)
{
    const QPointer<QNetworkReply> networkReply = reply;
    reply.clear();
    if (!networkReply) {
        return;
    }
    disconnect(networkReply, nullptr, this, nullptr);
    if (abort && !networkReply->isFinished()) {
        networkReply->abort();
    }
    networkReply->deleteLater();
}

void
ArenaTicketOperation::succeed(QString ticket)
{
    if (terminal) {
        return;
    }
    terminal = true;
    releaseReply(false);
    emit succeeded(ticket);
    ticket.clear();
    ticket.squeeze();
    responseBody.clear();
    responseBody.squeeze();
    deleteLater();
}

void
ArenaTicketOperation::fail(Error error)
{
    if (terminal) {
        return;
    }
    terminal = true;
    releaseReply(true);
    responseBody.clear();
    responseBody.squeeze();
    emit failed(error);
    deleteLater();
}

void
Profile::loadBearerToken()
{
    const auto generation = sessionGeneration;
    auto* job = new QKeychain::ReadPasswordJob(keychainService(), this);
    job->setKey(credentialKey(guid));
    connect(job, &QKeychain::Job::finished, this, [this, job, generation]() {
        job->deleteLater();
        if (generation != sessionGeneration || job->error()) {
            return;
        }
        const auto token = job->binaryData();
        if (!token.isEmpty()) {
            networkRequestFactory.setBearerToken(token);
            fetchOnlineData();
        }
    });
    job->start();
}
void
Profile::fetchOnlineData()
{
    const auto generation = sessionGeneration;
    setLoginState(LoginState::LoggingIn);
    const auto request = networkRequestFactory.createRequest("users/me");
    auto* reply = networkManager->get(request);
    ownAccountReply(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != sessionGeneration) {
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            spdlog::error("Error fetching online data for user {}: {}",
                          vars.getGeneralVars()->getName().toStdString(),
                          reply->errorString().toStdString());
            setLoginState(LoginState::LoginFailed);
            return;
        }
        const auto document = QJsonDocument::fromJson(reply->readAll());
        const auto json = document.object();
        if (!document.isObject() || json["name"].toString().isEmpty() ||
            json["id"].toVariant().toLongLong() <= 0) {
            setLoginState(LoginState::LoginFailed);
            return;
        }
        auto onlineData = OnlineUserData{};
        onlineData.username = json["name"].toString();
        onlineData.userId = json["id"].toVariant().toLongLong();
        onlineData.image = json["image"].toString();

        setOnlineUserData(onlineData);
        if (generation != sessionGeneration) {
            return;
        }
        setLoginState(LoginState::LoggedIn);
        if (generation != sessionGeneration) {
            return;
        }
        if (!json["tachiId"].isNull()) {
            fetchTachiData(json["tachiId"].toInt());
        }
    });
}
void
Profile::setLoginState(LoginState state)
{
    if (state == loginState) {
        return;
    }
    loginState = state;
    emit loginStateChanged();
}
void
Profile::setTachiLoginState(LoginState state)
{
    if (state == tachiLoginState) {
        return;
    }
    tachiLoginState = state;
    emit tachiLoginStateChanged();
}
void
Profile::setOnlineUserData(const std::optional<OnlineUserData>& newUserData)
{
    if (this->userData == newUserData) {
        return;
    }
    this->userData = newUserData;
    emit onlineUserDataChanged();
}
void
Profile::setTachiData(const std::optional<TachiData>& newTachiData)
{
    if (this->tachiData == newTachiData) {
        return;
    }
    this->tachiData = newTachiData;
    emit tachiDataChanged();
}
Profile::Profile(const std::filesystem::path& mainDbPath,
                 const std::filesystem::path& initialDbPath,
                 const QMap<QString, themes::ThemeFamily>& themeFamilies,
                 QList<QString> assetsPaths,
                 QNetworkAccessManager* initialNetworkManager,
                 library::SongAssetStore* initialSongAssetStore,
                 QObject* parent)
  : QObject(parent)
  , db(createDb(initialDbPath))
  , readDb(db::SqliteCppDb::openReadOnly(initialDbPath))
  , dbPath(initialDbPath)
  , themeConfig(createConfig(themeFamilies,
                             initialDbPath.parent_path() / "theme_config.json")
                  .release())
  , vars(this, configWriter, themeFamilies, std::move(assetsPaths))
  , networkManager(initialNetworkManager)
  , songAssetStore(initialSongAssetStore)
{
    themeConfig->setParent(this);
    vars.setParent(this);
    scoreDb.setParent(this);
    importPool.setMaxThreadCount(1);
    db.execute("CREATE TABLE IF NOT EXISTS properties ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "key TEXT NOT NULL UNIQUE,"
               "value"
               ");");
    const auto folderName = initialDbPath.parent_path().filename();
    auto statement = db.createStatement("INSERT OR IGNORE INTO properties "
                                        "(key, value) VALUES ('guid', ?);");
    statement.bind(1, folderName.string());
    statement.execute();
    auto getGuid = db.createStatement("SELECT value FROM properties "
                                      "WHERE key = 'guid';");
    auto guidResult =
      getGuid.executeAndGet<std::string>().value_or(std::string{});
    guid = QString::fromStdString(guidResult);
    networkRequestFactory.setBaseUrl(vars.getGeneralVars()->getWebApiUrl());
    connect(
      vars.getGeneralVars(), &GeneralVars::websiteBaseUrlChanged, this, [this] {
          logout();
          networkRequestFactory.setBaseUrl(
            vars.getGeneralVars()->getWebApiUrl());
      });
    auto headers = networkRequestFactory.commonHeaders();
    headers.append(QHttpHeaders::WellKnownHeader::ContentType,
                   "application/json");
    networkRequestFactory.setCommonHeaders(headers);
    loadBearerToken();
    for (auto* connection : { &db, &readDb }) {
        auto attachStatement =
          connection->createStatement("ATTACH DATABASE ? AS song_db;");
        attachStatement.bind(1, support::pathToUtfString(mainDbPath));
        attachStatement.execute();
    }
    connect(themeConfig,
            &QQmlPropertyMap::valueChanged,
            this,
            &Profile::saveThemeConfig);
    saveThemeConfig();
    auto transaction = db.transaction();
    auto versionStmt =
      db.createStatement("SELECT value FROM properties WHERE key = 'version';");
    auto version =
      versionStmt.executeAndGet<int64_t>().transform([](int64_t v) {
          return support::unpackVersion(static_cast<uint64_t>(v));
      });
    db.execute("CREATE TABLE IF NOT EXISTS score ("
               "id INTEGER PRIMARY KEY,"
               "guid TEXT NOT NULL UNIQUE,"
               "sha256 TEXT NOT NULL,"
               "md5 TEXT NOT NULL,"
               "points INTEGER NOT NULL,"
               "max_points INTEGER NOT NULL,"
               "max_hits INTEGER NOT NULL,"
               "normal_note_count INTEGER NOT NULL,"
               "scratch_count INTEGER NOT NULL,"
               "ln_count INTEGER NOT NULL,"
               "bss_count INTEGER NOT NULL,"
               "mine_count INTEGER NOT NULL,"
               "max_combo INTEGER NOT NULL,"
               "poor INTEGER NOT NULL,"
               "empty_poor INTEGER NOT NULL,"
               "bad INTEGER NOT NULL,"
               "good INTEGER NOT NULL,"
               "great INTEGER NOT NULL,"
               "perfect INTEGER NOT NULL,"
               "mine_hits INTEGER NOT NULL,"
               "clear_type TEXT NOT NULL,"
               "keymode INTEGER NOT NULL,"
               "unix_timestamp INTEGER NOT NULL,"
               "length INTEGER NOT NULL,"
               "random_sequence STRING NOT NULL,"
               "random_seed INTEGER NOT NULL,"
               "note_order_algorithm INTEGER NOT NULL,"
               "note_order_algorithm_p2 INTEGER NOT NULL,"
               "dp_options INTEGER NOT NULL,"
               "game_version INTEGER NOT NULL,"
               "owner TEXT NOT NULL DEFAULT '',"
               "source INTEGER NOT NULL DEFAULT 0,"
               "ln_mode INTEGER NOT NULL DEFAULT 0"
               ");");
    // For migration from earlier versions that did not have scratch_count
    auto checkScratchColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'scratch_count';");
    auto scratchColumnExists =
      checkScratchColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!scratchColumnExists) {
        db.execute(
          "ALTER TABLE score ADD COLUMN scratch_count INTEGER NOT NULL "
          "DEFAULT 0;");
    }
    // For migration from earlier versions that did not have bss_count
    auto checkColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'bss_count';");
    auto columnExists = checkColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!columnExists) {
        db.execute(
          "ALTER TABLE score ADD COLUMN bss_count INTEGER NOT NULL DEFAULT 0;");
    }
    // For migration from earlier versions that did not have source
    auto checkSourceColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'owner';");
    auto sourceColumnExists =
      checkSourceColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!sourceColumnExists) {
        db.execute("ALTER TABLE score ADD COLUMN owner TEXT NOT NULL DEFAULT "
                   "'';");
    }
    // For migration from earlier versions that did not have keymode
    auto checkKeymodeColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'keymode';");
    auto keymodeColumnExists =
      checkKeymodeColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!keymodeColumnExists) {
        db.execute(
          "ALTER TABLE score ADD COLUMN keymode INTEGER NOT NULL DEFAULT 0;");
    }
    auto checkScoreSourceColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'source';");
    const auto scoreSourceColumnExists =
      checkScoreSourceColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!scoreSourceColumnExists) {
        db.execute(
          "ALTER TABLE score ADD COLUMN source INTEGER NOT NULL DEFAULT 0;");
    }
    auto checkLongNoteModeColumn =
      db.createStatement("SELECT COUNT(*) FROM pragma_table_info('score') "
                         "WHERE name = 'ln_mode';");
    const auto longNoteModeColumnExists =
      checkLongNoteModeColumn.executeAndGet<int64_t>().value_or(0) > 0;
    if (!longNoteModeColumnExists) {
        db.execute(
          "ALTER TABLE score ADD COLUMN ln_mode INTEGER NOT NULL DEFAULT 0;");
    }
    db.execute("CREATE TABLE IF NOT EXISTS score_course ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "guid TEXT NOT NULL UNIQUE,"
               "identifier TEXT NOT NULL,"
               "score_guids TEXT NOT NULL,"
               "clear_type TEXT NOT NULL,"
               "max_combo INTEGER NOT NULL,"
               "constraints TEXT NOT NULL,"
               "unix_timestamp INTEGER NOT NULL,"
               "game_version INTEGER NOT NULL);");
    db.execute("CREATE TABLE IF NOT EXISTS replay_data ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "score_guid TEXT NOT NULL UNIQUE,"
               "replay_data BLOB NOT NULL,"
               "FOREIGN KEY(score_guid) REFERENCES score(guid)"
               ");");
    db.execute("CREATE INDEX IF NOT EXISTS score_md5_timestamp_index "
               "ON score(md5, unix_timestamp DESC);");
    db.execute(
      "CREATE INDEX IF NOT EXISTS score_course_identifier_timestamp_index "
      "ON score_course(identifier, unix_timestamp DESC);");
    if (version && *version < replayDataMigrationVersion) {
        scores::BmsReplayData::migrateStoredReplayData(db);
    }
    if (!version || *version < tableListUrlMigrationVersion) {
        vars.getGeneralVars()->resetTableListUrl();
    }
    db.execute("CREATE TABLE IF NOT EXISTS gauge_history ("
               "id INTEGER PRIMARY KEY AUTOINCREMENT,"
               "score_guid TEXT NOT NULL UNIQUE,"
               "gauge_info BLOB NOT NULL,"
               "FOREIGN KEY(score_guid) REFERENCES score(guid)"
               ");");
    auto stmt = db.createStatement(
      "INSERT OR REPLACE INTO properties (key, value) VALUES "
      "('version', ?);");
    stmt.bind(1, static_cast<int64_t>(support::currentVersion));
    stmt.execute();
    transaction.commit();
    scoreDb.refreshResults();
}
auto
Profile::getPath() const -> std::filesystem::path
{
    return dbPath;
}
auto
Profile::getPathQString() const -> QString
{
    return support::pathToQString(dbPath);
}
auto
Profile::getDb() -> db::SqliteCppDb&
{
    return db;
}
auto
Profile::getScoreDb() -> scores::ScoreDb*
{
    return &scoreDb;
}
void
Profile::saveThemeConfig()
{
    configWriter.write(dbPath.parent_path() / "theme_config.json",
                       themeSelections(*themeConfig));
}

void
Profile::reloadThemes(const QMap<QString, themes::ThemeFamily>& families)
{
    // Re-read the saved choice so a removed override can be restored. Do not
    // persist a temporary fallback just because the catalog was rescanned.
    const auto path = dbPath.parent_path() / "theme_config.json";
    // A rescan during an atomic save must not restore the old disk value.
    auto config = createConfig(
      families,
      configWriter.isWriting(path) ? std::nullopt : std::optional(path),
      themeConfig);
    auto* previous = themeConfig;
    if (previous->count() == config->count() &&
        std::ranges::all_of(config->keys(), [&](const QString& key) {
            return previous->value(key) == config->value(key);
        })) {
        vars.reloadThemes(families);
        return;
    }
    config->setParent(this);
    themeConfig = config.release();
    disconnect(previous, nullptr, this, nullptr);
    previous->deleteLater();
    connect(themeConfig,
            &QQmlPropertyMap::valueChanged,
            this,
            &Profile::saveThemeConfig);
    vars.reloadThemes(families);
    emit themeConfigChanged();
}

auto
Profile::getThemeConfig() const -> QQmlPropertyMap*
{
    return themeConfig;
}
auto
Profile::getVars() -> Vars*
{
    return &vars;
}
auto
Profile::getGuid() const -> QString
{
    return guid;
}
void
Profile::fetchTachiData(int tachiId)
{
    const auto generation = sessionGeneration;
    const auto request = QNetworkRequest("https://boku.tachi.ac/api/v1/users/" +
                                         QString::number(tachiId));
    auto* reply = networkManager->get(request);
    ownAccountReply(reply);
    setTachiLoginState(LoginState::LoggingIn);
    connect(
      reply,
      &QNetworkReply::finished,
      this,
      [this, reply, tachiId, generation]() {
          reply->deleteLater();
          if (generation != sessionGeneration) {
              return;
          }
          if (reply->error() != QNetworkReply::NoError) {
              spdlog::error("Error fetching tachi data for user {}: {}",
                            vars.getGeneralVars()->getName().toStdString(),
                            reply->errorString().toStdString());
              setTachiLoginState(LoginState::LoginFailed);
              return;
          }
          QJsonParseError parseError;
          auto doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
          if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
              spdlog::error("Error parsing tachi data for user {}: {}",
                            vars.getGeneralVars()->getName().toStdString(),
                            parseError.errorString().toStdString());
              setTachiLoginState(LoginState::LoginFailed);
              return;
          }

          auto json = doc.object();
          if (json["success"].toBool() != true) {
              spdlog::error("Tachi data response unsuccessful for user {}: {}",
                            vars.getGeneralVars()->getName().toStdString(),
                            json["description"].toString().toStdString());
              setTachiLoginState(LoginState::LoginFailed);
          } else {
              auto body = json["body"].toObject();
              auto localTachiData = TachiData{};
              localTachiData.username = body["username"].toString();
              localTachiData.image = "https://boku.tachi.ac/api/v1/users/" +
                                     QString::number(tachiId) + "/pfp";
              localTachiData.userId = tachiId;
              setTachiData(std::move(localTachiData));
              if (generation == sessionGeneration) {
                  setTachiLoginState(LoginState::LoggedIn);
              }
          }
      });
}
void
Profile::login(const QString& email, const QString& password)
{
    invalidateSession();
    const auto generation = sessionGeneration;
    auto request = networkRequestFactory.createRequest("auth/sign-in/email");

    QJsonObject json;
    json["email"] = email;
    json["password"] = password;

    // Ensure Content-Type is explicitly set and body is compact JSON
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QByteArray loginBody =
      QJsonDocument(json).toJson(QJsonDocument::Compact);
    QNetworkReply* reply = networkManager->post(request, loginBody);
    ownAccountReply(reply);

    setLoginState(LoginState::LoggingIn);

    connect(reply, &QNetworkReply::finished, this, [reply, this, generation]() {
        if (generation != sessionGeneration) {
            return;
        }
        if (reply->error() == QNetworkReply::NoError) {
            auto data = reply->readAll();
            auto doc = QJsonDocument::fromJson(data);
            auto obj = doc.object();
            auto token = obj["token"].toString();
            if (!token.isEmpty()) {
                auto* job =
                  new QKeychain::WritePasswordJob(keychainService(), this);
                job->setKey(credentialKey(guid));
                job->setBinaryData(token.toLatin1());
                connect(job, &QKeychain::Job::finished, [job] {
                    if (job->error()) {
                        spdlog::error(
                          "Failed to store token in keychain: {} - {}",
                          magic_enum::enum_name(job->error()),
                          job->errorString().toStdString());
                    }
                });
                job->start();
                networkRequestFactory.setBearerToken(token.toLatin1());
                fetchOnlineData();
            } else {
                spdlog::error("Login response did not contain a token");
                setLoginState(LoginState::LoginFailed);
            }
            reply->deleteLater();
        } else {
            spdlog::error("Login request failed: {} - {}",
                          magic_enum::enum_name(reply->error()),
                          reply->errorString().toStdString());
            setLoginState(LoginState::LoginFailed);
            reply->deleteLater();
        }
    });
}
void
Profile::logout()
{
    auto* job = new QKeychain::DeletePasswordJob(keychainService(), this);
    auto request = networkRequestFactory.createRequest("auth/sign-out");
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QByteArray logoutBody = QByteArrayLiteral("{}");
    auto* reply = networkManager->post(request, logoutBody);
    connect(
      reply, &QNetworkReply::finished, reply, &QNetworkReply::deleteLater);
    job->setKey(credentialKey(guid));
    connect(job, &QKeychain::Job::finished, [job] {
        if (job->error()) {
            spdlog::error("Failed to delete token from keychain: {} - {}",
                          magic_enum::enum_name(job->error()),
                          job->errorString().toStdString());
        }
        job->deleteLater();
    });
    job->start();
    invalidateSession();
}

auto
Profile::credentialKey(const QString& guid) -> QString
{
    return QStringLiteral("RhythmGame/profiles/%1/token").arg(guid);
}

void
Profile::ownAccountReply(QNetworkReply* reply)
{
    reply->setParent(this);
    accountReplies.insert(reply);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        accountReplies.remove(reply);
        reply->deleteLater();
    });
}

void
Profile::invalidateSession()
{
    ++sessionGeneration;
    for (auto* op : findChildren<online::ScoreSyncOperation*>(
           QString{}, Qt::FindDirectChildrenOnly)) {
        op->cancel();
    }
    const auto replies = std::exchange(accountReplies, {});
    for (auto* reply : replies) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    networkRequestFactory.clearBearerToken();
    setLoginState(LoginState::NotLoggedIn);
    setTachiLoginState(LoginState::NotLoggedIn);
    setOnlineUserData({});
    setTachiData({});
}

Profile::~Profile()
{
    invalidateSession();
    threadPool.waitForDone();
    importPool.waitForDone();
}
auto
Profile::getLoginState() const -> LoginState
{
    return loginState;
}
auto
Profile::getTachiLoginState() const -> LoginState
{
    return tachiLoginState;
}
auto
Profile::getOnlineUserData() const -> QVariant
{
    return userData ? QVariant::fromValue(*userData) : support::nullVariant();
}
auto
Profile::getOnlineUserDataValue() const -> std::optional<OnlineUserData>
{
    return userData;
}
auto
Profile::requestArenaTicket() -> ArenaTicketOperation*
{
    auto* operation = new ArenaTicketOperation(this);
    if (loginState != LoginState::LoggedIn) {
        const QPointer<ArenaTicketOperation> guarded(operation);
        QMetaObject::invokeMethod(
          operation,
          [guarded] {
              if (guarded) {
                  guarded->fail(ArenaTicketOperation::Error::NotLoggedIn);
              }
          },
          Qt::QueuedConnection);
        return operation;
    }

    auto request = networkRequestFactory.createRequest("auth/token");
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute,
                         QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    operation->attachReply(networkManager->get(request));
    return operation;
}
auto
Profile::getTachiData() const -> QVariant
{
    return tachiData ? QVariant::fromValue(*tachiData) : support::nullVariant();
}
auto
Profile::submitScore(const scores::BmsScore& score,
                     const charts::ChartData& chartData) const -> QNetworkReply*
{
    if (score.getResult()->getGuid().isEmpty() || score.isImported() ||
        score.getReplayData() == nullptr ||
        score.getGaugeHistory() == nullptr) {
        return nullptr;
    }
    QJsonObject json;
    auto scoreData = score.getResult()->toJson();
    scoreData["replayData"] = score.getReplayData()->toJsonArray();
    scoreData["gaugeHistory"] = score.getGaugeHistory()->toJsonArray();
    json["scoreData"] = scoreData;
    json["chartData"] = chartData.toJson();
    auto request = networkRequestFactory.createRequest("scores");
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    const QByteArray body = QJsonDocument(json).toJson(QJsonDocument::Compact);
    return networkManager->post(request, body);
}
auto
Profile::uploadScores() -> online::ScoreSyncOperation*
{
    auto* op = new online::ScoreSyncOperation(this);
    if (!userData) {
        op->setFinished(true);
        return op;
    }
    const auto userId = userData->userId;

    fetchLocalGuids(
      db,
      threadPool,
      this,
      [this, op, userId](const QSet<QString>& localGuids) {
          if (op->isFinished()) {
              return;
          }
          fetchServerGuids(
            networkManager,
            networkRequestFactory,
            static_cast<int>(userId),
            op,
            [this, op, localGuids](const QSet<QString>& serverGuids) {
                op->start((localGuids - serverGuids).values(),
                          [this, op](const QString& newGuid) {
                              dispatchUpload(op, newGuid);
                          });
            },
            [op](const QString& err) {
                spdlog::error("scores guid fetch failed: {}",
                              err.toStdString());
                op->reportError(err);
                op->setFinished(true);
            });
      },
      [op](const QString& err) {
          spdlog::error("Error fetching local guids for upload: {}",
                        err.toStdString());
          op->reportError(err);
          op->setFinished(true);
      });

    return op;
}

auto
Profile::downloadScores() -> online::ScoreSyncOperation*
{
    auto* op = new online::ScoreSyncOperation(this);
    if (!userData) {
        op->setFinished(true);
        return op;
    }
    const auto userId = userData->userId;

    fetchLocalGuids(
      db,
      threadPool,
      this,
      [this, op, userId](const QSet<QString>& localGuids) {
          if (op->isFinished()) {
              return;
          }
          fetchServerGuids(
            networkManager,
            networkRequestFactory,
            static_cast<int>(userId),
            op,
            [this, op, localGuids](const QSet<QString>& serverGuids) {
                op->start((serverGuids - localGuids).values(),
                          [this, op](const QString& newGuid) {
                              dispatchDownload(op, newGuid);
                          });
            },
            [op](const QString& err) {
                spdlog::error("scores guid fetch failed: {}",
                              err.toStdString());
                op->reportError(err);
                op->setFinished(true);
            });
      },
      [op](const QString& err) {
          spdlog::error("Error fetching local guids for download: {}",
                        err.toStdString());
          op->reportError(err);
          op->setFinished(true);
      });

    return op;
}

auto
Profile::importBokutachiScores() -> online::ScoreSyncOperation*
{
    auto* op = new online::ScoreSyncOperation(this);
    if (!tachiData || tachiLoginState != LoginState::LoggedIn) {
        op->setFinished(true);
        return op;
    }

    static constexpr std::array games = { "bms-7k", "bms-14k" };
    op->setTotal(static_cast<int>(games.size()));
    for (const auto* game : games) {
        const auto url =
          QUrl(QStringLiteral("https://boku.tachi.ac/api/v1/users/%1/games/%2/"
                              "pbs/all")
                 .arg(tachiData->userId)
                 .arg(QString::fromLatin1(game)));
        auto request = QNetworkRequest(url);
        request.setTransferTimeout(30000);
        auto* reply = networkManager->get(request);
        op->ownReply(reply);
        connect(
          reply,
          &QNetworkReply::finished,
          op,
          [this, reply, op, gameName = QString::fromLatin1(game)] {
              if (op->isFinished()) {
                  return;
              }
              const auto error = reply->error();
              const auto errorText = reply->errorString();
              const auto response = reply->readAll();
              reply->deleteLater();
              if (error != QNetworkReply::NoError) {
                  op->reportError(
                    QStringLiteral("Bokutachi %1 import failed: %2")
                      .arg(gameName, errorText));
                  op->increment();
                  return;
              }

              threadPool.start([this, op, response, gameName] {
                  if (op->isCancelled()) {
                      return;
                  }
                  try {
                      const auto imported =
                        scores::importers::importBokutachiPersonalBests(
                          db, response);
                      spdlog::info(
                        "Imported {} {} personal bests from Bokutachi",
                        imported,
                        gameName.toStdString());
                      QMetaObject::invokeMethod(
                        this,
                        [this, op] {
                            scoreDb.refreshResults();
                            op->increment();
                        },
                        Qt::QueuedConnection);
                  } catch (const std::exception& exception) {
                      const auto message = QString::fromUtf8(exception.what());
                      QMetaObject::invokeMethod(
                        this,
                        [this, op, gameName, message] {
                            scoreDb.refreshResults();
                            op->reportError(
                              QStringLiteral("Bokutachi %1 import failed: %2")
                                .arg(gameName, message));
                            op->increment();
                        },
                        Qt::QueuedConnection);
                  }
              });
          });
    }
    return op;
}

// Called on a worker for one of the bounded in-flight scores.
auto
Profile::buildUploadPayload(const QString& newGuid) -> std::optional<Payload>
{
    constexpr auto columns =
      "score.max_points, score.max_hits, score.normal_note_count, "
      "score.scratch_count, score.ln_count, score.bss_count, score.mine_count, "
      "score.clear_type, score.points, score.max_combo, score.poor, "
      "score.empty_poor, score.bad, score.good, score.great, score.perfect, "
      "score.mine_hits, score.guid, score.sha256, score.md5, "
      "score.unix_timestamp, score.length, score.random_sequence, "
      "score.random_seed, score.note_order_algorithm, "
      "score.note_order_algorithm_p2, score.dp_options, score.keymode, "
      "score.game_version, score.owner, replay_data.*, gauge_history.* ";

    using Row = std::tuple<scores::BmsResult::DTO,
                           scores::BmsReplayData::DTO,
                           scores::BmsGaugeHistory::DTO>;

    auto statement = db.createStatement(
      std::string("SELECT ") + columns +
      "FROM score JOIN replay_data ON score.guid = replay_data.score_guid "
      "JOIN gauge_history ON score.guid = gauge_history.score_guid "
      "WHERE score.guid = ?");
    statement.bind(1, newGuid.toStdString());
    auto row = statement.executeAndGet<Row>();
    if (!row) {
        return {};
    }
    auto& resultDto = std::get<0>(*row);
    auto chartStmt = db.createStatement(
      "SELECT charts.id, charts.title, charts.artist, charts.subtitle, "
      "charts.subartist, charts.genre, charts.stage_file, charts.banner, "
      "charts.back_bmp, charts.rank, charts.total, charts.play_level, "
      "charts.difficulty, charts.is_random, charts.random_sequence, "
      "charts.normal_note_count, charts.scratch_count, charts.ln_count, "
      "charts.bss_count, charts.mine_count, charts.length, "
      "charts.initial_bpm, charts.max_bpm, charts.min_bpm, "
      "charts.main_bpm, "
      "charts.avg_bpm, charts.peak_density, charts.avg_density, "
      "charts.end_density, charts.path, charts.directory, charts.sha256, "
      "charts.md5, charts.keymode, charts.game_version, "
      "h.bpms, h.histogram_data "
      "FROM song_db.charts LEFT JOIN song_db.histogram_data h "
      "ON h.chart_id = charts.id "
      "WHERE charts.md5 = ? LIMIT 1");
    chartStmt.bind(1, resultDto.md5);
    const auto chartResults =
      chartStmt.executeAndGetAll<charts::ChartData::DTO>();
    if (chartResults.empty()) {
        return {};
    }

    auto chart = charts::ChartData::load(chartResults.front());

    if (resultDto.keymode == 0) {
        const auto chartKeymode = chart->getKeymode();
        resultDto.keymode =
          (resultDto.dpOptions == static_cast<int>(DpOptions::Battle))
            ? static_cast<int>(chartKeymode) * 2
            : static_cast<int>(chartKeymode);
    }

    auto result = scores::BmsResult::load(std::get<0>(*row));
    auto replay = scores::BmsReplayData::load(std::get<1>(*row));
    auto gauge = scores::BmsGaugeHistory::load(std::get<2>(*row));

    auto scoreData = result->toJson();
    scoreData["replayData"] = replay->toJsonArray();
    scoreData["gaugeHistory"] = gauge->toJsonArray();

    QJsonObject obj;
    obj["scoreData"] = std::move(scoreData);
    obj["chartData"] = chart->toJson();
    return Payload{ result->getGuid(), std::move(obj) };
}

void
Profile::dispatchUpload(online::ScoreSyncOperation* op, const QString& newGuid)
{
    threadPool.start([this, op, newGuid] {
        if (op->isCancelled()) {
            return;
        }
        std::optional<Payload> payload;
        QString error;
        try {
            payload = buildUploadPayload(newGuid);
            if (!payload) {
                error =
                  QStringLiteral("Score %1 has no local chart or replay data")
                    .arg(newGuid);
            }
        } catch (const std::exception& exception) {
            error = QString::fromUtf8(exception.what());
        }
        QMetaObject::invokeMethod(
          this,
          [this, op, newGuid, payload = std::move(payload), error] {
              if (op->isFinished()) {
                  return;
              }
              if (!error.isEmpty()) {
                  op->reportError(error);
                  op->increment();
                  return;
              }
              auto request = networkRequestFactory.createRequest("scores");
              request.setTransferTimeout(30000);
              request.setHeader(QNetworkRequest::ContentTypeHeader,
                                "application/json; charset=utf-8");
              auto* reply = networkManager->post(
                request,
                QJsonDocument(payload->json).toJson(QJsonDocument::Compact));
              op->ownReply(reply);
              connect(
                reply, &QNetworkReply::finished, op, [reply, op, newGuid] {
                    if (op->isFinished()) {
                        return;
                    }
                    if (reply->error() != QNetworkReply::NoError) {
                        op->reportError(
                          QStringLiteral("Upload failed for %1: %2")
                            .arg(newGuid, reply->errorString()));
                    }
                    op->increment();
                });
          },
          Qt::QueuedConnection);
    });
}

// Called on the main thread. Fires one GET and saves the result.
void
Profile::dispatchDownload(online::ScoreSyncOperation* op,
                          const QString& newGuid)
{
    auto request = networkRequestFactory.createRequest(
      QStringLiteral("scores/%1").arg(newGuid));
    request.setTransferTimeout(30000);
    auto* reply = networkManager->get(request);
    op->ownReply(reply);

    connect(reply,
            &QNetworkReply::finished,
            op,
            [this, reply, op, newGuid]() mutable {
                reply->deleteLater();
                if (op->isFinished()) {
                    return;
                }
                if (reply->error() != QNetworkReply::NoError) {
                    spdlog::error("Score download failed for {}: {}",
                                  newGuid.toStdString(),
                                  reply->errorString().toStdString());
                    op->reportError(QStringLiteral("Download failed for %1: %2")
                                      .arg(newGuid, reply->errorString()));
                    op->increment();
                    return;
                }
                auto data = reply->readAll();
                threadPool.start([this, op, newGuid, data]() mutable {
                    if (op->isCancelled()) {
                        return;
                    }
                    try {
                        auto score =
                          scores::BmsScore::fromRemoteJson(data, newGuid);
                        score->save(db);

                        QMetaObject::invokeMethod(
                          this,
                          [this, op, newGuid]() {
                              scoreDb.refreshResults({ newGuid });
                              op->increment();
                          },
                          Qt::QueuedConnection);
                    } catch (const std::exception& e) {
                        spdlog::error("Error saving downloaded score {}: {}",
                                      newGuid.toStdString(),
                                      e.what());
                        QMetaObject::invokeMethod(
                          this,
                          [op, msg = std::string(e.what())]() mutable {
                              op->reportError(QString::fromStdString(msg));
                              op->increment();
                          },
                          Qt::QueuedConnection);
                    }
                });
            });
}

} // namespace profiles

namespace profiles {

void
Profile::importReplays(const QString& folderPath)
{
    auto* operation = beginImportOp();
    importPool.start([this, folderPath, operation]() {
        try {
            scores::importers::startBeatorajaReplayImport(
              this, songAssetStore, folderPath, operation);
            QMetaObject::invokeMethod(
              operation,
              [this, operation] {
                  scoreDb.refreshResults();
                  operation->finish();
              },
              Qt::QueuedConnection);
        } catch (const std::exception& exception) {
            QMetaObject::invokeMethod(
              operation,
              [this, operation, message = QString::fromUtf8(exception.what())] {
                  scoreDb.refreshResults();
                  operation->fail(message);
              },
              Qt::QueuedConnection);
        }
    });
}

auto
Profile::beginImportOp() -> scores::importers::ReplayImportOperation*
{
    currentImportOp = new scores::importers::ReplayImportOperation(0, this);
    emit replayImportOperationChanged();
    return currentImportOp;
}

auto
Profile::getReplayImportOperation() const
  -> scores::importers::ReplayImportOperation*
{
    return currentImportOp;
}

void
Profile::importScores(const QString& databasePath)
{
    auto* operation = beginScoreImportOp();
    importPool.start([this, databasePath, operation] {
        auto callbacks = scores::importers::ScoreImportCallbacks{
            .started =
              [operation](int total) {
                  QMetaObject::invokeMethod(
                    operation,
                    [operation, total] { operation->setTotal(total); },
                    Qt::QueuedConnection);
              },
            .imported =
              [operation] {
                  QMetaObject::invokeMethod(
                    operation,
                    [operation] { operation->incrementImported(); },
                    Qt::QueuedConnection);
              },
            .skipped =
              [operation] {
                  QMetaObject::invokeMethod(
                    operation,
                    [operation] { operation->incrementSkipped(); },
                    Qt::QueuedConnection);
              },
            .failed =
              [operation](QString message) {
                  QMetaObject::invokeMethod(
                    operation,
                    [operation, message = std::move(message)] {
                        operation->reportError(message);
                        operation->incrementErrored();
                    },
                    Qt::QueuedConnection);
              },
        };
        try {
            scores::importers::importLocalScoreDatabase(
              db, databasePath, callbacks);
            QMetaObject::invokeMethod(
              operation,
              [this, operation] {
                  scoreDb.refreshResults();
                  operation->finish();
              },
              Qt::QueuedConnection);
        } catch (const std::exception& exception) {
            const auto message = QString::fromUtf8(exception.what());
            QMetaObject::invokeMethod(
              operation,
              [this, operation, message] {
                  scoreDb.refreshResults();
                  operation->fail(message);
              },
              Qt::QueuedConnection);
        }
    });
}

auto
Profile::beginScoreImportOp() -> scores::importers::ReplayImportOperation*
{
    currentScoreImportOp =
      new scores::importers::ReplayImportOperation(0, this);
    emit scoreImportOperationChanged();
    return currentScoreImportOp;
}

auto
Profile::getScoreImportOperation() const
  -> scores::importers::ReplayImportOperation*
{
    return currentScoreImportOp;
}

} // namespace profiles
