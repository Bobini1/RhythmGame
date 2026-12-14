#include "DiscordIpcClient.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QUuid>
#include <QRegularExpression>
#ifdef Q_OS_WIN
#include <QSettings>
#elif defined(Q_OS_LINUX)
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#endif
#include <QtEndian>
#include <utility>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace qml {
namespace {
// https://docs.discord.com/developers/topics/rpc#rpc-over-ipc
enum Opcode : quint32
{
    Handshake,
    Frame,
    Close,
    Ping,
    Pong
};
constexpr auto ApplicationId = "1576694108112691300";
constexpr int EndpointCount = 10;
constexpr quint32 MaxPayload = 64 * 1024;

QString
endpoint(int index)
{
    const auto name = QStringLiteral("discord-ipc-%1").arg(index);
#ifdef Q_OS_WIN
    return name;
#else
    for (const auto* variable :
         { "XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP" }) {
        const auto directory = qEnvironmentVariable(variable);
        if (!directory.isEmpty()) {
            return QDir(directory).filePath(name);
        }
    }
    return QDir(QStringLiteral("/tmp")).filePath(name);
#endif
}

QStringList
discordEndpoints()
{
    QStringList names;
    for (int i = 0; i < EndpointCount; ++i) {
        names.append(endpoint(i));
    }
    return names;
}

QString
activityText(const QString& value)
{
    auto bytes = value.simplified().toUtf8();
    constexpr int limit = 128;
    if (bytes.size() > limit) {
        auto end = limit;
        while ((static_cast<unsigned char>(bytes[end]) & 0xc0) == 0x80) {
            --end;
        }
        bytes.truncate(end);
    }
    return QString::fromUtf8(bytes);
}
} // namespace

DiscordIpcClient::DiscordIpcClient(QObject* parent)
  : DiscordIpcClient(discordEndpoints(), parent)
{
}

DiscordIpcClient::DiscordIpcClient(QStringList initialEndpoints,
                                   QObject* parent)
  : QObject(parent)
  , endpoints(std::move(initialEndpoints))
{
    reconnect.setSingleShot(true);
    handshakeTimeout.setSingleShot(true);
    publish.setSingleShot(true);
    socket.setReadBufferSize(MaxPayload + 8);
    connect(
      &reconnect, &QTimer::timeout, this, &DiscordIpcClient::connectToDiscord);
    connect(
      &handshakeTimeout, &QTimer::timeout, this, &DiscordIpcClient::retry);
    connect(
      &socket, &QLocalSocket::errorOccurred, this, &DiscordIpcClient::retry);
    connect(
      &socket, &QLocalSocket::disconnected, this, &DiscordIpcClient::retry);
    connect(
      &socket, &QLocalSocket::readyRead, this, &DiscordIpcClient::readFrames);
    connect(&socket,
            &QLocalSocket::connected,
            this,
            &DiscordIpcClient::sendHandshake);
    connect(&publish, &QTimer::timeout, this, [this] {
        sendActivity(currentActivity);
    });
    if (!this->endpoints.isEmpty()) {
        reconnect.start(0);
    }
}

DiscordIpcClient::~DiscordIpcClient()
{
    disconnect(&socket, nullptr, this, nullptr);
    if (ready) {
        sendActivity(QJsonValue::Null);
        socket.flush();
    }
}

void
DiscordIpcClient::registerLaunchCommand()
{
    // Desktop Discord opens this scheme, then delivers the room ID over IPC.
    const auto scheme =
      QStringLiteral("discord-") + QString::fromLatin1(ApplicationId);
#ifdef Q_OS_WIN
    const auto executable =
      QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    QSettings handler(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\") +
                        scheme,
                      QSettings::NativeFormat);
    handler.setValue("Default", "URL:RhythmGame Arena");
    handler.setValue("URL Protocol", QStringLiteral(""));
    handler.setValue("shell/open/command/Default",
                     QStringLiteral("\"%1\"").arg(executable));
    handler.sync();
    if (handler.status() != QSettings::NoError) {
        qWarning() << "Could not register Discord's RhythmGame launch command";
    }
#elif defined(Q_OS_LINUX)
    const QDir bin(QCoreApplication::applicationDirPath());
    auto executable = QCoreApplication::applicationFilePath();
    // Bundled Linux releases and Nix packages supply launch wrappers.
    for (const auto& name :
         { QStringLiteral("RhythmGame.sh"), QStringLiteral("RhythmGame") }) {
        const QFileInfo wrapper(bin.filePath(name));
        if (wrapper.isExecutable() && wrapper.isFile()) {
            executable = wrapper.absoluteFilePath();
            break;
        }
    }
    if (executable.contains('\n') || executable.contains('\r')) {
        return;
    }
    // Desktop-entry string escaping is decoded before Exec argument quoting.
    for (const QChar ch : QStringLiteral("\\\"$\x60")) {
        executable.replace(ch, QStringLiteral("\\") + ch);
    }
    executable.replace('\\', "\\\\").replace('%', "%%");
    const QDir applications(
      QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation));
    const auto filename = scheme + ".desktop";
    const auto contents =
      QStringLiteral(
        "[Desktop Entry]\nType=Application\nName=RhythmGame Arena\n"
        "NoDisplay=true\nExec=\"%1\" %u\nMimeType=x-scheme-handler/%2;\n")
        .arg(executable, scheme)
        .toUtf8();
    QFile current(applications.filePath(filename));
    if (!current.open(QIODevice::ReadOnly) || current.readAll() != contents) {
        current.close();
        QSaveFile file(current.fileName());
        if (!applications.mkpath(".") || !file.open(QIODevice::WriteOnly) ||
            file.write(contents) != contents.size() || !file.commit()) {
            qWarning() << "Could not write Discord's RhythmGame desktop entry";
            return;
        }
    }
    if (!QProcess::startDetached(
          QStringLiteral("xdg-mime"),
          { QStringLiteral("default"),
            filename,
            QStringLiteral("x-scheme-handler/") + scheme })) {
        qWarning() << "Could not register Discord's RhythmGame launch command";
    }
#endif
}

void
DiscordIpcClient::connectToDiscord()
{
    const auto& name = endpoints.at(nextEndpoint);
    nextEndpoint = (nextEndpoint + 1) % endpoints.size();
    handshakeTimeout.start(5000);
#ifdef Q_OS_WIN
    // QLocalSocket::connectToServer waits up to five seconds for a busy pipe.
    // Probe once so contention cannot stall gameplay.
    const auto pipeName = QStringLiteral(R"(\\.\pipe\)") + name;
    const auto handle = CreateFileW(
      reinterpret_cast<LPCWSTR>(pipeName.utf16()),
      GENERIC_READ | GENERIC_WRITE,
      0,
      nullptr,
      OPEN_EXISTING,
      FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS,
      nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        retry();
        return;
    }
    if (!socket.setSocketDescriptor(reinterpret_cast<qintptr>(handle))) {
        CloseHandle(handle);
        retry();
        return;
    }
    sendHandshake();
#else
    socket.connectToServer(name);
#endif
}

void
DiscordIpcClient::sendHandshake()
{
    sendFrame(
      Handshake,
      QJsonDocument(QJsonObject{ { "v", 1 }, { "client_id", ApplicationId } })
        .toJson(QJsonDocument::Compact));
}

void
DiscordIpcClient::retry()
{
    if (reconnect.isActive()) {
        return;
    }
    if (ready) {
        nextEndpoint = 0;
    }
    ready = false;
    publish.stop();
    handshakeTimeout.stop();
    reconnect.start(nextEndpoint == 0 ? 15000 : 0);
    socket.abort();
}

void
DiscordIpcClient::setActivity(const QJsonObject& value)
{
    auto sanitized = value;
    for (const auto* key : { "details", "state" }) {
        const auto text = activityText(value.value(key).toString());
        if (text.isEmpty()) {
            sanitized.remove(key);
        } else {
            sanitized.insert(key, text);
        }
    }
    if (currentActivity != sanitized) {
        currentActivity = sanitized;
        emit activityChanged();
        if (ready && !publish.isActive()) {
            // Coalesce rapid navigation and course transitions into the latest
            // state.
            publish.start(2200);
        }
    }
}

void
DiscordIpcClient::sendFrame(quint32 opcode, const QByteArray& payload)
{
    QByteArray packet(8, Qt::Uninitialized);
    qToLittleEndian(opcode, packet.data());
    qToLittleEndian(static_cast<quint32>(payload.size()), packet.data() + 4);
    socket.write(packet + payload);
}

void
DiscordIpcClient::sendActivity(const QJsonValue& value)
{
    const QJsonObject args{ { "pid", QCoreApplication::applicationPid() },
                            { "activity", value } };
    const QJsonObject command{
        { "cmd", "SET_ACTIVITY" },
        { "args", args },
        { "nonce", QUuid::createUuid().toString(QUuid::WithoutBraces) }
    };
    sendFrame(Frame, QJsonDocument(command).toJson(QJsonDocument::Compact));
}

void
DiscordIpcClient::readFrames()
{
    while (socket.bytesAvailable() >= 8) {
        const auto header = socket.peek(8);
        const auto opcode = qFromLittleEndian<quint32>(header.constData());
        const auto size = qFromLittleEndian<quint32>(header.constData() + 4);
        if (size > MaxPayload || opcode == Close) {
            retry();
            return;
        }
        if (socket.bytesAvailable() < 8 + size) {
            return;
        }
        socket.read(8);
        const auto payload = socket.read(size);
        if (opcode == Ping) {
            sendFrame(Pong, payload);
        } else if (opcode == Frame) {
            const auto message = QJsonDocument::fromJson(payload).object();
            const auto event = message.value("evt");
            if (!ready && event == "READY") {
                ready = true;
                handshakeTimeout.stop();
                const QJsonObject subscribe{ { "cmd", "SUBSCRIBE" },
                                             { "evt", "ACTIVITY_JOIN" },
                                             { "nonce",
                                               QUuid::createUuid().toString(
                                                 QUuid::WithoutBraces) } };
                sendFrame(
                  Frame,
                  QJsonDocument(subscribe).toJson(QJsonDocument::Compact));
                sendActivity(currentActivity);
            } else if (ready && event == "ACTIVITY_JOIN" &&
                       message.value("cmd") == "DISPATCH") {
                const auto id =
                  message.value("data").toObject().value("secret").toString();
                static const QRegularExpression roomId(
                  QStringLiteral("\\A[A-Za-z0-9._:-]{1,128}\\z"));
                if (roomId.match(id).hasMatch()) {
                    emit joinRequested(id);
                }
            } else if (event == "ERROR") {
                qWarning() << "Discord Rich Presence:"
                           << message.value("data")
                                .toObject()
                                .value("message")
                                .toString();
            }
        }
    }
}
} // namespace qml
