#include "network/UdpVideoReceiver.h"

#include <QNetworkDatagram>

UdpVideoReceiver::UdpVideoReceiver(QObject *parent) : UdpVideoReceiver(CtvdFrameAssembler::Limits{}, parent) {}

UdpVideoReceiver::UdpVideoReceiver(CtvdFrameAssembler::Limits limits, QObject *parent)
    : QObject(parent), assembler_(limits)
{
    connect(&socket_, &QUdpSocket::readyRead, this, &UdpVideoReceiver::readPendingDatagrams);
    cleanupTimer_.setInterval(static_cast<int>(assembler_.limits().cleanupInterval.count()));
    connect(&cleanupTimer_, &QTimer::timeout, this, &UdpVideoReceiver::cleanupIncompleteFrames);
}

bool UdpVideoReceiver::start(quint16 port, const QHostAddress &senderFilter)
{
    senderFilter_ = senderFilter;
    if (!socket_.bind(QHostAddress::AnyIPv4, port)) {
        emit errorOccurred(QStringLiteral("Unable to bind video receiver on UDP port %1: %2")
                               .arg(port).arg(socket_.errorString()));
        return false;
    }
    cleanupTimer_.start();
    emit warningOccurred(QStringLiteral("Waiting for CTVD v1 video on UDP port %1.").arg(socket_.localPort()));
    return true;
}

quint16 UdpVideoReceiver::port() const noexcept { return socket_.localPort(); }
bool UdpVideoReceiver::isListening() const noexcept { return socket_.state() == QAbstractSocket::BoundState; }

void UdpVideoReceiver::readPendingDatagrams()
{
    while (socket_.hasPendingDatagrams()) {
        QNetworkDatagram datagram = socket_.receiveDatagram();
        if (!datagram.isValid()) continue;
        if (!senderFilter_.isNull() && datagram.senderAddress() != senderFilter_) continue;
        auto complete = assembler_.addDatagram(datagram.data());
        if (!complete) {
            if (!assembler_.lastError().isEmpty()
                && (!warningRateLimit_.isValid() || warningRateLimit_.elapsed() >= 5000)) {
                warningRateLimit_.restart();
                emit warningOccurred(assembler_.lastError());
            }
            continue;
        }
        // Serial-number arithmetic prevents late completions replacing a newer frame
        // and remains valid across uint32 frame-ID wraparound.
        const quint32 frameIdDistance = complete->frameId - newestFrameId_;
        if (hasDisplayedFrame_ && (frameIdDistance == 0 || frameIdDistance >= 0x80000000U)) continue;
        newestFrameId_ = complete->frameId;
        hasDisplayedFrame_ = true;
        emit frameReceived(complete->image, complete->frameId, complete->timestampUnixMs);
    }
}

void UdpVideoReceiver::cleanupIncompleteFrames() { assembler_.expire(); }
