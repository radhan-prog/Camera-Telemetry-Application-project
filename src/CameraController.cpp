#include "CameraController.hpp"

#include <QHostAddress>
#include <QJsonObject>
#include <QTimer>
#include <QtGlobal>

CameraController::CameraController(QObject *parent)
    : QObject(parent)
{
    connect(&receiver_, &UdpVideoReceiver::frameReceived, this,
            [this](const QImage &image, quint32, quint64) { queueFrame(image); });
    connect(&receiver_, &UdpVideoReceiver::errorOccurred, this, &CameraController::errorOccurred);
    connect(&receiver_, &UdpVideoReceiver::warningOccurred, this, &CameraController::warningOccurred);
    connect(&commandClient_, &UdpCommandClient::commandPending, this,
            [this](const QString &id, const QString &name) {
                emit commandStatusChanged(QStringLiteral("Pending: %1 (%2)").arg(name, id),
                                          QStringLiteral("pending"));
            });
    connect(&commandClient_, &UdpCommandClient::commandFinished, this,
            [this](const QString &, const QString &name, const QString &status,
                   const QString &message, const QJsonObject &parameters) {
                emit commandResult(name, status, message);
                const QString label = status == QStringLiteral("success")
                    ? QStringLiteral("Succeeded")
                    : status == QStringLiteral("timeout") ? QStringLiteral("Timed out")
                                                            : QStringLiteral("Failed");
                emit commandStatusChanged(QStringLiteral("%1: %2 — %3").arg(label, name, message), status);
                if (status == QStringLiteral("success") && name == QStringLiteral("camera.set_resolution")) {
                    emit resolutionChanged(parameters.value(QStringLiteral("width")).toInt(),
                                           parameters.value(QStringLiteral("height")).toInt());
                } else if (status != QStringLiteral("success")) {
                    emit warningOccurred(QStringLiteral("%1: %2").arg(label, message));
                }
            });
    connect(&commandClient_, &UdpCommandClient::networkError,
            this, &CameraController::errorOccurred);

    bool portOk = false;
    const QByteArray configuredPort = qgetenv("CAMERATELEMETRY_VIDEO_PORT");
    const uint parsedPort = configuredPort.isEmpty() ? 5004U : configuredPort.toUInt(&portOk);
    if (!configuredPort.isEmpty() && (!portOk || parsedPort == 0 || parsedPort > 65535U)) {
        emit errorOccurred(QStringLiteral("CAMERATELEMETRY_VIDEO_PORT must be between 1 and 65535."));
        return;
    }

    QHostAddress senderFilter;
    const QString configuredSender = QString::fromLocal8Bit(qgetenv("CAMERATELEMETRY_VIDEO_SENDER_IPV4")).trimmed();
    if (!configuredSender.isEmpty()) {
        if (!senderFilter.setAddress(configuredSender)
            || senderFilter.protocol() != QAbstractSocket::IPv4Protocol) {
            emit errorOccurred(QStringLiteral("CAMERATELEMETRY_VIDEO_SENDER_IPV4 must be an IPv4 address literal."));
            return;
        }
    }
    QTimer::singleShot(0, this, [this, parsedPort, senderFilter]() {
        if (receiver_.start(static_cast<quint16>(parsedPort), senderFilter))
            emit stateChanged(QStringLiteral("Waiting for video"));
    });
}

CameraController::~CameraController() = default;

bool CameraController::play()
{
    return !sendRemoteCommand(QStringLiteral("camera.start_stream")).isEmpty();
}

void CameraController::stop()
{
    sendRemoteCommand(QStringLiteral("camera.stop_stream"));
}

void CameraController::pause()
{
    sendRemoteCommand(QStringLiteral("camera.pause_stream"));
}

void CameraController::resume()
{
    sendRemoteCommand(QStringLiteral("camera.resume_stream"));
}

void CameraController::forward()
{
    sendRemoteCommand(QStringLiteral("camera.forward"));
}

void CameraController::rewind()
{
    sendRemoteCommand(QStringLiteral("camera.rewind"));
}

void CameraController::goLive()
{
    sendRemoteCommand(QStringLiteral("camera.go_live"));
}

bool CameraController::setResolution(int width, int height)
{
    const bool supported = (width == 640 && height == 480)
        || (width == 1280 && height == 720) || (width == 1920 && height == 1080);
    if (!supported) {
        emit errorOccurred(QStringLiteral("Unsupported resolution. Choose 640 x 480, 1280 x 720, or 1920 x 1080."));
        return false;
    }
    return !sendRemoteCommand(QStringLiteral("camera.set_resolution"),
                              {{QStringLiteral("width"), width},
                               {QStringLiteral("height"), height}}).isEmpty();
}

QString CameraController::sendRemoteCommand(const QString &commandName,
                                            const QJsonObject &parameters)
{
    return commandClient_.sendCommand(commandName, parameters);
}

void CameraController::queueFrame(const QImage &frame)
{
    pendingFrame_ = frame;
    if (frameDeliveryQueued_) return;
    frameDeliveryQueued_ = true;
    QTimer::singleShot(0, this, &CameraController::deliverNewestFrame);
}

void CameraController::deliverNewestFrame()
{
    frameDeliveryQueued_ = false;
    if (!pendingFrame_.isNull()) emit frameReady(pendingFrame_);
    pendingFrame_ = QImage();
    if (receiver_.isListening()) {
        emit stateChanged(QStringLiteral("Receiving"));
    }
}
