#include "TelemetryGenerator.hpp"
#include "network/UdpGpsReceiver.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

namespace {
QJsonObject validObject(const QString &sequence = QStringLiteral("1"),
                        const QString &source = QStringLiteral("gps_sensor"))
{
    return {{QStringLiteral("protocol"), QStringLiteral("camera-telemetry-gps")},
            {QStringLiteral("schema_version"), 1},
            {QStringLiteral("latitude"), 12.9716},
            {QStringLiteral("longitude"), 77.5946},
            {QStringLiteral("altitude"), 920.5},
            {QStringLiteral("fix_quality"), 1},
            {QStringLiteral("satellite_count"), 8},
            {QStringLiteral("timestamp"), QStringLiteral("2026-12-14T10:00:00.123Z")},
            {QStringLiteral("sequence"), sequence},
            {QStringLiteral("data_source"), source}};
}

QByteArray json(const QJsonObject &object = validObject())
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

}

class UdpGpsReceiverTests : public QObject
{
    Q_OBJECT
private slots:
    void parsesValidGpsJson();
    void rejectsInvalidJsonAndIdentity_data();
    void rejectsInvalidJsonAndIdentity();
    void rejectsMissingFieldsAndTypes_data();
    void rejectsMissingFieldsAndTypes();
    void rejectsInvalidCoordinates_data();
    void rejectsInvalidCoordinates();
    void acceptsNullOptionalsAndPairedNullCoordinates();
    void acceptsBothDataSources();
    void sequenceHandlingRejectsOldAndDuplicateMessages();
    void staleStateAndInvalidMessageDoesNotRefreshIt();
};

void UdpGpsReceiverTests::parsesValidGpsJson()
{
    auto parsed = UdpGpsReceiver::parseMessage(json());
    QVERIFY(parsed.has_value());
    QCOMPARE(*parsed->latitude, 12.9716);
    QCOMPARE(*parsed->longitude, 77.5946);
    QCOMPARE(*parsed->altitude, 920.5);
    QCOMPARE(*parsed->fixQuality, 1);
    QCOMPARE(*parsed->satelliteCount, 8);
    QCOMPARE(parsed->timestamp, QStringLiteral("2026-12-14T10:00:00.123Z"));
    QCOMPARE(parsed->sequenceNumber, quint64(1));
    QCOMPARE(parsed->dataSource, QStringLiteral("gps_sensor"));
}

void UdpGpsReceiverTests::rejectsInvalidJsonAndIdentity_data()
{
    QTest::addColumn<QByteArray>("datagram");
    QTest::newRow("invalid JSON") << QByteArrayLiteral("{not-json");
    auto wrongProtocol = validObject();
    wrongProtocol.insert(QStringLiteral("protocol"), QStringLiteral("other"));
    QTest::newRow("wrong protocol") << json(wrongProtocol);
    auto wrongVersion = validObject();
    wrongVersion.insert(QStringLiteral("schema_version"), 2);
    QTest::newRow("unsupported version") << json(wrongVersion);
}

void UdpGpsReceiverTests::rejectsInvalidJsonAndIdentity()
{
    QFETCH(QByteArray, datagram);
    QString error;
    QVERIFY(!UdpGpsReceiver::parseMessage(datagram, &error));
    QVERIFY(!error.isEmpty());
}

void UdpGpsReceiverTests::rejectsMissingFieldsAndTypes_data()
{
    QTest::addColumn<QJsonObject>("object");
    auto missing = validObject();
    missing.remove(QStringLiteral("satellite_count"));
    QTest::newRow("missing field") << missing;
    auto badLatitude = validObject();
    badLatitude.insert(QStringLiteral("latitude"), QStringLiteral("12.9"));
    QTest::newRow("latitude type") << badLatitude;
    auto badAltitude = validObject();
    badAltitude.insert(QStringLiteral("altitude"), QStringLiteral("high"));
    QTest::newRow("altitude type") << badAltitude;
    auto badFix = validObject();
    badFix.insert(QStringLiteral("fix_quality"), 1.5);
    QTest::newRow("fix quality type") << badFix;
    auto badTimestamp = validObject();
    badTimestamp.insert(QStringLiteral("timestamp"), QStringLiteral("2026-12-14T10:00:00Z"));
    QTest::newRow("timestamp format") << badTimestamp;
    auto badSequence = validObject();
    badSequence.insert(QStringLiteral("sequence"), 2);
    QTest::newRow("sequence type") << badSequence;
    auto badSource = validObject();
    badSource.insert(QStringLiteral("data_source"), QStringLiteral("simulated"));
    QTest::newRow("source value") << badSource;
}

void UdpGpsReceiverTests::rejectsMissingFieldsAndTypes()
{
    QFETCH(QJsonObject, object);
    QVERIFY(!UdpGpsReceiver::parseMessage(json(object)));
}

void UdpGpsReceiverTests::rejectsInvalidCoordinates_data()
{
    QTest::addColumn<QJsonObject>("object");
    auto latitude = validObject(); latitude.insert(QStringLiteral("latitude"), 90.1);
    QTest::newRow("latitude range") << latitude;
    auto longitude = validObject(); longitude.insert(QStringLiteral("longitude"), -180.1);
    QTest::newRow("longitude range") << longitude;
    auto halfNull = validObject(); halfNull.insert(QStringLiteral("latitude"), QJsonValue::Null);
    QTest::newRow("one coordinate null") << halfNull;
}

void UdpGpsReceiverTests::rejectsInvalidCoordinates()
{
    QFETCH(QJsonObject, object);
    QVERIFY(!UdpGpsReceiver::parseMessage(json(object)));
}

void UdpGpsReceiverTests::acceptsNullOptionalsAndPairedNullCoordinates()
{
    auto object = validObject();
    object.insert(QStringLiteral("latitude"), QJsonValue::Null);
    object.insert(QStringLiteral("longitude"), QJsonValue::Null);
    object.insert(QStringLiteral("altitude"), QJsonValue::Null);
    object.insert(QStringLiteral("fix_quality"), QJsonValue::Null);
    object.insert(QStringLiteral("satellite_count"), QJsonValue::Null);
    auto parsed = UdpGpsReceiver::parseMessage(json(object));
    QVERIFY(parsed.has_value());
    QVERIFY(!parsed->latitude);
    QVERIFY(!parsed->longitude);
    QVERIFY(!parsed->altitude);
    QVERIFY(!parsed->fixQuality);
    QVERIFY(!parsed->satelliteCount);
}

void UdpGpsReceiverTests::acceptsBothDataSources()
{
    for (const QString &source : {QStringLiteral("gps_sensor"), QStringLiteral("gps_simulated")}) {
        auto parsed = UdpGpsReceiver::parseMessage(json(validObject(QStringLiteral("1"), source)));
        QVERIFY(parsed.has_value());
        QCOMPARE(parsed->dataSource, source);
    }
}

void UdpGpsReceiverTests::sequenceHandlingRejectsOldAndDuplicateMessages()
{
    QVERIFY(UdpGpsReceiver::isNewerSequence(2, 0, false));
    QVERIFY(UdpGpsReceiver::isNewerSequence(3, 2, true));
    QVERIFY(!UdpGpsReceiver::isNewerSequence(2, 2, true));
    QVERIFY(!UdpGpsReceiver::isNewerSequence(1, 2, true));
    QVERIFY(!UdpGpsReceiver::isNewerSequence(0, 0, false));
}

void UdpGpsReceiverTests::staleStateAndInvalidMessageDoesNotRefreshIt()
{
    TelemetryGenerator telemetry(nullptr, 120);
    QCOMPARE(telemetry.gpsStatus(), QStringLiteral("No GPS data"));

    auto valid = UdpGpsReceiver::parseMessage(json());
    QVERIFY(valid.has_value());
    telemetry.updateGpsMessage(*valid);
    QCOMPARE(telemetry.gpsStatus(), QStringLiteral("GPS fix"));
    QVERIFY(!telemetry.gpsStale());

    QTest::qWait(75);
    QString error;
    QVERIFY(!UdpGpsReceiver::parseMessage(QByteArrayLiteral("invalid"), &error));
    QVERIFY(!error.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(telemetry.gpsStale(), 150);
    QCOMPARE(telemetry.gpsStatus(), QStringLiteral("Stale GPS data"));
    QVERIFY(!telemetry.temperatureAvailable());
    QVERIFY(!telemetry.speedAvailable());
    QVERIFY(!telemetry.motorRpmAvailable());
}

QTEST_GUILESS_MAIN(UdpGpsReceiverTests)
#include "UdpGpsReceiverTests.moc"
