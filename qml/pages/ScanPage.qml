import QtQuick 2.0
import Sailfish.Silica 1.0
import QtMultimedia 5.6
import "../components"

/*
 * QR viewfinder. Opened directly from the main pulley menu.
 * A valid scan replaces this page with the shared account editor.
 *
 * Decoding does NOT go through VideoOutput's `filters`: the camera service on
 * this device offers no renderer control, so VideoOutput uses Qt's overlay
 * backend, which runs no filter chain at all (see src/qrfilter.h for the full
 * findings). Instead the page takes still captures — camerabin's image
 * branch, the same path the gallery uses for photos — into a private cache
 * file (qrFilter.requestCapture()), and hands each written file back via
 * imageSaved (the preview signal imageCaptured never fires on this device;
 * only file captures are guaranteed). A valid decoded otpauth URI
 * opens a prefilled account dialog after a short visual confirmation.
 *
 * Focus runs continuously on purpose: stills taken with focus latched at
 * startup came out soft as the phone moved, and soft stills do not decode.
 */
Page {
    id: scanPage

    Connections {
        target: vaultKeyStore
        onAboutToLock: { scanPage.scanned = null; scanPage.succeeded = true; captureTimer.stop(); successTimer.stop(); camera.stop() }
    }

    Connections {
        target: Qt.application
        onStateChanged: if (Qt.application.state === Qt.ApplicationActive && scanPage.succeeded && scanPage.scanned) successTimer.restart()
    }

    allowedOrientations: Orientation.Portrait

    // Set once an otpauth code decoded: stops the camera, flips the reticle
    // green and delays the pop so the confirmation is actually seen.
    property bool succeeded: false
    property var scanned: null

    // Consecutive capture failures, so a broken camera says so once instead
    // of silently never scanning.
    property int captureFailures: 0

    function noteCaptureFailure() {
        if (++captureFailures === 3) {
            toast.show(qsTr("Camera capture failed"))
        }
    }

    function succeed() {
        if (succeeded)
            return
        succeeded = true
        captureTimer.stop()
        camera.stop()
        successTimer.restart()
    }

    Camera {
        id: camera
        position: Camera.BackFace

        focus {
            focusMode: Camera.FocusContinuous
        }

        imageCapture {
            onImageSaved: function (id, fileName) {
                scanPage.captureFailures = 0
                qrFilter.submitImageFile(fileName)
            }
            onCaptureFailed: function (id, message) {
                scanPage.noteCaptureFailure()
            }
            // Fire the next capture the moment the camera is ready again —
            // polling alone missed the short ready windows.
            onReadyForCaptureChanged: {
                if (camera.imageCapture.ready && !scanPage.succeeded) {
                    qrFilter.requestCapture()
                }
            }
        }

        Component.onCompleted: qrFilter.attachCamera(camera)
    }

    VideoOutput {
        id: viewfinder
        anchors.fill: parent
        source: camera
    }

    // Fallback beat: the readiness edge above does most of the work; this
    // covers page activation and any missed edge. requestCapture() itself
    // refuses while a capture is in flight, so the two never queue up.
    // It also watches for a dead camera (camerabin has been seen to drop to
    // Unloaded after a pipeline error) and restarts it after it stays down
    // for a couple of beats.
    property int unloadedTicks: 0
    property int cameraRestarts: 0
    Timer {
        id: captureTimer
        interval: 700
        repeat: true
        running: scanPage.status === PageStatus.Active && !scanPage.succeeded
        onTriggered: {
            if (camera.status === Camera.UnloadedStatus) {
                if (++scanPage.unloadedTicks >= 3 && scanPage.cameraRestarts < 5) {
                    scanPage.unloadedTicks = 0
                    scanPage.cameraRestarts++
                    camera.start()
                }
            } else {
                scanPage.unloadedTicks = 0
            }
            qrFilter.requestCapture()
        }
    }

    // Confirmation linger: banner + green reticle stay up for a beat before
    // returning to the (already filled) form.
    Timer {
        id: successTimer
        interval: 1600
        onTriggered: {
            if (pageStack.currentPage === scanPage && scanPage.scanned && vaultKeyStore.state === "unlocked" && vaultKeyStore.canEnter) {
                var a = scanPage.scanned
                scanPage.scanned = null
                pageStack.replace(Qt.resolvedUrl("AddAccountPage.qml"), { issuer: a.issuer, name: a.name, secret: a.secret, digits: a.digits, period: a.period })
            }
        }
    }

    onStatusChanged: {
        if (status === PageStatus.Active && !succeeded && vaultKeyStore.state === "unlocked") {
            captureFailures = 0
            camera.start()
        } else if (status === PageStatus.Deactivating || status === PageStatus.Inactive) {
            camera.stop()
            qrFilter.cancel()
        }
    }

    Rectangle {
        id: reticle
        anchors.centerIn: parent
        width: Math.min(parent.width, parent.height) * 0.68
        height: width
        radius: Theme.paddingSmall
        color: "transparent"
        border.color: scanPage.succeeded ? "#33cc33" : Theme.highlightColor
        border.width: 3
        opacity: scanPage.succeeded ? 1.0 : 0.55
    }

    /*
     * The confirmation itself, in the middle of the screen: during a scan
     * the eye is on the reticle, so a toast down at the edge was easy to
     * miss even while the frame turned green. Appears only on success and
     * lingers until successTimer pops the page.
     */
    Rectangle {
        id: successBanner
        anchors.centerIn: parent
        width: successLabel.width + Theme.paddingLarge * 2
        height: successLabel.height + Theme.paddingMedium * 2
        radius: Theme.paddingSmall
        color: Theme.highlightBackgroundColor
        opacity: scanPage.succeeded ? 1.0 : 0.0
        visible: opacity > 0.0
        z: 1

        Behavior on opacity {
            NumberAnimation { duration: 150 }
        }

        Label {
            id: successLabel
            anchors.centerIn: parent
            text: qsTr("QR code scanned")
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeLarge
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.paddingLarge
        anchors.horizontalCenter: parent.horizontalCenter
        width: scanHint.width + Theme.paddingLarge * 2
        height: scanHint.height + Theme.paddingMedium
        radius: Theme.paddingSmall
        color: Theme.highlightBackgroundColor
        opacity: 0.85

        Label {
            id: scanHint
            anchors.centerIn: parent
            text: scanPage.succeeded ? qsTr("QR code scanned")
                                     : qsTr("Point the camera at a QR code")
            color: Theme.primaryColor
            font.pixelSize: Theme.fontSizeSmall
        }
    }

    Connections {
        target: qrFilter

        onDecoded: {
            if (scanPage.succeeded || pageStack.currentPage !== scanPage || vaultKeyStore.state !== "unlocked" || !vaultKeyStore.canEnter) return
            var parsed = importer.parseText(text)
            if (text.indexOf("otpauth://totp/") !== 0 || parsed.length !== 1) { toast.show(qsTr("Not an authenticator QR code")); return }
            scanPage.scanned = parsed[0]
            scanPage.succeed()
        }
    }

    Toast { id: toast }
}
