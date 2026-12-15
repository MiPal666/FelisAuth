# FelisAuth 1.0.1

Security and maintenance update for Sailfish OS.

- Optional 6–12-digit PINs; existing six-digit PINs and encrypted vaults remain compatible.
- Hardened PIN retry persistence and restart handling; improved device-lock state checks.
- Reduced exposure of account secrets to QML; improved clipboard expiry and QR capture cleanup.
- New encrypted backups use 600,000 PBKDF2-HMAC-SHA256 iterations; older encrypted backups remain readable.
- Explicit executable hardening (PIE, NX, Full RELRO and stack protector) and vendored libsodium archive checksum verification during build.
- Corrected permissions of installed public application resources and removed the version number from the unlock screen. The version remains available in About.

Tested on Jolla Phone 2026, Sailfish OS 5.2: existing vault compatibility, TOTP, QR, backup and locking scenarios; candidate crypto checks 18/18 and PIN retry-state checks 17/17. See MAINTENANCE-1.0.1.md and SECURITY-NOTES.md for test scope and limitations.

**Before updating:** keep a complete encrypted backup outside the phone. Before downgrading to 1.0.0, change any longer PIN back to six digits and verify unlock. The backup passphrase is independent of the app PIN.

Made with ❤️ for Sailfish OS.
