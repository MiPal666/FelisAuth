import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components/QrCode.js" as QR
Page {
    id: page
    property int accountId: 0
    property string issuer: ""
    property string accountName: ""
    property var matrix: []
    property bool failed: false
    allowedOrientations: Orientation.Portrait
    function clear() { matrix = []; issuer = ""; accountName = ""; accountId = 0; canvas.visible = false; canvas.requestPaint() }
    Connections { target: vaultKeyStore; onAboutToLock: page.clear() }
    onStatusChanged: if (status === PageStatus.Deactivating) clear()
    Component.onCompleted: {
        if (vaultKeyStore.state !== "unlocked" || !vaultKeyStore.canEnter) { failed = true; return }
        try { matrix = QR.matrixForAscii(backup.accountUri(accountId)); failed = !matrix.length }
        catch (e) { failed = true; matrix = [] }
        canvas.requestPaint()
    }
    SilicaFlickable {
        anchors.fill: parent; contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column; width: parent.width; spacing: Theme.paddingLarge
            PageHeader { title: qsTr("QR code") }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: page.issuer + (page.accountName.length ? "\n" + page.accountName : ""); color: Theme.highlightColor; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; textFormat: Text.PlainText }
            Canvas {
                id: canvas
                anchors.horizontalCenter: parent.horizontalCenter; width: parent.width - 2 * Theme.horizontalPageMargin; height: width
                visible: !page.failed && page.matrix.length > 0 && vaultKeyStore.state === "unlocked"
                onPaint: {
                    var c = getContext("2d"); c.clearRect(0, 0, width, height)
                    var n = page.matrix.length; if (!n) return
                    var unit = Math.floor(width / (n + 8)); if (unit < 1) return
                    var off = Math.floor((width - unit * (n + 8)) / 2)
                    c.fillStyle = "#ffffff"; c.fillRect(0, 0, width, height)
                    c.fillStyle = "#000000"
                    for (var y = 0; y < n; ++y) for (var x = 0; x < n; ++x) if (page.matrix[y][x]) c.fillRect(off + (x + 4) * unit, off + (y + 4) * unit, unit, unit)
                }
                onWidthChanged: requestPaint()
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; visible: page.failed; text: qsTr("Could not generate QR code for this account."); color: Theme.errorColor; wrapMode: Text.WordWrap }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("This QR code contains your secret key. Only show it to a trusted device."); color: Theme.secondaryColor; wrapMode: Text.WordWrap }
        }
    }
}
