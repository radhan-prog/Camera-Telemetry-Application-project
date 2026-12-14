#include "CameraController.hpp"
#include "TelemetryGenerator.hpp"
#include "network/UdpGpsReceiver.h"
#include "VideoItem.hpp"

#include <QDebug>
#include <QGuiApplication>
#include <QHostAddress>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QtQml>

int main(int argc, char *argv[])
{
    constexpr auto laptop2Ip = "192.168.144.127";
    constexpr auto videoPort = "5004";
    constexpr auto gpsPort = "5005";
    constexpr auto commandPort = "5006";

    // The existing network clients read their settings during construction.
    // Set their fixed configuration here so no launch-time environment is needed.
    qputenv("CAMERATELEMETRY_VIDEO_PORT", videoPort);
    qunsetenv("CAMERATELEMETRY_VIDEO_SENDER_IPV4");
    qputenv("CAMERATELEMETRY_GPS_PORT", gpsPort);
    qunsetenv("CAMERATELEMETRY_GPS_SENDER_IPV4");
    qputenv("CAMERATELEMETRY_COMMAND_TARGET_IPV4", laptop2Ip);
    qputenv("CAMERATELEMETRY_COMMAND_PORT", commandPort);

    QGuiApplication app(argc, argv);
    app.setApplicationName("Camera Telemetry");
    app.setOrganizationName("Militros");

    qmlRegisterType<VideoItem>("CameraTelemetry", 1, 0, "VideoItem");

    CameraController cameraController;
    TelemetryGenerator telemetryGenerator;
    UdpGpsReceiver gpsReceiver;
    QObject::connect(&gpsReceiver, &UdpGpsReceiver::gpsMessageReceived,
                     &telemetryGenerator, &TelemetryGenerator::updateGpsMessage);
    QObject::connect(&gpsReceiver, &UdpGpsReceiver::warningOccurred,
                     [](const QString &message) { qWarning().noquote() << message; });
    QObject::connect(&gpsReceiver, &UdpGpsReceiver::errorOccurred,
                     [](const QString &message) { qWarning().noquote() << message; });
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("cameraController", &cameraController);
    engine.rootContext()->setContextProperty("telemetryGenerator", &telemetryGenerator);

    const QUrl mainUrl(QStringLiteral("qrc:/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated, &app,
                     [mainUrl](QObject *object, const QUrl &url) {
                         if (!object && url == mainUrl) {
                             QCoreApplication::exit(-1);
                         }
                     },
                     Qt::QueuedConnection);
    engine.load(mainUrl);
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    telemetryGenerator.start();
    QTimer::singleShot(0, &gpsReceiver, [&gpsReceiver]() {
        gpsReceiver.start(5005, QHostAddress::AnyIPv4);
    });
    return app.exec();
}
