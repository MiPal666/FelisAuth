#include "clipboardhelper.h"
#include <QDateTime>

ClipboardHelper::ClipboardHelper(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &ClipboardHelper::clearCopied);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive || !m_copyElapsed.isValid()) return;
        const qint64 wall = QDateTime::currentMSecsSinceEpoch() - m_copyWallStart;
        if (wall < 0 || wall >= 30000 || m_copyElapsed.elapsed() >= 30000)
            clearCopied();
    });
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this]() {
        if (!m_changing && !m_copied.isEmpty() && QGuiApplication::clipboard()->text() != m_copied)
            forget();
    });
}
void ClipboardHelper::forget()
{
    m_timer.stop();
    m_copyElapsed.invalidate();
    m_copyWallStart = 0;
    m_copied.fill(QChar(0));
    m_copied.clear();
}
void ClipboardHelper::setEnabled(bool enabled)
{
    m_enabled = enabled;
    // Disable new clipboard operations independently of the lifetime of
    // an already copied value. The timer and explicit clear remain active.
}
void ClipboardHelper::setText(const QString &text)
{
    if (!m_enabled || text.isEmpty()) return;
    forget();
    m_copied = text;
    m_changing = true;
    QGuiApplication::clipboard()->setText(text);
    m_changing = false;
    m_copyWallStart = QDateTime::currentMSecsSinceEpoch();
    m_copyElapsed.start();
    m_timer.start(30000);
}
void ClipboardHelper::clearCopied()
{
    if (!m_copied.isEmpty() && QGuiApplication::clipboard()->text() == m_copied) {
        m_changing = true;
        QGuiApplication::clipboard()->clear();
        m_changing = false;
    }
    forget();
}
QString ClipboardHelper::text()
{
    return m_enabled ? QGuiApplication::clipboard()->text() : QString();
}
