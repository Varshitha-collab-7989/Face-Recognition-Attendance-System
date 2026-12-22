# System Architecture

## High-Level Component Diagram

```mermaid
flowchart LR
    subgraph UI["Qt 6 Desktop UI (Main Thread)"]
        LOGIN["LoginDialog\n(First-Run Setup / Sign In)"]
        MW["MainWindow\n(Sidebar Navigation)"]
        DASH["Dashboard & Reports\n(Qt Charts)"]
        REC["RecognitionPage"]
        REG["RegistrationPage"]
        UM["UserManagementPage"]
        ATT["AttendanceRecordsPage"]
        SET["SettingsPage"]
    end

    subgraph Worker["Background QThread"]
        CW["CameraWorker\n(cv::VideoCapture)"]
    end

    subgraph Core["C++17 Core Library (fas_core)"]
        FD["FaceDetector\n(YuNet ONNX + Quality + Liveness)"]
        FR["FaceRecognizer\n(SFace ONNX + N x 128 Matrix Index)"]
        AUTH["AuthManager\n(PBKDF2-HMAC-SHA256)"]
        UMGR["UserManager\n(CRUD + Consent)"]
        AMGR["AttendanceManager\n(Atomic Check-in + CSV)"]
        SEC["Security\n(AES-256-GCM + Validation)"]
        DB["DatabaseManager\n(SQLite3 WAL + Prepared Stmts)"]
    end

    CAM["Webcam"] --> CW
    CW --> FD
    FD --> FR
    FR --> AMGR
    CW -- "Queued Signals (frames, events)" --> MW
    MW --> REC & REG & DASH & UM & ATT & SET
    LOGIN --> AUTH
    REG --> UMGR
    REG --> FR
    UM --> UMGR
    ATT & DASH --> AMGR
    AUTH & UMGR & AMGR --> DB
    AUTH & UMGR --> SEC
```

## Database Entity-Relationship Diagram

```mermaid
erDiagram
    ADMIN {
        int admin_id PK
        text username UK
        text password_hash
        text created_at
    }
    USERS {
        text user_id PK
        text full_name
        text department
        text email
        text phone
        int consent_given
        text consent_at
        text registered_at
    }
    FACE_EMBEDDINGS {
        int embedding_id PK
        text user_id FK
        blob embedding_data "AES-256-GCM encrypted"
        int embedding_dim "128"
        real quality_score
        text model_version
        text created_at
    }
    ATTENDANCE {
        int attendance_id PK
        text user_id FK
        text attendance_date "UNIQUE with user_id"
        text check_in_time
        text status "Present | Late | Excused"
        real similarity_score
    }
    SETTINGS {
        text key PK
        text value
        text updated_at
    }
    AUDIT_LOG {
        int log_id PK
        text event_type
        text actor
        text details
        text created_at
    }

    USERS ||--o{ FACE_EMBEDDINGS : "has templates"
    USERS ||--o{ ATTENDANCE : "logs daily check-in"
```

## Real-Time Recognition Pipeline

1. `CameraWorker` reads a frame from `cv::VideoCapture` on a dedicated `QThread` (with automatic reconnect on disconnect).
2. `FaceDetector` runs OpenCV `FaceDetectorYN` (YuNet) to locate all faces and 5 landmarks per frame.
3. Optional passive RGB liveness checks analyze texture sharpness, glare ratio, and inter-frame landmark micro-motion.
4. `FaceRecognizer` aligns each face crop with `FaceRecognizerSF::alignCrop`, extracts a 128-dim L2-normalized embedding, and executes a single matrix-vector dot product (`N x 128` matrix × query vector) under a `std::shared_mutex` read lock.
5. Matched identities trigger `AttendanceManager::markAttendance`, which executes a `BEGIN IMMEDIATE` SQLite transaction guarded by `UNIQUE(user_id, attendance_date)` to prevent duplicate attendance even across concurrent threads.
6. Annotated frames and status events are pushed to the Qt main thread via queued signals so the UI never freezes.
