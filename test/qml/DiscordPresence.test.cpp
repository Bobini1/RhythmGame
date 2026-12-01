#include "DiscordIpcClient.h"

#include <catch2/catch_test_macros.hpp>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QLocalServer>
#include <QScopeGuard>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>
#include <QSignalSpy>
#include <QUuid>
#include <QtEndian>
#include <memory>
#ifdef Q_OS_WIN
#include <QDir>
#include <QSettings>
#include <qt_windows.h>
#elif defined(Q_OS_LINUX)
#include <QFile>
#include <QTemporaryDir>
#endif

namespace {
void
ensureApplication()
{
    if (!QCoreApplication::instance()) {
        static int argc = 1;
        static char name[] = "DiscordPresence.test";
        static char* argv[] = { name, nullptr };
        static QCoreApplication app(argc, argv);
    }
}

QByteArray
frame(quint32 opcode, const QByteArray& payload)
{
    QByteArray bytes(8, Qt::Uninitialized);
    qToLittleEndian(opcode, bytes.data());
    qToLittleEndian(quint32(payload.size()), bytes.data() + 4);
    return bytes + payload;
}

QByteArray
readFrame(QLocalSocket& peer, quint32 opcode)
{
    REQUIRE(QTest::qWaitFor([&] { return peer.bytesAvailable() >= 8; }));
    const auto header = peer.read(8);
    REQUIRE(qFromLittleEndian<quint32>(header.data()) == opcode);
    const auto size = qFromLittleEndian<quint32>(header.data() + 4);
    REQUIRE(QTest::qWaitFor([&] { return peer.bytesAvailable() >= size; }));
    return peer.read(size);
}
}

TEST_CASE("Discord activity follows chart mode and installed table levels",
          "[DiscordPresence][qml]")
{
    ensureApplication();
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQml
        import RhythmGameQml

        DiscordActivity {
            id: root
            property string kind: "select"
            property int mode: ChartData.K7
            property int resultMode: ChartData.K14
            property bool inRoom: false
            property int occupants: 3
            arena: ({state: inRoom ? ArenaSession.InRoom : ArenaSession.Browsing, roomId: "room-1",
                     roomName: "Friday BMS", members: {count: occupants}, roomCapacity: 6})
            property bool ranked: true
            property bool bySha: false
            property string level: "12"
            property string subtitle: ""
            property string subartist: ""
            readonly property var metadata: ({
                title: "Song", subtitle: root.subtitle, artist: "Artist", subartist: root.subartist,
                keymode: mode, playLevel: 3, md5: "md5", sha256: "sha"
            })
            tables: QtObject {
                signal contentsChanged()
                function search(id) {
                    return root.ranked && id === (root.bySha ? "sha256/sha" : "md5")
                        ? [{symbol: "★", levelName: root.level}, {symbol: "x", levelName: "99"}] : [];
                }
            }
            screen: kind === "gameplay"
                ? {kind, gameplay: {chartData: metadata, keymode: mode, status: ChartRunner.Running}}
                : kind === "result" ? {kind, result: {chartData: metadata, players: [{score: {result: {keymode: resultMode}}}]}} : {kind}
        }
    )",
                      QUrl());
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    std::unique_ptr<QObject> object(component.create());
    REQUIRE(object);
    const auto activity = [&] {
        return object->property("activity")
          .value<QJSValue>()
          .toVariant()
          .toJsonObject();
    };
    CHECK(activity().value("details") == "Browsing songs");
    object->setProperty("kind", "gameplay");
    CHECK(activity().value("details") == QStringLiteral("Song · Artist"));
    object->setProperty("subtitle", "[Another]");
    object->setProperty("subartist", "feat. Guest");
    const auto fullCredits =
      QStringLiteral("Song [Another] · Artist feat. Guest");
    CHECK(activity().value("details") == fullCredits);
    CHECK(activity().value("state") == QStringLiteral("Playing · SP · ★12"));
    CHECK(activity().value("timestamps").toObject().value("start").toInteger() >
          0);
    object->setProperty("bySha", true);
    object->setProperty("level", QStringLiteral("★4"));
    auto* tables = object->property("tables").value<QObject*>();
    REQUIRE(tables);
    REQUIRE(QMetaObject::invokeMethod(tables, "contentsChanged"));
    CHECK(activity().value("state") == QStringLiteral("Playing · SP · ★4"));
    for (int mode : { 5, 7, 10, 14 }) {
        object->setProperty("mode", mode);
        CHECK(activity().value("state").toString().contains(mode >= 10 ? "DP"
                                                                       : "SP"));
    }
    object->setProperty("ranked", false);
    REQUIRE(QMetaObject::invokeMethod(tables, "contentsChanged"));
    object->setProperty("mode", 7);
    object->setProperty("kind", "result");
    CHECK(activity().value("details") == fullCredits);
    CHECK(activity().value("state") ==
          QStringLiteral("Viewing results · DP · Lv. 3"));
    CHECK_FALSE(activity().contains("timestamps"));
    object->setProperty("kind", "select");
    CHECK_FALSE(activity().contains("state"));
    object->setProperty("inRoom", true);
    CHECK(activity().value("details") == "Friday BMS");
    CHECK(activity().value("timestamps").toObject().value("start").toInteger() >
          0);
    const auto party = activity().value("party").toObject();
    CHECK(party.value("size").toArray() == QJsonArray{ 3, 6 });
    CHECK(activity().value("supported_platforms").toArray() ==
          QJsonArray{ "desktop" });
    CHECK(activity().value("secrets").toObject().value("join") == "room-1");
    object->setProperty("occupants", 6);
    CHECK(activity().value("party").toObject().value("id") ==
          party.value("id"));
    CHECK_FALSE(activity().contains("secrets"));
    object->setProperty("inRoom", false);
    CHECK_FALSE(activity().contains("party"));
}

TEST_CASE(
  "Discord IPC publishes the latest activity after READY and clears it on exit",
  "[DiscordPresence]")
{
    ensureApplication();
    QLocalServer server;
    const auto name = QUuid::createUuid().toString(QUuid::WithoutBraces);
    REQUIRE(server.listen(name));
    auto client = std::make_unique<rhythm_game_qml::DiscordIpcClient>(
      QStringList{ name + "-absent", name }, nullptr);
    client->setActivity({ { "details", "Browsing songs" } });
    REQUIRE(QTest::qWaitFor([&] { return server.hasPendingConnections(); }));
    std::unique_ptr<QLocalSocket> peer(server.nextPendingConnection());
    const auto hello = QJsonDocument::fromJson(readFrame(*peer, 0)).object();
    CHECK(hello.value("client_id") == "1576694108112691300");
    CHECK(hello.value("v") == 1);
    const auto ready = frame(1, R"({"cmd":"DISPATCH","evt":"READY"})");
    peer->write(ready.first(6));
    peer->flush();
    client->setActivity({ { "details", "Playing" } });
    peer->write(ready.sliced(6) + frame(3, "ping"));
    const auto args = [&] {
        const auto msg = QJsonDocument::fromJson(readFrame(*peer, 1)).object();
        REQUIRE(msg.value("cmd") == "SET_ACTIVITY");
        return msg.value("args").toObject();
    };
    const auto subscription =
      QJsonDocument::fromJson(readFrame(*peer, 1)).object();
    REQUIRE(subscription.value("cmd") == "SUBSCRIBE");
    REQUIRE(subscription.value("evt") == "ACTIVITY_JOIN");
    const auto first = args();
    CHECK(first.value("pid").toInteger() == QCoreApplication::applicationPid());
    CHECK(first.value("activity").toObject().value("details") == "Playing");
    CHECK(readFrame(*peer, 4) == "ping");
    QSignalSpy joins(client.get(),
                     &rhythm_game_qml::DiscordIpcClient::joinRequested);
    peer->write(frame(
      1,
      R"({"cmd":"SUBSCRIBE","evt":"ACTIVITY_JOIN","data":{"secret":"ignored"}})"));
    peer->write(frame(
      1,
      R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN","data":{"secret":"https://example.com/"}})"));
    peer->write(frame(
      1,
      R"({"cmd":"DISPATCH","evt":"ACTIVITY_JOIN","data":{"secret":"room-1"}})"));
    REQUIRE(QTest::qWaitFor([&] { return !joins.isEmpty(); }));
    REQUIRE(joins.count() == 1);
    CHECK(joins.front().front().toString() == "room-1");
    client->setActivity({ { "details", "Finished playing" } });
    client->setActivity({ { "details", "Viewing results" } });
    CHECK(args().value("activity").toObject().value("details") ==
          "Viewing results");
    client.reset();
    CHECK(args().value("activity").isNull());
}

#ifdef Q_OS_WIN
TEST_CASE(
  "Discord registers the current executable as the Windows launch handler",
  "[DiscordPresence]")
{
    ensureApplication();
    // Exercise the production registration without replacing the user's real
    // handler.
    const auto path = (QStringLiteral("Software\\RhythmGameLaunchTest-") +
                       QUuid::createUuid().toString(QUuid::WithoutBraces))
                        .toStdWString();
    HKEY isolated{};
    REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER,
                            path.c_str(),
                            0,
                            nullptr,
                            REG_OPTION_NON_VOLATILE,
                            KEY_ALL_ACCESS,
                            nullptr,
                            &isolated,
                            nullptr) == ERROR_SUCCESS);
    const auto cleanup = qScopeGuard([&] {
        RegCloseKey(isolated);
        RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str());
    });
    REQUIRE(RegOverridePredefKey(HKEY_CURRENT_USER, isolated) == ERROR_SUCCESS);
    const auto restore =
      qScopeGuard([] { RegOverridePredefKey(HKEY_CURRENT_USER, nullptr); });
    rhythm_game_qml::DiscordIpcClient::registerLaunchCommand();
    QSettings key(
      QStringLiteral(
        "HKEY_CURRENT_USER\\Software\\Classes\\discord-1576694108112691300"),
      QSettings::NativeFormat);
    CHECK(key.contains("URL Protocol"));
    CHECK(key.value("shell/open/command/Default").toString() ==
          QStringLiteral("\"%1\"").arg(
            QDir::toNativeSeparators(QCoreApplication::applicationFilePath())));
}
#elif defined(Q_OS_LINUX)
TEST_CASE("Discord retries Linux registration with an existing desktop entry",
          "[DiscordPresence]")
{
    ensureApplication();
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto dataHome = qgetenv("XDG_DATA_HOME");
    const auto path = qgetenv("PATH");
    const auto restore = qScopeGuard([&] {
        if (dataHome.isNull()) {
            qunsetenv("XDG_DATA_HOME");
        } else {
            qputenv("XDG_DATA_HOME", dataHome);
        }
        qputenv("PATH", path);
    });
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());
    qputenv("PATH", directory.path().toUtf8());
    rhythm_game_qml::DiscordIpcClient::registerLaunchCommand();
    const auto entry = QStringLiteral("discord-1576694108112691300.desktop");
    REQUIRE(QFile::exists(directory.filePath("applications/" + entry)));

    QFile helper(directory.filePath("xdg-mime"));
    REQUIRE(helper.open(QIODevice::WriteOnly));
    helper.write(
      "#!/bin/sh\nprintf '%s\\n' \"$@\" > \"$XDG_DATA_HOME/registered\"\n");
    helper.close();
    REQUIRE(helper.setPermissions(QFile::ReadOwner | QFile::ExeOwner));
    rhythm_game_qml::DiscordIpcClient::registerLaunchCommand();
    const auto expected = "default\n" + entry.toUtf8() +
                          "\nx-scheme-handler/discord-1576694108112691300\n";
    REQUIRE(QTest::qWaitFor([&] {
        QFile record(directory.filePath("registered"));
        return record.open(QIODevice::ReadOnly) && record.readAll() == expected;
    }));
}
#endif
