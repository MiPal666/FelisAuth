import QtQuick 2.0
import Sailfish.Silica 1.0
Page {
    id: page
    allowedOrientations: Orientation.Portrait
    property bool entered: false
    property bool creating: vaultKeyStore.state === "missing"
    property bool pinReady: !vaultKeyStore.busy && vaultKeyStore.canEnter && (creating || (vaultKeyStore.state === "locked" && vaultKeyStore.retrySeconds === 0))
    property bool resetAvailable: !vaultKeyStore.busy && (vaultKeyStore.state === "locked" || vaultKeyStore.state === "error" || vaultKeyStore.state === "resetPending")
    function clearPin() { pin.text = ""; confirm.text = ""; pin.focus = false; confirm.focus = false; focusTimer.stop() }
    function updatePage() {
        if (status !== PageStatus.Active || entered || !vaultKeyStore.canEnter || !pin || !confirm) return
        if (vaultKeyStore.state === "unlocked") { entered = true; clearPin(); Qt.inputMethod.hide(); pageStack.replace(Qt.resolvedUrl("MainPage.qml"), {}, PageStackAction.Immediate) }
        else if (vaultKeyStore.state === "idle" && !vaultKeyStore.busy) vaultKeyStore.load()
        else if (pinReady && !pin.activeFocus && !confirm.activeFocus && !focusTimer.running) focusTimer.start()
    }
    function submit() {
        if (!pinReady || !/^[0-9]{6,12}$/.test(pin.text) || (creating && pin.text !== confirm.text)) return
        var a = pin.text; var b = confirm.text; var setup = creating
        clearPin(); Qt.inputMethod.hide()
        if (setup) vaultKeyStore.createPin(a, b); else vaultKeyStore.verifyPin(a)
        a = ""; b = ""
    }
    onStatusChanged: { if (status === PageStatus.Active) updatePage(); else if (status === PageStatus.Deactivating) { clearPin(); Qt.inputMethod.hide() } }
    onPinReadyChanged: if (pinReady) updatePage()
    Timer { id: focusTimer; interval: 220; onTriggered: if (page.status === PageStatus.Active && page.pinReady && !page.entered) { pin.forceActiveFocus(); Qt.inputMethod.show() } }
    Connections { target: vaultKeyStore; onChanged: page.updatePage(); onClearPinEntry: page.clearPin() }
    Connections { target: Qt.application; onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) page.clearPin(); else page.updatePage() }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: Math.max(height, column.height + 2 * Theme.paddingLarge)
        PullDownMenu {
            MenuItem { text: qsTr("About"); onClicked: { page.clearPin(); pageStack.push(Qt.resolvedUrl("AboutPage.qml")) } }
            MenuItem { visible: page.resetAvailable; text: vaultKeyStore.state === "resetPending" ? qsTr("Finish vault reset") : qsTr("Forgot PIN?"); onClicked: { page.clearPin(); pageStack.push(Qt.resolvedUrl("ResetVaultPage.qml")) } }
            MenuItem { visible: !vaultKeyStore.busy && (vaultKeyStore.state === "error" || vaultKeyStore.state === "idle"); text: qsTr("Retry"); onClicked: vaultKeyStore.load() }
        }
        Column {
            id: column
            width: parent.width - 2 * Theme.horizontalPageMargin
            x: Theme.horizontalPageMargin
            y: Math.max(Theme.paddingLarge, (parent.height - height) / 2)
            spacing: Theme.paddingMedium
            Image { anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(172, parent.width * 0.32); height: width; source: Qt.resolvedUrl("../img/harbour-felisauth.png"); fillMode: Image.PreserveAspectFit; smooth: true }
            Label { width: parent.width; text: "FelisAuth"; horizontalAlignment: Text.AlignHCenter; font.pixelSize: Theme.fontSizeExtraLarge }
            Label { width: parent.width; text: appVersion; horizontalAlignment: Text.AlignHCenter; color: Theme.secondaryHighlightColor; font.pixelSize: Theme.fontSizeSmall }
            Label { width: parent.width; text: page.creating ? qsTr("Create a PIN to protect your accounts.") : qsTr("Unlock your encrypted vault."); color: Theme.secondaryColor; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; visible: page.pinReady }
            Label { width: parent.width; text: vaultKeyStore.message; textFormat: Text.PlainText; visible: text.length > 0; color: Theme.highlightColor; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
            Label { width: parent.width; visible: !vaultKeyStore.monitorReady && !vaultKeyStore.busy; text: qsTr("Waiting for device lock state. Retry or restart the application if this persists."); color: Theme.secondaryColor; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: vaultKeyStore.busy; visible: running }
            TextField {
                id: pin; anchors.horizontalCenter: parent.horizontalCenter; width: Math.min(parent.width, Theme.itemSizeLarge * 3); visible: page.pinReady; enabled: page.pinReady
                label: qsTr("PIN (6–12 digits)"); placeholderText: label; echoMode: TextInput.Password; horizontalAlignment: TextInput.AlignHCenter
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,12}/ }
                EnterKey.enabled: /^[0-9]{6,12}$/.test(text); EnterKey.iconSource: page.creating ? "image://theme/icon-m-enter-next" : "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: if (page.creating) confirm.forceActiveFocus(); else page.submit()
            }
            TextField {
                id: confirm; anchors.horizontalCenter: parent.horizontalCenter; width: pin.width; visible: page.pinReady && page.creating; enabled: visible
                label: qsTr("Repeat PIN"); placeholderText: label; echoMode: TextInput.Password; horizontalAlignment: TextInput.AlignHCenter
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                validator: RegExpValidator { regExp: /[0-9]{0,12}/ }
                EnterKey.enabled: /^[0-9]{6,12}$/.test(pin.text) && pin.text === text; EnterKey.iconSource: "image://theme/icon-m-enter-accept"; EnterKey.onClicked: page.submit()
            }
            Label { width: parent.width; visible: page.creating && confirm.text.length >= 6 && confirm.text !== pin.text; text: qsTr("PINs do not match"); color: Theme.errorColor; horizontalAlignment: Text.AlignHCenter }
            Label { width: parent.width; visible: vaultKeyStore.state === "locked" && vaultKeyStore.retrySeconds > 0; text: qsTr("Try again in %1 s").arg(vaultKeyStore.retrySeconds); color: Theme.secondaryColor; horizontalAlignment: Text.AlignHCenter }
        }
    }
}
