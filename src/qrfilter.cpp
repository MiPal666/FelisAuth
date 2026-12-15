/*
 * QR code decoding — see qrfilter.h for the capture-based flow and why the
 * platform service is used.
 *
 * submitImageFile() loads one captured still (scaled while decoding) and
 * converts it to tightly packed ARGB32 -> submitPending() writes the pixels
 * into a memfd and calls the service asynchronously -> callFinished() emits
 * decoded() and lets the next image through. One decode in flight at a time
 * keeps things cheap.
 *
 * No decoded payloads or capture paths are logged.
 */

#include "qrfilter.h"

#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusError>
#include <QtDBus/QDBusInterface>
#include <QtDBus/QDBusPendingCall>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusReply>
#include <QtDBus/QDBusUnixFileDescriptor>

#include <QtMultimedia/QCamera>
#include <QtMultimedia/QCameraViewfinderSettings>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <sodium.h>
#include <QImageReader>
#include <QSize>
#include <QStandardPaths>
#include <QRegExp>
#include <QTimer>
#include <QVariant>

#include <sys/syscall.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstring>

namespace {

const char kService[] = "org.amberapi.zxing";
const char kObjectPath[] = "/org/amberapi/zxing";
const char kInterface[] = "org.amberapi.zxing";

// The pixel format the daemon decodes — see tests/probe_zxing.cpp, which
// found that QVideoFrame::Format_ARGB32 works while RGB32/Y8/RGB24/RGB565
// return nothing.
const int kPixelFormat = 1;     // QVideoFrame::Format_ARGB32

// How long to leave the camera alone after handing over an image.
const int kSampleIntervalMs = 150;

// Longest edge sent to the daemon. With the capture negotiated down to
// kCaptureMaxEdge this never triggers — it is the safety net should the
// camera ever hand over a larger still (native is 8192x6144, ~200 MB as
// ARGB32, which no D-Bus message would carry). 19.7 MB payloads
// (2560x1920) were accepted by the daemon on-device.
const int kDecodeMaxEdge = 2560;

// Largest capture edge requested from the camera. Native stills are
// 8192x6144 and take ~3 s each (measured on-device); at 1920x1440 the
// capture cycle drops to ~1.5 s and the payload fits D-Bus comfortably.
// The supported list contains 2560x1440, but selecting it makes camerabin
// fail with "failed to negotiate caps" and drop the pipeline to Unloaded —
// the camera then never comes back, so 1920x1440 is the ceiling.
const int kCaptureMaxEdge = 1920;

int createFrameFd()
{
#ifdef __NR_memfd_create
    return int(syscall(__NR_memfd_create, "felisauth-frame", 0x0001u /* MFD_CLOEXEC */));
#else
    return -1;
#endif
}

QString privateScanDirectory()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (dir.isEmpty() || !QDir().mkpath(dir)) return QString();
    const QFileInfo info(dir);
    if (info.isSymLink() || !info.isDir() ||
            ::chmod(QFile::encodeName(dir).constData(), 0700) != 0) return QString();
    return dir;
}
bool isOwnedCaptureName(const QString &name)
{
    return name == QStringLiteral("scan.jpg") ||
            QRegExp(QStringLiteral("felisauth-scan-[0-9]+-[0-9]+\\.jpg")).exactMatch(name);
}
bool isOwnedCapturePath(const QString &path)
{
    const QString dir = privateScanDirectory();
    const QString name = QFileInfo(path).fileName();
    return !dir.isEmpty() && isOwnedCaptureName(name) &&
            path == QDir(dir).filePath(name);
}
void sweepCaptures(const QString &dir)
{
    if (dir.isEmpty()) return;
    QDir cache(dir);
    const auto stale = cache.entryList(QStringList() << QStringLiteral("scan.jpg")
                         << QStringLiteral("felisauth-scan-*.jpg"), QDir::Files | QDir::Hidden);
    for (const QString &file : stale)
        if (isOwnedCaptureName(file)) cache.remove(file);
}

} // namespace

QrFilter::QrFilter(QObject *parent)
    : QObject(parent)
    , m_resolutionDone(false)
    , m_busy(0)
    , m_width(0)
    , m_height(0)
    , m_fd(-1)
{
    sweepCaptures(privateScanDirectory());
}

QrFilter::~QrFilter()
{
    cancel();
    if (m_fd >= 0)
        close(m_fd);
}

void QrFilter::attachCamera(QObject *qmlCamera)
{
    if (!qmlCamera) return;

    QObject *capture = qmlCamera->property("imageCapture").value<QObject *>();
    if (!capture) return;

    cancel();
    m_enabled = true;
    m_camera = qmlCamera;
    m_captureGroup = capture;
    m_resolutionDone = false;           // this camera still wants configuring

    // Captures go to a private cache file, never to the gallery: the path is
    // handed to every capture via captureToLocation(), read back through
    // imageSaved and deleted by submitImageFile(). Sweeping the old file
    // here also cleans up after a crash mid-scan.
    const QString dir = privateScanDirectory();
    if (dir.isEmpty()) { cancel(); m_scanFilePath.clear(); return; }
    sweepCaptures(dir);
    m_scanFilePath = dir + QStringLiteral("/felisauth-scan-%1-%2.jpg").arg(qint64(getpid())).arg(m_generation);
    QFile::remove(m_scanFilePath);

    attemptResolution(0);
}

bool QrFilter::requestCapture()
{
    QObject *capture = m_captureGroup.data();
    if (!capture || m_scanFilePath.isEmpty())
        return false;
    if (!m_resolutionDone)
        return false;                   // a resolution change may be reloading
                                        // the pipeline — capturing now would
                                        // be swallowed by the reload
    if (!capture->property("ready").toBool())
        return false;                   // a capture is already in flight

    const bool invoked = QMetaObject::invokeMethod(capture, "captureToLocation",
                                                   Q_ARG(QString, m_scanFilePath));

    return invoked;
}

void QrFilter::attemptResolution(int attempt)
{
    QObject *capture = m_captureGroup.data();
    if (!capture)
        return;
    if (configureResolution(capture)) {
        m_resolutionDone = true;
        return;
    }
    if (attempt < 5) {
        // The camera reports no resolutions while it is still starting up
        // (the first attempt right after Camera.onCompleted sees an empty
        // list), so keep asking until it settles.
        const quint64 generation = m_generation;
        QTimer::singleShot(1500, this, [this, attempt, generation]() {
            if (m_enabled && generation == m_generation)
                attemptResolution(attempt + 1);
        });
    } else {
        m_resolutionDone = true;        // give up — the default size works

    }
}

bool QrFilter::configureResolution(QObject *capture)
{
    // Default stills are the sensor's full 8192x6144 — a ~3 s capture cycle
    // and a 200 MB ARGB32 buffer. Ask for the largest supported size that
    // fits kCaptureMaxEdge; if the camera reports nothing (it may still be
    // starting up), leave the default alone rather than risk a broken size.
    const QCamera *qcam = qobject_cast<QCamera *>(
            m_camera ? m_camera->property("mediaObject").value<QObject *>()
                     : nullptr);
    if (!qcam) {

        return false;                   // camera not constructed yet — retry
    }

    QSize chosen;
    QString supported;
    const QList<QSize> sizes = qcam->supportedViewfinderResolutions();
    for (const QSize &s : sizes) {
        if (!supported.isEmpty())
            supported += QLatin1Char(' ');
        supported += QString::fromLatin1("%1x%2").arg(s.width()).arg(s.height());
        if (s.isValid() && s.width() <= kCaptureMaxEdge
                && s.height() <= kCaptureMaxEdge
                && s.width() * s.height() > chosen.width() * chosen.height()) {
            chosen = s;
        }
    }

    if (supported.isEmpty())
        return false;                   // not answering yet — retry

    if (chosen.isValid()) capture->setProperty("resolution", QSize(chosen));

    return true;
}

void QrFilter::submitImageFile(const QString &fileName)
{
    if (!isOwnedCapturePath(fileName)) return;
    if (!m_enabled || fileName != m_scanFilePath) {
        // Late camera callbacks can refer to an already cancelled generation.
        QFile::remove(fileName);
        return;
    }
    const QFileInfo info(fileName);
    if (!info.isFile() || info.isSymLink() ||
            !QFile::setPermissions(fileName, QFile::ReadOwner | QFile::WriteOwner)) {
        QFile::remove(fileName);
        return;
    }
    QImageReader reader(fileName);
    reader.setAutoTransform(true);      // honour EXIF orientation

    // Scale during decoding: only the small buffer is allocated, and Qt's
    // JPEG reader can downscale cheaply.
    const QSize size = reader.size();
    if (!size.isValid()) { QFile::remove(fileName); return; }
    if (qMax(size.width(), size.height()) > kDecodeMaxEdge) {
        reader.setScaledSize(size.scaled(kDecodeMaxEdge, kDecodeMaxEdge,
                                         Qt::KeepAspectRatio));
    }

    const QImage image = reader.read();
    QFile::remove(fileName);            // scans must not litter the gallery

    if (image.isNull() || qMax(image.width(), image.height()) > kDecodeMaxEdge) return;

    submitFrame(image);
}

void QrFilter::submitFrame(const QImage &image)
{
    if (!m_enabled || image.isNull())
        return;

    if (!m_busy.testAndSetOrdered(0, 1))
        return;                         // a decode is still in flight

    if (m_lastSubmit.isValid() && m_lastSubmit.elapsed() < kSampleIntervalMs) {
        m_busy.storeRelease(0);
        return;
    }

    const QImage argb = image.format() == QImage::Format_ARGB32
            ? image
            : image.convertToFormat(QImage::Format_ARGB32);
    if (argb.isNull()) {
        m_busy.storeRelease(0);
        return;
    }

    // The daemon reads width*height*4 bytes with no stride, so rows are
    // repacked if the capture's lines happen to be padded.
    const int stride = argb.width() * 4;
    m_pixels.resize(stride * argb.height());
    if (argb.bytesPerLine() == stride) {
        std::memcpy(m_pixels.data(), argb.constBits(), size_t(m_pixels.size()));
    } else {
        for (int row = 0; row < argb.height(); ++row)
            std::memcpy(m_pixels.data() + row * stride, argb.constScanLine(row),
                        size_t(stride));
    }

    m_frameGeneration = m_generation;
    m_width = argb.width();
    m_height = argb.height();
    m_lastSubmit.start();

    QMetaObject::invokeMethod(this, "submitPending", Qt::QueuedConnection);
}

void QrFilter::submitPending()
{
    if (!m_enabled || m_frameGeneration != m_generation) {
        if (!m_pixels.isEmpty()) sodium_memzero(m_pixels.data(), size_t(m_pixels.size()));
        m_pixels.clear(); m_busy.storeRelease(0); return;
    }
    const int fd = createFrameFd();
    if (fd < 0) {
        if (!m_pixels.isEmpty()) sodium_memzero(m_pixels.data(), size_t(m_pixels.size()));
        m_pixels.clear();
        m_busy.storeRelease(0);
        return;
    }

    const int byteCount = m_pixels.size();
    const bool written = write(fd, m_pixels.constData(), size_t(byteCount)) == ssize_t(byteCount);
    sodium_memzero(m_pixels.data(), size_t(m_pixels.size()));
    m_pixels.clear();
    if (!written) {
        close(fd);
        m_busy.storeRelease(0);
        return;
    }
    lseek(fd, 0, SEEK_SET);

    QDBusInterface iface(QLatin1String(kService), QLatin1String(kObjectPath),
                         QLatin1String(kInterface), QDBusConnection::sessionBus());
    if (!iface.isValid()) {
        close(fd);
        m_busy.storeRelease(0);
        return;
    }

    QList<QVariant> arguments;
    arguments << QVariant::fromValue(QDBusUnixFileDescriptor(fd))
              << QVariant::fromValue(quint32(byteCount))
              << QVariant::fromValue(m_width)
              << QVariant::fromValue(m_height)
              << QVariant::fromValue(kPixelFormat);

    m_fd = fd;      // closed once the service has read the buffer
    QDBusPendingCallWatcher *watcher =
            new QDBusPendingCallWatcher(iface.asyncCallWithArgumentList(QLatin1String("decodeFromDescriptor"),
                                                                        arguments),
                                        this);
    watcher->setProperty("scanGeneration", QVariant::fromValue(m_frameGeneration));
    connect(watcher, &QDBusPendingCallWatcher::finished,
            this, &QrFilter::callFinished);
}

void QrFilter::callFinished(QDBusPendingCallWatcher *watcher)
{
    if (m_fd >= 0) {
        close(m_fd);
        m_fd = -1;
    }
    m_busy.storeRelease(0);

    if (!m_enabled || watcher->property("scanGeneration").toULongLong() != m_generation) {
        watcher->deleteLater(); return;
    }
    if (!watcher->isError()) {
        const QString text = QDBusReply<QString>(watcher->reply()).value();
        if (!text.isEmpty()) emit decoded(text);
    }

    watcher->deleteLater();
}

void QrFilter::cancel()
{
    ++m_generation;
    m_enabled = false;
    m_camera.clear(); m_captureGroup.clear();
    if (!m_pixels.isEmpty()) sodium_memzero(m_pixels.data(), size_t(m_pixels.size()));
    m_pixels.clear();
    const QString cancelledPath = m_scanFilePath;
    m_scanFilePath.clear();
    if (!cancelledPath.isEmpty() && isOwnedCapturePath(cancelledPath)) {
        QFile::remove(cancelledPath);
        // The camera may finish writing after cancellation or page destruction.
        // These paths are generation-specific, so no active scan is removed.
        for (int delay : {2000, 10000}) {
            QTimer::singleShot(delay, this, [cancelledPath]() {
                if (isOwnedCapturePath(cancelledPath)) QFile::remove(cancelledPath);
            });
        }
    }
    if (m_fd >= 0) { close(m_fd); m_fd = -1; }
    // Pending daemon replies are ignored by generation. The service may
    // still have its own file descriptor and copies.
}
