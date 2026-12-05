import QtQuick 2.0
import Sailfish.Silica 1.0
Rectangle {
    id: toast
    property string message: ""
    function show(text, duration) {
        timer.stop(); message = text
        timer.interval = duration === undefined ? 3000 : duration
        if (timer.interval > 0) timer.restart()
    }
    function clear() { timer.stop(); message = "" }
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: Theme.paddingLarge
    width: Math.min(parent.width - 2 * Theme.horizontalPageMargin, toastLabel.implicitWidth + 2 * Theme.paddingLarge)
    height: toastLabel.height + 2 * Theme.paddingMedium
    radius: Theme.paddingSmall
    color: Theme.highlightBackgroundColor
    z: 100
    visible: message.length > 0
    Label {
        id: toastLabel
        anchors.centerIn: parent
        width: parent.width - 2 * Theme.paddingLarge
        text: toast.message
        color: Theme.primaryColor
        font.pixelSize: Theme.fontSizeMedium
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
    MouseArea { anchors.fill: parent; onClicked: toast.clear() }
    Timer { id: timer; interval: 3000; onTriggered: toast.clear() }
}
