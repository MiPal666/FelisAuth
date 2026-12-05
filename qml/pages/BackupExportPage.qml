import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

// Selected/all accounts export.
Dialog {
    id: exportPage

    Connections {
        target: vaultKeyStore
        onAboutToLock: { exportPage.selectedIds = []; passphrase.text = ""; confirm.text = ""; passphrase.focus = false; confirm.focus = false }
    }


    allowedOrientations: Orientation.Portrait

    property bool encrypted: formatBox.currentIndex === 0
    property bool allAccounts: scopeBox.currentIndex === 0
    property var selectedIds: []
    property string originalPath: backup.transferPath(encrypted, false)
    property string folder: backup.transferPath(true, false).replace(/\/[^/]+$/, "")
    property string targetPath: folder + "/" + originalPath.substring(originalPath.lastIndexOf('/') + 1)
    canAccept: readyToExport && folder.length > 0
    Component { id: folderPicker; FolderPickerDialog { onAccepted: if (vaultKeyStore.state === "unlocked" && selectedPath.length) exportPage.folder = selectedPath } }
    onDone: {
        if (result === DialogResult.Accepted && canAccept) exportNow()
        passphrase.text = ""; confirm.text = ""; selectedIds = []; plainWarning.checked = false
    }
    property bool readyToExport: vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter
                                 && (allAccounts ? accountModel.count > 0 : selectedIds.length > 0)
                                 && (encrypted ? passphrase.text.length > 0 && passphrase.text === confirm.text : plainWarning.checked)

    function toggleAccount(id) {
        var ids = selectedIds.slice(0)
        var index = ids.indexOf(id)
        if (index >= 0) ids.splice(index, 1)
        else ids.push(id)
        selectedIds = ids
    }

    function fileName() {
        return targetPath.substring(targetPath.lastIndexOf('/') + 1)
    }

    function exportNow() {
        if (!readyToExport) return
        var error = backup.saveExport(targetPath, encrypted ? passphrase.text : "",
                                      encrypted, allAccounts, selectedIds)
        var dest = pageStack.find(function(p) { return p.preferencesPage === true })
        if (dest) dest.showFeedback(error.length ? error : qsTr("Export saved: %1").arg(targetPath), error.length ? 0 : 5000)
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            x: Theme.horizontalPageMargin
            width: parent.width - Theme.horizontalPageMargin * 2
            spacing: Theme.paddingMedium

            DialogHeader { title: qsTr("Export accounts"); acceptText: qsTr("Export") }

            SectionHeader { text: qsTr("Format") }

            ComboBox {
                id: formatBox
                currentIndex: 0
                onCurrentIndexChanged: if (plainWarning) plainWarning.checked = false
                width: parent.width
                label: qsTr("Format")
                menu: ContextMenu {
                    MenuItem { text: qsTr("Encrypted export (.enc)") }
                    MenuItem { text: qsTr("Plain text for other apps (.txt)") }
                }
            }

            Label {
                width: parent.width
                text: exportPage.encrypted
                      ? qsTr("Create an encrypted export compatible with SailAuth and FelisAuth.")
                      : qsTr("Write one otpauth:// URI per line — readable by GNOME Authenticator, FreeOTP+, Aegis and other apps.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }

            ComboBox {
                id: scopeBox
                width: parent.width
                label: qsTr("Accounts")
                menu: ContextMenu {
                    MenuItem { text: qsTr("All accounts") }
                    MenuItem { text: qsTr("Selected accounts") }
                }
            }

            Label {
                width: parent.width
                visible: !exportPage.allAccounts
                text: qsTr("Select accounts to export: %1").arg(exportPage.selectedIds.length)
                color: Theme.secondaryColor
                wrapMode: Text.WordWrap
            }

            Column {
                width: parent.width
                visible: !exportPage.allAccounts
                Repeater {
                    model: exportPage.allAccounts ? 0 : accountModel
                    delegate: ListItem {
                        width: parent.width
                        contentHeight: Theme.itemSizeSmall
                        onClicked: exportPage.toggleAccount(model.accountId)
                        Label {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: (exportPage.selectedIds.indexOf(model.accountId) >= 0 ? "✓  " : "○  ")
                                  + (model.issuer.length > 0 ? model.issuer + " — " : "") + model.name
                            color: exportPage.selectedIds.indexOf(model.accountId) >= 0 ? Theme.highlightColor : Theme.primaryColor
                            truncationMode: TruncationMode.Fade
                        }
                    }
                }
            }

            SectionHeader { text: qsTr("Location") }
            ValueButton { width: parent.width; label: qsTr("Destination folder"); value: exportPage.folder; onClicked: pageStack.push(folderPicker) }
            Label { width: parent.width; text: qsTr("File: %1").arg(exportPage.fileName()); color: Theme.secondaryColor; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            SectionHeader {
                text: qsTr("Passphrase")
                visible: exportPage.encrypted
            }

            TextField {
                id: passphrase
                visible: exportPage.encrypted
                width: parent.width
                label: qsTr("Passphrase")
                placeholderText: qsTr("Encrypts the file")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                EnterKey.enabled: text.length > 0
                EnterKey.onClicked: confirm.forceActiveFocus()
            }

            TextField {
                id: confirm
                visible: exportPage.encrypted
                width: parent.width
                label: qsTr("Repeat passphrase")
                placeholderText: qsTr("Must match")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhSensitiveData
                EnterKey.enabled: exportPage.readyToExport
                EnterKey.onClicked: { focus = false; Qt.inputMethod.hide() }
            }

            Label {
                width: parent.width
                visible: exportPage.encrypted && confirm.text.length > 0
                         && confirm.text !== passphrase.text
                text: qsTr("Passphrases do not match")
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
            }

            Label {
                width: parent.width
                visible: exportPage.encrypted
                text: qsTr("The encrypted file opens only with this passphrase. Use a strong, separate passphrase and keep it safe.")
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }

            Label {
                width: parent.width
                visible: !exportPage.encrypted
                text: qsTr("Plain text is not encrypted: anyone who gets this file can generate your codes. Delete it after the other app has imported it.")
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }

            TextSwitch {
                id: plainWarning
                visible: !exportPage.encrypted
                width: parent.width
                text: qsTr("I understand the risks of an unencrypted export")
                checked: false
            }

        }
        VerticalScrollDecorator {}
    }
}
