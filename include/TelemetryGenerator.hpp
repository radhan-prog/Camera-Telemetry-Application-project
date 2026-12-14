#pragma once

#include "network/UdpGpsReceiver.h"

#include <QObject>
#include <QTimer>

class TelemetryGenerator : public QObject
{
    Q_OBJECT
    Q_PROPERTY(double temperature READ temperature NOTIFY telemetryUpdated)
    Q_PROPERTY(bool temperatureAvailable READ temperatureAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(int speed READ speed NOTIFY telemetryUpdated)
    Q_PROPERTY(bool speedAvailable READ speedAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(double latitude READ latitude NOTIFY telemetryUpdated)
    Q_PROPERTY(double longitude READ longitude NOTIFY telemetryUpdated)
    Q_PROPERTY(bool coordinatesAvailable READ coordinatesAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(double altitude READ altitude NOTIFY telemetryUpdated)
    Q_PROPERTY(bool altitudeAvailable READ altitudeAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(int fixQuality READ fixQuality NOTIFY telemetryUpdated)
    Q_PROPERTY(bool fixQualityAvailable READ fixQualityAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(int satelliteCount READ satelliteCount NOTIFY telemetryUpdated)
    Q_PROPERTY(bool satelliteCountAvailable READ satelliteCountAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(int motorRpm READ motorRpm NOTIFY telemetryUpdated)
    Q_PROPERTY(bool motorRpmAvailable READ motorRpmAvailable NOTIFY telemetryUpdated)
    Q_PROPERTY(QString timestamp READ timestamp NOTIFY telemetryUpdated)
    Q_PROPERTY(QString sequence READ sequence NOTIFY telemetryUpdated)
    Q_PROPERTY(QString dataSource READ dataSource NOTIFY telemetryUpdated)
    Q_PROPERTY(QString gpsStatus READ gpsStatus NOTIFY telemetryUpdated)
    Q_PROPERTY(bool gpsStale READ gpsStale NOTIFY telemetryUpdated)
    Q_PROPERTY(QString lastUpdate READ lastUpdate NOTIFY telemetryUpdated)

public:
    explicit TelemetryGenerator(QObject *parent = nullptr, int staleTimeoutMs = 3000);

    double temperature() const { return 0.0; }
    bool temperatureAvailable() const { return false; }
    int speed() const { return 0; }
    bool speedAvailable() const { return false; }
    double latitude() const { return latitude_; }
    double longitude() const { return longitude_; }
    bool coordinatesAvailable() const { return coordinatesAvailable_; }
    double altitude() const { return altitude_; }
    bool altitudeAvailable() const { return altitudeAvailable_; }
    int fixQuality() const { return fixQuality_; }
    bool fixQualityAvailable() const { return fixQualityAvailable_; }
    int satelliteCount() const { return satelliteCount_; }
    bool satelliteCountAvailable() const { return satelliteCountAvailable_; }
    int motorRpm() const { return 0; }
    bool motorRpmAvailable() const { return false; }
    QString timestamp() const { return timestamp_; }
    QString sequence() const { return sequence_; }
    QString dataSource() const { return dataSource_; }
    QString gpsStatus() const;
    bool gpsStale() const { return stale_; }
    QString lastUpdate() const;

    void start();

public slots:
    void updateGpsMessage(const GpsTelemetryMessage &message);

signals:
    void telemetryUpdated();

private slots:
    void markStale();

private:
    QTimer freshnessTimer_;
    int staleTimeoutMs_ = 3000;
    double latitude_ = 0.0;
    double longitude_ = 0.0;
    double altitude_ = 0.0;
    int fixQuality_ = 0;
    int satelliteCount_ = 0;
    bool coordinatesAvailable_ = false;
    bool altitudeAvailable_ = false;
    bool fixQualityAvailable_ = false;
    bool satelliteCountAvailable_ = false;
    bool hasReceivedMessage_ = false;
    bool stale_ = false;
    QString timestamp_;
    QString sequence_;
    QString dataSource_;
};
