import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"

ApplicationWindow {
    id: appWindow

    initialPage: Component { PinSetupPage {} }
    Connections {
        target: vaultKeyStore
        onVaultLocked: {
            pageStack.completeAnimation()
            pageStack.clear()
            pageStack.push(Qt.resolvedUrl("pages/PinSetupPage.qml"), {}, PageStackAction.Immediate)
        }
    }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations
}
