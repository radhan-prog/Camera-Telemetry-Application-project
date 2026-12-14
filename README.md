# Camera Telemetry Qt Quick Application

A Qt 6 C++ application with a QML dashboard, CTVD v1 UDP video reception, playback controls, and simulated vehicle telemetry.

## Features

- CTVD v1 JPEG frame reception over UDP on port 5004
- GPS JSON v1 reception over UDP on port 5005 with three-second stale detection
- Remote Play, Stop, Pause, Resume, Rewind, Forward, Go Live, and resolution commands with UUID-matched acknowledgements
- GPS position, altitude, fix quality, satellite count, source, timestamp, and sequence from Laptop 2
- Temperature, speed, and motor RPM shown as unavailable because the GPS protocol does not provide them
- QML-based dashboard with reusable components
- Reassembled JPEG frames rendered in the existing custom `QQuickPaintedItem`
- Camera and telemetry implemented in separate C++ classes
- CMake build configuration

## Requirements

- Qt 6.5 or newer (`Quick`, `Qml`, and `QuickControls2`)
- CMake 3.16 or newer
- A C++17 compiler

## Controls

- Video reception starts automatically and does not open a webcam on this laptop.
- Camera controls send commands to Laptop 2 and report pending, success, failure, and timeout status.

Socket errors are shown in a dialog. CTVD warnings appear in the status banner and a popup.

## UDP video configuration

The receiver binds to `0.0.0.0:5004` by default. Set `CAMERATELEMETRY_VIDEO_PORT` to use another local UDP port, or set `CAMERATELEMETRY_VIDEO_SENDER_IPV4` to accept packets only from Laptop 2's IPv4 address. If the sender address is unset, CTVD packets from any IPv4 source are accepted. The application does not configure network interfaces or firewall rules.

The GPS receiver binds to `0.0.0.0:5005` by default. Set `CAMERATELEMETRY_GPS_PORT` to use another local port, or set `CAMERATELEMETRY_GPS_SENDER_IPV4` to filter GPS packets to Laptop 2's IPv4 address. GPS values become stale after three seconds without a newer valid message. Temperature, speed, and motor RPM are displayed as `N/A` because the GPS protocol does not provide them.

Commands are sent to `CAMERATELEMETRY_COMMAND_TARGET_IPV4` on UDP port `5006` by default. `CAMERATELEMETRY_COMMAND_PORT` changes the destination port, and `CAMERATELEMETRY_COMMAND_TIMEOUT_MS` sets the acknowledgement timeout (default 5000 ms). The app binds an ephemeral local IPv4 UDP port and keeps it open so Laptop 2 can reply to the command sender port. Commands are not retried.

Linux/macOS example:

```sh
CAMERATELEMETRY_VIDEO_SENDER_IPV4=192.168.1.20 \
CAMERATELEMETRY_GPS_SENDER_IPV4=192.168.1.20 \
CAMERATELEMETRY_COMMAND_TARGET_IPV4=192.168.1.20 \
./build-stage7c/CameraTelemetryApp
```

PowerShell example:

```powershell
$env:CAMERATELEMETRY_VIDEO_SENDER_IPV4 = "192.168.1.20"
$env:CAMERATELEMETRY_GPS_SENDER_IPV4 = "192.168.1.20"
$env:CAMERATELEMETRY_COMMAND_TARGET_IPV4 = "192.168.1.20"
& ".\build-msvc\Release\CameraTelemetryApp.exe"
```

## Project structure

```text
Components/
  qmldir
  Theme.qml
  SplashScreen.qml
  MainScreen.qml
  Camerascreen.qml
  Controls.qml
  Telemetrydata.qml
include/
  CameraController.hpp
  network/
    CtvdFrameAssembler.h
    UdpGpsReceiver.h
    UdpCommandClient.h
    UdpVideoReceiver.h
  TelemetryGenerator.hpp
  VideoItem.hpp
src/
  main.cpp
  CameraController.cpp
  CtvdFrameAssembler.cpp
  UdpGpsReceiver.cpp
  UdpCommandClient.cpp
  UdpVideoReceiver.cpp
  TelemetryGenerator.cpp
  VideoItem.cpp
main.qml
resources.qrc
tests/
  CtvdFrameAssemblerTests.cpp
  UdpGpsReceiverTests.cpp
  UdpCommandClientTests.cpp
CMakeLists.txt
```

## Windows Build

Install Visual Studio 2022 Build Tools with **Desktop development with C++** and a
Windows SDK. Use an MSVC-built Qt installation.

```powershell
cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_PREFIX_PATH="D:\Qt\6.8.3\msvc2022_64"
cmake --build build-msvc --config Release --parallel
```

For a local run, add the Qt runtime directory to `PATH`:

```powershell
$env:PATH = "D:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
& ".\build-msvc\Release\CameraTelemetryApp.exe"
```

In the app, the splash screen transitions to the telemetry dashboard. Video and GPS receivers bind during startup. Camera command packets require `CAMERATELEMETRY_COMMAND_TARGET_IPV4`; the other source-address filters are optional.
