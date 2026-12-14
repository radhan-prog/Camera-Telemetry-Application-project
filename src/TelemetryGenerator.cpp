#include "TelemetryGenerator.hpp"

#include <QDateTime>

TelemetryGenerator::TelemetryGenerator(QObject *parent, int staleTimeoutMs)
    : QObject(parent), staleTimeoutMs_(qMax(1, staleTimeoutMs))
{
    freshnessTimer_.setSingleShot(true);
    connect(&freshnessTimer_, &QTimer::timeout, this, &TelemetryGenerator::markStale);
}

QString TelemetryGenerator::gpsStatus() const
{
    if (!hasReceivedMessage_) return QStringLiteral("No GPS data");
    if (stale_) return QStringLiteral("Stale GPS data");
    if (!coordinatesAvailable_ || (fixQualityAvailable_ && fixQuality_ == 0))
        return QStringLiteral("No GPS fix");
    if (!fixQualityAvailable_) return QStringLiteral("GPS fix status unknown");
    return QStringLiteral("GPS fix");
}

QString TelemetryGenerator::lastUpdate() const
{
    const QDateTime parsed = QDateTime::fromString(timestamp_, Qt::ISODateWithMs);
    return parsed.isValid() ? parsed.toLocalTime().toString(QStringLiteral("hh:mm:ss"))
                            : QStringLiteral("--");
}

void TelemetryGenerator::start()
{
    freshnessTimer_.stop();
    hasReceivedMessage_ = false;
    stale_ = false;
    emit telemetryUpdated();
}

void TelemetryGenerator::updateGpsMessage(const GpsTelemetryMessage &message)
{
    coordinatesAvailable_ = message.latitude.has_value() && message.longitude.has_value();
    if (coordinatesAvailable_) {
        latitude_ = *message.latitude;
        longitude_ = *message.longitude;
    }
    altitudeAvailable_ = message.altitude.has_value();
    if (altitudeAvailable_) altitude_ = *message.altitude;
    fixQualityAvailable_ = message.fixQuality.has_value();
    if (fixQualityAvailable_) fixQuality_ = *message.fixQuality;
    satelliteCountAvailable_ = message.satelliteCount.has_value();
    if (satelliteCountAvailable_) satelliteCount_ = *message.satelliteCount;

    timestamp_ = message.timestamp;
    sequence_ = message.sequence;
    dataSource_ = message.dataSource;
    hasReceivedMessage_ = true;
    stale_ = false;
    freshnessTimer_.start(staleTimeoutMs_);
    emit telemetryUpdated();
}

void TelemetryGenerator::markStale()
{
    if (!hasReceivedMessage_ || stale_) return;
    stale_ = true;
    emit telemetryUpdated();
}
