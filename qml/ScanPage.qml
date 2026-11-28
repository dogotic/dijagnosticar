import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dijagnosticar

Page {
    id: page
    readonly property bool connected: AppController.connectionState === AppController.Connected

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // ---- Vehicle / adapter info ------------------------------------
        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 2
            Layout.fillWidth: true

            Label { text: "Adapter:"; opacity: 0.7 }
            Label { text: AppController.elmVersion || "–"; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: "Protokol:"; opacity: 0.7 }
            Label { text: AppController.protocolName || "–"; Layout.fillWidth: true; elide: Text.ElideRight }
            Label { text: "Napon:"; opacity: 0.7 }
            Label { text: AppController.voltage || "–" }
            Label { text: "VIN:"; opacity: 0.7 }
            Label { text: AppController.vin || "–"; font.family: "monospace" }
        }

        // ---- Controls --------------------------------------------------
        CheckBox {
            id: deepScan
            checked: true
            enabled: !AppController.scanning
            text: "Dubinski sken (samo CAN)"
        }
        ColumnLayout {
            enabled: deepScan.checked && !AppController.scanning
            Layout.leftMargin: 32
            spacing: 0
            RadioButton {
                id: extendedRange
                checked: true
                text: "Prošireni raspon 600–7FF (~2 min, npr. PSA)"
            }
            RadioButton {
                text: "Brzi raspon 700–7FF (~1 min)"
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            opacity: 0.7
            font.pixelSize: 12
            text: "OBD-II upit nalazi samo module vezane uz emisije (motor, mjenjač). "
                  + "Dubinski sken šalje \"10 01\" (default session, ne mijenja ništa) na svaku "
                  + "CAN adresu i nalazi i ostale module (ABS, airbag, instrumenti...)."
        }
        RowLayout {
            Button {
                text: "Skeniraj"
                highlighted: true
                enabled: page.connected && !AppController.busy
                onClicked: AppController.startScan(deepScan.checked, extendedRange.checked)
            }
            Button {
                text: "Prekini"
                enabled: AppController.scanning
                onClicked: AppController.cancelScan()
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: "ECU-ova: " + AppController.ecuModel.count
                font.bold: true
            }
        }
        ProgressBar {
            Layout.fillWidth: true
            value: AppController.progress
            visible: AppController.scanning
        }
        Label {
            visible: !page.connected
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Najprije se spoji na adapter (kartica \"Veza\")."
        }

        // ---- ECU list ----------------------------------------------------
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: AppController.ecuModel

            delegate: Frame {
                id: card
                required property string address
                required property string requestAddress
                required property string name
                required property string hint
                required property string vin
                required property string source
                required property int pidCount
                required property string udsReply

                width: ListView.view.width

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: card.address
                            font.family: "monospace"
                            font.bold: true
                            font.pixelSize: 18
                        }
                        Label {
                            text: card.requestAddress ? "← " + card.requestAddress : ""
                            font.family: "monospace"
                            opacity: 0.7
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: card.source
                            font.pixelSize: 12
                            opacity: 0.7
                        }
                    }
                    Label {
                        visible: text.length > 0
                        text: card.name || card.hint
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                    Label {
                        visible: card.pidCount >= 0
                        text: "Podržano PID-ova (01–20): " + card.pidCount
                        font.pixelSize: 12
                        opacity: 0.7
                    }
                    Label {
                        visible: card.vin.length > 0
                        text: "VIN: " + card.vin
                        font.pixelSize: 12
                        font.family: "monospace"
                    }
                    Label {
                        visible: card.udsReply.length > 0
                        text: "10 01 → " + card.udsReply
                        font.pixelSize: 12
                        font.family: "monospace"
                        opacity: 0.7
                    }
                }
            }
        }
    }
}
