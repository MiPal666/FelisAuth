import QtQuick 2.0
import Sailfish.Silica 1.0

// Development step: validates the key only; the SQLite account store is unchanged.
Page {
    id: page
    allowedOrientations: Orientation.Portrait
    function clearPin() { pin.text = ""; confirm.text = ""; pin.focus = false; confirm.focus = false }
    onStatusChanged: {
        if (status === PageStatus.Active && vaultKeyStore.state === "idle" && !vaultKeyStore.busy)
            vaultKeyStore.load()
        if (status === PageStatus.Deactivating) { clearPin(); vaultKeyStore.leave() }
    }
    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) page.clearPin()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium
            PageHeader { title: "PIN (DEV)"; leftMargin: 0 }
            Label {
                width: parent.width
                text: "Development only: verifies PIN and protected key. Accounts are NOT encrypted yet."
                color: Theme.secondaryColor
                wrapMode: Text.WordWrap
            }
            Label {
                width: parent.width
                text: vaultKeyStore.message
                wrapMode: Text.WordWrap
                color: Theme.highlightColor
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: vaultKeyStore.busy
                visible: running
            }
            TextField {
                id: pin
                width: parent.width
                visible: !vaultKeyStore.busy && (vaultKeyStore.state === "missing" || vaultKeyStore.state === "locked")
                enabled: vaultKeyStore.state === "missing" || vaultKeyStore.retrySeconds === 0
                label: "Six-digit PIN"
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            TextField {
                id: confirm
                width: parent.width
                visible: !vaultKeyStore.busy && vaultKeyStore.state === "missing"
                label: "Repeat PIN"
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            Label {
                width: parent.width
                visible: vaultKeyStore.state === "locked" && vaultKeyStore.retrySeconds > 0
                text: "Try again in " + vaultKeyStore.retrySeconds + " s"
                color: Theme.secondaryColor
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !vaultKeyStore.busy && (vaultKeyStore.state === "missing" || vaultKeyStore.state === "locked")
                text: vaultKeyStore.state === "missing" ? "Create PIN" : "Verify PIN"
                enabled: /^[0-9]{6}$/.test(pin.text) && (vaultKeyStore.state === "missing" ? pin.text === confirm.text : vaultKeyStore.retrySeconds === 0)
                onClicked: {
                    var first = pin.text
                    var second = confirm.text
                    page.clearPin()
                    if (vaultKeyStore.state === "missing") vaultKeyStore.createPin(first, second)
                    else vaultKeyStore.verifyPin(first)
                    first = ""; second = ""
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !vaultKeyStore.busy && (vaultKeyStore.state === "error" || vaultKeyStore.state === "verified" || vaultKeyStore.state === "idle")
                text: "Read protected key again"
                onClicked: { page.clearPin(); vaultKeyStore.load() }
            }
        }
    }
}
