# リリースの準備ができているかを確かめる（版の番号と、文書がそろっているか）。足りなければ止まる。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\check-release.ps1
# 最後の行に版の番号（1.1.1 など）を出す
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $root
function Read-Text([string]$path) { [IO.File]::ReadAllText((Join-Path $root $path)) }

if ((Read-Text "CMakeLists.txt") -notmatch 'project\(\s*Diapason\s+VERSION\s+([0-9.]+)') { throw "Diapason VERSION not found in CMakeLists.txt" }
$version = $Matches[1]
$problems = @()

$notes = "docs\release-notes\$version.md"
if (-not (Test-Path $notes)) { $problems += "$notes does not exist" }
elseif (-not (Read-Text $notes).Trim()) { $problems += "$notes is empty" }

foreach ($manual in "docs\manual\manual.ja.md", "docs\manual\manual.en.md") {
    if ((Read-Text $manual) -notmatch "(?m)^- $([regex]::Escape($version)):") { $problems += "$manual has no line for $version in the version history" }
}

# 公開した版の番号は使い回さない（タグは、下書きを公開したときに付く）
$tag = & git ls-remote --tags origin "refs/tags/v$version"
if ($LASTEXITCODE) { throw "Could not read the tags on GitHub" }
if ($tag) { $problems += "v$version is already released. Raise the version in CMakeLists.txt" }

if ($problems) { throw ("Not ready to release ${version}:`n  " + ($problems -join "`n  ")) }
Write-Host "Ready to release AD-6 $version"
$version
