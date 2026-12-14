#include "network/UdpCommandClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkDatagram>
#include <QSignalSpy>
#include <QUdpSocket>
#include <QtTest>

namespace {
QByteArray acknowledgement(const QString &id, const QString &status = QStringLiteral("success"),
                           const QString &message = QStringLiteral("applied"))
{
    return QJsonDocument(QJsonObject{
        {QStringLiteral("protocol"), QStringLiteral("camera-telemetry-command-ack")},
        {QStringLiteral("schema_version"), 1},
        {QStringLiteral("command_id"), id},
        {QStringLiteral("status"), status},
        {QStringLiteral("status_message"), message}
    }).toJson(QJsonDocument::Compact);
}

bool reply(QUdpSocket &server, const QNetworkDatagram &request, const QByteArray &bytes)
{
    return server.writeDatagram(bytes, request.senderAddress(), request.senderPort()) == bytes.size();
}

QNetworkDatagram nextDatagram(QUdpSocket &server)
{
    if (!server.hasPendingDatagrams()) server.waitForReadyRead(1000);
    return server.receiveDatagram();
}
}

class UdpCommandClientTests : public QObject
{
    Q_OBJECT
private slots:
    void generatesExactCommandJsonForAllCommands();
    void parsesAcknowledgement_data();
    void parsesAcknowledgement();
    void successAckMatchesUuidAndDuplicateIsIgnored();
    void failureAckIsReported();
    void invalidAndUnknownAcksDoNotCompleteCommands();
    void pendingCommandsAreMatchedIndependently();
    void reportsTimeoutWithoutRetry();
    void rejectsUnsupportedResolutionLocally();
};

void UdpCommandClientTests::generatesExactCommandJsonForAllCommands()
{
    const QString id = QStringLiteral("550e8400-e29b-41d4-a716-446655440000");
    const QStringList names = {
        QStringLiteral("camera.start_stream"), QStringLiteral("camera.stop_stream"),
        QStringLiteral("camera.pause_stream"), QStringLiteral("camera.resume_stream"),
        QStringLiteral("camera.forward"), QStringLiteral("camera.rewind"),
        QStringLiteral("camera.go_live")
    };
    for (const QString &name : names) {
        const QJsonObject object = QJsonDocument::fromJson(
            UdpCommandClient::createCommandJson(id, name)).object();
        QCOMPARE(object.size(), 5);
        QCOMPARE(object.value(QStringLiteral("protocol")).toString(),
                 QStringLiteral("camera-telemetry-command"));
        QCOMPARE(object.value(QStringLiteral("schema_version")).toInt(), 1);
        QCOMPARE(object.value(QStringLiteral("command_id")).toString(), id);
        QCOMPARE(object.value(QStringLiteral("command_name")).toString(), name);
        QVERIFY(object.value(QStringLiteral("parameters")).toObject().isEmpty());
    }
    for (const QSize resolution : {QSize(640, 480), QSize(1280, 720), QSize(1920, 1080)}) {
        const QJsonObject params{{QStringLiteral("width"), resolution.width()},
                                 {QStringLiteral("height"), resolution.height()}};
        const QJsonObject command = QJsonDocument::fromJson(UdpCommandClient::createCommandJson(
            id, QStringLiteral("camera.set_resolution"), params)).object();
        QCOMPARE(command.value(QStringLiteral("parameters")).toObject(), params);
    }
}

void UdpCommandClientTests::parsesAcknowledgement_data()
{
    const QString id = QStringLiteral("550e8400-e29b-41d4-a716-446655440000");
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<QString>("expectedStatus");
    QTest::newRow("success") << acknowledgement(id) << QStringLiteral("success");
    QTest::newRow("failure") << acknowledgement(id, QStringLiteral("failure"),
                                                   QStringLiteral("unsupported"))
                              << QStringLiteral("failure");
    QTest::newRow("invalid JSON") << QByteArrayLiteral("{bad") << QString();
    auto wrongProtocol = QJsonDocument::fromJson(acknowledgement(id)).object();
    wrongProtocol.insert(QStringLiteral("protocol"), QStringLiteral("wrong"));
    QTest::newRow("wrong protocol") << QJsonDocument(wrongProtocol).toJson(QJsonDocument::Compact)
                                    << QString();
    auto wrongVersion = QJsonDocument::fromJson(acknowledgement(id)).object();
    wrongVersion.insert(QStringLiteral("schema_version"), 2);
    QTest::newRow("wrong version") << QJsonDocument(wrongVersion).toJson(QJsonDocument::Compact)
                                    << QString();
}

void UdpCommandClientTests::parsesAcknowledgement()
{
    QFETCH(QByteArray, bytes);
    QFETCH(QString, expectedStatus);
    const auto parsed = UdpCommandClient::parseAcknowledgement(bytes);
    if (expectedStatus.isEmpty()) {
        QVERIFY(!parsed);
    } else {
        QVERIFY(parsed);
        QCOMPARE(parsed->status, expectedStatus);
        QCOMPARE(parsed->commandId, QStringLiteral("550e8400-e29b-41d4-a716-446655440000"));
    }
}

void UdpCommandClientTests::successAckMatchesUuidAndDuplicateIsIgnored()
{
    QUdpSocket server;
    QVERIFY(server.bind(QHostAddress::LocalHost, 0));
    UdpCommandClient client;
    QVERIFY(client.configure(QHostAddress::LocalHost, server.localPort(), 1000,
                             QHostAddress::LocalHost));
    QSignalSpy pending(&client, &UdpCommandClient::commandPending);
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);

    const QString id = client.sendCommand(QStringLiteral("camera.pause_stream"));
    QVERIFY(!id.isEmpty());
    QCOMPARE(pending.size(), 1);
    const QNetworkDatagram request = nextDatagram(server);
    QVERIFY(request.isValid());
    const QJsonObject command = QJsonDocument::fromJson(request.data()).object();
    QCOMPARE(command.value(QStringLiteral("command_id")).toString(), id);
    QVERIFY(reply(server, request, acknowledgement(QStringLiteral("00000000-0000-0000-0000-000000000001"))));
    QVERIFY(reply(server, request, acknowledgement(id)));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(reply(server, request, acknowledgement(id)));
    QTest::qWait(20);
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(2).toString(), QStringLiteral("success"));
    QCOMPARE(client.pendingCommandCount(), 0);
}

void UdpCommandClientTests::failureAckIsReported()
{
    QUdpSocket server;
    QVERIFY(server.bind(QHostAddress::LocalHost, 0));
    UdpCommandClient client;
    QVERIFY(client.configure(QHostAddress::LocalHost, server.localPort(), 1000,
                             QHostAddress::LocalHost));
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);
    const QString id = client.sendCommand(QStringLiteral("camera.start_stream"));
    const QNetworkDatagram request = nextDatagram(server);
    QVERIFY(request.isValid());
    QVERIFY(reply(server, request, acknowledgement(id, QStringLiteral("failure"),
                                                    QStringLiteral("camera unavailable"))));
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(2).toString(), QStringLiteral("failure"));
    QCOMPARE(finished.first().at(3).toString(), QStringLiteral("camera unavailable"));
}

void UdpCommandClientTests::invalidAndUnknownAcksDoNotCompleteCommands()
{
    QUdpSocket server;
    QVERIFY(server.bind(QHostAddress::LocalHost, 0));
    UdpCommandClient client;
    QVERIFY(client.configure(QHostAddress::LocalHost, server.localPort(), 1000,
                             QHostAddress::LocalHost));
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);
    const QString id = client.sendCommand(QStringLiteral("camera.go_live"));
    const QNetworkDatagram request = nextDatagram(server);
    QVERIFY(request.isValid());
    QVERIFY(reply(server, request, QByteArrayLiteral("not-json")));
    QVERIFY(reply(server, request, acknowledgement(QStringLiteral("00000000-0000-0000-0000-000000000001"))));
    QTest::qWait(20);
    QCOMPARE(finished.size(), 0);
    QVERIFY(reply(server, request, acknowledgement(id)));
    QTRY_COMPARE(finished.size(), 1);
}

void UdpCommandClientTests::pendingCommandsAreMatchedIndependently()
{
    QUdpSocket server;
    QVERIFY(server.bind(QHostAddress::LocalHost, 0));
    UdpCommandClient client;
    QVERIFY(client.configure(QHostAddress::LocalHost, server.localPort(), 1000,
                             QHostAddress::LocalHost));
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);
    const QString firstId = client.sendCommand(QStringLiteral("camera.pause_stream"));
    const QString secondId = client.sendCommand(QStringLiteral("camera.resume_stream"));
    QVERIFY(firstId != secondId);
    const QNetworkDatagram first = nextDatagram(server);
    const QNetworkDatagram second = nextDatagram(server);
    QVERIFY(first.isValid() && second.isValid());
    const QJsonObject firstCommand = QJsonDocument::fromJson(first.data()).object();
    const QJsonObject secondCommand = QJsonDocument::fromJson(second.data()).object();
    QVERIFY(firstCommand.value(QStringLiteral("command_id")).toString() !=
            secondCommand.value(QStringLiteral("command_id")).toString());
    QVERIFY(reply(server, second, acknowledgement(secondId)));
    QVERIFY(reply(server, first, acknowledgement(firstId)));
    QTRY_COMPARE(finished.size(), 2);
    QCOMPARE(client.pendingCommandCount(), 0);
}

void UdpCommandClientTests::reportsTimeoutWithoutRetry()
{
    QUdpSocket server;
    QVERIFY(server.bind(QHostAddress::LocalHost, 0));
    UdpCommandClient client;
    QVERIFY(client.configure(QHostAddress::LocalHost, server.localPort(), 100,
                             QHostAddress::LocalHost));
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);
    const QString id = client.sendCommand(QStringLiteral("camera.stop_stream"));
    QVERIFY(!id.isEmpty());
    QVERIFY(nextDatagram(server).isValid());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 300);
    QCOMPARE(finished.first().at(2).toString(), QStringLiteral("timeout"));
    QCOMPARE(client.pendingCommandCount(), 0);
    QVERIFY(!server.hasPendingDatagrams());
}

void UdpCommandClientTests::rejectsUnsupportedResolutionLocally()
{
    UdpCommandClient client;
    QSignalSpy finished(&client, &UdpCommandClient::commandFinished);
    const QString id = client.sendCommand(QStringLiteral("camera.set_resolution"),
                                          {{QStringLiteral("width"), 800},
                                           {QStringLiteral("height"), 600}});
    QVERIFY(id.isEmpty());
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(2).toString(), QStringLiteral("failure"));
    QVERIFY(finished.first().at(3).toString().contains(QStringLiteral("Supported resolutions")));
}

QTEST_GUILESS_MAIN(UdpCommandClientTests)
#include "UdpCommandClientTests.moc"
