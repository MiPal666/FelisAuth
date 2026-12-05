import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
Dialog {
    id: page
    allowedOrientations: Orientation.Portrait
    property bool encrypted: formatBox.currentIndex === 0
    property bool pasted: formatBox.currentIndex === 2
    property bool replaceMode: modeBox.currentIndex === 1
    property string filePath: ""
    property var found: []
    property bool verified: false
    property int added: 0
    property int duplicates: 0
    property int skipped: 0
    property string errorMessage: ""
    property bool initializing: true
    property bool clearing: false
    property int focusTries: 0
    property var mainDestination: null
    readonly property bool ready: vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter
    canAccept: ready && verified && found.length > 0 && (!replaceMode || replaceWarning.checked)
    acceptDestination: mainDestination
    acceptDestinationAction: PageStackAction.Pop
    Component.onCompleted: { mainDestination = pageStack.find(function(p) { return p.accountListPage === true }); initializing = false }
    function invalidate() { found = []; verified = false; added = 0; duplicates = 0; skipped = 0; replaceWarning.checked = false; errorMessage = "" }
    function clearSensitive() { focusTimer.stop(); pasteTimer.stop(); clearing = true; invalidate(); passphrase.text = ""; pastedText.text = ""; passphrase.focus = false; pastedText.focus = false; clearing = false }
    Connections { target: vaultKeyStore; onAboutToLock: page.clearSensitive() }
    function fileChosen(path) {
        if (!ready) return
        invalidate(); filePath = path; passphrase.text = ""
        if (encrypted) { focusTries = 0; focusTimer.restart() }
        else readSource()
    }
    function readSource(keepFocus) {
        invalidate()
        if (!ready || (!pasted && !filePath.length) || (encrypted && !passphrase.text.length)) return
        var r
        if (encrypted) r = replaceMode ? backup.openRestore(filePath, passphrase.text) : backup.openBackup(filePath, passphrase.text)
        else if (replaceMode) r = pasted ? importer.readRestoreContent(pastedText.text) : importer.readRestoreText(filePath)
        else { var a = pasted ? importer.parseText(pastedText.text) : importer.parseFile(filePath); r = {ok: a.length > 0, accounts: a, skipped: importer.skippedCount(), error: qsTr("No valid accounts found")} }
        skipped = r.skipped || 0
        if (!r.ok || !r.accounts.length) { errorMessage = r.error || qsTr("No valid accounts found"); return }
        if (!replaceMode) {
            var stats = database.mergePreview(r.accounts, false)
            if (!stats.ok) { errorMessage = qsTr("Invalid accounts. No accounts were changed."); return }
            added = stats.added; duplicates = stats.duplicates
        }
        found = r.accounts; verified = true
        if (!keepFocus) { passphrase.focus = false; pastedText.focus = false; Qt.inputMethod.hide() }
    }
    function formatChanged() {
        if (initializing) return
        clearSensitive(); filePath = ""
    }
    function modeChanged() {
        if (initializing) return
        invalidate()
        if (!encrypted || passphrase.text.length) readSource(pasted)
    }
    onDone: {
        if (result === DialogResult.Accepted && canAccept) {
            var ok = false; var message = ""
            if (replaceMode) {
                ok = importer.restoreAccounts(found)
                if (ok) message = qsTr("Restored %1 accounts").arg(found.length)
            } else {
                var stats = database.mergePreview(found, true)
                ok = stats.ok
                if (ok) { message = qsTr("Imported %1 accounts; skipped %2 duplicates").arg(stats.added).arg(stats.duplicates); if (skipped) message += "\n" + qsTr("Unsupported or invalid accounts skipped: %1").arg(skipped) }
            }
            if (ok) accountModel.refresh()
            if (mainDestination) mainDestination.showFeedback(ok ? message : qsTr("Could not save encrypted vault"), ok ? 5000 : 0)
        }
        clearSensitive()
    }
    Timer { id: focusTimer; interval: 250; onTriggered: if (page.ready && page.encrypted && page.filePath.length) { if (pageStack.currentPage === page) { passphrase.forceActiveFocus(); Qt.inputMethod.show() } else if (++page.focusTries < 8) restart() } }
    Timer { id: pasteTimer; interval: 250; onTriggered: if (page.pasted && page.ready) page.readSource(true) }
    Component { id: picker; FilePickerPage { onSelectedContentPropertiesChanged: if (selectedContentProperties) page.fileChosen(selectedContentProperties.filePath) } }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column; width: parent.width; spacing: Theme.paddingMedium
            DialogHeader { title: qsTr("Import accounts"); acceptText: page.replaceMode ? qsTr("Restore") : qsTr("Import") }
            ComboBox { id: formatBox; currentIndex: 0; width: parent.width; label: qsTr("Format"); menu: ContextMenu { MenuItem { text: qsTr("Encrypted file (.enc)") } MenuItem { text: qsTr("Plain file (.txt / .json)") } MenuItem { text: qsTr("OTP URI text") } }
                onCurrentIndexChanged: page.formatChanged() }
            ValueButton { width: parent.width; visible: !page.pasted; label: qsTr("File"); value: page.filePath.length ? page.filePath.substring(page.filePath.lastIndexOf('/') + 1) : qsTr("Choose file"); onClicked: pageStack.push(picker) }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: !page.pasted && page.filePath.length > 0; text: page.filePath; wrapMode: Text.Wrap; color: Theme.secondaryColor; textFormat: Text.PlainText }
            TextField { id: passphrase; width: parent.width; visible: page.encrypted && page.filePath.length > 0; label: qsTr("Passphrase"); placeholderText: label; echoMode: TextInput.Password; inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData; EnterKey.enabled: text.length > 0; EnterKey.iconSource: "image://theme/icon-m-enter-accept"; EnterKey.onClicked: page.readSource(); onTextChanged: if (!page.initializing && !page.clearing) page.invalidate() }
            TextArea { id: pastedText; width: parent.width; visible: page.pasted; label: qsTr("Paste otpauth:// URIs"); placeholderText: "otpauth://totp/..."; inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData; onTextChanged: if (!page.initializing && !page.clearing) { page.invalidate(); pasteTimer.restart() } }
            ComboBox { id: modeBox; currentIndex: 0; width: parent.width; label: qsTr("Import mode"); menu: ContextMenu { MenuItem { text: qsTr("Add to existing accounts") } MenuItem { text: qsTr("Replace all accounts") } }
                onCurrentIndexChanged: page.modeChanged() }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: page.replaceMode ? qsTr("All existing accounts will be replaced. PIN and settings remain unchanged. Plain restoration requires OTP URI text.") : qsTr("New accounts are added; duplicates are skipped."); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: page.errorMessage.length > 0; text: page.errorMessage; color: Theme.errorColor; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            SectionHeader { text: qsTr("Summary"); visible: page.verified }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: page.verified; text: qsTr("Existing accounts: %1").arg(accountModel.count) + "\n" + qsTr("Accounts in file: %1").arg(page.found.length) + (page.replaceMode ? "" : "\n" + qsTr("Duplicates: %1").arg(page.duplicates) + "\n" + qsTr("New accounts: %1").arg(page.added)) + "\n" + qsTr("Resulting accounts: %1").arg(page.replaceMode ? page.found.length : accountModel.count + page.added); color: Theme.primaryColor; wrapMode: Text.WordWrap }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: !page.replaceMode && page.skipped > 0; text: qsTr("Unsupported or invalid accounts skipped: %1").arg(page.skipped); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
            TextSwitch { id: replaceWarning; width: parent.width; visible: page.verified && page.replaceMode; text: qsTr("I understand that all %1 existing accounts will be replaced.").arg(accountModel.count) }
        }
        VerticalScrollDecorator {}
    }
}
