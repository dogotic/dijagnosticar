import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Dijagnosticar

Page {
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8

        RowLayout {
            CheckBox {
                id: follow
                text: "Prati kraj"
                checked: true
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "Očisti"
                onClicked: AppController.clearLog()
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: AppController.logModel
            ScrollBar.vertical: ScrollBar {}

            delegate: Label {
                required property string display
                width: ListView.view.width
                text: display
                wrapMode: Text.WrapAnywhere
                font.family: "monospace"
                font.pixelSize: 11
            }

            onCountChanged: if (follow.checked) Qt.callLater(list.positionViewAtEnd)
            // Lines added while the tab was hidden are not scrolled to; catch up when shown.
            onVisibleChanged: if (visible && follow.checked) Qt.callLater(list.positionViewAtEnd)
        }
    }
}
