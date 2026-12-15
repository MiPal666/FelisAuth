# FelisAuth 1.0.1 maintenance
Baseline: 1.0.0-1, commit 02f861b6786ec689e626274269ac70dc7fa92ef3.
Candidate: 1.0.1-0.1, dedicated maintenance branch. Not released.

| ID | Source review and change | Remaining verification |
|---|---|---|
| AUTH-01 | Optional numeric PIN of 6–12 digits; six-digit PIN and v1 wrapping unchanged. | Existing vault unlock; change 6→12→6 with synthetic accounts; reject shorter/longer/non-ASCII inputs. |
| AUTH-02 | Charge before decryption retained; atomic retry state, fail-closed invalid state, monotonic in-process delay, bounded restart delay. | Synthetic retry-state tests and wrong-PIN/restart regression. No destructive tests against the live vault. |
| AUTH-03 | Retain combined pepper/wrapper in owner-only device-protected Secrets. Splitting two values into records with the same owner and protection does not create independent trust domains; migration would add failure modes. | Review if a separately protected hardware-backed key becomes available. |
| AUTH-04 | Retain existing DeviceLockKeepUnlocked storage semantics to avoid untested Secrets migration; require known device-lock state and reduce QML seed exposure. | Verify startup, manual lock, background, display/device lock, PIN rotation and interrupted Secrets operations on Jolla. A future Relock experiment must use a disposable vault, not production credentials. |
| AUTH-05 | Preserve clipboard copy window, recheck expiry on resume, restrict QR cleanup to owned names and generations, close memfd on exec. | Copy/replace/timeout/lock, QR scan/reopen/cancel, stale cache inspection. |
| AUTH-06 | New encrypted exports use 600k PBKDF2-HMAC-SHA256 rounds, v1 envelope and old read range retained. | Synthetic legacy 200k restore and new encrypted export round trip; measure latency. |
| AUTH-07 | Vendored libsodium 1.0.22-stable retained; require expected SHA-256 during RPM build; explicit linker/compiler hardening. | Verify archive signature, dependency versions and distro patches, actual ELF, run all tests and inspect RPM. |

References checked 2026-12-15:
- https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html (600k PBKDF2-SHA256 password-hashing work factor used as a practical benchmark for export KDF, not a certification).
- https://security-tracker.debian.org/tracker/source-package/libsodium and https://www.suse.com/support/update/announcement/2026/suse-su-202621393-1/ (Ed25519 validation CVE-2025-69277 / CVE-2025-15444 fixed in the relevant 1.0.21 update; FelisAuth uses Argon2id, BLAKE2b and XChaCha20-Poly1305 rather than Ed25519).
- https://www.openssl-library.org/news/openssl-3.5-notes/ (upstream 3.5.10 is newer than previously observed system 3.5.7; need actual Jolla package version, vendor backports and affected API review. No bundled OpenSSL replacement.)
- https://sailfishos.org/develop/docs/sailfish-secrets/sailfish-secrets-secretmanager.html/ (available device-lock semantics).

## Test gates
1. Keep a verified encrypted export outside the phone, save the original RPM and its hash. Never share real seeds, PINs, exports or passphrases.
2. Run old on-device --crypto-self-test (15 checks). Build clean from candidate and run synthetic Qt tests using tests/run-qt-tests.sh in a supported Qt5 environment; target self-test now expects 18 checks.
3. Inspect RPM version, files, dependencies, licenses, SHA-256 and ELF hardening. Install candidate only after inspection.
4. Existing-vault unlock and unchanged TOTP, add/edit/delete synthetic account, QR and import/export, PIN retry and lock behavior, 6→12→6 PIN test with rollback-safe six-digit PIN.
5. Rollback test with six-digit PIN; never downgrade while a longer PIN is active. Restore candidate and recheck. Do not reset the production vault.
6. Owner approval before final release 1.0.1-1, main, tag or Harpoon publication.

No automated or target test is marked passed until executed. Local retry state cannot defend against an attacker able to delete/roll back app files as the same user or root. This is maintenance, not a security certification.
