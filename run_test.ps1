# run_test.ps1
# Automatiza: compilar, subir y ejecutar test_yadra en dispositivo Android
# Versión optimizada con logging, validación y recuperación de errores

param(
    [string]$ModelFile = "bmm_model.yet",
    [switch]$SkipBuild,
    [switch]$Verbose,
    [switch]$CleanFirst,
    [int]$Jobs = 14
)

# ============================================================================
# CONFIGURACIÓN
# ============================================================================
$ErrorActionPreference = "Stop"
$ProjectRoot = $PSScriptRoot
$BuildDir = "$ProjectRoot\cmake-build-debug-android-ndk"
$YetFile = "$ProjectRoot\model\$ModelFile"
$BinaryName = "test_yadra"
$BinaryPath = "$BuildDir\$BinaryName"
$DeviceDir = "/data/local/tmp/yadra"
$CMakeExe = "C:\Users\angel\AppData\Local\Programs\CLion\bin\cmake\win\x64\bin\cmake.exe"
$LogFile = "$ProjectRoot\test_log.txt"

# ============================================================================
# FUNCIONES AUXILIARES
# ============================================================================

function Write-Log {
    param([string]$Message, [string]$Level = "INFO")
    $timestamp = Get-Date -Format "yyyy-MM-dd HH:mm:ss"
    $colors = @{
        "INFO" = "Cyan"
        "SUCCESS" = "Green"
        "WARNING" = "Yellow"
        "ERROR" = "Red"
    }
    Write-Host "[$timestamp] [$Level] $Message" -ForegroundColor $colors[$Level]
    Add-Content -Path $LogFile -Value "[$timestamp] [$Level] $Message"
}

function Test-Command {
    param([string]$Command)
    return (Get-Command $Command -ErrorAction SilentlyContinue) -ne $null
}

function Get-DeviceInfo {
    try {
        $device = adb get-serialno 2>$null
        $model = adb shell getprop ro.product.model 2>$null
        $soc = adb shell getprop ro.hardware 2>$null
        return @{
            "Serial" = $device.Trim()
            "Model" = $model.Trim()
            "SoC" = $soc.Trim()
        }
    } catch {
        return $null
    }
}

function Get-FileSize {
    param([string]$Path)
    if (Test-Path $Path) {
        $size = (Get-Item $Path).Length
        if ($size -lt 1KB) { return "$size B" }
        elseif ($size -lt 1MB) { return "{0:N2} KB" -f ($size / 1KB) }
        else { return "{0:N2} MB" -f ($size / 1MB) }
    }
    return "N/A"
}

function Measure-ExecutionTime {
    param([scriptblock]$Block, [string]$Description)
    Write-Log "Starting: $Description" "INFO"
    $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()
    try {
        & $Block
        $stopwatch.Stop()
        Write-Log "Completed: $Description (${stopwatch.ElapsedMilliseconds}ms)" "SUCCESS"
        return $true
    } catch {
        $stopwatch.Stop()
        Write-Log "Failed: $Description - $($_.Exception.Message)" "ERROR"
        return $false
    }
}

# ============================================================================
# VALIDACIONES INICIALES
# ============================================================================

Write-Log "=== YadraMTK Test Runner ===" "INFO"
Write-Log "Project Root: $ProjectRoot" "INFO"

# 1. Verificar ADB
if (-not (Test-Command "adb")) {
    Write-Log "ADB not found. Install Android SDK Platform-Tools." "ERROR"
    Write-Log "Download from: https://developer.android.com/tools/releases/platform-tools" "WARNING"
    exit 1
}

# 2. Verificar dispositivo conectado
$deviceInfo = Get-DeviceInfo
if (-not $deviceInfo) {
    Write-Log "No Android device detected. Check USB connection and enable USB debugging." "ERROR"
    Write-Log "Run 'adb devices' to verify." "WARNING"
    exit 1
}

Write-Log "Device detected: $($deviceInfo.Model) ($($deviceInfo.SoC))" "SUCCESS"

# 3. Verificar modelo .yet
if (-not (Test-Path $YetFile)) {
    Write-Log "$YetFile not found!" "ERROR"
    Write-Log "Run 'python model\pth_to_yet.py' first." "WARNING"

    # Listar modelos disponibles
    $availableModels = Get-ChildItem "$ProjectRoot\model\*.yet" -ErrorAction SilentlyContinue
    if ($availableModels) {
        Write-Log "Available models:" "INFO"
        foreach ($model in $availableModels) {
            Write-Log "  - $($model.Name) ($(Get-FileSize $model.FullName))" "INFO"
        }
    }
    exit 1
}

$modelSize = Get-FileSize $YetFile
Write-Log "Model file: $ModelFile ($modelSize)" "SUCCESS"

# 4. Verificar CMake
if (-not (Test-Path $CMakeExe)) {
    Write-Log "CMake not found at: $CMakeExe" "ERROR"
    exit 1
}

# ============================================================================
# COMPILACIÓN
# ============================================================================

if ($CleanFirst) {
    Write-Log "Cleaning build directory..." "INFO"
    if (Test-Path $BuildDir) {
        Remove-Item -Path $BuildDir -Recurse -Force
    }

    # Regenerar configuración CMake
    Write-Log "Regenerating CMake configuration..." "INFO"
    $cmakeConfigArgs = @(
        "-S", $ProjectRoot,
        "-B", $BuildDir,
        "-DCMAKE_BUILD_TYPE=Debug"
    )

    & $CMakeExe $cmakeConfigArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Log "CMake configuration failed" "ERROR"
        exit 1
    }
    Write-Log "CMake configuration completed" "SUCCESS"
}

if (-not $SkipBuild) {
    $buildSuccess = Measure-ExecutionTime {
        if (-not (Test-Path $BuildDir)) {
            throw "Build directory not found. Run CMake configuration first."
        }

        $buildArgs = @("--build", $BuildDir, "--target", $BinaryName, "-j", $Jobs)
        if ($Verbose) {
            $buildArgs += "--verbose"
        }

        & $CMakeExe $buildArgs
        if ($LASTEXITCODE -ne 0) {
            throw "CMake build failed with exit code $LASTEXITCODE"
        }
    } "Build"

    if (-not $buildSuccess) { exit 1 }
} else {
    Write-Log "Skipping build (--SkipBuild flag)" "WARNING"
}

# 5. Verificar binario
if (-not (Test-Path $BinaryPath)) {
    Write-Log "$BinaryPath not found after build." "ERROR"
    exit 1
}

$binarySize = Get-FileSize $BinaryPath
Write-Log "Binary compiled: $binarySize" "SUCCESS"

# ============================================================================
# PREPARAR DISPOSITIVO
# ============================================================================

Write-Log "Preparing device..." "INFO"

# Crear directorio en dispositivo
$null = adb shell "mkdir -p $DeviceDir" 2>&1

# Verificar espacio disponible
$freeSpace = adb shell "df $DeviceDir | tail -1 | awk '{print `$4}'"
Write-Log "Device free space: $([math]::Round($freeSpace.Trim()/1024, 2)) MB" "INFO"

# ============================================================================
# TRANSFERIR ARCHIVOS
# ============================================================================

$transferSuccess = Measure-ExecutionTime {
    Write-Log "Pushing model file..." "INFO"
    adb push $YetFile "$DeviceDir/" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to push model file"
    }

    Write-Log "Pushing binary..." "INFO"
    adb push $BinaryPath "$DeviceDir/" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to push binary"
    }
} "File Transfer"

if (-not $transferSuccess) { exit 1 }

# ============================================================================
# EJECUTAR EN DISPOSITIVO
# ============================================================================

Write-Log "=== Executing on device ===" "INFO"
Write-Log "Command: ./$BinaryName $ModelFile" "INFO"

$deviceOutput = adb shell @"
cd $DeviceDir &&
chmod +x $BinaryName &&
./$BinaryName $ModelFile 2>&1
"@

# Mostrar salida del dispositivo
Write-Host "`n--- Device Output ---" -ForegroundColor Magenta
Write-Host $deviceOutput
Write-Host "--- End Output ---`n" -ForegroundColor Magenta

# Guardar en log
Add-Content -Path $LogFile -Value "`n--- Device Output ---`n$deviceOutput`n--- End Output ---"

# Análisis detallado de errores
$hasErrors = $false
$errorDetails = @()

if ($deviceOutput -match "ERROR") {
    $hasErrors = $true
    $errorLines = ($deviceOutput -split "`n" | Where-Object { $_ -match "ERROR" })
    foreach ($line in $errorLines) {
        $errorDetails += $line.Trim()
    }
}

if ($deviceOutput -match "Failed to") {
    $hasErrors = $true
    $failLines = ($deviceOutput -split "`n" | Where-Object { $_ -match "Failed to" })
    foreach ($line in $failLines) {
        $errorDetails += $line.Trim()
    }
}

if ($hasErrors) {
    Write-Log "Execution FAILED with errors:" "ERROR"
    foreach ($detail in $errorDetails) {
        Write-Log "  → $detail" "ERROR"
    }

    # Sugerencias según el tipo de error
    if ($deviceOutput -match "Failed to set value for operand") {
        Write-Host "`n💡 DEBUGGING SUGGESTIONS:" -ForegroundColor Yellow
        Write-Host "  1. Check tensor data types match in pth_to_yet.py" -ForegroundColor Cyan
        Write-Host "  2. Verify tensor sizes: expected vs actual" -ForegroundColor Cyan
        Write-Host "  3. Ensure constant tensors have data, inputs/outputs don't" -ForegroundColor Cyan
        Write-Host "  4. Run with debug build: cmake -DCMAKE_BUILD_TYPE=Debug" -ForegroundColor Cyan
    }

    exit 1
} else {
    Write-Log "Execution completed successfully" "SUCCESS"
}

# ============================================================================
# RECUPERAR RESULTADOS (si existen)
# ============================================================================

$resultsFile = "$DeviceDir/benchmark_results.json"
$localResults = "$ProjectRoot\benchmark_results.json"

$hasResults = adb shell "[ -f $resultsFile ] && echo 'exists'" 2>$null
if ($hasResults -match "exists") {
    Write-Log "Downloading benchmark results..." "INFO"
    adb pull "$resultsFile" "$localResults" | Out-Null
    if (Test-Path $localResults) {
        Write-Log "Results saved to: $localResults" "SUCCESS"

        # Mostrar resumen si es JSON válido
        try {
            $results = Get-Content $localResults | ConvertFrom-Json
            Write-Host "`n=== Benchmark Summary ===" -ForegroundColor Cyan
            Write-Host "Latency: $($results.avg_latency_ms) ms (avg)" -ForegroundColor Green
            Write-Host "Throughput: $($results.tflops) TFLOPS" -ForegroundColor Green
            Write-Host "Memory: $($results.peak_memory_mb) MB (peak)" -ForegroundColor Green
        } catch {
            Write-Log "Could not parse benchmark results" "WARNING"
        }
    }
}

Write-Log "=== Test completed ===" "SUCCESS"
Write-Log "Full log saved to: $LogFile" "INFO"