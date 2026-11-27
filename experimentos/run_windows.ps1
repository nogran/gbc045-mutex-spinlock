# Roda todo o experimento no Windows nativo (sem WSL, sem Cygwin).
# Uso, num PowerShell aberto na raiz do repositório:
#   powershell -ExecutionPolicy Bypass -File experimentos\run_windows.ps1
# Para compilar com MSVC, abra antes o "x64 Native Tools Command Prompt for VS"
# e chame o powershell a partir dele (ou tenha o gcc do MinGW-w64 no PATH).
param(
    [int]$Reps = 30,
    [switch]$SemVarredura
)
$ErrorActionPreference = "Continue"
Set-Location (Join-Path $PSScriptRoot "..")

Write-Host "== compilando =="
Push-Location code
cmd /c build_windows.bat
$ok = $LASTEXITCODE
Pop-Location
if ($ok -ne 0) { Write-Error "falha na compilacao"; exit 1 }

New-Item -ItemType Directory -Force dados, testes | Out-Null

Write-Host "== testes de cada operacao =="
.\code\test_ops.exe | Tee-Object -FilePath testes\test_ops_windows.txt

Write-Host "== informacoes da maquina =="
$cpu = Get-CimInstance Win32_Processor | Select-Object -First 1
$os  = Get-CimInstance Win32_OperatingSystem
$info = @(
    "data: $(Get-Date -Format o)",
    "Caption: $($os.Caption)",
    "Version: $($os.Version) build $($os.BuildNumber)",
    "Name: $($cpu.Name)",
    "NumberOfCores: $($cpu.NumberOfCores)",
    "NumberOfLogicalProcessors: $($cpu.NumberOfLogicalProcessors)",
    "Plano de energia: $(powercfg /getactivescheme)"
)
$info | Out-File -Encoding utf8 dados\sistema_windows.txt
$info | ForEach-Object { Write-Host $_ }
Write-Host "Feche navegador e outros programas, deixe o notebook na tomada"
Write-Host "e use o plano de energia 'Alto desempenho' / 'Desempenho maximo'."

$ns = (.\code\bench_lock.exe --calibrate | Out-String).Trim()
"ns_por_iter: $ns" | Out-File -Append -Encoding utf8 dados\sistema_windows.txt
Write-Host "calibracao: $ns ns por iteracao"

Write-Host "== matriz do enunciado ($Reps repeticoes) =="
.\code\bench_lock.exe --matrix --reps $Reps --ns-per-iter $ns --out dados\windows_matriz.csv
if ($LASTEXITCODE -ne 0) { Write-Warning "bench_lock terminou com codigo $LASTEXITCODE" }

if (-not $SemVarredura) {
    Write-Host "== varredura de duracao da secao critica ($Reps repeticoes) =="
    .\code\bench_lock.exe --sweep --reps $Reps --ns-per-iter $ns --out dados\windows_varredura.csv
    if ($LASTEXITCODE -ne 0) { Write-Warning "bench_lock terminou com codigo $LASTEXITCODE" }
}

Write-Host "Pronto. Dados brutos em dados\. Copie dados\windows_* e testes\test_ops_windows.txt"
Write-Host "para o repositorio e rode: python experimentos\analisar.py"
