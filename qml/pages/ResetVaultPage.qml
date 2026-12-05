import QtQuick 2.0
import Sailfish.Silica 1.0
Dialog {
    id: page
    allowedOrientations: Orientation.Portrait
    canAccept: understood.checked && vaultKeyStore.canEnter && !vaultKeyStore.busy && (vaultKeyStore.state === "locked" || vaultKeyStore.state === "error" || vaultKeyStore.state === "resetPending")
    onDone: if (result === DialogResult.Accepted && canAccept) vaultKeyStore.resetVault()
    Connections { target: vaultKeyStore; onClearPinEntry: understood.checked = false }
    Connections { target: Qt.application; onStateChanged: if (Qt.application.state !== Qt.ApplicationActive) understood.checked = false }
    SilicaFlickable {
        anchors.fill: parent; contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column; width: parent.width; spacing: Theme.paddingLarge
            DialogHeader { title: qsTr("Reset vault?"); acceptText: qsTr("Reset") }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("All local accounts and their protected keys will be permanently removed. Without an existing backup or other recovery method, you may lose access to your accounts. Exported backup files are not deleted. This action cannot be undone."); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
            TextSwitch { id: understood; text: qsTr("I understand that all local accounts will be deleted.") }
        }
    }
}
