// Synthetic checks only; never opens the application's own PIN settings.
#include "../security/pinattempts.h"
#include <QTemporaryDir>
#include <cstdio>

int main()
{
    int failures = 0;
    auto check = [&failures](const char *name, bool ok) {
        std::printf("%s: %s\n", name, ok ? "OK" : "FAIL");
        if (!ok) ++failures;
    };
    QTemporaryDir dir;
    if (!dir.isValid()) return 1;
    const QString path = dir.path() + "/attempts.conf";
    const auto initial = FaPinAttempts::read(path);
    check("Missing state (first use)", initial.valid && initial.failures == 0);
    check("Retry delays", FaPinAttempts::delaySeconds(0) == 0 &&
          FaPinAttempts::delaySeconds(1) == 2 && FaPinAttempts::delaySeconds(5) == 32 &&
          FaPinAttempts::delaySeconds(6) == 60);
    check("Monotonic remaining seconds", FaPinAttempts::remainingSeconds(2000, 0) == 2 &&
          FaPinAttempts::remainingSeconds(2000, 1999) == 1 &&
          FaPinAttempts::remainingSeconds(2000, 2000) == 0);
    check("Persist before decrypt", FaPinAttempts::write(path, 3, 8));
    const auto charged = FaPinAttempts::read(path);
    check("Restart preserves charged count", charged.valid && charged.failures == 3 &&
          FaPinAttempts::delaySeconds(charged.failures) == 8);
    const auto mode = QFile::permissions(path);
    check("Owner-only mode", !(mode & (QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
                                     QFile::ReadOther | QFile::WriteOther | QFile::ExeOther)));
    check("Cannot reduce charged delay", !FaPinAttempts::write(path, 3, 0));
    check("Invalid write preserves prior state", FaPinAttempts::read(path).failures == 3);
    check("Reset after success", FaPinAttempts::write(path, 0, 0));
    const auto reset = FaPinAttempts::read(path);
    check("Persisted success resets count", reset.valid && reset.failures == 0);
    const QString legacyPath = dir.path() + "/legacy.conf";
    {
        QSettings legacy(legacyPath, QSettings::IniFormat);
        legacy.setValue("failures", 6); legacy.setValue("deadline", qint64(1)); legacy.sync();
    }
    const auto legacy = FaPinAttempts::read(legacyPath);
    check("Legacy expired wall deadline cannot bypass restart delay", legacy.valid &&
          legacy.failures == 6 && FaPinAttempts::delaySeconds(legacy.failures) == 60);
    const QString invalidPath = dir.path() + "/invalid.conf";
    {
        QFile invalid(invalidPath);
        if (!invalid.open(QIODevice::WriteOnly)) return 1;
        invalid.write("[General]\nfailures=999\ndeadline=0\n");
    }
    check("Malformed state fails closed", !FaPinAttempts::read(invalidPath).valid);
    const QString missingKey = dir.path() + "/missing-key.conf";
    {
        QFile invalid(missingKey);
        if (!invalid.open(QIODevice::WriteOnly)) return 1;
        invalid.write("[General]\nfailures=3\n");
    }
    check("Missing key fails closed", !FaPinAttempts::read(missingKey).valid);
    const QString link = dir.path() + "/link.conf";
    check("Create symlink fixture", QFile::link(path, link));
    check("Symlink state rejected", !FaPinAttempts::read(link).valid && !FaPinAttempts::write(link, 1, 2));
    check("Directory cannot be written", !FaPinAttempts::write(dir.path(), 1, 2));
    check("Missing parent cannot be written", !FaPinAttempts::write(dir.path() + "/absent/file", 1, 2));
    std::printf("PIN retry self-test: %s\n", failures ? "FAIL" : "OK");
    return failures ? 1 : 0;
}
