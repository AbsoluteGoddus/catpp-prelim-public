#!/usr/bin/env bash
# Builds catpp v0 and the test runner using Catpp only.
# Uses build/catpp.exe as the cached compiler when the source changed.
# --full rebuilds Catpp by Catpp from the store binary.
# Run from the repository root: ./build.sh [--full]
set -e
cd "$(dirname "$0")"

STORE="${CATPP_BINARIES:-.}"
SRC_DIRS=(code include)
TESTER_SRC=tests/tester.xpp

FULL=0
TRACE_FLAGS=()
for arg in "$@"; do
    case "$arg" in
        --full) FULL=1 ;;
        --progress|--progress=json|--profile|--profile=json) TRACE_FLAGS+=("$arg") ;;
        *) echo "build.sh: unknown option: $arg" >&2; exit 2 ;;
    esac
done

if [ ! -d build ]; then mkdir -p build; fi

# Milliseconds from bash's builtin microsecond clock (no process spawn).
now_ms() {
    if [ -n "${EPOCHREALTIME-}" ]; then
        local t="${EPOCHREALTIME/./}"
        printf '%s\n' "$((10#${t:0:${#t}-3}))"
    else
        date +%s%3N
    fi
}
T0="$(now_ms)"
CATPP_MS=0
GCC_MS=0
LINK_MS=0

# Lists the sources in sorted order. One find process, no bash globs.
# Lists the sources. One find process, no bash globs.
list_sources() {
    find code include -type f \( -name '*.xpp' -o -name '*.h' \) -print
}

ensure_store_binary() {
    if [ ! -f "$STORE/catpp.exe" ]; then
        echo "build.sh: missing Catpp store binary: $STORE/catpp.exe" >&2
        echo "build.sh: set CATPP_BINARIES to the folder with catpp.exe" >&2
        exit 2
    fi
}

supports_new_cli() {
    "$1" help 2>/dev/null | grep -q "^commands:" ;
}

NEED_CATPP=0
NEED_TESTER=0
if [ "$FULL" = "1" ]; then
    if [ -f build/catpp.exe ] && supports_new_cli build/catpp.exe; then
        echo "build.sh: rebuilding Catpp by Catpp from build/catpp.exe"
    else
        ensure_store_binary
        cp "$STORE/catpp.exe" build/catpp.exe
        if ! supports_new_cli build/catpp.exe; then
            echo "build.sh: stored bootstrap binary predates this CLI; bootstrap once from it" >&2
            exit 2
        fi
        echo "build.sh: rebuilding Catpp by Catpp from $STORE/catpp.exe"
    fi
    NEED_CATPP=1
    NEED_TESTER=1
elif [ ! -f build/catpp.exe ]; then
    ensure_store_binary
    cp "$STORE/catpp.exe" build/catpp.exe
    if ! supports_new_cli build/catpp.exe; then
        echo "build.sh: stored bootstrap binary predates this CLI; bootstrap once from it" >&2
        exit 2
    fi
    echo "build.sh: bootstrapped build/catpp.exe from $STORE/catpp.exe"
    NEED_CATPP=1
    NEED_TESTER=1
else
    STAMP=build/catpp.stamp
    CUR_LIST="$(list_sources)"
    NEWER=""
    if [ -f "$STAMP" ]; then
        NEWER="$(find code include -type f -newer "$STAMP" -print -quit)"
    fi
    if [ ! -f "$STAMP" ] || [ ! -f build/src.list ] || [ ! -f build/tester.list ]; then
        NEED_CATPP=1
    else
        if [ "$CUR_LIST" != "$(<build/src.list)" ] || [ -n "$NEWER" ]; then
            NEED_CATPP=1
        fi
        if [ "$CUR_LIST" != "$(<build/tester.list)" ] || [ -n "$NEWER" ] || [ "$TESTER_SRC" -nt "$STAMP" ]; then
            NEED_TESTER=1
        fi
    fi
fi

if [ "$NEED_CATPP" = "0" ] && [ "$NEED_TESTER" = "0" ]; then
    echo "build.sh: source unchanged, keeping build/catpp.exe and build/tester.exe"
    exit 0
fi

# Runs the default split build (per-module objects + cached link) and adds the
# compiler's measured catpp/gcc/link times to the totals.
run_split_build() {
    local tool="$1"
    local src="$2"
    local exe="$3"
    local extra="${4:-}"
    local ef="build/.catpp_build.err"
    local rc line cms gms lms
    local trace="${TRACE_FLAGS[*]}"
    if [ "${5:-}" = "notrace" ]; then trace=""; fi
    set +e
    if [ -n "$extra" ]; then
        CATPP_CC_LEVEL="${CATPP_CC_LEVEL_OPT:--Og}" CATPP_BUILD_TIMING=1 "$tool" build --release $trace -o "$exe" "$src" 2>"$ef"
    else
        CATPP_BUILD_TIMING=1 "$tool" build $trace -o "$exe" "$src" 2>"$ef"
    fi
    rc=$?
    set -e
    if [ "$rc" -ne 0 ]; then
        cat "$ef" >&2
        exit "$rc"
    fi
    if [ ${#TRACE_FLAGS[@]} -gt 0 ]; then cat "$ef" >&2; fi
    line=""
    while IFS= read -r l; do
        case "$l" in catpp_timing_ms:*) line="$l" ;; esac
    done < "$ef"
    if [ -n "$line" ]; then
        rest="${line#*catpp=}"
        cms="${rest%% *}"
        rest="${line#* gcc=}"
        gms="${rest%% *}"
        rest="${line#* link=}"
        lms="${rest%% *}"
        CATPP_MS=$((CATPP_MS + ${cms:-0}))
        GCC_MS=$((GCC_MS + ${gms:-0}))
        LINK_MS=$((LINK_MS + ${lms:-0}))
    fi
    rm -f "$ef"
}

if [ "$NEED_CATPP" = "1" ]; then
    cp -f build/catpp.exe build/catpp_tool.exe
    run_split_build ./build/catpp_tool.exe code/v0/main.xpp build/catpp.exe --release notrace
    rm -f build/catpp_tool.exe
    case "$(uname -s)" in
        MINGW*|MSYS*|CYGWIN*)
            # The freshly built compiler embeds the Windows stack-size link
            # flag; relink once with it so normal builds keep enough stack.
            cp -f build/catpp.exe build/catpp_tool.exe
            run_split_build ./build/catpp_tool.exe code/v0/main.xpp build/catpp.exe --release
            rm -f build/catpp_tool.exe
            ;;
    esac
    NEED_TESTER=1
fi

if [ "$NEED_TESTER" = "1" ]; then
    run_split_build ./build/catpp.exe tests/tester.xpp build/tester.exe
fi

touch build/catpp.stamp
list_sources > build/src.list
cp build/src.list build/tester.list
TOTAL_MS=$(( $(now_ms) - T0 ))
echo "built build/catpp.exe and build/tester.exe"
echo "timing_ms: catpp=${CATPP_MS} gcc=${GCC_MS} link=${LINK_MS} total=${TOTAL_MS}"
