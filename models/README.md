# ONNX Models Directory

Large binary ONNX model weights are intentionally excluded from Git tracking.

Run the download script from the repository root to fetch the **official OpenCV Zoo** models and verify their SHA-256 checksums:

- **Windows (PowerShell):**
  ```powershell
  .\scripts\download_models.ps1
  ```
- **Linux / macOS:**
  ```bash
  chmod +x scripts/download_models.sh && ./scripts/download_models.sh
  ```

## Expected Files & Official Sources

| Local File | Upstream OpenCV Zoo File | Size | SHA-256 |
|---|---|---:|---|
| `yunet.onnx` | `face_detection_yunet_2023mar.onnx` ([Hugging Face](https://huggingface.co/opencv/face_detection_yunet)) | 232,589 B | `8F2383E4DD3CFBB4553EA8718107FC0423210DC964F9F4280604804ED2552FA4` |
| `sface.onnx` | `face_recognition_sface_2021dec.onnx` ([Hugging Face](https://huggingface.co/opencv/face_recognition_sface)) | 38,696,353 B | `0BA9FBFA01B5270C96627C4EF784DA859931E02F04419C829E83484087C34E79` |

Please refer to the upstream [OpenCV Zoo](https://github.com/opencv/opencv_zoo) repository for model licenses and documentation.
