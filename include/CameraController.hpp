#pragma once

#include <QImage>
#include <QObject>
#include "network/UdpCommandClient.h"
#include "network/UdpVideoReceiver.h"

class CameraController : public QObject
{
    Q_OBJECT

public:
    explicit CameraController(QObject *parent = nullptr);
    ~CameraController() override;

public slots:
    bool play();
    void stop();
    void pause();
    void resume();
    void forward();
    void rewind();
    void goLive();
    bool setResolution(int width, int height);

signals:
    void frameReady(const QImage &frame);
    void errorOccurred(const QString &message);
    void warningOccurred(const QString &message);
    void resolutionChanged(int width, int height);
    void stateChanged(const QString &state);
    void commandStatusChanged(const QString &message, const QString &status);
    void commandResult(const QString &commandName, const QString &status, const QString &message);

private:
    UdpVideoReceiver receiver_;
    UdpCommandClient commandClient_;
    QImage pendingFrame_;
    bool frameDeliveryQueued_ = false;

    void queueFrame(const QImage &frame);
    void deliverNewestFrame();
    QString sendRemoteCommand(const QString &commandName, const QJsonObject &parameters = {});
};
