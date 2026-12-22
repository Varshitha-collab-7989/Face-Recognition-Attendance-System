# Helper script to launch FaceAttendanceSystem with MSYS2 UCRT64 runtime DLLs on PATH
$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ExePath = Join-Path $ProjectRoot "build\FaceAttendanceSystem.exe"

if (-not (Test-Path $ExePath)) {
    Write-Error "Executable not found at $ExePath. Build the project first with CMake."
}

$MsysRoot = if ($env:MSYS2_ROOT) { $env:MSYS2_ROOT } else { "C:\msys64" }
$MsysBin = Join-Path $MsysRoot "ucrt64\bin"
$QtPlugins = Join-Path $MsysRoot "ucrt64\share\qt6\plugins"

if (Test-Path $MsysBin) {
    $env:PATH = "$MsysBin;$env:PATH"
}
if (Test-Path $QtPlugins) {
    $env:QT_PLUGIN_PATH = $QtPlugins
}

Start-Process -FilePath $ExePath -WorkingDirectory (Split-Path -Parent $ExePath)
