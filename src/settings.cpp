#include "settings.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>

namespace {
const auto kKeySoundEnabled = QStringLiteral("soundEnabled");
const auto kKeySortMode = QStringLiteral("sortMode");
}

/*
 * Sandbox-aware settings location.  Inside the Sailjail/firejail sandbox
 * the app can only write to directories the launch profile creates and
 * whitelists: for OrganizationName=harbour.felisauth and
 * ApplicationName=harbour-felisauth that is
 * ~/.config/harbour.felisauth/harbour-felisauth/.  The legacy
 * ~/.config/harbour-felisauth is whitelisted but never created, so a
 * QSettings("harbour-felisauth", ...) file there silently fails to persist.
 * The same absolute path is used outside the sandbox, so manual debug runs
 * share the state.  QSettings gets an explicit file name, so no org/app
 * path resolution happens at all.
 */
QString Settings::settingsFilePath()
{
    const QString path = QDir::homePath()
            + QStringLiteral("/.config/harbour.felisauth/harbour-felisauth/settings.conf");
    QDir().mkpath(QFileInfo(path).absolutePath());
    return path;
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_settings(settingsFilePath(), QSettings::IniFormat)
    , m_soundEnabled(m_settings.value(kKeySoundEnabled, true).toBool())
    , m_sortMode(m_settings.value(kKeySortMode, 0).toInt())
    , m_lockSeconds(m_settings.value(QStringLiteral("lockSeconds"), 30).toInt())
{
    if (m_sortMode < 0 || m_sortMode > 2)
        m_sortMode = 0;

    if (m_lockSeconds != 0 && m_lockSeconds != 30 && m_lockSeconds != 60 && m_lockSeconds != 300)
        m_lockSeconds = 30;

    qDebug() << "settings file:" << m_settings.fileName();
}

bool Settings::soundEnabled() const
{
    return m_soundEnabled;
}

void Settings::setSoundEnabled(bool on)
{
    if (m_soundEnabled == on)
        return;
    m_soundEnabled = on;
    m_settings.setValue(kKeySoundEnabled, on);
    emit soundEnabledChanged();
}

int Settings::sortMode() const
{
    return m_sortMode;
}

void Settings::setSortMode(int mode)
{
    if (mode < 0 || mode > 2)
        mode = 0;
    if (m_sortMode == mode)
        return;

    m_sortMode = mode;
    m_settings.setValue(kKeySortMode, mode);
    emit sortModeChanged(mode);
}

void Settings::setLockSeconds(int seconds)
{
    if (seconds != 0 && seconds != 30 && seconds != 60 && seconds != 300) return;
    if (m_lockSeconds == seconds) return;
    m_lockSeconds = seconds;
    m_settings.setValue(QStringLiteral("lockSeconds"), seconds);
    m_settings.sync();
    if (m_settings.status() != QSettings::NoError) qWarning("Could not save lock timeout");
    emit lockSecondsChanged(seconds);
}
