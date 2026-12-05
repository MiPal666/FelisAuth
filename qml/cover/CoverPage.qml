import QtQuick 2.0
import Sailfish.Silica 1.0

// Deliberately no account data, code generation, countdown or cover actions.
CoverBackground {
    Column {
        anchors.centerIn: parent
        width: parent.width
        spacing: Theme.paddingMedium

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width * 0.65, 172)
            height: width
            source: Qt.resolvedUrl("../img/harbour-felisauth.png")
            fillMode: Image.PreserveAspectFit
            smooth: true
        }

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "FelisAuth"
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeMedium
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: vaultKeyStore.state === "unlocked" ? qsTr("Unlocked") : qsTr("Locked")
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
    }
}
