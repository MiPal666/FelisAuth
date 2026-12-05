import QtQuick 2.0
import Sailfish.Silica 1.0

// Mandatory entry page. Never push the account page before successful vault opening.
Page {
    id: page
    allowedOrientations: Orientation.Portrait
    function clearPin() { pin.text = ""; confirm.text = ""; pin.focus = false; confirm.focus = false }
    property bool confirmReset: false
    function clearEntry() { clearPin(); confirmReset = false }
    property bool entered: false
    function updatePage() {
        if (status !== PageStatus.Active || entered || !vaultKeyStore.canEnter) return
        if (vaultKeyStore.state === "unlocked") {
            entered = true
            clearPin()
            pageStack.replace(Qt.resolvedUrl("MainPage.qml"), {}, PageStackAction.Immediate)
        } else if (vaultKeyStore.state === "idle" && !vaultKeyStore.busy) {
            vaultKeyStore.load()
        }
    }
    onStatusChanged: {
        if (status === PageStatus.Active) updatePage()
        if (status === PageStatus.Deactivating) clearEntry()
    }
    Connections {
        target: vaultKeyStore
        onChanged: page.updatePage()
        onClearPinEntry: page.clearEntry()
    }
    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) page.clearEntry()
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            spacing: Theme.paddingMedium
            PageHeader { title: "FelisAuth"; leftMargin: 0 }
            Label {
                width: parent.width
                text: vaultKeyStore.state === "resetPending" ? qsTr("Vault reset") :
                      vaultKeyStore.state === "missing" ? qsTr("Create a PIN to protect your accounts.") : qsTr("Unlock your encrypted vault.")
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
                visible: !page.confirmReset && !vaultKeyStore.busy && (vaultKeyStore.state === "missing" || vaultKeyStore.state === "locked")
                enabled: vaultKeyStore.canEnter && (vaultKeyStore.state === "missing" || vaultKeyStore.retrySeconds === 0)
                label: qsTr("Six-digit PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            TextField {
                id: confirm
                width: parent.width
                visible: !page.confirmReset && !vaultKeyStore.busy && vaultKeyStore.state === "missing"
                label: qsTr("Repeat PIN")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,6}/ }
            }
            Label {
                width: parent.width
                visible: !page.confirmReset && vaultKeyStore.state === "locked" && vaultKeyStore.retrySeconds > 0
                text: qsTr("Try again in %1 s").arg(vaultKeyStore.retrySeconds)
                color: Theme.secondaryColor
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !page.confirmReset && !vaultKeyStore.busy && (vaultKeyStore.state === "missing" || vaultKeyStore.state === "locked")
                text: vaultKeyStore.state === "missing" ? qsTr("Create PIN") : qsTr("Unlock")
                enabled: vaultKeyStore.canEnter && /^[0-9]{6}$/.test(pin.text) && (vaultKeyStore.state === "missing" ? pin.text === confirm.text : vaultKeyStore.retrySeconds === 0)
                onClicked: {
                    var first = pin.text
                    var second = confirm.text
                    var creating = vaultKeyStore.state === "missing"
                    page.clearPin()
                    if (creating) vaultKeyStore.createPin(first, second)
                    else vaultKeyStore.verifyPin(first)
                    first = ""; second = ""
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !page.confirmReset && !vaultKeyStore.busy && (vaultKeyStore.state === "error" || vaultKeyStore.state === "idle")
                text: qsTr("Retry")
                enabled: vaultKeyStore.canEnter
                onClicked: { page.clearPin(); vaultKeyStore.load() }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !page.confirmReset && !vaultKeyStore.busy &&
                         (vaultKeyStore.state === "locked" || vaultKeyStore.state === "error" || vaultKeyStore.state === "resetPending")
                enabled: vaultKeyStore.canEnter
                text: vaultKeyStore.state === "resetPending" ? qsTr("Finish vault reset") : qsTr("Forgot PIN?")
                onClicked: { page.clearPin(); page.confirmReset = true }
            }
            Label {
                width: parent.width
                visible: page.confirmReset && !vaultKeyStore.busy
                text: qsTr("All local accounts and their protected keys will be permanently removed. Without an existing backup or other recovery method, you may lose access to your accounts. Exported backup files are not deleted. This action cannot be undone.")
                color: Theme.errorColor
                wrapMode: Text.WordWrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.confirmReset && !vaultKeyStore.busy
                text: qsTr("Cancel")
                onClicked: page.confirmReset = false
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.confirmReset && !vaultKeyStore.busy
                enabled: vaultKeyStore.canEnter
                text: qsTr("Delete all accounts")
                onClicked: { page.confirmReset = false; vaultKeyStore.resetVault() }
            }
        }
    }
}
