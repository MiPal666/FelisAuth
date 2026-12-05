# Security policy

## Reporting a vulnerability

Please do not post a real TOTP seed, PIN, recovery export, or sensitive screenshot in a public issue. Use the repository's private vulnerability reporting feature if available, or contact the maintainer through their GitHub profile ([MiPal666](https://github.com/MiPal666)) to arrange a private channel. Include the FelisAuth version, Sailfish OS version, reproduction steps with synthetic data, expected and actual behavior, and relevant sanitized logs.

## Scope and support

FelisAuth is an offline authenticator. The current public release, once available, is the intended target for security fixes. There is no independent security audit or certification. See [SECURITY-NOTES.md](SECURITY-NOTES.md) for implementation details and limitations. Keep an encrypted, independently recoverable export and verify codes when migrating accounts. No project maintainer can recover a forgotten PIN or lost secret.
