#ifndef SETTINGS_H
#define SETTINGS_H

#include <QObject>
#include <QSettings>

/*
 * Persistent app settings.
 *
 * Backed by an explicitly named INI file at the one config location that is
 * both whitelisted and actually writable inside the Sailjail/firejail
 * sandbox (see settingsFilePath() in settings.cpp).  QSettings' usual
 * org/app form would resolve to ~/.config/harbour-felisauth, which the launch
 * profile whitelists but never creates — writes there fail silently.
 */
class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool soundEnabled READ soundEnabled WRITE setSoundEnabled NOTIFY soundEnabledChanged)
    Q_PROPERTY(int lockSeconds READ lockSeconds WRITE setLockSeconds NOTIFY lockSecondsChanged)
    Q_PROPERTY(int sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)

public:
    explicit Settings(QObject *parent = nullptr);

    bool soundEnabled() const;
    void setSoundEnabled(bool on);

    int sortMode() const;
    void setSortMode(int mode);

    int lockSeconds() const { return m_lockSeconds; }
    void setLockSeconds(int seconds);

signals:
    void lockSecondsChanged(int seconds);
    void soundEnabledChanged();
    void sortModeChanged(int mode);

private:
    static QString settingsFilePath();

    QSettings m_settings;
    bool m_soundEnabled;
    int m_sortMode;
    int m_lockSeconds;
};

#endif // SETTINGS_H
