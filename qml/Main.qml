import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Dijagnosticar

ApplicationWindow {
    id: window
    width: 420
    height: 800
    visible: true
    title: "Dijagnostičar"

    Material.theme: Material.System
    Material.accent: Material.Teal
    Material.primary: Material.BlueGrey

    readonly property bool connected: AppController.connectionState === AppController.Connected

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 8

            Rectangle {
                width: 12
                height: 12
                radius: 6
                color: AppController.connectionState === AppController.Connected ? "#43a047"
                     : AppController.connectionState === AppController.Connecting ? "#fbc02d"
                     : "#e53935"
            }
            Label {
                Layout.fillWidth: true
                text: AppController.statusText
                elide: Text.ElideRight
                font.pixelSize: 14
            }
            ToolButton {
                text: "Odspoji"
                visible: AppController.connectionState !== AppController.Disconnected
                onClicked: AppController.disconnectAdapter()
            }
            // Keeps the bar at the Material height (48) when the button is hidden;
            // otherwise the bar shrinks to the label and hugs the status bar.
            Item { Layout.preferredHeight: 48 }
        }
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: tabs.currentIndex

        ConnectPage {
            onConnectRequested: tabs.currentIndex = 1
        }
        ScanPage {}
        LivePage {}
        DtcPage {}
        LogPage {}
    }

    // Android 15+ draws the app edge-to-edge. Material ToolBar pads itself by
    // SafeArea, TabBar does not, so keep the tabs above the navigation bar.
    footer: TabBar {
        id: tabs
        bottomPadding: SafeArea.margins.bottom
        leftPadding: SafeArea.margins.left
        rightPadding: SafeArea.margins.right
        TabButton { text: "Veza" }
        TabButton { text: "ECU-ovi" }
        TabButton { text: "Uživo" }
        TabButton { text: "Greške" }
        TabButton { text: "Log" }
    }
}
