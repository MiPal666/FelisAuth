#ifndef FELISAUTH_PINATTEMPTS_H
#define FELISAUTH_PINATTEMPTS_H

#include <QByteArray>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QSettings>
#include <QString>
#include <QtGlobal>
#include <QVariant>

// Pure retry-state persistence, separate from Secrets and the live vault.
// The INI keys are deliberately compatible with FelisAuth 1.0.0.
namespace FaPinAttempts {
struct State { bool valid; int failures; };
inline int delaySeconds(int failures)
{
    return failures <= 0 ? 0 : qMin(60, 1 << qMin(6, failures));
}
inline int remainingSeconds(int delayMs, qint64 elapsedMs)
{
    const qint64 left = qint64(delayMs) - qMax(qint64(0), elapsedMs);
    return left > 0 ? int(qMin(qint64(60), (left + 999) / 1000)) : 0;
}
inline State read(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) return {true, 0};
    if (!info.isFile() || info.isSymLink() || info.size() > 4096) return {false, 0};
    QSettings attempts(path, QSettings::IniFormat);
    attempts.sync();
    bool countOk = false, deadlineOk = false;
    const int failures = attempts.value(QStringLiteral("failures")).toInt(&countOk);
    const qint64 deadline = attempts.value(QStringLiteral("deadline")).toLongLong(&deadlineOk);
    const bool valid = attempts.status() == QSettings::NoError &&
            countOk && failures >= 0 && failures <= 6 && deadlineOk && deadline >= 0 &&
            ((failures == 0) == (deadline == 0));
    return {valid, valid ? failures : 0};
}
inline bool write(const QString &path, int failures, int delay)
{
    if (failures < 0 || failures > 6 || delay != delaySeconds(failures)) return false;
    const QFileInfo info(path);
    if (info.isSymLink() || (info.exists() && !info.isFile())) return false;
    // Wall-clock deadline is for older readers only. A new process reapplies
    // the bounded delay instead of trusting a user-adjustable clock.
    const qint64 deadline = delay ? qMax(qint64(1), QDateTime::currentMSecsSinceEpoch() + delay * 1000LL) : 0;
    const QByteArray payload = QByteArray("[General]\nfailures=") + QByteArray::number(failures) +
            "\ndeadline=" + QByteArray::number(deadline) + "\n";
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (!file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) || file.write(payload) != payload.size()) {
        file.cancelWriting(); return false;
    }
    return file.commit();
}
}
#endif
