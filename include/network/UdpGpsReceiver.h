#pragma once

#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonObject>
#include <QObject>
#include <QUdpSocket>

#include <optional>

struct GpsTelemetryMessage
{
    std::optional<double> latitude;
    std::optional<double> longitude;
    std::optional<double> altitude;
    std::optional<int> fixQuality;
    std::optional<int> satelliteCount;
    QString timestamp;
    quint64 sequenceNumber = 0;
    QString sequence;
    QString dataSource;
};
Q_DECLARE_METATYPE(GpsTelemetryMessage)

class UdpGpsReceiver : public QObject
{
    Q_OBJECT
public:
    explicit UdpGpsReceiver(QObject *parent = nullptr);
    bool start(quint16 port = 5005, const QHostAddress &senderFilter = QHostAddress());
    bool startFromEnvironment();
    quint16 port() const noexcept;
    bool isListening() const noexcept;

    static std::optional<GpsTelemetryMessage> parseMessage(const QByteArray &datagram,
                                                            QString *error = nullptr);
    static bool isNewerSequence(quint64 incoming, quint64 current, bool hasCurrent) noexcept;

signals:
    void gpsMessageReceived(const GpsTelemetryMessage &message);
    void errorOccurred(const QString &message);
    void warningOccurred(const QString &message);

private slots:
    void readPendingDatagrams();

private:
    QUdpSocket socket_;
    QHostAddress senderFilter_;
    quint64 lastSequence_ = 0;
    bool hasSequence_ = false;
    QElapsedTimer warningRateLimit_;
};
