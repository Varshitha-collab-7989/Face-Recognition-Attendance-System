# Security Policy

## Reporting a Vulnerability

If you discover a security vulnerability in this project, please **do not** open a public GitHub issue with exploit details.

Instead, report it privately via GitHub's **Security Advisories** feature ("Report a vulnerability") on this repository, including:
- A clear description of the issue and its impact
- Steps to reproduce (without sharing real biometric data or personal records)
- Suggested remediation, if available

## Security Architecture Highlights

- **Administrator Authentication:** Salted **PBKDF2-HMAC-SHA256** (`200,000` iterations, 16-byte CSPRNG salt, constant-time comparison via `CRYPTO_memcmp`). No hardcoded production default password—fresh installs require creating an administrator account in the First-Run Setup dialog (or via `FAS_ADMIN_USER` / `FAS_ADMIN_PASSWORD` environment variables for headless provisioning).
- **Biometric Data Protection at Rest:** 128-dim SFace embeddings are encrypted with **AES-256-GCM** (`ENC1` magic header + 12-byte random IV + 16-byte authentication tag) before writing to SQLite. Tampered blobs fail GCM tag verification.
- **Key Management:** The 256-bit master key is stored in `data/.keystore.key` (gitignored) or injected via the `FAS_BIOMETRIC_KEY` environment variable (64 hex characters).
- **Database Security:** Parameterized SQLite prepared statements prevent SQL injection. Transactions (`BEGIN IMMEDIATE`) and `UNIQUE(user_id, attendance_date)` constraints prevent duplicate attendance race conditions.
- **CSV Export Hardening:** User-supplied text fields are neutralized against spreadsheet formula injection (`=`, `+`, `-`, `@`).
- **Logging Hygiene:** Application logs record operational metadata only and never log passwords, encryption keys, or biometric embeddings.
- **Consent & Erasure:** Biometric registration requires explicit informed consent, and stored embeddings can be permanently erased independently of user attendance history.

## Known Limitations

- Passive RGB liveness heuristics help deter static prints and screen glare, but **do not guarantee immunity** against high-resolution video replay or 3D masks.
- Local SQLite and keystore security depends on host OS file permissions and endpoint security.
