cmake_minimum_required(VERSION 3.16)
project(CameraTelemetryApp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Quick Qml QuickControls2 Network)

add_executable(CameraTelemetryApp
    src/main.cpp
    src/CameraController.cpp
    src/UdpVideoReceiver.cpp
    src/CtvdFrameAssembler.cpp
    src/UdpGpsReceiver.cpp
    src/UdpCommandClient.cpp
    src/TelemetryGenerator.cpp
    src/VideoItem.cpp
    include/CameraController.hpp
    include/network/UdpVideoReceiver.h
    include/network/CtvdFrameAssembler.h
    include/network/UdpGpsReceiver.h
    include/network/UdpCommandClient.h
    include/TelemetryGenerator.hpp
    include/VideoItem.hpp
    resources.qrc
)

target_include_directories(CameraTelemetryApp PRIVATE include)
target_link_libraries(CameraTelemetryApp PRIVATE
    Qt6::Quick
    Qt6::Qml
    Qt6::QuickControls2
    Qt6::Network
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(CtvdFrameAssemblerTests
        tests/CtvdFrameAssemblerTests.cpp
        src/CtvdFrameAssembler.cpp
        include/network/CtvdFrameAssembler.h
    )
    target_include_directories(CtvdFrameAssemblerTests PRIVATE include)
    target_link_libraries(CtvdFrameAssemblerTests PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
    add_test(NAME CtvdFrameAssemblerTests COMMAND CtvdFrameAssemblerTests)

    add_executable(UdpGpsReceiverTests
        tests/UdpGpsReceiverTests.cpp
        src/UdpGpsReceiver.cpp
        src/TelemetryGenerator.cpp
        include/network/UdpGpsReceiver.h
        include/TelemetryGenerator.hpp
    )
    target_include_directories(UdpGpsReceiverTests PRIVATE include)
    target_link_libraries(UdpGpsReceiverTests PRIVATE Qt6::Core Qt6::Network Qt6::Test)
    add_test(NAME UdpGpsReceiverTests COMMAND UdpGpsReceiverTests)

    add_executable(UdpCommandClientTests
        tests/UdpCommandClientTests.cpp
        src/UdpCommandClient.cpp
        include/network/UdpCommandClient.h
    )
    target_include_directories(UdpCommandClientTests PRIVATE include)
    target_link_libraries(UdpCommandClientTests PRIVATE Qt6::Core Qt6::Network Qt6::Test)
    add_test(NAME UdpCommandClientTests COMMAND UdpCommandClientTests)
endif()

set_target_properties(CameraTelemetryApp PROPERTIES
    WIN32_EXECUTABLE ON
)
