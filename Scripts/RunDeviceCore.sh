#!/system/bin/sh

# Run from the extracted artifact, using the same two filters as CTest.
cd "$(dirname "$0")" || exit 1
export TMPDIR="$PWD/tmp"
mkdir -p "$TMPDIR" || exit 1

{
    date -u
    cat BuildInfo.txt
    printf '\nDevice: '
    getprop ro.product.model
    printf 'Android: '
    getprop ro.build.version.release
    printf 'ABI: '
    getprop ro.product.cpu.abi

    printf '\n=== LSGCoreTests (CTest filter) ===\n'
    ./LSGCoreTests --gtest_color=no '--gtest_filter=-ObjectModelStressTests.*' --gtest_output=xml:core-tests.xml
    CoreResult=$?

    printf '\n=== LSGObjectModelStress (CTest filter) ===\n'
    ./LSGCoreTests --gtest_color=no '--gtest_filter=ObjectModelStressTests.*' --gtest_output=xml:core-stress.xml
    StressResult=$?

    printf '\n=== LSGCoreBench (full Release benchmark) ===\n'
    ./LSGCoreBench --out=benchmark-log-android-arm64.md
    BenchResult=$?

    printf '\nExit codes: core=%s stress=%s benchmark=%s\n' "$CoreResult" "$StressResult" "$BenchResult"
    if [ "$CoreResult" -eq 0 ] && [ "$StressResult" -eq 0 ] && [ "$BenchResult" -eq 0 ]; then
        printf 'RESULT: PASS\n'
        Result=0
    else
        printf 'RESULT: FAIL\n'
        Result=1
    fi
} > core.txt 2>&1
ReportResult=$?

if [ "$ReportResult" -ne 0 ]; then
    exit "$ReportResult"
fi
printf 'Saved %s/core.txt (exit %s)\n' "$PWD" "$Result"
exit "$Result"
