#include "network/CtvdFrameAssembler.h"

#include <QtEndian>

#include <algorithm>

namespace {
constexpr qsizetype HeaderSize = 32;
quint16 readU16(const char *p) { return qFromBigEndian<quint16>(reinterpret_cast<const uchar *>(p)); }
quint32 readU32(const char *p) { return qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(p)); }
quint64 readU64(const char *p) { return qFromBigEndian<quint64>(reinterpret_cast<const uchar *>(p)); }
}

CtvdFrameAssembler::CtvdFrameAssembler() : CtvdFrameAssembler(Limits{}) {}

CtvdFrameAssembler::CtvdFrameAssembler(Limits limits) : limits_(limits)
{
    limits_.maximumFrameBytes = std::clamp<qsizetype>(limits_.maximumFrameBytes, 1, 2 * 1024 * 1024);
    limits_.maximumPayloadBytes = std::clamp<qsizetype>(limits_.maximumPayloadBytes, 1, 1200);
    limits_.maximumIncompleteFrames = qBound(1, limits_.maximumIncompleteFrames, 32);
    limits_.maximumBufferedBytes = std::clamp<qsizetype>(limits_.maximumBufferedBytes,
        limits_.maximumFrameBytes, limits_.maximumFrameBytes * limits_.maximumIncompleteFrames);
    if (limits_.incompleteTimeout.count() <= 0)
        limits_.incompleteTimeout = std::chrono::milliseconds(250);
    if (limits_.cleanupInterval.count() <= 0)
        limits_.cleanupInterval = std::chrono::milliseconds(500);
}

void CtvdFrameAssembler::setError(const QString &error) { lastError_ = error; }

bool CtvdFrameAssembler::parse(const QByteArray &d, Packet *p, QString *error) const
{
    auto fail = [error](const QString &message) { if (error) *error = message; return false; };
    if (d.size() < HeaderSize) return fail(QStringLiteral("CTVD datagram is shorter than its 32-byte header."));
    if (d.left(4) != QByteArrayLiteral("CTVD")) return fail(QStringLiteral("Invalid CTVD magic."));
    if (static_cast<quint8>(d[4]) != 1) return fail(QStringLiteral("Unsupported CTVD version."));
    if (static_cast<quint8>(d[5]) != 0) return fail(QStringLiteral("Unsupported CTVD flags."));
    if (readU16(d.constData() + 6) != HeaderSize) return fail(QStringLiteral("Invalid CTVD header length."));
    const quint16 payloadSize = readU16(d.constData() + 24);
    if (payloadSize == 0 || payloadSize > limits_.maximumPayloadBytes)
        return fail(QStringLiteral("Invalid CTVD JPEG payload length."));
    if (d.size() != HeaderSize + payloadSize) return fail(QStringLiteral("CTVD payload length does not match datagram size."));
    // Laptop2SensorService documents these reserved bytes as ignored by receivers.
    p->frameId = readU32(d.constData() + 8);
    p->chunkIndex = readU16(d.constData() + 12);
    p->totalChunks = readU16(d.constData() + 14);
    p->timestampUnixMs = readU64(d.constData() + 16);
    p->payload = d.mid(HeaderSize, payloadSize);
    if (p->totalChunks == 0) return fail(QStringLiteral("CTVD total_chunks is zero."));
    const quint32 maxChunks = static_cast<quint32>((limits_.maximumFrameBytes + limits_.maximumPayloadBytes - 1) / limits_.maximumPayloadBytes);
    if (p->totalChunks > maxChunks || p->chunkIndex >= p->totalChunks)
        return fail(QStringLiteral("CTVD chunk index or total_chunks is invalid."));
    if (p->chunkIndex + 1 < p->totalChunks && payloadSize != limits_.maximumPayloadBytes)
        return fail(QStringLiteral("Non-final CTVD chunk has an invalid payload size."));
    return true;
}

void CtvdFrameAssembler::discard(quint32 id)
{
    auto it = frames_.find(id);
    if (it == frames_.end()) return;
    bufferedBytes_ -= it->bytes;
    frames_.erase(it);
}

void CtvdFrameAssembler::expire(Clock::time_point now)
{
    for (auto it = frames_.begin(); it != frames_.end();) {
        if (now - it->created >= limits_.incompleteTimeout) {
            bufferedBytes_ -= it->bytes;
            it = frames_.erase(it);
        } else ++it;
    }
}

std::optional<CtvdFrameAssembler::CompletedFrame> CtvdFrameAssembler::addDatagram(
    const QByteArray &datagram, Clock::time_point now)
{
    lastError_.clear();
    expire(now);
    Packet p;
    QString error;
    if (!parse(datagram, &p, &error)) { setError(error); return std::nullopt; }

    auto it = frames_.find(p.frameId);
    if (it == frames_.end()) {
        while (frames_.size() >= limits_.maximumIncompleteFrames
               || bufferedBytes_ + p.payload.size() > limits_.maximumBufferedBytes) {
            if (frames_.isEmpty()) { setError(QStringLiteral("CTVD buffer limit exceeded.")); return std::nullopt; }
            auto oldest = frames_.begin();
            for (auto candidate = frames_.begin(); candidate != frames_.end(); ++candidate)
                if (candidate->created < oldest->created) oldest = candidate;
            discard(oldest.key());
        }
        Frame f;
        f.totalChunks = p.totalChunks;
        f.timestampUnixMs = p.timestampUnixMs;
        f.chunks.resize(p.totalChunks);
        f.received.fill(false, p.totalChunks);
        f.created = now;
        it = frames_.insert(p.frameId, std::move(f));
    } else if (it->totalChunks != p.totalChunks || it->timestampUnixMs != p.timestampUnixMs) {
        discard(p.frameId);
        setError(QStringLiteral("Inconsistent CTVD metadata for frame."));
        return std::nullopt;
    }

    if (it->received[p.chunkIndex]) return std::nullopt;
    if (it->bytes + p.payload.size() > limits_.maximumFrameBytes
        || bufferedBytes_ + p.payload.size() > limits_.maximumBufferedBytes) {
        discard(p.frameId);
        setError(QStringLiteral("CTVD frame exceeds configured size or memory limit."));
        return std::nullopt;
    }
    it->chunks[p.chunkIndex] = std::move(p.payload);
    it->received[p.chunkIndex] = true;
    ++it->receivedCount;
    it->bytes += it->chunks[p.chunkIndex].size();
    bufferedBytes_ += it->chunks[p.chunkIndex].size();
    if (it->receivedCount != it->totalChunks) return std::nullopt;

    CompletedFrame result;
    result.frameId = p.frameId;
    result.timestampUnixMs = it->timestampUnixMs;
    result.jpeg.reserve(static_cast<int>(it->bytes));
    for (const QByteArray &chunk : it->chunks) result.jpeg.append(chunk);
    bufferedBytes_ -= it->bytes;
    frames_.erase(it);
    if (result.jpeg.isEmpty() || result.jpeg.size() > limits_.maximumFrameBytes) {
        setError(QStringLiteral("Reassembled CTVD frame has an invalid size."));
        return std::nullopt;
    }
    if (!result.image.loadFromData(result.jpeg, "JPEG") || result.image.isNull()) {
        setError(QStringLiteral("Reassembled CTVD frame is not a valid JPEG image."));
        return std::nullopt;
    }
    return result;
}
