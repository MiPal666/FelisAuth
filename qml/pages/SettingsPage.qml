import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: settingsPage

    allowedOrientations: Orientation.Portrait

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: settingsColumn.height + Theme.paddingLarge

        Column {
            id: settingsColumn
            width: parent.width - Theme.horizontalPageMargin * 2
            x: Theme.horizontalPageMargin
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Settings")
                leftMargin: 0
            }

            SectionHeader {
                text: qsTr("General")
            }

            TextSwitch {
                id: soundSwitch
                text: qsTr("Sound feedback")
                description: qsTr("Play a sound when a code is copied")
                checked: settings.soundEnabled
                onCheckedChanged: settings.soundEnabled = checked
            }

            ComboBox {
                id: sortModeCombo
                width: parent.width
                label: qsTr("Account order")
                currentIndex: settings.sortMode

                menu: ContextMenu {
                    MenuItem { text: qsTr("Custom") }
                    MenuItem { text: qsTr("A–Z") }
                    MenuItem { text: qsTr("Z–A") }
                }

                onCurrentIndexChanged: {
                    if (currentIndex !== settings.sortMode)
                        settings.sortMode = currentIndex
                }
            }

            SectionHeader {
                text: qsTr("Data")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Export backup")
                onClicked: {
                    var page = pageStack.push(
                                Qt.resolvedUrl("BackupExportPage.qml"))
                    page.done.connect(function(message) { toast.show(message) })
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Import backup")
                onClicked: {
                    var page = pageStack.push(
                                Qt.resolvedUrl("BackupImportPage.qml"))
                    page.done.connect(function(message) { toast.show(message) })
                }
            }

            Label {
                width: parent.width
                text: qsTr("Accounts are stored only in this device's app data directory. Nothing is uploaded anywhere.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.WordWrap
            }

            // Development-only: remove after secure-storage integration.
            SectionHeader { text: "Secrets probe (DEV)" }
            Label {
                width: parent.width
                text: secretsProbe.status
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                color: Theme.secondaryColor
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Store test blob"
                enabled: !secretsProbe.busy
                onClicked: secretsProbe.store()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Read test blob"
                enabled: !secretsProbe.busy
                onClicked: secretsProbe.read()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Delete test blob"
                enabled: !secretsProbe.busy
                onClicked: secretsProbe.remove()
            }

            SectionHeader {
                text: qsTr("About")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("About FelisAuth")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
        }
    }

    Toast { id: toast }
}
