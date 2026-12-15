import QtQuick 2.0
import Sailfish.Silica 1.0
import QtMultimedia 5.0
import "../components"

/*
 * Fixed page header and search field. Only the account list scrolls.
 * The clipped list keeps its pulley menus below the fixed header, even
 * when a menu rests above the flickable's content origin.
 * Filter live from the fixed search field, outside the scrolling list.
 */
Page {
    id: mainPage
    readonly property bool accountListPage: true
    property string pendingFeedback: ""
    property int pendingDuration: 3000
    function showFeedback(message, duration) {
        pendingFeedback = message; pendingDuration = duration
        if (status === PageStatus.Active) displayFeedback()
    }
    function displayFeedback() {
        if (pendingFeedback.length) { toast.show(pendingFeedback, pendingDuration); pendingFeedback = "" }
    }
    onStatusChanged: if (status === PageStatus.Active) displayFeedback()
    Connections { target: vaultKeyStore; onAboutToLock: { pendingFeedback = ""; searchField.text = ""; toast.clear() } }


    Column {
        id: fixedHeader
        anchors.top: parent.top
        width: parent.width
        z: 1

        PageHeader {
            title: "FelisAuth"
        }

        SearchField {
            id: searchField
            x: Theme.horizontalPageMargin
            width: parent.width - Theme.horizontalPageMargin * 2
            placeholderText: qsTr("Search accounts")
            // Use the source count, not the filtered count.
            visible: accountModel.count > 0

            EnterKey.enabled: text.length > 0
            EnterKey.text: qsTr("Search")
            EnterKey.onClicked: {
                filteredAccountModel.filterText = text
                listView.positionViewAtBeginning()
            }
            onTextChanged: {
                if (filteredAccountModel.filterText !== text) {
                    filteredAccountModel.filterText = text
                    if (listView)
                        listView.positionViewAtBeginning()
                }
            }
        }
    }

    SilicaListView {
        id: listView
        anchors.top: fixedHeader.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        clip: true
        model: filteredAccountModel

        delegate: ListItem {
            id: accountItem
            width: listView.width
            contentHeight: Theme.itemSizeLarge

            Column {
                id: textColumn
                anchors.left: parent.left
                anchors.leftMargin: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - Theme.horizontalPageMargin * 2 - codeLabel.width - Theme.paddingLarge

                Label {
                    width: parent.width
                    text: model.issuer.length > 0 ? model.issuer : model.name
                    textFormat: Text.PlainText
                    color: Theme.primaryColor
                    font.pixelSize: Theme.fontSizeMedium
                    truncationMode: TruncationMode.Fade
                }

                Label {
                    width: parent.width
                    visible: text.length > 0
                    text: model.name
                    textFormat: Text.PlainText
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeSmall
                    truncationMode: TruncationMode.Fade
                }
            }

            Label {
                id: codeLabel
                anchors.right: parent.right
                anchors.rightMargin: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                text: model.code
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeLarge
                font.bold: true
                font.family: "monospace"
            }

            // Remaining lifetime of this account's own TOTP period.
            Item {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Theme.horizontalPageMargin
                anchors.rightMargin: Theme.horizontalPageMargin
                height: Math.max(6, Math.round(Theme.paddingSmall / 2))

                Rectangle {
                    anchors.fill: parent
                    radius: height / 2
                    color: Theme.primaryColor
                    opacity: 0.25
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: parent.width * Math.max(0, Math.min(1,
                        model.remaining / Math.max(1, model.period)))
                    radius: Math.min(height / 2, width / 2)
                    color: Theme.highlightColor
                }
            }

            onClicked: {
                clipboardHelper.setText(model.code)
                toast.show(qsTr("Code copied"), 2000)
                if (settings.soundEnabled) {
                    copyPlayer.seek(0)
                    copyPlayer.play()
                }
            }

            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Edit")
                    onClicked: pageStack.push(Qt.resolvedUrl("EditAccountPage.qml"), {
                        accountId: model.accountId,
                        issuer: model.issuer,
                        name: model.name,
                        secret: accountModel.accountSecretForEdit(model.accountId),
                        digits: model.digits,
                        period: model.period
                    })
                }
                MenuItem {
                    text: qsTr("Show QR code")
                    onClicked: pageStack.push(Qt.resolvedUrl("AccountQrPage.qml"), { accountId: model.accountId, issuer: model.issuer, accountName: model.name })
                }
                MenuItem {
                    text: qsTr("Delete")
                    onClicked: pageStack.push(Qt.resolvedUrl("ConfirmDeletePage.qml"), {
                        accountId: model.accountId,
                        issuer: model.issuer,
                        name: model.name
                    })
                }
            }
        }

        ViewPlaceholder {
            enabled: listView.count === 0
            text: accountModel.count > 0 ? qsTr("No matches") : qsTr("No accounts yet")
            hintText: accountModel.count > 0 ? qsTr("Try a different search")
                                            : qsTr("Pull down to add an account")
        }

        PullDownMenu {
            MenuItem { text: qsTr("About"); onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml")) }
            MenuItem { text: qsTr("Settings"); onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml")) }
            MenuItem { text: qsTr("Lock vault"); onClicked: vaultKeyStore.lockNow() }
            MenuItem {
                text: qsTr("Sort accounts") + ": " + (settings.sortMode === 1 ? qsTr("A–Z") : settings.sortMode === 2 ? qsTr("Z–A") : qsTr("Custom"))
                onClicked: settings.sortMode = (settings.sortMode + 1) % 3
            }
            MenuItem { text: qsTr("Import accounts"); onClicked: pageStack.push(Qt.resolvedUrl("ImportPage.qml")) }
            MenuItem { text: qsTr("New account manually"); onClicked: pageStack.push(Qt.resolvedUrl("AddAccountPage.qml")) }
            MenuItem { text: qsTr("New account from QR code"); onClicked: pageStack.push(Qt.resolvedUrl("ScanPage.qml")) }
        }
    }

    /*
     * One tick per second. This only notifies the delegates that the code and
     * the countdown changed — resetting the whole model every second would
     * tear down each delegate and lose scroll position and open menus.
     * Whenever the time window rolls over the model reports both roles again,
     * so the codes themselves are always recomputed from the clock.
     */
    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: accountModel.tick()
    }

    // Copy feedback: the system's own keypress click (2.8 KB, has shipped in
    // /usr/share/sounds/jolla-ambient for ages). Played only when the
    // Settings toggle is on. The Audio permission (added to the .desktop for
    // this) is what opens the PulseAudio socket inside the sandbox.
    MediaPlayer {
        id: copyPlayer
        source: "file:///usr/share/sounds/jolla-ambient/stereo/keyboard_letter.wav"
    }

    Toast { id: toast }
}
