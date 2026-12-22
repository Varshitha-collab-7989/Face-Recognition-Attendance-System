# Downloads the official OpenCV Zoo YuNet and SFace ONNX models into models/
# and verifies their SHA-256 checksums.
$ErrorActionPreference = "Stop"
$ModelsDir = Join-Path (Split-Path -Parent $PSScriptRoot) "models"
New-Item -ItemType Directory -Force -Path $ModelsDir | Out-Null

$Models = @(
    @{
        Name   = "yunet.onnx"
        Url    = "https://huggingface.co/opencv/face_detection_yunet/resolve/main/face_detection_yunet_2023mar.onnx"
        Sha256 = "8F2383E4DD3CFBB4553EA8718107FC0423210DC964F9F4280604804ED2552FA4"
    },
    @{
        Name   = "sface.onnx"
        Url    = "https://huggingface.co/opencv/face_recognition_sface/resolve/main/face_recognition_sface_2021dec.onnx"
        Sha256 = "0BA9FBFA01B5270C96627C4EF784DA859931E02F04419C829E83484087C34E79"
    }
)

foreach ($m in $Models) {
    $DestPath = Join-Path $ModelsDir $m.Name
    Write-Host "Downloading $($m.Name) from official OpenCV Zoo..."
    curl.exe -fL --retry 3 -o $DestPath $m.Url

    $ActualHash = (Get-FileHash -Path $DestPath -Algorithm SHA256).Hash.ToUpperInvariant()
    if ($ActualHash -ne $m.Sha256) {
        Remove-Item -Path $DestPath -Force -ErrorAction SilentlyContinue
        throw "SHA-256 verification FAILED for $($m.Name)! Expected $($m.Sha256), got $ActualHash."
    }
    Write-Host "  [OK] $($m.Name) verified (SHA-256: $ActualHash)"
}

Write-Host "`nAll official OpenCV Zoo ONNX models downloaded and verified successfully."
