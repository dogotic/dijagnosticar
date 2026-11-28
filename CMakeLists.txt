cmake_minimum_required(VERSION 3.21)

project(dijagnosticar VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for clangd (symlink build/desktop/compile_commands.json)

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Bluetooth Network)
find_package(Qt6 6.9 QUIET OPTIONAL_COMPONENTS SerialPort Test)

qt_standard_project_setup(REQUIRES 6.9)
qt_policy(SET QTP0004 NEW)

# ---------------------------------------------------------------------------
# dijagnosticar_core: everything that talks to the ELM327 and the car.
# No UI code here, so the unit tests can link against it.
# ---------------------------------------------------------------------------
qt_add_library(dijagnosticar_core STATIC
    src/transport/Transport.h
    src/transport/BluetoothTransport.h src/transport/BluetoothTransport.cpp
    src/transport/TcpTransport.h       src/transport/TcpTransport.cpp
    src/transport/EmulatorTransport.h  src/transport/EmulatorTransport.cpp
    src/elm/Elm327.h                   src/elm/Elm327.cpp
    src/elm/ObdMessages.h              src/elm/ObdMessages.cpp
    src/elm/ElmJob.h                   src/elm/ElmJob.cpp
    src/diag/Dtc.h                     src/diag/Dtc.cpp
    src/diag/DtcReader.h               src/diag/DtcReader.cpp
    src/live/Pids.h                    src/live/Pids.cpp
    src/live/LiveMonitor.h             src/live/LiveMonitor.cpp
    src/scan/EcuInfo.h
    src/scan/EcuScanner.h              src/scan/EcuScanner.cpp
)
target_include_directories(dijagnosticar_core PUBLIC src)
target_link_libraries(dijagnosticar_core PUBLIC Qt6::Core Qt6::Bluetooth Qt6::Network)

# USB/serial ELM327 is only useful on desktop (handy for testing with a real
# adapter on a PC). Android has no QSerialPort access to USB devices.
if(TARGET Qt6::SerialPort AND NOT ANDROID)
    target_sources(dijagnosticar_core PRIVATE
        src/transport/SerialTransport.h src/transport/SerialTransport.cpp)
    target_link_libraries(dijagnosticar_core PUBLIC Qt6::SerialPort)
    target_compile_definitions(dijagnosticar_core PUBLIC DIJAGNOSTICAR_HAVE_SERIALPORT)
endif()

# ---------------------------------------------------------------------------
# The app (QML UI)
# ---------------------------------------------------------------------------
qt_add_executable(dijagnosticar
    src/main.cpp
    src/app/AppController.h       src/app/AppController.cpp
    src/app/EcuListModel.h        src/app/EcuListModel.cpp
    src/app/BondedDevices.h       src/app/BondedDevices.cpp
    src/app/LiveDataModel.h       src/app/LiveDataModel.cpp
    src/app/AndroidUtils.h        src/app/AndroidUtils.cpp
)

qt_add_qml_module(dijagnosticar
    URI Dijagnosticar
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/ConnectPage.qml
        qml/ScanPage.qml
        qml/DtcPage.qml
        qml/LivePage.qml
        qml/Sparkline.qml
        qml/LogPage.qml
)

# qmltyperegistrations includes the QML_ELEMENT headers by bare file name.
target_include_directories(dijagnosticar PRIVATE src/app)

target_link_libraries(dijagnosticar PRIVATE
    dijagnosticar_core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)

set_target_properties(dijagnosticar PROPERTIES
    QT_ANDROID_PACKAGE_NAME "org.dijagnosticar.app"
    QT_ANDROID_APP_NAME "Dijagnostičar"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_VERSION_CODE 1
)

include(GNUInstallDirs)
install(TARGETS dijagnosticar
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# ---------------------------------------------------------------------------
# Tests (desktop only)
# ---------------------------------------------------------------------------
if(TARGET Qt6::Test AND NOT ANDROID)
    enable_testing()
    add_subdirectory(tests)
endif()
