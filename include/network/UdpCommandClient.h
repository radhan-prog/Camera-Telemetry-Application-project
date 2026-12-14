#pragma once

#include <QHostAddress>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

#include <optional>

struct CommandAckMessage
{
    QString commandId;
    QString status;
    QString statusMessage;
};

class UdpCommandClient : public QObject
{
    Q_OBJECT
public:
    explicit UdpCommandClient(QObject *parent = nullptr);
    ~UdpCommandClient() override;

    bool configure(const QHostAddress &targetIpv4, quint16 targetPort = 5006,
                   int acknowledgementTimeoutMs = 5000,
                   const QHostAddress &localBindAddress = QHostAddress::AnyIPv4,
                   quint16 localPort = 0, QString *error = nullptr);
    bool configureFromEnvironment(QString *error = nullptr);
    QString sendCommand(const QString &commandName, const QJsonObject &parameters = {});
    quint16 localPort() const noexcept;
    int pendingCommandCount() const noexcept;

    static QByteArray createCommandJson(const QString &commandId,
                                        const QString &commandName,
                                        const QJsonObject &parameters = {});
    static std::optional<CommandAckMessage> parseAcknowledgement(const QByteArray &datagram,
                                                                  QString *error = nullptr);

signals:
    void commandPending(const QString &commandId, const QString &commandName);
    void commandFinished(const QString &commandId, const QString &commandName,
                         const QString &status, const QString &message,
                         const QJsonObject &parameters);
    void networkError(const QString &message);

private slots:
    void readPendingDatagrams();

private:
    struct PendingCommand {
        QString commandName;
        QJsonObject parameters;
        QTimer *timeout = nullptr;
    };
    void finishCommand(const QString &commandId, const QString &status, const QString &message);

    QUdpSocket socket_;
    QHostAddress targetAddress_;
    quint16 targetPort_ = 5006;
    int acknowledgementTimeoutMs_ = 5000;
    bool configured_ = false;
    QString configurationError_;
    QHash<QString, PendingCommand> pending_;
};
