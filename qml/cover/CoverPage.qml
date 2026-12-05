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
            // Fill most of the cover, allowing for transparent icon margins.
            width: Math.min(parent.width * 0.84, parent.parent.height * 0.62)
            height: width
            source: "file:///usr/share/icons/hicolor/256x256/apps/harbour-felisauth.png"
            onStatusChanged: {
                if (status === Image.Error && source.toString().indexOf("/icons/hicolor/") !== -1)
                    source = "file:///usr/share/harbour-felisauth/qml/img/harbour-felisauth.png"
            }
            fillMode: Image.PreserveAspectFit
            smooth: true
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
