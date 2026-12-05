import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    allowedOrientations: Orientation.Portrait
    backNavigation: !vaultKeyStore.busy
    function clearFields() {
        oldPin.text = ""; newPin.text = ""; confirmation.text = ""
        oldPin.focus = false; newPin.focus = false; confirmation.focus = false
    }
    onStatusChanged: {
        if (status === PageStatus.Active) vaultKeyStore.beginPinChange()
        if (status === PageStatus.Deactivating) clearFields()
    }
    Connections {
        target: vaultKeyStore
        onClearPinEntry: page.clearFields()
    }
    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) page.clearFields()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("Change PIN"); leftMargin: 0 }
            Label {
                width: parent.width
                text: qsTr("Change the PIN protecting your vault. Your accounts will remain unchanged.")
                wrapMode: Text.WordWrap
                color: Theme.secondaryColor
            }
            Label {
                width: parent.width
                visible: text.length > 0
                text: vaultKeyStore.changeMessage
                color: Theme.highlightColor
                wrapMode: Text.WordWrap
            }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: vaultKeyStore.busy; visible: running }
            TextField {
                id: oldPin
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: !vaultKeyStore.busy && vaultKeyStore.canEnter && vaultKeyStore.retrySeconds === 0
                label: qsTr("Current PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            TextField {
                id: newPin
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: oldPin.enabled
                label: qsTr("New six-digit PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            TextField {
                id: confirmation
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: oldPin.enabled
                label: qsTr("Repeat new PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            Label {
                width: parent.width
                visible: vaultKeyStore.retrySeconds > 0
                text: qsTr("Try again in %1 s").arg(vaultKeyStore.retrySeconds)
                color: Theme.secondaryColor
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !vaultKeyStore.changeDone
                text: qsTr("Change PIN")
                enabled: oldPin.enabled && /^[0-9]{6}$/.test(oldPin.text) && /^[0-9]{6}$/.test(newPin.text) && newPin.text !== oldPin.text && newPin.text === confirmation.text
                onClicked: {
                    var a = oldPin.text; var b = newPin.text; var c = confirmation.text
                    page.clearFields()
                    vaultKeyStore.changePin(a, b, c)
                    a = ""; b = ""; c = ""
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: vaultKeyStore.changeDone && !vaultKeyStore.busy
                text: qsTr("Done")
                onClicked: pageStack.pop()
            }
        }
    }
}
