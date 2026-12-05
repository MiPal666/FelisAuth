import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

// Selected/all accounts export.
Page {
    id: exportPage

    Connections {
        target: vaultKeyStore
        onAboutToLock: { exportPage.selectedIds = []; passphrase.text = ""; confirm.text = ""; passphrase.focus = false; confirm.focus = false }
    }

    signal done(string message)

    allowedOrientations: Orientation.Portrait

    property bool encrypted: formatBox.currentIndex === 0
    property bool allAccounts: scopeBox.currentIndex === 0
    property var selectedIds: []
    property string targetPath: backup.transferPath(encrypted, false)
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
        if (error.length > 0) {
            toast.show(error)
        } else {
            passphrase.text = ""
            confirm.text = ""
            exportPage.done(qsTr("Export saved to Documents/%1").arg(fileName()))
            pageStack.pop()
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
                title: qsTr("Export accounts")
                leftMargin: 0
            }

            SectionHeader { text: qsTr("Format") }

            ComboBox {
                id: formatBox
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

            Label {
                width: parent.width
                text: qsTr("File: Documents/%1").arg(exportPage.fileName())
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                truncationMode: TruncationMode.Fade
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
                EnterKey.onClicked: exportPage.exportNow()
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

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Export accounts")
                enabled: exportPage.readyToExport
                onClicked: exportPage.exportNow()
            }
        }
    }

    Toast { id: toast }
}
