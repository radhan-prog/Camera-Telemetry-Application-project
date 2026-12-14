#pragma once

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QVector>

#include <chrono>
#include <optional>

class CtvdFrameAssembler
{
public:
    using Clock = std::chrono::steady_clock;
    struct Limits {
        qsizetype maximumFrameBytes = 2 * 1024 * 1024;
        qsizetype maximumPayloadBytes = 1200;
        int maximumIncompleteFrames = 32;
        std::chrono::milliseconds incompleteTimeout{250};
        std::chrono::milliseconds cleanupInterval{500};
        qsizetype maximumBufferedBytes = 32 * 2 * 1024 * 1024;
    };
    struct Packet {
        quint32 frameId = 0;
        quint16 chunkIndex = 0;
        quint16 totalChunks = 0;
        quint64 timestampUnixMs = 0;
        QByteArray payload;
    };
    struct CompletedFrame {
        quint32 frameId = 0;
        quint64 timestampUnixMs = 0;
        QByteArray jpeg;
        QImage image;
    };

    CtvdFrameAssembler();
    explicit CtvdFrameAssembler(Limits limits);
    std::optional<CompletedFrame> addDatagram(const QByteArray &datagram,
                                               Clock::time_point now = Clock::now());
    void expire(Clock::time_point now = Clock::now());
    qsizetype bufferedBytes() const noexcept { return bufferedBytes_; }
    int incompleteFrameCount() const noexcept { return frames_.size(); }
    const QString &lastError() const noexcept { return lastError_; }
    const Limits &limits() const noexcept { return limits_; }

private:
    struct Frame {
        quint16 totalChunks = 0;
        quint64 timestampUnixMs = 0;
        QVector<QByteArray> chunks;
        QVector<bool> received;
        int receivedCount = 0;
        qsizetype bytes = 0;
        Clock::time_point created;
    };
    bool parse(const QByteArray &datagram, Packet *packet, QString *error) const;
    void discard(quint32 frameId);
    void setError(const QString &error);

    Limits limits_;
    QHash<quint32, Frame> frames_;
    qsizetype bufferedBytes_ = 0;
    QString lastError_;
};
