import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dijagnosticar

ScrollView {
    id: page
    signal connectRequested()

    contentWidth: availableWidth
    readonly property bool idle: AppController.connectionState === AppController.Disconnected

    ColumnLayout {
        width: page.availableWidth
        spacing: 12

        // ---- Bluetooth -------------------------------------------------
        GroupBox {
            title: "Bluetooth"
            Layout.fillWidth: true
            Layout.margins: 12
            Layout.bottomMargin: 0

            ColumnLayout {
                anchors.fill: parent

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    text: "Adapter najprije upari u Android postavkama (PIN je obično 1234 ili 0000)."
                }
                RowLayout {
                    Button {
                        text: "Traži uređaje"
                        enabled: !AppController.discovering
                        onClicked: AppController.refreshBluetoothDevices()
                    }
                    BusyIndicator {
                        running: AppController.discovering
                        visible: running
                        Layout.preferredHeight: 36
                        Layout.preferredWidth: 36
                    }
                }
                Repeater {
                    model: AppController.bluetoothDevices
                    delegate: ItemDelegate {
                        required property var modelData
                        Layout.fillWidth: true
                        enabled: page.idle
                        text: modelData.name + "\n" + modelData.address
                        onClicked: {
                            AppController.connectBluetooth(modelData.address, modelData.name)
                            page.connectRequested()
                        }
                    }
                }
            }
        }

        // ---- Wi-Fi -----------------------------------------------------
        GroupBox {
            title: "Wi-Fi"
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12

            ColumnLayout {
                anchors.fill: parent
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    text: "Spoji mobitel na Wi-Fi mrežu adaptera (najčešće 192.168.0.10, port 35000)."
                }
                RowLayout {
                    TextField {
                        id: hostField
                        Layout.fillWidth: true
                        text: "192.168.0.10"
                        placeholderText: "IP adresa"
                        inputMethodHints: Qt.ImhPreferNumbers
                    }
                    TextField {
                        id: portField
                        Layout.preferredWidth: 90
                        text: "35000"
                        placeholderText: "Port"
                        inputMethodHints: Qt.ImhDigitsOnly
                        validator: IntValidator { bottom: 1; top: 65535 }
                    }
                }
                Button {
                    text: "Spoji"
                    enabled: page.idle && hostField.text.length > 0 && portField.acceptableInput
                    onClicked: {
                        AppController.connectWifi(hostField.text, parseInt(portField.text))
                        page.connectRequested()
                    }
                }
            }
        }

        // ---- Serial (desktop only) -------------------------------------
        GroupBox {
            title: "Serijski port (USB)"
            visible: AppController.serialSupported
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12

            RowLayout {
                anchors.fill: parent
                ComboBox {
                    id: portBox
                    Layout.fillWidth: true
                    model: AppController.serialPorts
                }
                ComboBox {
                    id: baudBox
                    model: [38400, 9600, 115200, 230400, 500000]
                }
                ToolButton {
                    text: "↻"
                    onClicked: AppController.refreshSerialPorts()
                }
                Button {
                    text: "Spoji"
                    enabled: page.idle && portBox.currentIndex >= 0
                    onClicked: {
                        AppController.connectSerial(portBox.currentText, parseInt(baudBox.currentText))
                        page.connectRequested()
                    }
                }
            }
        }

        // ---- Demo ------------------------------------------------------
        GroupBox {
            title: "Demo"
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 12

            ColumnLayout {
                anchors.fill: parent
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    opacity: 0.7
                    text: "Simulirani ELM327 i auto (CAN 11-bit) za isprobavanje bez auta."
                }
                Button {
                    text: "Pokreni demo"
                    enabled: page.idle
                    onClicked: {
                        AppController.connectDemo()
                        page.connectRequested()
                    }
                }
            }
        }
    }
}
