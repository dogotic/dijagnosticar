import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Dijagnosticar

Page {
    id: page
    readonly property bool connected: AppController.connectionState === AppController.Connected
    readonly property bool canRun: connected && !AppController.busy

    function kindColor(kind) {
        // DtcEntry::Kind: 0 stored, 1 pending, 2 permanent
        return kind === 0 ? "#e53935" : kind === 1 ? "#fb8c00" : "#8e24aa"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: "Pročitaj greške"
                highlighted: true
                enabled: page.canRun
                onClicked: AppController.readDtcs()
            }
            Button {
                text: "Obriši greške"
                enabled: page.canRun
                onClicked: confirmClear.open()
            }
            BusyIndicator {
                running: AppController.dtcBusy
                visible: running
                Layout.preferredWidth: 36
                Layout.preferredHeight: 36
            }
        }

        Label {
            visible: !page.connected
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Najprije se spoji na adapter (kartica \"Veza\")."
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            opacity: 0.7
            font.pixelSize: 12
            text: "Čitaju se OBD-II greške modula vezanih uz emisije (motor, mjenjač). "
                  + "Greške ABS-a, airbaga i ostalih modula zahtijevaju protokol proizvođača."
        }
        Label {
            visible: AppController.dtcHasResults && AppController.dtcResults.length === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Nijedan ECU nije odgovorio."
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: AppController.dtcResults

            delegate: Frame {
                id: ecuCard
                required property var modelData
                width: ListView.view.width

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: ecuCard.modelData.address
                            font.family: "monospace"
                            font.bold: true
                            font.pixelSize: 18
                        }
                        Label {
                            text: ecuCard.modelData.title
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                    Label {
                        visible: ecuCard.modelData.milKnown
                        text: (ecuCard.modelData.milOn ? "● Lampica motora (MIL) UKLJUČENA"
                                                       : "○ Lampica motora (MIL) isključena")
                              + "  ·  potvrđenih grešaka: " + ecuCard.modelData.confirmedCount
                        color: ecuCard.modelData.milOn ? "#e53935" : palette.windowText
                        font.pixelSize: 12
                    }
                    Label {
                        visible: ecuCard.modelData.codes.length === 0
                        text: "✓ Nema grešaka"
                        color: "#43a047"
                    }

                    Repeater {
                        model: ecuCard.modelData.codes
                        delegate: RowLayout {
                            id: codeRow
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 10

                            Label {
                                text: codeRow.modelData.code
                                font.family: "monospace"
                                font.bold: true
                                font.pixelSize: 16
                                Layout.alignment: Qt.AlignTop
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0
                                Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: codeRow.modelData.description
                                    opacity: codeRow.modelData.manufacturer ? 0.7 : 1.0
                                }
                                Label {
                                    text: codeRow.modelData.kindText + " · " + codeRow.modelData.system
                                    color: page.kindColor(codeRow.modelData.kind)
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmClear
        anchors.centerIn: parent
        // Fixed width: a binding to page.width causes a startup binding loop
        // in the Material Dialog. 320 fits the narrowest phones (360 dp).
        width: 320
        modal: true
        title: "Obrisati greške?"
        // Own buttons: standardButtons would show Qt's untranslated "Yes"/"Cancel".
        footer: DialogButtonBox {
            Button {
                text: "Odustani"
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: "Obriši"
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }

        contentItem: Label {
            wrapMode: Text.Wrap
            text: "• Motor mora biti UGAŠEN, kontakt uključen.\n"
                  + "• Gasi se lampica motora i brišu zamrznuti podaci (freeze frame).\n"
                  + "• Resetiraju se monitori spremnosti (readiness) – dok se ponovno ne "
                  + "završe vožnjom, auto može pasti na EKO testu tehničkog pregleda.\n"
                  + "• Ako kvar još postoji, greška će se vratiti.\n"
                  + "• Trajne (permanent) greške se ovime ne brišu."
        }

        onAccepted: AppController.clearDtcs()
    }
}
