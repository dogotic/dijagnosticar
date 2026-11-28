import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Dijagnosticar

Page {
    id: page
    readonly property bool connected: AppController.connectionState === AppController.Connected
    // Editing: show every supported parameter with a checkbox.
    // Otherwise: only the selected ones, as tiles.
    property bool editing: false

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: AppController.liveRunning ? "Zaustavi" : "Pokreni praćenje"
                highlighted: !AppController.liveRunning
                enabled: AppController.liveRunning || (page.connected && !AppController.busy)
                onClicked: AppController.liveRunning ? AppController.stopLive() : AppController.startLive()
            }
            Button {
                text: page.editing ? "Gotovo" : "Odaberi (" + AppController.liveModel.selectedCount + ")"
                flat: true
                enabled: AppController.liveModel.count > 0
                onClicked: page.editing = !page.editing
            }
            Item { Layout.fillWidth: true }
            Label {
                visible: AppController.livePolling
                text: AppController.liveRate.toFixed(1) + " Hz"
                opacity: 0.7
            }
        }

        Label {
            visible: !page.connected
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Najprije se spoji na adapter (kartica \"Veza\")."
        }
        Label {
            visible: AppController.livePolling
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            opacity: 0.7
            font.pixelSize: 12
            text: "ECU " + AppController.liveTarget + " · podržano parametara: "
                  + (AppController.liveModel.count - 1)
                  + (AppController.liveUnknownCount > 0
                     ? " (+" + AppController.liveUnknownCount + " koje aplikacija još ne prikazuje)" : "")
                  + ". Više odabranih parametara = sporije osvježavanje."
        }
        Label {
            visible: AppController.livePolling && !page.editing
                     && AppController.liveModel.selectedCount === 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: "Nijedan parametar nije odabran. Pritisni \"Odaberi\"."
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: page.editing ? 0 : 8
            model: AppController.liveModel
            ScrollBar.vertical: ScrollBar {}

            delegate: Item {
                id: row
                required property int key
                required property string name
                required property string unit
                required property string valueText
                required property real value
                required property bool hasValue
                required property real rangeMin
                required property real rangeMax
                required property string minText
                required property string maxText
                required property bool selected
                required property var history
                required property string error

                readonly property bool shown: page.editing || selected
                width: ListView.view.width
                height: shown ? (page.editing ? check.implicitHeight : tile.implicitHeight) : 0
                visible: shown

                CheckDelegate {
                    id: check
                    visible: page.editing
                    width: parent.width
                    text: row.name + (row.unit ? " (" + row.unit + ")" : "")
                    checked: row.selected
                    onToggled: AppController.setLiveSelected(row.key, checked)
                }

                Frame {
                    id: tile
                    visible: !page.editing
                    width: parent.width

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 2

                        Label {
                            text: row.name
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            opacity: 0.8
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: row.valueText
                                font.pixelSize: 30
                                font.bold: true
                            }
                            Label {
                                text: row.unit
                                Layout.alignment: Qt.AlignBottom
                                Layout.bottomMargin: 5
                                opacity: 0.7
                            }
                            Item { Layout.fillWidth: true }
                            Label {
                                visible: row.hasValue
                                text: "min " + row.minText + "\nmax " + row.maxText
                                font.pixelSize: 11
                                opacity: 0.6
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                        ProgressBar {
                            Layout.fillWidth: true
                            from: row.rangeMin
                            to: row.rangeMax
                            value: row.value
                            visible: row.hasValue
                        }
                        Sparkline {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 40
                            values: row.history
                            rangeMin: row.rangeMin
                            rangeMax: row.rangeMax
                            lineColor: Material.accent
                        }
                        Label {
                            visible: row.error.length > 0
                            text: "Nema podataka: " + row.error
                            font.pixelSize: 11
                            color: "#e53935"
                        }
                    }
                }
            }
        }
    }
}
