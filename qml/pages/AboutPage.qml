import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: aboutPage
    allowedOrientations: Orientation.Portrait

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: aboutColumn.height + Theme.paddingLarge
        VerticalScrollDecorator {}

        Column {
            id: aboutColumn
            width: parent.width - Theme.horizontalPageMargin * 2
            x: Theme.horizontalPageMargin
            spacing: Theme.paddingLarge

            PageHeader { title: qsTr("About"); leftMargin: 0 }

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "file:///usr/share/icons/hicolor/256x256/apps/harbour-felisauth.png"
                width: Math.round(parent.width * 0.26)
                onStatusChanged: {
                    if (status === Image.Error && source.toString().indexOf("/icons/hicolor/") !== -1)
                        source = Qt.resolvedUrl("../img/harbour-felisauth.png")
                }
                height: width
                fillMode: Image.PreserveAspectFit
            }
            Label {
                width: parent.width
                text: "FelisAuth"
                font.pixelSize: Theme.fontSizeExtraLarge
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                width: parent.width
                text: qsTr("Version %1").arg(appVersion)
                color: Theme.highlightColor
                horizontalAlignment: Text.AlignHCenter
            }
            Label {
                width: parent.width
                text: qsTr("A native two-factor authenticator for Sailfish OS. Generates time-based codes locally, without cloud services.")
                font.pixelSize: Theme.fontSizeSmall
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            Separator { width: parent.width; color: Theme.secondaryColor; opacity: 0.35 }
            Label {
                width: parent.width
                text: qsTr("Created by Michal with the assistance of Klára (AI).")
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Theme.fontSizeSmall
                wrapMode: Text.WordWrap
            }
            Label {
                width: parent.width
                text: qsTr("License") + ": GPL-3.0-only"
                color: Theme.secondaryColor
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: Theme.fontSizeSmall
                MouseArea { anchors.fill: parent; onClicked: Qt.openUrlExternally("https://www.gnu.org/licenses/gpl-3.0.html") }
            }
            Separator { width: parent.width; color: Theme.secondaryColor; opacity: 0.35 }
            BackgroundItem {
                width: parent.width
                height: sourceColumn.height + Theme.paddingMedium * 2
                onClicked: Qt.openUrlExternally("https://github.com/MiPal666/FelisAuth")
                Column {
                    id: sourceColumn
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    Label { width: parent.width; text: qsTr("Source code"); color: Theme.highlightColor }
                    Label { width: parent.width; text: "GitHub · MiPal666"; color: Theme.secondaryColor; font.pixelSize: Theme.fontSizeSmall }
                }
            }
            BackgroundItem {
                width: parent.width
                height: webColumn.height + Theme.paddingMedium * 2
                onClicked: Qt.openUrlExternally("https://apps.feliscatus.cz")
                Column {
                    id: webColumn
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    Label { width: parent.width; text: qsTr("Felis applications website"); color: Theme.highlightColor }
                    Label { width: parent.width; text: "apps.feliscatus.cz"; color: Theme.secondaryColor; font.pixelSize: Theme.fontSizeSmall }
                }
            }
            Separator { width: parent.width; color: Theme.secondaryColor; opacity: 0.35 }
            SectionHeader { text: qsTr("Original project") }
            Label {
                width: parent.width
                text: qsTr("FelisAuth is an independently developed fork of SailAuth by Teppo Saari (kapitaali). Original authorship and license are preserved.")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            BackgroundItem {
                width: parent.width
                height: upstreamColumn.height + Theme.paddingMedium * 2
                onClicked: Qt.openUrlExternally("https://github.com/kapitaali/harbour-sailauth")
                Column {
                    id: upstreamColumn
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    Label { width: parent.width; text: qsTr("SailAuth on GitHub"); color: Theme.highlightColor }
                    Label { width: parent.width; text: "GitHub · kapitaali"; color: Theme.secondaryColor; font.pixelSize: Theme.fontSizeSmall }
                }
            }
            Label {
                width: parent.width
                text: qsTr("Includes libsodium (ISC license) and QRCode for JavaScript (MIT license).")
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            Separator { width: parent.width; color: Theme.secondaryColor; opacity: 0.35 }
            Label {
                width: parent.width
                text: qsTr("Part of the Felis application family")
                font.italic: true
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeSmall
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }
}
