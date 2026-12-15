import QtQuick 2.0
import Sailfish.Silica 1.0
Dialog {
    id: form
    property bool editing: false
    property int accountId: 0
    property string issuer: ""
    property string name: ""
    property string secret: ""
    property int digits: 6
    property int period: 30
    allowedOrientations: Orientation.Portrait
    canAccept: vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter && totp.validateSecret(secretField.text)
               && (digitsField.text === "6" || digitsField.text === "8") && /^[0-9]+$/.test(periodField.text)
               && Number(periodField.text) >= 5 && Number(periodField.text) <= 300
    function wipe() { issuer = ""; name = ""; secret = ""; issuerField.text = ""; nameField.text = ""; secretField.text = ""; reveal.checked = false; revealTimer.stop() }
    Component.onCompleted: { secretField.text = form.secret; form.secret = "" }
    QtObject { id: reveal; property bool checked: false }
    Timer { id: revealTimer; interval: 15000; onTriggered: reveal.checked = false }
    Connections { target: vaultKeyStore; onAboutToLock: form.wipe() }
    Connections { target: Qt.application; onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) { reveal.checked = false; revealTimer.stop() } }
    onDone: {
        if (result === DialogResult.Accepted && canAccept) {
            var ok = editing ? accountModel.updateAccount(accountId, issuerField.text.trim(), nameField.text.trim(), secretField.text.trim(), Number(digitsField.text), Number(periodField.text))
                             : accountModel.addAccount(issuerField.text.trim(), nameField.text.trim(), secretField.text.trim(), Number(digitsField.text), Number(periodField.text))
            var dest = pageStack.find(function(p) { return p.accountListPage === true })
            if (dest) dest.showFeedback(ok ? (editing ? qsTr("Changes saved") : qsTr("Account added")) : qsTr("Could not save encrypted vault"), ok ? 3000 : 0)
        }
        wipe()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: fields.height + Theme.paddingLarge
        Column {
            id: fields
            width: parent.width
            spacing: Theme.paddingMedium
            DialogHeader { title: form.editing ? qsTr("Edit Account") : qsTr("New account"); acceptText: qsTr("Save") }
            TextField { id: issuerField; width: parent.width; label: qsTr("Issuer"); placeholderText: label; text: form.issuer; EnterKey.iconSource: "image://theme/icon-m-enter-next"; EnterKey.onClicked: nameField.forceActiveFocus() }
            TextField { id: nameField; width: parent.width; label: qsTr("Account name"); placeholderText: label; text: form.name; EnterKey.iconSource: "image://theme/icon-m-enter-next"; EnterKey.onClicked: secretField.forceActiveFocus() }
            Row {
                width: parent.width
                TextField {
                    id: secretField
                    width: parent.width - eye.width
                    label: qsTr("Secret key")
                    placeholderText: qsTr("Base32 encoded secret")
                    echoMode: reveal.checked ? TextInput.Normal : TextInput.Password
                    inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData | Qt.ImhNoAutoUppercase
                    EnterKey.iconSource: "image://theme/icon-m-enter-next"
                    EnterKey.onClicked: digitsField.forceActiveFocus()
                }
                IconButton {
                    id: eye
                    width: Theme.itemSizeSmall
                    height: secretField.height
                    icon.source: "image://theme/" + (reveal.checked ? "icon-splus-hide-password" : "icon-splus-show-password")
                    onClicked: {
                        reveal.checked = !reveal.checked
                        if (reveal.checked) revealTimer.restart(); else revealTimer.stop()
                    }
                }
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: secretField.text.length > 0 && !totp.validateSecret(secretField.text); text: qsTr("Not a valid Base32 secret (A–Z and 2–7 only)"); color: Theme.errorColor; wrapMode: Text.WordWrap }
            TextField { id: digitsField; width: parent.width; label: qsTr("Digits"); text: String(form.digits); inputMethodHints: Qt.ImhDigitsOnly; EnterKey.iconSource: "image://theme/icon-m-enter-next"; EnterKey.onClicked: periodField.forceActiveFocus() }
            TextField { id: periodField; width: parent.width; label: qsTr("Period (seconds)"); text: String(form.period); inputMethodHints: Qt.ImhDigitsOnly; EnterKey.iconSource: "image://theme/icon-m-enter-close"; EnterKey.onClicked: { focus = false; Qt.inputMethod.hide() } }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("Digits: 6 or 8. Period: 5–300 seconds."); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
        }
        VerticalScrollDecorator {}
    }
}
