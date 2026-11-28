# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Dijagnostičar (code identifiers: `dijagnosticar`, QML module `Dijagnosticar`, Android package `org.dijagnosticar.app`) is a Qt 6 (C++17 + QML) Android app that talks to an ELM327 OBD-II adapter over Bluetooth Classic (SPP), Wi-Fi (TCP) or, on desktop only, a serial port. Its current features are detecting the ECUs in a car, reading and clearing OBD-II trouble codes (DTCs), and live data (service 01 PIDs). The UI text is in Croatian; the code and its comments are in English.

`doc/ELM327_AT_Commands.pdf` is the reference for adapter AT commands, including which ELM firmware version introduced each one (clones often report v1.5 but miss commands added after v1.4). The PDF is copy-protected, but `pdftotext -layout doc/ELM327_AT_Commands.pdf -` still extracts its text.

## Build and test

Qt is installed in `~/Qt/6.12.0` (kits `gcc_64` and `android_*`), the Android SDK in `~/Android/Sdk`, and the JDK in `~/jdk-21.0.2`. The JDK is not on PATH.

```sh
# Desktop build (with a Demo/emulator connection, so no car is needed) and tests
cmake -S . -B build/desktop -G Ninja -DCMAKE_PREFIX_PATH=$HOME/Qt/6.12.0/gcc_64 -DCMAKE_BUILD_TYPE=Debug
cmake --build build/desktop
ctest --test-dir build/desktop --output-on-failure
build/desktop/tests/tst_ecuscanner deepScanFindsUdsOnlyModules   # a single test function
ln -sf build/desktop/compile_commands.json .                    # for clangd

# Android arm64 debug APK
export JAVA_HOME=$HOME/jdk-21.0.2 PATH=$HOME/jdk-21.0.2/bin:$PATH
~/Qt/6.12.0/android_arm64_v8a/bin/qt-cmake -S . -B build/android-arm64-debug -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DQT_HOST_PATH=$HOME/Qt/6.12.0/gcc_64 \
  -DANDROID_SDK_ROOT=$HOME/Android/Sdk -DANDROID_NDK_ROOT=$HOME/Android/Sdk/ndk/27.2.12479018
cmake --build build/android-arm64-debug --target apk
adb install -r build/android-arm64-debug/android-build/build/outputs/apk/debug/android-build-debug.apk
```

User manual and code documentation (Croatian) are in `docs/*.md`. Images are in `docs/images/`; they are phone screenshots, half-size JPEGs. Regenerate the PDFs with `python3 docs/build_pdf.py`, which needs `pip install markdown` and a Chromium-based browser (`brave` on this machine). Nested lists in those Markdown files need 4-space indentation, or python-markdown flattens them. Keep the docs in sync when features change.

Qt 6.9 is the minimum version, because the QML `SafeArea` attached property was added in 6.9. To build a signed release APK, use `-DCMAKE_BUILD_TYPE=Release -DQT_ANDROID_SIGN_APK=ON` plus the `QT_ANDROID_KEYSTORE_PATH`, `QT_ANDROID_KEYSTORE_ALIAS`, `QT_ANDROID_KEYSTORE_STORE_PASS` and `QT_ANDROID_KEYSTORE_KEY_PASS` environment variables. The output is `android-build/build/outputs/apk/release/android-build-release-signed.apk`. Full build docs (Croatian) are in `docs/dokumentacija-koda.md`, chapter 3.

Android permissions (Bluetooth, location ≤ API 30, Internet) come from the Qt modules' dependency XML files. There is no custom `AndroidManifest.xml`.

## Architecture

The code has three layers. Everything except `src/app` and `qml` is in the static library `dijagnosticar_core`, which the tests link against.

1. **`src/transport/`**: `Transport` is an abstract byte pipe with the signals `opened`, `closed`, `dataReceived` and `errorOccurred`. `BluetoothTransport` (RFCOMM, SerialPort UUID), `TcpTransport` and `SerialTransport` (desktop only, behind `DIJAGNOSTICAR_HAVE_SERIALPORT`) implement it. **`EmulatorTransport`** simulates an ELM327 and a CAN 11-bit car (2 OBD ECUs, 4 UDS-only ECUs and one PSA-style KWP module at 6A8/688), including trouble codes that service 04 clears (permanent codes survive) and diesel-like live PIDs whose values change over time. Supported-PID bitmaps are derived from each simulated ECU's `pids` list. The app's "Demo" connection and the tests use it, so any new command a job sends must also be handled in the emulator.
2. **`src/elm/`**:
   - `Elm327` queues commands and sends one at a time. A response is the text up to the `>` prompt. If a command times out, the class drains any late reply for 1 s before the next command, so responses never shift onto the wrong command. It strips echo, `SEARCHING...` and `BUS INIT: ...OK`, and sets `ElmResponse::error` (`NO DATA`, `?`, `TIMEOUT`, …).
   - `ObdMessages` holds pure parsing functions. They turn response lines into per-ECU messages, reassembling ISO-TP frames on CAN, and decode Mode 09 VIN and ECU names.
   - **The parser assumes `ATH1` and `ATS1`** (headers on, spaces on). For CAN, the parsed frame bytes include the ISO-TP PCI byte. For K-line and J1850, the ECU's ID is the source byte (the 3rd header byte) and the last byte is a checksum, which is dropped.
   - `ElmJob` is the base class for every conversation with the car. It provides a callback-driven step runner (`run(steps, done)`), cancel/abort handling and `initAdapter()`. `initAdapter()` sends `ATZ`, applies the settings the parser needs, runs `0100` for protocol detection and reads the protocol with `ATDPN`/`ATDP`. **Every job begins with a full `initAdapter()`**, so a job never depends on what an earlier, possibly aborted, job left in the adapter.
3. **Jobs**, which are subclasses of `ElmJob`:
   - **`src/scan/EcuScanner`** finds the ECUs. It runs in phases:
   1. Initialise the adapter (`initAdapter`).
   2. Every responder to `0100` is an OBD ECU. Read Mode 09 PIDs 02 (VIN) and 0A (ECU name) from them.
   3. Optional deep scan, CAN only: send UDS `10 01` (default session, which changes nothing in the ECU) to every physical ID: 11-bit IDs 700–7FF (receive filter `ATCF 700`/`ATCM 700`) or, with the extended range, 600–7FF (filter `600`/`600`), or 29-bit IDs 18DAxxF1 (filter 18DAF1xx). A negative reply (`7F 10 xx`) also counts as a found ECU; KWP2000 ECUs, such as PSA modules, reply that way. The extended range exists because PSA cars are expected to use 6xx diagnostic IDs. On the user's Peugeot 407 2.0 HDi, only the engine ECU (7E8) answered; no 6xx modules were found.
   4. Restore the adapter's settings. This also happens when the scan is cancelled.
   - **`src/diag/DtcReader`** reads and clears OBD-II trouble codes with functional requests: `0101` for MIL status and DTC count, `03` for stored codes, `07` for pending codes, `0A` for permanent codes (CAN only) and `04` to clear. `src/diag/Dtc` decodes the codes. On CAN, the byte after the service ID is the number of codes; on K-line, each message has three code slots padded with `00 00`. `Dtc` also holds a Croatian description table, which contains only generic SAE codes. Manufacturer-specific codes (P1xxx, …) have no description. These services reach only emissions-related ECUs, so ABS and airbag codes would need manufacturer protocols.
   - **`src/live/LiveMonitor`** handles live data. After `initAdapter`, it picks as target the ECU with the most PIDs in its `0100` bitmap. It then follows the range chain `0120`, `0140`, … for as long as the previous bitmap has its last bit set. Finally it sets `ATAT2` and polls the selected PIDs round-robin with functional requests, using only the target ECU's answer, until `cancel()`. A cancel counts as a successful finish. `src/live/Pids` is the table of decodable PIDs (SAE J1979 formulas, Croatian names, ranges for the UI bar). It also has a pseudo-PID `kAdapterVoltage`, which reads `ATRV`. To show a new PID, add a row to that table and add a value to `EmulatorTransport::pidValue`. The live selection is saved in `QSettings` (`live/selection`). Android keeps the screen on while monitoring (`AndroidUtils.cpp`).

`src/app/AppController` is a QML singleton (`import Dijagnosticar`). It owns the transport, `Elm327`, the jobs (only one runs at a time; `busy` covers all of them), Bluetooth discovery, runtime permission requests and the log model. `BondedDevices.cpp` uses JNI to list Bluetooth devices already paired in Android settings, because Qt's discovery agent doesn't list them. QML files live in `qml/` and belong to the module `Dijagnosticar`. Classes registered with `QML_ELEMENT` must be in `src/app`, which is on the include path for the generated type registrations.

Offscreen screenshots (`QT_QPA_PLATFORM=offscreen` with `grabWindow()`) don't draw the background of a Material `highlighted` button, so such a button looks invisible there; that is an artifact of offscreen rendering, not a bug. Don't bind a Material `Dialog` width to the page width, because it causes a binding loop at startup; use a fixed width.
