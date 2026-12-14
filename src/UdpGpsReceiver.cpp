#include "network/UdpGpsReceiver.h"

#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkDatagram>
#include <QRegularExpression>

#include <cmath>
#include <limits>

namespace {
void setError(QString *error, const QString &message)
{
    if (error) *error = message;
}

bool isOptionalFiniteNumber(const QJsonValue &value)
{
    return value.isNull() || (value.isDouble() && std::isfinite(value.toDouble()));
}

std::optional<int> optionalNonNegativeInt(const QJsonValue &value, bool *valid)
{
    if (value.isNull()) return std::nullopt;
    if (!value.isDouble() || !std::isfinite(value.toDouble()) || value.toDouble() < 0.0
        || std::floor(value.toDouble()) != value.toDouble()
        || value.toDouble() > std::numeric_limits<int>::max()) {
        *valid = false;
        return std::nullopt;
    }
    return value.toInt();
}

bool isUtcTimestamp(const QString &value)
{
    static const QRegularExpression format(
        QStringLiteral("^\\d{4}-\\d{2}-\\d{2}T\\d{2}:\\d{2}:\\d{2}\\.\\d{3}Z$"));
    if (!format.match(value).hasMatch()) return false;
    const QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);
    return parsed.isValid() && parsed.offsetFromUtc() == 0;
}
}

UdpGpsReceiver::UdpGpsReceiver(QObject *parent) : QObject(parent)
{
    qRegisterMetaType<GpsTelemetryMessage>();
    connect(&socket_, &QUdpSocket::readyRead, this, &UdpGpsReceiver::readPendingDatagrams);
}

bool UdpGpsReceiver::start(quint16 port, const QHostAddress &senderFilter)
{
    if (socket_.state() == QAbstractSocket::BoundState) return true;
    senderFilter_ = senderFilter;
    if (!socket_.bind(QHostAddress::AnyIPv4, port)) {
        emit errorOccurred(QStringLiteral("Unable to bind GPS receiver on UDP port %1: %2")
                               .arg(port).arg(socket_.errorString()));
        return false;
    }
    return true;
}

bool UdpGpsReceiver::startFromEnvironment()
{
    bool portOk = false;
    const QByteArray portValue = qgetenv("CAMERATELEMETRY_GPS_PORT");
    const uint portNumber = portValue.isEmpty() ? 5005U : portValue.toUInt(&portOk);
    if (!portValue.isEmpty() && (!portOk || portNumber == 0 || portNumber > 65535U)) {
        emit errorOccurred(QStringLiteral("CAMERATELEMETRY_GPS_PORT must be between 1 and 65535."));
        return false;
    }

    QHostAddress sender;
    const QString senderText = QString::fromLocal8Bit(qgetenv("CAMERATELEMETRY_GPS_SENDER_IPV4")).trimmed();
    if (!senderText.isEmpty()
        && (!sender.setAddress(senderText) || sender.protocol() != QAbstractSocket::IPv4Protocol)) {
        emit errorOccurred(QStringLiteral("CAMERATELEMETRY_GPS_SENDER_IPV4 must be an IPv4 address literal."));
        return false;
    }
    return start(static_cast<quint16>(portNumber), sender);
}

bool UdpGpsReceiver::isNewerSequence(quint64 incoming, quint64 current, bool hasCurrent) noexcept
{
    return incoming > 0 && (!hasCurrent || incoming > current);
}

quint16 UdpGpsReceiver::port() const noexcept { return socket_.localPort(); }
bool UdpGpsReceiver::isListening() const noexcept { return socket_.state() == QAbstractSocket::BoundState; }

std::optional<GpsTelemetryMessage> UdpGpsReceiver::parseMessage(const QByteArray &datagram,
                                                                QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(datagram, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        setError(error, QStringLiteral("GPS datagram is not a valid JSON object."));
        return std::nullopt;
    }
    const QJsonObject object = document.object();
    const QStringList requiredFields = {
        QStringLiteral("protocol"), QStringLiteral("schema_version"),
        QStringLiteral("latitude"), QStringLiteral("longitude"),
        QStringLiteral("altitude"), QStringLiteral("fix_quality"),
        QStringLiteral("satellite_count"), QStringLiteral("timestamp"),
        QStringLiteral("sequence"), QStringLiteral("data_source")
    };
    bool exactFields = object.size() == requiredFields.size();
    for (const QString &field : requiredFields) exactFields = exactFields && object.contains(field);
    if (!exactFields) {
        setError(error, QStringLiteral("GPS JSON must contain exactly the ten protocol fields."));
        return std::nullopt;
    }
    if (!object.value(QStringLiteral("protocol")).isString()
        || object.value(QStringLiteral("protocol")).toString() != QStringLiteral("camera-telemetry-gps")
        || !object.value(QStringLiteral("schema_version")).isDouble()
        || object.value(QStringLiteral("schema_version")).toDouble() != 1.0) {
        setError(error, QStringLiteral("GPS protocol identifier or schema_version is invalid."));
        return std::nullopt;
    }

    const QJsonValue latitude = object.value(QStringLiteral("latitude"));
    const QJsonValue longitude = object.value(QStringLiteral("longitude"));
    if (latitude.isNull() != longitude.isNull()) {
        setError(error, QStringLiteral("Latitude and longitude must both be null or both be numbers."));
        return std::nullopt;
    }
    if ((!latitude.isNull() && (!latitude.isDouble() || !std::isfinite(latitude.toDouble())
                                || latitude.toDouble() < -90.0 || latitude.toDouble() > 90.0))
        || (!longitude.isNull() && (!longitude.isDouble() || !std::isfinite(longitude.toDouble())
                                    || longitude.toDouble() < -180.0 || longitude.toDouble() > 180.0))) {
        setError(error, QStringLiteral("GPS coordinates are outside their valid ranges or have invalid types."));
        return std::nullopt;
    }
    if (!isOptionalFiniteNumber(object.value(QStringLiteral("altitude")))) {
        setError(error, QStringLiteral("Altitude must be a finite number or null."));
        return std::nullopt;
    }

    bool integerFieldsValid = true;
    const auto fixQuality = optionalNonNegativeInt(object.value(QStringLiteral("fix_quality")), &integerFieldsValid);
    const auto satellites = optionalNonNegativeInt(object.value(QStringLiteral("satellite_count")), &integerFieldsValid);
    if (!integerFieldsValid) {
        setError(error, QStringLiteral("fix_quality and satellite_count must be non-negative integers or null."));
        return std::nullopt;
    }

    const QString timestamp = object.value(QStringLiteral("timestamp")).toString();
    if (!object.value(QStringLiteral("timestamp")).isString() || !isUtcTimestamp(timestamp)) {
        setError(error, QStringLiteral("timestamp must be UTC ISO 8601 with millisecond precision."));
        return std::nullopt;
    }
    static const QRegularExpression decimalSequence(QStringLiteral("^[0-9]+$"));
    const QJsonValue sequenceValue = object.value(QStringLiteral("sequence"));
    const QString sequence = sequenceValue.toString();
    bool sequenceOk = false;
    const quint64 sequenceNumber = sequence.toULongLong(&sequenceOk, 10);
    if (!sequenceValue.isString() || !decimalSequence.match(sequence).hasMatch()
        || !sequenceOk || sequenceNumber == 0) {
        setError(error, QStringLiteral("sequence must be a positive decimal uint64 string."));
        return std::nullopt;
    }

    const QJsonValue sourceValue = object.value(QStringLiteral("data_source"));
    const QString source = sourceValue.toString();
    if (!sourceValue.isString() || (source != QStringLiteral("gps_sensor")
                                    && source != QStringLiteral("gps_simulated"))) {
        setError(error, QStringLiteral("data_source must be gps_sensor or gps_simulated."));
        return std::nullopt;
    }

    GpsTelemetryMessage message;
    if (!latitude.isNull()) {
        message.latitude = latitude.toDouble();
        message.longitude = longitude.toDouble();
    }
    if (!object.value(QStringLiteral("altitude")).isNull())
        message.altitude = object.value(QStringLiteral("altitude")).toDouble();
    message.fixQuality = fixQuality;
    message.satelliteCount = satellites;
    message.timestamp = timestamp;
    message.sequenceNumber = sequenceNumber;
    message.sequence = sequence;
    message.dataSource = source;
    if (error) error->clear();
    return message;
}

void UdpGpsReceiver::readPendingDatagrams()
{
    while (socket_.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = socket_.receiveDatagram();
        if (!datagram.isValid()) continue;
        if (!senderFilter_.isNull() && datagram.senderAddress() != senderFilter_) continue;

        QString error;
        auto message = parseMessage(datagram.data(), &error);
        if (!message) {
            if (!warningRateLimit_.isValid() || warningRateLimit_.elapsed() >= 5000) {
                warningRateLimit_.restart();
                emit warningOccurred(error);
            }
            continue;
        }
        if (!isNewerSequence(message->sequenceNumber, lastSequence_, hasSequence_)) continue;
        hasSequence_ = true;
        lastSequence_ = message->sequenceNumber;
        emit gpsMessageReceived(*message);
    }
}
