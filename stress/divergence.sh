#!/usr/bin/env bash
# Compare interpreted and AetherC output byte-for-byte for arithmetic and literal cases.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2

CATPP="./build/catpp.exe"
if [ ! -x "$CATPP" ]; then
    echo "divergence: build/catpp.exe is missing; run bash build.sh first" >&2
    exit 2
fi

TMPROOT="$ROOT/build/.divergence_tmp"
rm -rf "$TMPROOT"
mkdir -p "$TMPROOT"

total=0
diverge=0

for CASE in stress/cases/*; do
    [ -d "$CASE" ] || continue
    name="$(basename "$CASE")"
    case "$name" in
        arith_*|arith2_*|lit2_*|ct_bare_literal*|parse_unicode_string|w3_*|w4_safe_lib_*|w4_trait_contract_pass_*|w4_var_conv_*|w4_trait_ct_emit_*|w4_long_ident_*|w4_deep_namespace_*|w4_thread_handle_*|w4_file_handle_*|w7_*|w8_*|w9_*|w10_*|w11_*|w12_*|w13_*|w14_*|w15_*|w16_*|w17_*|w18_*|w21_*) ;;
        *) continue ;;
    esac
    case "$name" in
        w7_prove_*|w8_prove_*|w8_sbx_*|w9_prove_*|w9_sbx_*|w9_pct_star_err_*|w10_sbx_*|w11_sbx_*|w11_prove_*|w11_loop_max_fail_*|w12_generic_op_err_*|w15_sbx_*|w15_host_*|w16_sbx_*|w16_apex_signed_*|w17_ct_global_bad_*|w17_ct_local_bad_*|w17_err_fail_*|w17_err_end_fail_*|w17_clink_*|w18_err_unproved_fail_*|w18_err_unknown_pass_*|w18_err_unknown_fail_*|w18_diag_promote_*|w18_diag_error_keep_*|w18_diag_safe_reason_*|w18_diag_promote_wins_*) continue ;;
    esac
    src="$CASE/$name.xpp"
    [ -f "$src" ] || continue
    total=$((total + 1))
    mkdir -p "$TMPROOT/$name"
    timeout 30 "$CATPP" "$src" --interp >"$TMPROOT/$name/i.out" 2>"$TMPROOT/$name/i.err"
    irc=$?
    rm -f "$CASE/$name.c" "$CASE/$name.exe"
    timeout 30 "$CATPP" "$src" -g AetherC --run >"$TMPROOT/$name/c.out" 2>"$TMPROOT/$name/c.err"
    crc=$?
    rm -f "$CASE/$name.c" "$CASE/$name.exe"
    tr -d '\r' <"$TMPROOT/$name/i.out" >"$TMPROOT/$name/i.out.n"
    tr -d '\r' <"$TMPROOT/$name/i.err" >"$TMPROOT/$name/i.err.n"
    tr -d '\r' <"$TMPROOT/$name/c.out" >"$TMPROOT/$name/c.out.n"
    tr -d '\r' <"$TMPROOT/$name/c.err" >"$TMPROOT/$name/c.err.n"
    same=1
    [ "$irc" = "$crc" ] || same=0
    cmp -s "$TMPROOT/$name/i.out.n" "$TMPROOT/$name/c.out.n" || same=0
    cmp -s "$TMPROOT/$name/i.err.n" "$TMPROOT/$name/c.err.n" || same=0
    if [ "$same" = "1" ]; then
        echo "SAME      $name"
    else
        echo "DIVERGE   $name (interp exit=$irc, codegen exit=$crc)"
        diverge=$((diverge + 1))
    fi
done

echo "divergence: total=$total diverge=$diverge"
[ "$diverge" -eq 0 ]
