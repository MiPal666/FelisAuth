import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: settingsPage
    readonly property bool preferencesPage: true
    property string pendingFeedback: ""
    property int pendingDuration: 3000
    function showFeedback(message, duration) {
        pendingFeedback = message; pendingDuration = duration
        if (status === PageStatus.Active) displayFeedback()
    }
    function displayFeedback() {
        if (pendingFeedback.length) { toast.show(pendingFeedback, pendingDuration); pendingFeedback = "" }
    }
    onStatusChanged: if (status === PageStatus.Active) displayFeedback()
    Connections { target: vaultKeyStore; onAboutToLock: { pendingFeedback = ""; toast.clear() } }


    allowedOrientations: Orientation.Portrait

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: settingsColumn.height + Theme.paddingLarge

        Column {
            id: settingsColumn
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: qsTr("Settings")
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
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Turning off the screen locks the vault immediately. Copied codes are cleared after 30 seconds, when the phone locks, or when you lock the vault manually.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                wrapMode: Text.WordWrap
            }

            ValueButton {
                width: parent.width
                label: qsTr("Change PIN")
                description: qsTr("Change the PIN protecting your vault. Your accounts will remain unchanged.")
                enabled: !vaultKeyStore.busy && vaultKeyStore.retrySeconds === 0
                onClicked: pageStack.push(Qt.resolvedUrl("ChangePinPage.qml"))
            }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: vaultKeyStore.busy; visible: running }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: vaultKeyStore.changeMessage.length > 0
                text: vaultKeyStore.changeMessage
                wrapMode: Text.WordWrap
                color: Theme.highlightColor
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: vaultKeyStore.retrySeconds > 0; text: qsTr("Try again in %1 s").arg(vaultKeyStore.retrySeconds); color: Theme.secondaryColor }
            SectionHeader { text: qsTr("Import and export") }
            ValueButton {
                width: parent.width
                label: qsTr("Import accounts")
                description: qsTr("Add accounts or replace the entire vault")
                onClicked: pageStack.push(Qt.resolvedUrl("ImportPage.qml"))
            }
            ValueButton {
                width: parent.width
                label: qsTr("Export accounts")
                description: qsTr("Transfer accounts or create a backup")
                enabled: accountModel.count > 0
                onClicked: pageStack.push(Qt.resolvedUrl("BackupExportPage.qml"))
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Accounts are stored only in this device's app data directory. Nothing is uploaded anywhere.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }
        }
    }
    Toast { id: toast }
}
