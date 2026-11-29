#ifndef RHYTHMGAME_DISCORDIPCCLIENT_H
#define RHYTHMGAME_DISCORDIPCCLIENT_H

#include <QJsonObject>
#include <QLocalSocket>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace rhythm_game_qml {

class DiscordIpcClient : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QJsonObject activity READ activity WRITE setActivity NOTIFY
                 activityChanged)

  public:
    explicit DiscordIpcClient(QObject* parent = nullptr);
    DiscordIpcClient(QStringList endpoints, QObject* parent);
    ~DiscordIpcClient() override;
    static void registerLaunchCommand();
    auto activity() const -> QJsonObject { return currentActivity; }
    void setActivity(const QJsonObject& value);

  signals:
    void activityChanged();
    void joinRequested(const QString& roomId);

  private:
    void connectToDiscord();
    void retry();
    void sendHandshake();
    void readFrames();
    void sendFrame(quint32 opcode, const QByteArray& payload);
    void sendActivity(const QJsonValue& value);

    QLocalSocket socket;
    QTimer reconnect;
    QTimer handshakeTimeout;
    QTimer publish;
    QJsonObject currentActivity;
    const QStringList endpoints;
    qsizetype nextEndpoint = 0;
    bool ready = false;
};
} // namespace rhythm_game_qml

#endif
