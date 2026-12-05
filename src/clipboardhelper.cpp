#include "clipboardhelper.h"

ClipboardHelper::ClipboardHelper(QObject *parent) : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &ClipboardHelper::clearCopied);
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this]() {
        if (!m_changing && !m_copied.isEmpty() && QGuiApplication::clipboard()->text() != m_copied)
            forget();
    });
}
void ClipboardHelper::forget()
{
    m_timer.stop();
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
