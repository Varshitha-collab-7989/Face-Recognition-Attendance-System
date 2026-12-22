#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODELS_DIR="$(dirname "$SCRIPT_DIR")/models"
mkdir -p "$MODELS_DIR"

YUNET_URL="https://huggingface.co/opencv/face_detection_yunet/resolve/main/face_detection_yunet_2023mar.onnx"
SFACE_URL="https://huggingface.co/opencv/face_recognition_sface/resolve/main/face_recognition_sface_2021dec.onnx"

YUNET_SHA256="8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4"
SFACE_SHA256="0ba9fbfa01b5270c96627c4ef784da859931e02f04419c829e83484087c34e79"

verify_sha256() {
    local file="$1"
    local expected="$2"
    local actual
    if command -v sha256sum >/dev/null 2>&1; then
        actual="$(sha256sum "$file" | awk '{print tolower($1)}')"
    else
        actual="$(shasum -a 256 "$file" | awk '{print tolower($1)}')"
    fi
    if [[ "$actual" != "$expected" ]]; then
        echo "ERROR: SHA-256 mismatch for $file (expected $expected, got $actual)" >&2
        rm -f "$file"
        exit 1
    fi
    echo "  [OK] $(basename "$file") verified (SHA-256: $actual)"
}

echo "Downloading YuNet (face_detection_yunet_2023mar.onnx)..."
curl -fL --retry 3 -o "$MODELS_DIR/yunet.onnx" "$YUNET_URL"
verify_sha256 "$MODELS_DIR/yunet.onnx" "$YUNET_SHA256"

echo "Downloading SFace (face_recognition_sface_2021dec.onnx)..."
curl -fL --retry 3 -o "$MODELS_DIR/sface.onnx" "$SFACE_URL"
verify_sha256 "$MODELS_DIR/sface.onnx" "$SFACE_SHA256"

echo "All official OpenCV Zoo ONNX models downloaded and verified successfully."
