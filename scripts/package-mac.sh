#!/bin/bash
# AD-6 の Mac の配布物（zip）を作る（Windows は scripts/package.ps1）。
#   dist/AD-6-<版>-mac.zip   展開すると「AD-6 <版>」のフォルダーが 1 つできる
# 使い方: scripts/package-mac.sh （先に build に Release でビルドしておく。Python 3 と pandoc が要る）
# Apple への登録はしていないので、署名は仮のもの（ad hoc）。使う人は README.txt の手順で、Mac の制限を外す
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -nE 's/^project\( *Diapason +VERSION +([0-9.]+).*/\1/p' CMakeLists.txt)
[ -n "$version" ] || { echo "Diapason VERSION not found in CMakeLists.txt"; exit 1; }
built=build/Diapason_artefacts/Release
stage="dist/AD-6 $version"
zip="dist/AD-6-$version-mac.zip"
rm -rf "$stage" "$zip"
mkdir -p "$stage"

for b in VST3/AD-6.vst3 AU/AD-6.component Standalone/AD-6.app; do
    ditto "$built/$b" "$stage/${b##*/}"
    codesign --force --deep --sign - "$stage/${b##*/}"
    codesign --verify --deep --strict "$stage/${b##*/}"
done

python3 -X utf8 tools/build_manual.py build/manual
cp build/manual/"AD-6 Manual ("*").html" "$stage/"
# 文書は UTF-8（BOM 付き。テキストエディットで文字化けしない）、改行は LF
python3 -X utf8 tools/build_third_party.py mac build/THIRD-PARTY.txt
{ printf '\xef\xbb\xbf'; cat build/THIRD-PARTY.txt; } >"$stage/THIRD-PARTY.txt"
tr -d '\r' <LICENSE >"$stage/LICENSE.txt"
{ printf '\xef\xbb\xbf'; tr -d '\r' <Packaging/README-mac.txt | sed "s/@VERSION@/$version/g"; } >"$stage/README.txt"

ditto -c -k --keepParent "$stage" "$zip"
(cd "$stage" && find . -maxdepth 1 -mindepth 1 | sort)
echo "Created $zip"
shasum -a 256 "$zip"
