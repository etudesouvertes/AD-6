# pluginval（Tracktion のプラグイン自動検査ツール）で、ビルドした Diapason の VST3 を検査する。
# 初回は pluginval を GitHub から取ってきて build\tools\pluginval に置く（リポジトリには入れない）。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\validate.ps1 [-Config debug|release] [-Strictness 1〜10]
param(
    [ValidateSet("debug", "release")]
    [string]$Config = "release",
    [ValidateRange(1, 10)]
    [int]$Strictness = 5
)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$toolDir = Join-Path $root "build\tools\pluginval"
$pluginval = Join-Path $toolDir "pluginval.exe"
if (-not (Test-Path $pluginval)) {
    New-Item -ItemType Directory -Force -Path $toolDir | Out-Null
    $zip = Join-Path $toolDir "pluginval_Windows.zip"
    Invoke-WebRequest -Uri "https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_Windows.zip" -OutFile $zip
    Expand-Archive -Path $zip -DestinationPath $toolDir -Force
    Remove-Item $zip
}

$configDir = if ($Config -eq "release") { "Release" } else { "Debug" }
$plugin = Join-Path $root "build\Diapason_artefacts\$configDir\VST3\Diapason.vst3"
if (-not (Test-Path $plugin)) { throw "Diapason.vst3 not found. Build the $configDir configuration first." }
$logDir = Join-Path $toolDir "logs"
New-Item -ItemType Directory -Force -Path $logDir | Out-Null

# pluginval は画面を持つアプリとして作られているので、そのまま起動すると PowerShell は終わりを待たず、出力も捨ててしまう。
# 出力をパイプで受け取ると、終わるまで待って表示する。結果は logs にも残す
& $pluginval --strictness-level $Strictness --output-dir $logDir --validate $plugin 2>&1 | ForEach-Object { "$_" }
$code = $LASTEXITCODE
Write-Host ""
Write-Host ("Diapason.vst3 (strictness {0}): {1}" -f $Strictness, $(if ($code -eq 0) { "passed" } else { "FAILED" }))
exit $code
