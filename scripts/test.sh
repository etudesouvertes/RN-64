#!/bin/bash
# Mac で RN-64 の検査（音源・プラグイン本体と画面・メモリの確保）を全部走らせる（Windows は scripts/test.ps1）。1 つでも失敗したら、終了コード 1 で終わる。
# 使い方: scripts/test.sh [CPU の種類: arm64 | x86_64]
# 結果は build/test-logs に残る。GitHub Actions では、失敗した行を実行の画面にも出す
cd "$(dirname "$0")/.." || exit 2
arch=${1:-$(uname -m)}
suites="Engine Plugin Realtime"
logs=build/test-logs/$arch
for s in $suites; do
    [ -x "build/RN64${s}Test" ] || { echo "RN64${s}Test not found. Build it first."; exit 2; }
    mkdir -p "$logs/$s"
    { arch -"$arch" "build/RN64${s}Test" "$PWD/$logs/$s" >"$logs/$s.txt" 2>"$logs/$s.err.txt"; echo $? >"$logs/$s.exit"; } &
done
wait
failed=""
for s in $suites; do
    ok=$(grep -cE '^OK( |$)| ok *$' "$logs/$s.txt"); ng=$(grep -cE '^NG( |$)| FAIL *$' "$logs/$s.txt"); code=$(cat "$logs/$s.exit")
    if [ "$code" = 0 ] && [ "$ok" -gt 0 ] && [ "$ng" = 0 ]; then
        echo "passed  $s  OK $ok"
    else
        failed="$failed $s"
        echo "FAILED  $s  OK $ok  NG $ng  exit $code"
        lines=$(grep -E -A4 '^NG( |$)| FAIL *$' "$logs/$s.txt" | head -40)
        [ -n "$lines" ] || lines=$(tail -n 15 "$logs/$s.txt" "$logs/$s.err.txt")
        echo "$lines"
        if [ -n "$GITHUB_ACTIONS" ]; then
            text="OK $ok  NG $ng  exit $code"$'\n'"$lines"; text=${text//'%'/%25}; text=${text//$'\n'/%0A}
            echo "::error title=$arch $s::$text"
        fi
    fi
done
speed=$(grep -h '^speed' "$logs/Engine.txt")
echo "$speed"
if [ -n "$GITHUB_ACTIONS" ]; then text=${speed//'%'/%25}; echo "::notice title=$arch speed::${text//$'\n'/%0A}"; fi
[ -z "$failed" ] || { echo "FAILED:$failed"; exit 1; }
echo "All tests passed ($arch)"
