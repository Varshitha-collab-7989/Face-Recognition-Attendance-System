# Contributing

Thank you for your interest in contributing to **Face Recognition-Based Attendance Marking System**.

## Development Setup

1. Fork the repository and create a feature branch from `main`.
2. Install dependencies (C++17 compiler, CMake, Ninja, Qt 6, OpenCV 5, SQLite3, OpenSSL) as documented in [README.md](README.md).
3. Download and verify the official OpenCV Zoo ONNX models:
   - Windows: `.\scripts\download_models.ps1`
   - Linux/macOS: `./scripts/download_models.sh`
4. Build and run all tests:
   ```bash
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build --parallel
   ctest --test-dir build --output-on-failure
   ```

## Guidelines

- **No secrets or biometric data:** Never commit `.db`, `.key`, `.log`, `.csv`, real face photos, or face embeddings.
- **No ONNX binaries:** Do not commit `models/*.onnx`; update download scripts and checksums instead if model versions change.
- **Security & privacy first:** Preserve PBKDF2 password hashing, AES-256-GCM embedding encryption, SQLite prepared statements, and explicit user consent enforcement.
- **Tests required:** Include unit or integration tests under `tests/` for new features or bug fixes.
- **Code style:** Follow modern C++17 idioms, RAII resource management, and clean separation between `include/`/`src/` core logic and `ui/` Qt widgets.
- Keep pull requests focused with clear commit messages and test results.
