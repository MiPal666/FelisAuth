import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: page
    allowedOrientations: Orientation.Portrait
    backNavigation: !vaultKeyStore.busy
    function clearFields() {
        oldPin.text = ""; newPin.text = ""; confirmation.text = ""
        oldPin.focus = false; newPin.focus = false; confirmation.focus = false
    }
    canAccept: oldPin.enabled && /^[0-9]{6,12}$/.test(oldPin.text) && /^[0-9]{6,12}$/.test(newPin.text) && newPin.text !== oldPin.text && newPin.text === confirmation.text
    onOpened: { vaultKeyStore.beginPinChange(); oldPin.forceActiveFocus(); Qt.inputMethod.show() }
    onDone: {
        if (result === DialogResult.Accepted && canAccept) {
            var a = oldPin.text; var b = newPin.text; var c = confirmation.text
            clearFields(); vaultKeyStore.changePin(a, b, c); a = ""; b = ""; c = ""
        }
        clearFields()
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
            DialogHeader { title: qsTr("Change PIN"); acceptText: qsTr("Change") }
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
                textFormat: Text.PlainText
                color: Theme.highlightColor
                wrapMode: Text.WordWrap
            }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: vaultKeyStore.busy; visible: running }
            TextField {
                id: oldPin
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: newPin.forceActiveFocus()
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: !vaultKeyStore.busy && vaultKeyStore.canEnter && vaultKeyStore.retrySeconds === 0
                label: qsTr("Current PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,12}/ }
            }
            TextField {
                id: newPin
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: confirmation.forceActiveFocus()
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: oldPin.enabled
                label: qsTr("New PIN (6–12 digits)")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,12}/ }
            }
            TextField {
                id: confirmation
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: { focus = false; Qt.inputMethod.hide() }
                width: parent.width
                visible: !vaultKeyStore.changeDone
                enabled: oldPin.enabled
                label: qsTr("Repeat new PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,12}/ }
            }
            Label {
                width: parent.width
                visible: vaultKeyStore.retrySeconds > 0
                text: qsTr("Try again in %1 s").arg(vaultKeyStore.retrySeconds)
                color: Theme.secondaryColor
            }
        }
        VerticalScrollDecorator {}
    }
}
