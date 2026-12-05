import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

// Encrypted additive import, or complete restoration from .enc / OTP URI text.
Page {
    id: backupImportPage

    Connections {
        target: vaultKeyStore
        onAboutToLock: { backupImportPage.foundAccounts = []; replaceWarning.checked = false; passphrase.text = ""; passphrase.focus = false }
    }

    signal done(string message)

    property bool restoreMode: false
    property bool encrypted: !restoreMode || formatBox.currentIndex === 0
    property bool ready: vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter
    property string filePath: ""
    property var foundAccounts: []

    allowedOrientations: Orientation.Portrait

    Component {
        id: filePickerComponent

        FilePickerPage {
            onSelectedContentPropertiesChanged: {
                if (selectedContentProperties) {
                    backupImportPage.fileChosen(
                                selectedContentProperties.filePath)
                }
            }
        }
    }

    function fileChosen(path) {
        filePath = path
        foundAccounts = []
        replaceWarning.checked = false
        passphrase.text = ""
    }

    function openBackup() {
        if (!ready || filePath.length === 0 || (encrypted && passphrase.text.length === 0)) return
        foundAccounts = []
        replaceWarning.checked = false
        var result = !encrypted ? importer.readRestoreText(filePath)
                    : restoreMode ? backup.openRestore(filePath, passphrase.text)
                                  : backup.openBackup(filePath, passphrase.text)
        passphrase.text = ""
        passphrase.focus = false
        if (!result.ok) {
            toast.show(result.error)
            return
        }
        foundAccounts = result.accounts
    }

    function doRestore() {
        if (!ready || foundAccounts.length === 0) return
        if (restoreMode) {
            if (!replaceWarning.checked) return
            if (!importer.restoreAccounts(foundAccounts)) {
                toast.show(qsTr("Restore failed. Existing accounts were kept."))
                return
            }
            var restored = foundAccounts.length
            foundAccounts = []
            replaceWarning.checked = false
            accountModel.refresh()
            backupImportPage.done(qsTr("%n account restored", "", restored))
            pageStack.pop()
            return
        }
        var added = importer.importAccounts(foundAccounts)
        if (added > 0) {
            foundAccounts = []
            accountModel.refresh()
            backupImportPage.done(qsTr("%n account imported", "", added))
            pageStack.pop()
        } else {
            toast.show(qsTr("Nothing imported — duplicates or errors"))
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            x: Theme.horizontalPageMargin
            width: parent.width - Theme.horizontalPageMargin * 2
            spacing: Theme.paddingMedium

            PageHeader {
                title: backupImportPage.restoreMode ? qsTr("Restore accounts") : qsTr("Import encrypted file")
                leftMargin: 0
            }

            Label {
                width: parent.width
                text: backupImportPage.restoreMode ? qsTr("Replace every existing account with the accounts in the selected file. Your PIN and settings will stay unchanged.") : qsTr("Add accounts from an encrypted SailAuth or FelisAuth file. Existing accounts are kept and duplicates are skipped.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }

            ComboBox {
                id: formatBox
                width: parent.width
                visible: backupImportPage.restoreMode
                label: qsTr("Format")
                menu: ContextMenu {
                    MenuItem { text: qsTr("Encrypted file (.enc)"); onClicked: backupImportPage.fileChosen("") }
                    MenuItem { text: qsTr("Plain OTP text (.txt)"); onClicked: backupImportPage.fileChosen("") }
                }
            }

            SectionHeader {
                text: qsTr("File")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: backupImportPage.filePath.length > 0
                      ? backupImportPage.filePath.substring(
                            backupImportPage.filePath.lastIndexOf('/') + 1)
                      : qsTr("Choose file")
                onClicked: pageStack.push(filePickerComponent)
            }

            SectionHeader {
                text: qsTr("Passphrase")
                visible: backupImportPage.encrypted && backupImportPage.filePath.length > 0
            }

            TextField {
                id: passphrase
                width: parent.width
                visible: backupImportPage.encrypted && backupImportPage.filePath.length > 0
                label: qsTr("Passphrase")
                placeholderText: qsTr("The one used when exporting")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                EnterKey.enabled: text.length > 0
                EnterKey.onClicked: backupImportPage.openBackup()
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Read file")
                visible: backupImportPage.filePath.length > 0
                enabled: backupImportPage.ready && (!backupImportPage.encrypted || passphrase.text.length > 0)
                onClicked: backupImportPage.openBackup()
            }

            SectionHeader {
                text: qsTr("Accounts in file")
                visible: backupImportPage.foundAccounts.length > 0
            }

            Column {
                id: results
                width: parent.width
                visible: backupImportPage.foundAccounts.length > 0
                spacing: Theme.paddingSmall

                Repeater {
                    model: backupImportPage.foundAccounts

                    delegate: ListItem {
                        width: results.width
                        contentHeight: Theme.itemSizeSmall

                        Label {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - Theme.horizontalPageMargin * 2
                            text: (modelData.issuer.length > 0
                                   ? modelData.issuer + " — " : "") + modelData.name
                            color: Theme.primaryColor
                            font.pixelSize: Theme.fontSizeSmall
                            truncationMode: TruncationMode.Fade
                        }
                    }
                }
            }

            TextSwitch {
                id: replaceWarning
                width: parent.width
                visible: backupImportPage.restoreMode && backupImportPage.foundAccounts.length > 0
                text: qsTr("I understand that all %1 existing accounts will be replaced.").arg(accountModel.count)
                checked: false
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: backupImportPage.restoreMode ? qsTr("Restore %n account", "", backupImportPage.foundAccounts.length) : qsTr("Import %n account", "", backupImportPage.foundAccounts.length)
                enabled: backupImportPage.ready && (!backupImportPage.restoreMode || replaceWarning.checked)
                visible: backupImportPage.foundAccounts.length > 0
                onClicked: backupImportPage.doRestore()
            }
        }
    }

    Toast { id: toast }
}
