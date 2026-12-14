import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    property var theme
    property var telemetry
    color: theme.surface
    radius: 8
    border.color: theme.border

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 16

        Label {
            text: "Telemetry Data"
            color: root.theme.text
            font.family: root.theme.fontFamily
            font.pixelSize: root.theme.headingFontSize
            font.bold: true
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: root.theme.border
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 12
            rowSpacing: 18

            Label { text: "Temperature"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.temperatureAvailable
                      ? Number(root.telemetry.temperature).toFixed(1) + " °C" : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "Speed"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.speedAvailable
                      ? root.telemetry.speed + " km/h" : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "GPS Latitude"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.coordinatesAvailable
                      ? Number(root.telemetry.latitude).toFixed(5) : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "GPS Longitude"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.coordinatesAvailable
                      ? Number(root.telemetry.longitude).toFixed(5) : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "Motor RPM"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.motorRpmAvailable
                      ? root.telemetry.motorRpm + " rpm" : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "GPS Altitude"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.altitudeAvailable
                      ? Number(root.telemetry.altitude).toFixed(1) + " m" : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "Fix quality"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.fixQualityAvailable
                      ? root.telemetry.fixQuality : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "Satellites"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.satelliteCountAvailable
                      ? root.telemetry.satelliteCount : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }

            Label { text: "GPS source"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.dataSource.length > 0
                      ? root.telemetry.dataSource : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
                elide: Text.ElideLeft
            }

            Label { text: "Sequence"; color: root.theme.mutedText; font.family: root.theme.fontFamily }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: root.telemetry && root.telemetry.sequence.length > 0
                      ? root.telemetry.sequence : "N/A"
                color: root.theme.text
                font.family: root.theme.fontFamily
            }
        }

        Item {
            Layout.fillHeight: true
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: root.theme.border
        }

        Label {
            text: "GPS status: " + (root.telemetry ? root.telemetry.gpsStatus : "No GPS data")
            color: root.theme.mutedText
            font.family: root.theme.fontFamily
            font.pixelSize: root.theme.bodyFontSize
        }

        Label {
            text: "Last update: " + (root.telemetry ? root.telemetry.lastUpdate : "--")
            color: root.theme.mutedText
            font.family: root.theme.fontFamily
            font.pixelSize: root.theme.bodyFontSize
        }
    }
}
