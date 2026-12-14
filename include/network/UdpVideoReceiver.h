#pragma once

#include "network/CtvdFrameAssembler.h"

#include <QObject>
#include <QHostAddress>
#include <QElapsedTimer>
#include <QTimer>
#include <QUdpSocket>

class UdpVideoReceiver : public QObject
{
    Q_OBJECT
public:
    explicit UdpVideoReceiver(QObject *parent = nullptr);
    UdpVideoReceiver(CtvdFrameAssembler::Limits limits, QObject *parent);
    bool start(quint16 port = 5004, const QHostAddress &senderFilter = QHostAddress());
    quint16 port() const noexcept;
    bool isListening() const noexcept;

signals:
    void frameReceived(const QImage &image, quint32 frameId, quint64 timestampUnixMs);
    void errorOccurred(const QString &message);
    void warningOccurred(const QString &message);

private slots:
    void readPendingDatagrams();
    void cleanupIncompleteFrames();

private:
    QUdpSocket socket_;
    QTimer cleanupTimer_;
    CtvdFrameAssembler assembler_;
    QHostAddress senderFilter_;
    quint32 newestFrameId_ = 0;
    bool hasDisplayedFrame_ = false;
    QElapsedTimer warningRateLimit_;
};
