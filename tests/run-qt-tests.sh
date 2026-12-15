#!/bin/bash
# Run only synthetic tests in a host Qt5 environment or the i486 Sailfish build shell.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf -- "$tmp"' EXIT
moc src/totp.h -o "$tmp/moc_totp.cpp"
moc src/importer.h -o "$tmp/moc_importer.cpp"
moc src/backup.h -o "$tmp/moc_backup.cpp"
# pkg-config output intentionally word-split as compiler arguments.
g++ -std=gnu++11 -fPIC $(pkg-config --cflags Qt5Core) src/totp.cpp "$tmp/moc_totp.cpp" tests/tst_totp.cpp -o "$tmp/tst_totp" $(pkg-config --libs Qt5Core)
g++ -std=gnu++11 -fPIC $(pkg-config --cflags Qt5Core Qt5Sql) src/importer.cpp src/totp.cpp "$tmp/moc_importer.cpp" "$tmp/moc_totp.cpp" tests/tst_importer.cpp -o "$tmp/tst_importer" $(pkg-config --libs Qt5Core)
g++ -std=gnu++11 -fPIC $(pkg-config --cflags Qt5Core Qt5Sql) src/backup.cpp "$tmp/moc_backup.cpp" tests/tst_backup.cpp -o "$tmp/tst_backup" $(pkg-config --libs Qt5Core) -lcrypto
g++ -std=gnu++11 -fPIC $(pkg-config --cflags Qt5Core) tests/tst_pinattempts.cpp -o "$tmp/tst_pinattempts" $(pkg-config --libs Qt5Core)
for name in tst_totp tst_importer tst_backup tst_pinattempts; do
    echo "=== $name ==="
    "$tmp/$name"
done
