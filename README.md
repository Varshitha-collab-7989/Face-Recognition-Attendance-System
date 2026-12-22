# Face Recognition-Based Attendance Marking System

[![Windows C++ CI](https://github.com/Varshitha-collab-7989/Face-Recognition-Attendance-System/actions/workflows/ci.yml/badge.svg)](https://github.com/Varshitha-collab-7989/Face-Recognition-Attendance-System/actions/workflows/ci.yml)
[![Project Website](https://img.shields.io/badge/Website-Live%20Showcase-3B82F6.svg)](https://varshitha-collab-7989.github.io/Face-Recognition-Attendance-System/)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C.svg)](https://isocpp.org/)
[![Qt 6](https://img.shields.io/badge/Qt-6-41CD52.svg)](https://www.qt.io/)
[![OpenCV 5](https://img.shields.io/badge/OpenCV-5-5C3EE8.svg)](https://opencv.org/)

**Live Project Website:** https://varshitha-collab-7989.github.io/Face-Recognition-Attendance-System/

---

## 1. Project Introduction

A real-world, contactless **Face Recognition-Based Attendance Marking System** built natively in **C++17** using **Qt 6**, **OpenCV 5** (`FaceDetectorYN` / YuNet & `FaceRecognizerSF` / SFace), **SQLite3**, and **OpenSSL**.

All core functionality—real-time multi-face detection, landmark alignment, 128-dimensional SFace embedding extraction, vectorized cosine-similarity search for 1,000+ users, salted password hashing, AES-256-GCM biometric encryption at rest, transactional attendance recording, and the desktop interface—runs locally in C++ with zero Python dependencies or simulated recognition logic.

---

## 2. Features

- **First-Run Administrator Setup & Auth**: Interactive initial admin creation (no hardcoded production default password), PBKDF2-HMAC-SHA256 salted hashing (`200,000` iterations), constant-time verification, lockout after repeated failures, session timeout tracking, and in-app password change.
- **Biometric User Registration**: Multi-angle live webcam capture (up to 5 samples/user), real-time quality scoring (brightness, sharpness via Laplacian variance, face size ratio), explicit consent checkbox enforcement, 128-dim embedding validation, and clear `QMessageBox` feedback on every outcome.
- **Real-Time Multi-Face Detection & Recognition**: Official OpenCV Zoo **YuNet** detector + **SFace** recognizer executing on a background `QThread` so the Qt GUI never blocks, with automatic webcam disconnect/reconnect handling.
- **Scalable 1,000+ User Index**: L2-normalized embeddings cached in an in-memory contiguous `N × 128` `CV_32F` matrix for single-shot vectorized cosine similarity matching.
- **Automatic Duplicate-Safe Attendance**: Atomic `BEGIN IMMEDIATE` SQLite transactions + `UNIQUE(user_id, attendance_date)` constraint prevent duplicate check-ins even under concurrent threads; automatically classifies `Present` vs. `Late` via configurable cutoff time.
- **Analytics Dashboard & Reports**: KPI cards (total registered, present today, absent today, attendance rate), 7-day stacked bar chart, 30-day trend line chart, daily breakdown pie chart, department summary, and absentee report using `Qt6::Charts`.
- **Attendance & User Management**: Search/filter by name, ID, department, status, and date range; inspect individual attendance history; edit users; re-register face templates; permanently erase biometric embeddings independently of attendance logs; export CSV reports with formula-injection sanitization.
- **Modern Desktop UI**: Responsive sidebar navigation, Light & Dark theme switcher, crisp inline SVG icons, system status diagnostics, and SQLite online backups.
- **Basic Passive Liveness Heuristic**: Optional RGB anti-spoofing check combining texture sharpness, specular glare detection, and landmark micro-motion.

---

## 3. Screenshots

> Screenshots of the running application (redacted/anonymized for privacy) can be placed in [`assets/`](assets/). See [`assets/README.md`](assets/README.md) for privacy guidelines before adding images.

Planned views to showcase:
- First-Run Admin Setup / Login Screen
- Dashboard with KPI Cards & Attendance Charts
- Live Face Recognition & Attendance Toast Notifications
- User Registration with Multi-Angle Capture & Quality Meter
- Attendance Records & CSV Export

---

## 4. Technology Stack

| Layer | Technology |
|---|---|
| Core Language | C++17 |
| Desktop UI & Charts | Qt 6 (`Core`, `Gui`, `Widgets`, `Charts`, `Svg`, `Concurrent`) |
| Computer Vision | OpenCV 5 (`core`, `imgproc`, `imgcodecs`, `videoio`, `objdetect`, `dnn`) |
| Face Detection | YuNet ONNX (`face_detection_yunet_2023mar.onnx` via `cv::FaceDetectorYN`) |
| Face Recognition | SFace ONNX (`face_recognition_sface_2021dec.onnx` via `cv::FaceRecognizerSF`) |
| Database | SQLite3 (WAL mode, foreign keys, prepared statements, transactions) |
| Cryptography | OpenSSL (`PBKDF2-HMAC-SHA256`, `AES-256-GCM`, `CSPRNG`) |
| Build & CI | CMake 3.20+, Ninja, GitHub Actions (`windows-latest` + MSYS2 UCRT64) |
| Data Export | RFC-4180 CSV with spreadsheet formula-injection neutralization |

---

## 5. System Architecture

The application strictly separates the **Qt 6 UI** (main thread), **webcam/CV processing** (background `QThread`), and the **pure C++ core library** (`fas_core`, shared with tests and benchmarks).

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for detailed Mermaid component, database ER, and pipeline diagrams.

---

## 6. Project Folder Structure

```text
Face-Recognition-Attendance-System/
├── .github/workflows/ci.yml        # Automated Windows build, test & benchmark CI
├── .gitignore
├── CMakeLists.txt
├── CONTRIBUTING.md
├── LICENSE                         # MIT License
├── README.md
├── SECURITY.md
├── assets/                         # Placeholder for sanitized screenshots
├── database/
│   └── schema.sql                  # Normalized SQLite schema with constraints & indexes
├── docs/
│   └── ARCHITECTURE.md             # Architecture & ER diagrams
├── exports/                        # Runtime CSV output directory (gitignored)
├── include/                        # Core C++ headers
│   ├── AttendanceManager.h
│   ├── AuthManager.h
│   ├── CameraWorker.h
│   ├── DatabaseManager.h
│   ├── FaceDetector.h
│   ├── FaceRecognizer.h
│   ├── Logger.h
│   ├── Security.h
│   ├── Types.h
│   └── UserManager.h
├── models/                         # ONNX models downloaded locally (gitignored)
│   └── README.md
├── scripts/
│   ├── download_models.ps1         # Official OpenCV Zoo downloader + SHA-256 verify
│   ├── download_models.sh
│   └── run_app.ps1
├── src/                            # Core C++ implementations
│   ├── AttendanceManager.cpp
│   ├── AuthManager.cpp
│   ├── CameraWorker.cpp
│   ├── DatabaseManager.cpp
│   ├── FaceDetector.cpp
│   ├── FaceRecognizer.cpp
│   ├── Logger.cpp
│   ├── Security.cpp
│   ├── UserManager.cpp
│   └── main.cpp
├── tests/
│   ├── CMakeLists.txt
│   ├── benchmark_recognition.cpp   # 100–5,000 user cosine-similarity benchmark
│   ├── test_main.cpp               # Core unit & concurrency test suite (46 checks)
│   └── test_registration_ui.cpp    # Qt 6 Save button integration test (24 checks)
└── ui/                             # Qt 6 desktop views & theming
    ├── AttendanceRecordsPage.{h,cpp}
    ├── DashboardPage.{h,cpp}
    ├── LoginDialog.{h,cpp}
    ├── MainWindow.{h,cpp}
    ├── RecognitionPage.{h,cpp}
    ├── RegistrationPage.{h,cpp}
    ├── ReportsPage.{h,cpp}
    ├── SettingsPage.{h,cpp}
    ├── ThemeManager.{h,cpp}
    └── UserManagementPage.{h,cpp}
```

---

## 7. Installation Requirements

### Windows (MSYS2 UCRT64 — Recommended)

1. Install [MSYS2](https://www.msys2.org/) (default path `C:\msys64`, or set `MSYS2_ROOT`).
2. Open the **MSYS2 UCRT64** terminal and install:
   ```bash
   pacman -S --needed --noconfirm \
     mingw-w64-ucrt-x86_64-gcc \
     mingw-w64-ucrt-x86_64-cmake \
     mingw-w64-ucrt-x86_64-ninja \
     mingw-w64-ucrt-x86_64-qt6-base \
     mingw-w64-ucrt-x86_64-qt6-charts \
     mingw-w64-ucrt-x86_64-qt6-svg \
     mingw-w64-ucrt-x86_64-opencv \
     mingw-w64-ucrt-x86_64-sqlite3 \
     mingw-w64-ucrt-x86_64-openssl
   ```

### Linux (Ubuntu / Debian)

```bash
sudo apt update && sudo apt install -y \
  build-essential cmake ninja-build \
  qt6-base-dev qt6-charts-dev libqt6svg6-dev \
  libopencv-dev libsqlite3-dev libssl-dev curl
```

### Download & Verify Official ONNX Models

Model binaries are kept out of Git. Fetch them from the official OpenCV Zoo Hugging Face mirrors with automatic SHA-256 verification:

- **Windows (PowerShell):**
  ```powershell
  .\scripts\download_models.ps1
  ```
- **Linux / macOS:**
  ```bash
  chmod +x scripts/download_models.sh && ./scripts/download_models.sh
  ```

---

## 8. Build Instructions

### Windows (MSYS2 UCRT64)

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Optional standalone Qt deployment on Windows:
```powershell
windeployqt6 --no-translations --release build\FaceAttendanceSystem.exe
```

### Linux / macOS

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

---

## 9. How to Run the Application

- **Windows:**
  ```powershell
  .\scripts\run_app.ps1
  ```
- **Linux / macOS:**
  ```bash
  ./build/FaceAttendanceSystem
  ```

Runtime folders (`data/`, `logs/`, `exports/`) are created automatically beside the executable and are excluded from Git.

---

## 10. Administrator Authentication

- On **first launch** (empty database), the app opens **First-Run Administrator Setup**, requiring a username and strong password (≥ 8 characters, uppercase, lowercase, and digit). No hardcoded default password exists in production builds.
- For automated/headless provisioning only, you may pass `FAS_ADMIN_USER` and `FAS_ADMIN_PASSWORD` environment variables before first startup.
- Repeated failed logins trigger a temporary 30-second lockout.
- Administrators can update their password anytime in **Settings → Change Administrator Password**.

---

## 11. User Registration Process

1. Open **Register User** from the sidebar.
2. Enter a unique **User ID**, **Full Name**, and optional **Department**, **Email**, and **Phone**.
3. Check the **Biometric Consent** checkbox.
4. Click **Open Webcam** and capture **3–5 face samples** (straight, slight left, slight right, neutral/smile). Each frame is validated for lighting, sharpness, and face size.
5. Click **Save User & Biometrics**.
   - If any required field, consent, or valid 128-dim sample is missing, a warning dialog lists every missing item.
   - On success, embeddings are encrypted with AES-256-GCM, saved atomically to SQLite, and immediately added to the live recognition index and user management table.

---

## 12. Face Recognition Workflow

1. Open **Live Face Recognition** and click **Start Camera**.
2. `CameraWorker` captures frames on a background thread and passes them to **YuNet** (`FaceDetectorYN`) to detect multiple faces and 5 facial landmarks per frame.
3. Optional passive RGB liveness heuristics check texture sharpness, glare, and landmark micro-motion.
4. **SFace** (`FaceRecognizerSF`) aligns each face and extracts an L2-normalized 128-dim embedding.
5. Cosine similarity is computed against the cached `N × 128` matrix using a configurable threshold (default `0.363`, OpenCV's recommended SFace threshold).
6. Bounding boxes show name, ID, similarity score, and status (green = marked, amber = already marked, red = unknown, orange = liveness pending).

---

## 13. Attendance Marking Workflow

1. When a registered face passes threshold and liveness checks, `AttendanceManager::markAttendance()` runs inside a `BEGIN IMMEDIATE` SQLite transaction.
2. The system checks whether `(user_id, attendance_date)` already exists:
   - **New check-in:** inserts the row, classifying status as `Present` or `Late` based on the configured cutoff time, and refreshes the Dashboard.
   - **Duplicate check-in:** displays **Attendance Already Marked** without creating duplicate rows (also enforced by the DB `UNIQUE` constraint).
3. A per-user cooldown timer prevents repeated notification spam while standing in front of the camera.

---

## 14. Database Design

Defined in [`database/schema.sql`](database/schema.sql) with `PRAGMA foreign_keys = ON`, `PRAGMA journal_mode = WAL`, and `PRAGMA busy_timeout = 5000`:

- **`Admin`**: `admin_id`, `username` (UNIQUE), `password_hash`, `created_at`
- **`Users`**: `user_id` (PK), `full_name`, `department`, `email`, `phone`, `consent_given`, `consent_at`, `registered_at`
- **`Face_Embeddings`**: `embedding_id` (PK), `user_id` (FK `ON DELETE CASCADE`), `embedding_data` (AES-256-GCM BLOB), `embedding_dim`, `quality_score`, `model_version`, `created_at`
- **`Attendance`**: `attendance_id` (PK), `user_id` (FK `ON DELETE CASCADE`), `attendance_date`, `check_in_time`, `status`, `similarity_score`, `UNIQUE(user_id, attendance_date)`
- **`Settings`**: key/value application configuration
- **`Audit_Log`**: security-relevant audit events (never stores passwords, keys, or biometric blobs)

---

## 15. Security Implementation

- **Password hashing:** OpenSSL `PKCS5_PBKDF2_HMAC` (SHA-256, `200,000` iterations, 16-byte CSPRNG salt) + constant-time `CRYPTO_memcmp`.
- **Biometric encryption at rest:** OpenSSL **AES-256-GCM** (`ENC1` magic + 12-byte random IV + 16-byte tag); tampered blobs fail decryption.
- **Key isolation:** 256-bit key stored locally in `data/.keystore.key` (gitignored) or overridden via `FAS_BIOMETRIC_KEY` env var (64 hex chars).
- **SQL injection defense:** All queries use parameterized prepared statements via RAII `SqlStatement`.
- **CSV injection defense:** Leading `=`, `+`, `-`, `@` characters are escaped before export.
- **Consent & erasure:** Informed consent is enforced on both new registration and re-registration; biometric templates can be purged independently of attendance history.

See [`SECURITY.md`](SECURITY.md) for details and vulnerability reporting.

---

## 16. Automated Testing Results

Run all tests locally with:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
$env:QT_PLUGIN_PATH = "C:\msys64\ucrt64\share\qt6\plugins"
$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir build --output-on-failure
```

| CTest Suite | Result | Checks | Coverage |
|---|---|---:|---|
| `FaceAttendanceCoreTests` | Passed | 46/46 | PBKDF2 auth & password change, AES-256-GCM encrypt/tamper check, CSV injection neutralization, consent & duplicate User ID validation, multi-face index matching & unknown rejection, real YuNet/SFace ONNX loading, 8-thread concurrent duplicate-attendance prevention, filtering, dashboard stats, CSV export, biometric erasure, invalid DB error handling |
| `RegistrationButtonIntegrationTest` | Passed | 24/24 | Qt 6 offscreen integration test clicking the real `Save User & Biometrics` button with a real 128-dim SFace embedding: empty-form validation, invalid dimension rejection, consent enforcement, SQLite persistence & AES-256-GCM decryption verification, immediate live index update, duplicate ID rejection, and re-registration consent enforcement |

---

## 17. Performance Benchmark Results

Measured with `./build/tests/fas_benchmark.exe` on Windows (GCC 16.2, OpenCV 5.1.0, Release build, CPU-only, 128-dim L2-normalized embeddings, 3 samples per user, 500 queries per tier):

| Registered Users | Stored Embeddings | Index Build Time | Avg Lookup Latency | Throughput (QPS) | Matched |
|---:|---:|---:|---:|---:|---:|
| 100 | 300 | 0.53 ms | 84.9 µs | 11,783 | 500/500 |
| 1,000 | 3,000 | 1.32 ms | 852.3 µs | 1,173 | 500/500 |
| 2,000 | 6,000 | 3.16 ms | 1,732.3 µs | 577 | 500/500 |
| 5,000 | 15,000 | 7.25 ms | 4,377.5 µs | 228 | 500/500 |

> **Important:** This benchmark measures **only** the in-memory L2-normalized embedding lookup stage (matrix-vector cosine similarity). It does **not** represent total end-to-end face recognition latency, which also includes webcam frame capture, YuNet face detection, and SFace feature extraction per detected face.

---

## 18. Known Limitations

- **Passive RGB Liveness Check:** Texture, glare, and micro-motion checks help deter basic static photos but **cannot guarantee protection** against high-resolution video replay attacks or 3D masks.
- **Environmental Sensitivity:** Recognition accuracy depends on lighting uniformity, camera quality, pose angle, and face occlusions. Adjust thresholds under **Settings** if needed.
- **Local Single-Node Deployment:** Uses SQLite for reliable local/single-terminal deployments; multi-site networked deployments would require a client-server database and centralized key management (KMS).
- **Physical Webcam Testing:** Automated CI executes offscreen Qt tests and ONNX inference checks; live webcam capture must be verified on hardware with a connected camera.

---

## 19. Future Improvements

- Hardware-backed anti-spoofing (IR/depth cameras or dedicated neural PAD models).
- Approximate Nearest Neighbor (ANN) indexing (e.g., HNSW/FAISS) for 50,000+ users.
- Multi-camera / kiosk network mode with PostgreSQL backend and REST API.
- Automated scheduled database backups and email/webhook attendance digests.
- Installer packaging (NSIS / AppImage / MSIX) for one-click deployment.
- Sanitized UI screenshots and demo GIF in `assets/`.

---

## 20. License

Distributed under the **MIT License**. See [`LICENSE`](LICENSE) for more information.

Third-party model weights (YuNet and SFace) are downloaded directly from the official [OpenCV Zoo](https://github.com/opencv/opencv_zoo) and remain subject to their respective upstream licenses.
