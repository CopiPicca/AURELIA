$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

Write-Host "============================================================" -ForegroundColor Yellow
Write-Host "  AURELIA VOCAL - AUTO INSTALLER & RELEASE BUILDER (x64)" -ForegroundColor Yellow
Write-Host "============================================================" -ForegroundColor Yellow
Write-Host ""

function Find-VSPath {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($path -and (Test-Path $path)) {
            return $path.Trim()
        }
    }
    return $null
}

function Find-CMakeExe {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }

    $vsPath = Find-VSPath
    if ($vsPath) {
        $vsCmake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
        if (Test-Path $vsCmake) { return $vsCmake }
    }

    $stdCmake = "${env:ProgramFiles}\CMake\bin\cmake.exe"
    if (Test-Path $stdCmake) { return $stdCmake }

    $portableCmake = "$env:TEMP\aurelia-cmake\cmake-3.31.5-windows-x86_64\bin\cmake.exe"
    if (Test-Path $portableCmake) { return $portableCmake }

    return $null
}

# 1. Pastikan Git tersedia
if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    Write-Host "[ERROR] Git tidak ditemukan di PATH. Pastikan Git for Windows terpasang." -ForegroundColor Red
    exit 1
}

# 2. Pasang Visual Studio 2022 Build Tools jika belum ada (gratis, tanpa login)
$vsInstall = Find-VSPath
if (-not $vsInstall) {
    Write-Host "[1/4] Compiler C++ belum terpasang. Mengunduh Visual Studio 2022 Build Tools..." -ForegroundColor Cyan
    Write-Host "      (Gratis, resmi Microsoft, tanpa login & tanpa verifikasi HP)" -ForegroundColor Gray

    $installerPath = "$env:TEMP\vs_BuildTools.exe"
    if (Get-Command curl.exe -ErrorAction SilentlyContinue) {
        & curl.exe -L --progress-bar "https://aka.ms/vs/17/release/vs_BuildTools.exe" -o $installerPath
    } else {
        Invoke-WebRequest -Uri "https://aka.ms/vs/17/release/vs_BuildTools.exe" -OutFile $installerPath
    }

    if (-not (Test-Path $installerPath)) {
        Write-Host "[ERROR] Gagal mengunduh vs_BuildTools.exe. Periksa koneksi internet Anda." -ForegroundColor Red
        exit 1
    }

    Write-Host ""
    Write-Host "[2/4] Memasang MSVC C++ Compiler, Windows SDK, dan CMake..." -ForegroundColor Cyan
    Write-Host "      Mohon tunggu sampai proses instalasi selesai (sekitar 5-15 menit)..." -ForegroundColor Gray

    $proc = Start-Process -PassThru -Wait -FilePath $installerPath -ArgumentList `
        "--add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended --passive --norestart"

    if ($proc.ExitCode -ne 0 -and $proc.ExitCode -ne 3010) {
        Write-Host "[ERROR] Instalasi VS Build Tools keluar dengan kode: $($proc.ExitCode)" -ForegroundColor Red
        exit 1
    }
} else {
    Write-Host "[1/4] Visual Studio C++ Toolchain sudah terpasang: $vsInstall" -ForegroundColor Green
}

# 3. Temukan atau unduh CMake
$cmakeExe = Find-CMakeExe
if (-not $cmakeExe) {
    Write-Host "[2/4] Mengunduh CMake portable..." -ForegroundColor Cyan
    $cmakeZip = "$env:TEMP\cmake-portable.zip"
    $cmakeDir = "$env:TEMP\aurelia-cmake"
    Invoke-WebRequest -Uri "https://github.com/Kitware/CMake/releases/download/v3.31.5/cmake-3.31.5-windows-x86_64.zip" -OutFile $cmakeZip
    Expand-Archive -Path $cmakeZip -DestinationPath $cmakeDir -Force
    $cmakeExe = Find-CMakeExe
}

if (-not $cmakeExe) {
    Write-Host "[ERROR] CMake tidak ditemukan setelah instalasi." -ForegroundColor Red
    exit 1
}
Write-Host "[2/4] Menggunakan CMake: $cmakeExe" -ForegroundColor Green

# 4. Configure & Build Release
Write-Host ""
Write-Host "[3/4] Mengunduh JUCE 8.0.4 & mengonfigurasi proyek..." -ForegroundColor Cyan
& $cmakeExe -S $PSScriptRoot -B "$PSScriptRoot\build" -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] CMake configure gagal." -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "[4/4] Mem-build AureliaVocal (Release: VST3 & Standalone)..." -ForegroundColor Cyan
& $cmakeExe --build "$PSScriptRoot\build" --config Release --parallel
if ($LASTEXITCODE -ne 0) {
    Write-Host "[ERROR] Build Release gagal." -ForegroundColor Red
    exit 1
}

# 5. Pasang VST3 ke C:\Program Files\Common Files\VST3 dan siapkan folder Release_Ready
$vst3Source = "$PSScriptRoot\build\AureliaVocal_artefacts\Release\VST3\AureliaVocal.vst3"
$exeSource  = "$PSScriptRoot\build\AureliaVocal_artefacts\Release\Standalone\AureliaVocal.exe"

$vst3DestDir = "C:\Program Files\Common Files\VST3"
if (-not (Test-Path $vst3DestDir)) {
    New-Item -ItemType Directory -Force -Path $vst3DestDir | Out-Null
}

if (Test-Path $vst3Source) {
    Copy-Item -Recurse -Force $vst3Source "$vst3DestDir\AureliaVocal.vst3"
} else {
    Write-Host "[ERROR] File VST3 tidak ditemukan: $vst3Source" -ForegroundColor Red
    exit 1
}

$readyDir = "$PSScriptRoot\Release_Ready"
New-Item -ItemType Directory -Force -Path $readyDir | Out-Null
Copy-Item -Recurse -Force $vst3Source "$readyDir\AureliaVocal.vst3"
if (Test-Path $exeSource) {
    Copy-Item -Force $exeSource "$readyDir\AureliaVocal.exe"
}

Write-Host ""
Write-Host "============================================================" -ForegroundColor Green
Write-Host "  SELESAI! AURELIA VOCAL SIAP DIGUNAKAN" -ForegroundColor Green
Write-Host "============================================================" -ForegroundColor Green
Write-Host "1. VST3 sudah otomatis dipasang ke: $vst3DestDir\AureliaVocal.vst3"
Write-Host "   -> Buka Audacity lalu klik Rescan di menu Effect / Plugin Manager."
Write-Host "2. Aplikasi Standalone (.exe) siap pakai ada di:"
Write-Host "   -> $readyDir\AureliaVocal.exe"
Write-Host ""

Start-Process explorer.exe $readyDir
