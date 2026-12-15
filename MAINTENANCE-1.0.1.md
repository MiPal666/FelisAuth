# FelisAuth 1.0.1 maintenance
Baseline: 1.0.0-1, commit 02f861b6786ec689e626274269ac70dc7fa92ef3.
Release preparation: 1.0.1-1, owner approved 2026-12-15. Final RPM verification and publication pending. Tested candidates: 1.0.1-0.1 and 1.0.1-0.2.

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

## Executed verification — 2026-12-15

Tested build: 1.0.1-0.1, commit 592497c542178814421ce8dc033d868c63c3fd32.
- Baseline 1.0.0-1: root RPM verification clean; crypto 15/15. Public QML icon was mode 0600; corrected in candidate.
- Candidate SHA-256: 066a7c145fe406ecd5d2295afc5350f338c12240ed947e04daa7212ef8bfd6d9.
- Clean aarch64 build, RPM metadata/digests, public resource modes 0644/0755, unchanged runtime dependencies, ELF PIE/NX/RELRO/NOW/stack protector verified.
- Qt5 i486: TOTP, importer, encrypted backup (including 200k legacy fixture and new 600k exports), retry state 17/17 passed after SDK build dependencies installed.
- Jolla: upgrade and installed RPM verification clean; crypto 18/18.
- Owner confirmed existing PIN/vault/accounts/TOTP, search/details, clipboard timeout, background/device lock, QR display, new encrypted backup, preview of legacy backup without restoring, About icon/version.
- Owner confirmed synthetic QR capture, save, code generation, edit/delete, cancel and reopen; subsequent cache search for owned scan JPEGs empty.
- Owner confirmed encrypted backup outside phone and availability of original RPM (SHA-256 1d17d3f5328ce14267e734b825cc3639fca7500b1c2845de0481dceb93887f1a).
- Runtime OpenSSL 3.5.7; sailfishsecretsdaemon 0.2.44-1.14.3.jolla. Vendor backport status and upstream archive signature not established by these checks.

Candidate 0.2 adds only login-screen version removal with preserved blank line, plus release metadata and this record. Owner confirmed the visual change; Jolla reports 1.0.1-0.2, clean root RPM verification and crypto 18/18. Owner approved release 1.0.1-1 with documented test limitations on 2026-12-15. Final build and verification remain pending. The archive signature was verified during prior development as recorded in SECURITY-NOTES.md; not repeated in this maintenance. The expected archive hash is enforced at build time.
Not executed: real Secrets isolated-vault PIN rotation, wrong-PIN/restart integration, interrupted Secrets operations, full restore and rollback installation; no safe isolated Secrets identity established. Do not equate synthetic unit tests with these integration tests. No production vault reset or intentional lockout.

## Test gates
1. Keep a verified encrypted export outside the phone, save the original RPM and its hash. Never share real seeds, PINs, exports or passphrases.
2. Run old on-device --crypto-self-test (15 checks). Build clean from candidate and run synthetic Qt tests using tests/run-qt-tests.sh in a supported Qt5 environment; target self-test now expects 18 checks.
3. Inspect RPM version, files, dependencies, licenses, SHA-256 and ELF hardening. Install candidate only after inspection.
4. Existing-vault unlock and unchanged TOTP, add/edit/delete synthetic account, QR and import/export, PIN retry and lock behavior, 6→12→6 PIN test with rollback-safe six-digit PIN.
5. Rollback test with six-digit PIN; never downgrade while a longer PIN is active. Restore candidate and recheck. Do not reset the production vault.
6. Owner approval obtained; verify final 1.0.1-1 RPM before main, tag and publication.

No automated or target test is marked passed until executed. Local retry state cannot defend against an attacker able to delete/roll back app files as the same user or root. This is maintenance, not a security certification.
