import QtQuick 2.0
import Sailfish.Silica 1.0
Dialog {
    id: page
    property int accountId: 0
    property string issuer: ""
    property string name: ""
    allowedOrientations: Orientation.Portrait
    canAccept: accountId > 0 && vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter
    Connections { target: vaultKeyStore; onAboutToLock: { page.accountId = 0; page.issuer = ""; page.name = "" } }
    onDone: {
        if (result === DialogResult.Accepted && canAccept) {
            var ok = accountModel.deleteAccount(accountId)
            var dest = pageStack.find(function(p) { return p.accountListPage === true })
            if (dest) dest.showFeedback(ok ? qsTr("Account deleted") : qsTr("Could not save encrypted vault"), ok ? 3000 : 0)
        }
        issuer = ""; name = ""; accountId = 0
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column; width: parent.width; spacing: Theme.paddingLarge
            DialogHeader { title: qsTr("Delete account?"); acceptText: qsTr("Delete") }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: page.issuer + (page.name.length ? "\n" + page.name : ""); color: Theme.highlightColor; wrapMode: Text.WordWrap; textFormat: Text.PlainText }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("This cannot be undone. Without a backup or another recovery method you may lose access to this account."); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
        }
    }
}
