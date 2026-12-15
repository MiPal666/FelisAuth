#ifndef CLIPBOARDHELPER_H
#define CLIPBOARDHELPER_H

#include <QObject>
#include <QClipboard>
#include <QGuiApplication>
#include <QTimer>
#include <QElapsedTimer>

class ClipboardHelper : public QObject
{
    Q_OBJECT
public:
    explicit ClipboardHelper(QObject *parent = nullptr);

    Q_INVOKABLE void setText(const QString &text);
    Q_INVOKABLE QString text();
    void setEnabled(bool enabled);
    void clearCopied();
private:
    void forget();
    QTimer m_timer;
    QElapsedTimer m_copyElapsed;
    qint64 m_copyWallStart = 0;
    QString m_copied;
    bool m_enabled = false;
    bool m_changing = false;
};

#endif // CLIPBOARDHELPER_H
