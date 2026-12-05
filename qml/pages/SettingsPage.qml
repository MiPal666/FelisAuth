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

            SectionHeader { text: qsTr("Security") }
            ComboBox {
                id: lockTimeout
                width: parent.width
                label: qsTr("Lock when in background")
                property var seconds: [0, 30, 60, 300]
                currentIndex: seconds.indexOf(settings.lockSeconds)
                menu: ContextMenu {
                    MenuItem { text: qsTr("Immediately") }
                    MenuItem { text: qsTr("30 seconds") }
                    MenuItem { text: qsTr("1 minute") }
                    MenuItem { text: qsTr("5 minutes") }
                }
                onCurrentIndexChanged: if (currentIndex >= 0 && currentIndex < seconds.length && settings.lockSeconds !== seconds[currentIndex]) settings.lockSeconds = seconds[currentIndex]
            }
            Label {
                width: parent.width
                text: qsTr("Turning off the screen locks the vault immediately. Copied codes are cleared after 30 seconds, when the phone locks, or when you lock the vault manually.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.WordWrap
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Change PIN")
                enabled: !vaultKeyStore.busy
                onClicked: pageStack.push(Qt.resolvedUrl("ChangePinPage.qml"))
            }

            Label {
                width: parent.width
                visible: vaultKeyStore.changeMessage.length > 0
                text: vaultKeyStore.changeMessage
                wrapMode: Text.WordWrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            SectionHeader { text: qsTr("Import and export") }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Import accounts")
                onClicked: pageStack.push(Qt.resolvedUrl("ImportPage.qml"))
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Export accounts")
                enabled: accountModel.count > 0
                onClicked: {
                    var page = pageStack.push(Qt.resolvedUrl("BackupExportPage.qml"))
                    page.done.connect(function(message) { toast.show(message) })
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Restore accounts")
                onClicked: {
                    var page = pageStack.push(Qt.resolvedUrl("BackupImportPage.qml"), {restoreMode: true})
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
