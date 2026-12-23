# AD-6（開発の名前は Diapason）の配布物（インストーラーと zip）を作る。
# Release でビルドし、マニュアルの HTML を作り、dist\AD-6 <版>\ に集めて、次の 2 つにまとめる。
#   dist\AD-6-<版>-win64-setup.exe   インストーラー（Packaging\AD-6.iss）
#   dist\AD-6-<版>-win64.zip         手で入れる人向け
# 版は CMakeLists.txt の project(Diapason VERSION ...) から取る。
# 使い方: powershell -ExecutionPolicy Bypass -File scripts\package.ps1
# 必要なもの: build フォルダー（CMake で構成済み）、Visual Studio の CMake、Python、pandoc、
#             Inno Setup 6（winget install JRSoftware.InnoSetup）
$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
Set-Location $root

# 版
$cmakeLists = [IO.File]::ReadAllText((Join-Path $root "CMakeLists.txt"))
if ($cmakeLists -notmatch 'project\(\s*Diapason\s+VERSION\s+([0-9.]+)') { throw "Diapason VERSION not found in CMakeLists.txt" }
$version = $Matches[1]
Write-Host "AD-6 $version"

# 作業中の変更があれば知らせる（配布物とリポジトリの中身がずれないように）
$dirty = & git status --porcelain --untracked-files=no
if ($dirty) {
    Write-Warning "There are uncommitted changes. The package may not match the repository:"
    $dirty | ForEach-Object { Write-Warning "  $_" }
}

# CMake（PATH になければ Visual Studio に付属のもの）
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $cmake = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $cmake) { throw "cmake.exe not found" }
if (-not (Test-Path "build\CMakeCache.txt")) { throw "build folder is not configured (run CMake first)" }

if (-not (Get-Command pandoc -ErrorAction SilentlyContinue)) { throw "pandoc not found" }  # ビルドのあとで止まらないように
$iscc = @("$env:LOCALAPPDATA\Programs", ${env:ProgramFiles(x86)}, $env:ProgramFiles) |
    ForEach-Object { Join-Path $_ "Inno Setup 6\ISCC.exe" } | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 not found: winget install JRSoftware.InnoSetup" }

# ビルド
& $cmake --build build --config Release --target Diapason_VST3 Diapason_Standalone
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$vst3 = "build\Diapason_artefacts\Release\VST3\AD-6.vst3"
$exe = "build\Diapason_artefacts\Release\Standalone\AD-6.exe"

# Visual C++ のランタイムが要る作りになっていないか（入っていない PC で動かないため。CMakeLists.txt の CMAKE_MSVC_RUNTIME_LIBRARY）
foreach ($binary in $exe, "$vst3\Contents\x86_64-win\AD-6.vst3") {
    $bytes = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes((Join-Path $root $binary)))
    if ($bytes -match '(?i)(MSVCP|VCRUNTIME)140[_0-9a-z]*\.dll') { throw "$binary needs $($Matches[0]) (the C++ runtime must be built in)" }
}

# マニュアル（日本語と英語の HTML）
& python -X utf8 tools\build_manual.py build\manual
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$juce = "external\JUCE\modules"
$docs = "Packaging"

# 集める
$stage = "dist\AD-6 $version"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory $stage | Out-Null
$stageFull = (Resolve-Path $stage).Path
# VST3 は会社の名前のフォルダーに入れる（VST3 の置き場所に、このフォルダーごとコピーしてもらう）。
# 英字以外の文字（É）を含むフォルダー名をうまく扱えない DAW や道具があるので、E にする
$vendorDir = Join-Path $stageFull "VST3\Etudes ouvertes"
New-Item -ItemType Directory $vendorDir | Out-Null
Copy-Item $vst3 $vendorDir -Recurse
$standaloneDir = Join-Path $stageFull "Standalone"
New-Item -ItemType Directory $standaloneDir | Out-Null
Copy-Item $exe $standaloneDir
Get-ChildItem "build\manual\AD-6 Manual (*).html" | ForEach-Object { Copy-Item $_.FullName $stageFull }

# 文書は UTF-8（BOM 付き。古いメモ帳でも文字化けしない）、改行は CRLF
$utf8Bom = New-Object System.Text.UTF8Encoding $true
function Write-Doc([string]$name, [string]$text) {
    $text = ($text -replace "`r`n", "`n") -replace "`n", "`r`n"
    [IO.File]::WriteAllText((Join-Path $stageFull $name), $text, $utf8Bom)
}
function Read-Text([string]$path) { [IO.File]::ReadAllText((Resolve-Path $path)) }

Write-Doc "README.txt" ((Read-Text "$docs\README.txt").Replace("@VERSION@", $version))
Write-Doc "LICENSE.txt" (Read-Text "LICENSE")

# 部品のライセンス: 一覧のあとに、各部品のライセンスの全文を並べる（JUCE のソースに入っているものをそのまま使う）
$licences = [ordered]@{
    "zlib"                                   = "$juce\juce_core\zip\zlib\LICENSE"
    "HarfBuzz"                               = "$juce\juce_graphics\fonts\harfbuzz\COPYING"
    "SheenBidi"                              = "$juce\juce_graphics\unicode\sheenbidi\LICENSE"
    "LunaSVG"                                = "$juce\juce_graphics\drawables\lunasvg\LICENSE"
    "PlutoVG"                                = "$juce\juce_graphics\drawables\lunasvg\plutovg\LICENSE"
    "libpng"                                 = "$juce\juce_graphics\image_formats\pnglib\LICENSE"
    "Independent JPEG Group's JPEG software" = "$juce\juce_graphics\image_formats\jpglib\README"
    "VST3 SDK"                               = "$juce\juce_audio_processors_headless\format_types\VST3_SDK\LICENSE.txt"
}
$thirdParty = (Read-Text "$docs\THIRD-PARTY-header.txt").Replace("@VERSION@", $version)
foreach ($name in $licences.Keys) {
    $line = "=" * 78
    $thirdParty += "`n`n$line`n$name`n$line`n`n" + (Read-Text $licences[$name]).Trim()
}
Write-Doc "THIRD-PARTY.txt" ($thirdParty + "`n")

# インストーラー
& $iscc /Qp "/DAppVersion=$version" "/DStage=$stageFull" "/O$root\dist" "Packaging\AD-6.iss"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$setup = "dist\AD-6-$version-win64-setup.exe"

# zip。展開すると「AD-6 <版>」のフォルダーが 1 つできるようにする。
# Windows PowerShell 5.1 の Compress-Archive は区切りを \ で書く（zip の決まりは /）ので、.NET で 1 ファイルずつ入れる。
# 名前は UTF-8 で書く（マニュアルの名前の「日本語」が化けないように）
$zip = "dist\AD-6-$version-win64.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::Open((Join-Path $root $zip), [IO.Compression.ZipArchiveMode]::Create, [Text.Encoding]::UTF8)
try {
    Get-ChildItem $stageFull -Recurse -File | ForEach-Object {
        $entry = "AD-6 $version/" + $_.FullName.Substring($stageFull.Length + 1).Replace("\", "/")
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $_.FullName, $entry, [IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
}
finally { $archive.Dispose() }
Get-ChildItem $stageFull -Recurse -File | ForEach-Object { "  " + $_.FullName.Substring($stageFull.Length + 1) + "  (" + $_.Length + " bytes)" }
foreach ($file in $setup, $zip) {
    Write-Host "Created $file ($([math]::Round((Get-Item $file).Length / 1MB, 1)) MB)"
    Write-Host "  SHA-256 $((Get-FileHash $file -Algorithm SHA256).Hash.ToLower())"
}
