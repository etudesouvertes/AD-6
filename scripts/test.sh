#!/bin/bash
# Mac で DiapasonRender の検査を全部走らせる（Windows は scripts/test.ps1）。1 つでも失敗したら、終了コード 1 で終わる。
# 使い方: scripts/test.sh [CPU の種類: arm64 | x86_64]
# 結果は build/test-logs に残る。GitHub Actions では、失敗した行を実行の画面にも出す
cd "$(dirname "$0")/.." || exit 2   # 検査は、リポジトリの直下の Voices を読む
arch=${1:-$(uname -m)}
exe=build/DiapasonRender
[ -x "$exe" ] || { echo "$exe not found. Build it first."; exit 2; }
logs=build/test-logs/$arch
mkdir -p "$logs"
run() {
    local out="$logs/$1"
    mkdir -p "$out"
    if [ "$1" = realtime ] || [ "$1" = review ]; then arch -"$arch" "$exe" "--$1"; else arch -"$arch" "$exe" "--$1" "$PWD/$out"; fi >"$out.txt" 2>"$out.err.txt"
    echo $? >"$out.exit"
}
export -f run; export arch exe logs
suites="voice library arp realtime review mono digital unison steal lang-switch"
printf '%s\n' $suites | xargs -P "$(sysctl -n hw.ncpu)" -I{} bash -c 'run {}'
failed=""
for s in $suites; do
    ok=$(grep -cE '^ *OK( |$)' "$logs/$s.txt"); ng=$(grep -cE '^ *NG( |$)' "$logs/$s.txt"); code=$(cat "$logs/$s.exit")
    if [ "$code" = 0 ] && [ "$ok" -gt 0 ] && [ "$ng" = 0 ]; then
        echo "passed  $s  OK $ok"
    else
        failed="$failed $s"
        echo "FAILED  $s  OK $ok  NG $ng  exit $code"
        lines=$(grep -E -A4 '^ *NG( |$)' "$logs/$s.txt" | head -40)
        [ -n "$lines" ] || lines=$(tail -n 15 "$logs/$s.txt" "$logs/$s.err.txt")
        echo "$lines"
        if [ -n "$GITHUB_ACTIONS" ]; then
            text="OK $ok  NG $ng  exit $code"$'\n'"$lines"; text=${text//'%'/%25}; text=${text//$'\n'/%0A}
            echo "::error title=$arch $s::$text"
        fi
    fi
done
[ -z "$failed" ] || { echo "FAILED:$failed"; exit 1; }
echo "All tests passed ($arch)"
