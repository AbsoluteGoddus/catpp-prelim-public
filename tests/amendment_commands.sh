#!/usr/bin/env bash
# Tests for amendment-001 project files and libraries (app.xpp and lib.xpp):
# metadata, @deps, @entry, include resolution, roots/warnings/conflicts,
# app.xpp route rejection, and tasks in namespace tasks.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BASE_CATPP="${CATPP:-$ROOT/build/catpp.exe}"
if [ ! -x "$BASE_CATPP" ]; then
    echo "missing $BASE_CATPP; run bash build.sh first" >&2
    exit 2
fi

WORK="$(mktemp -d 2>/dev/null || mktemp -d -t catpp_amend)"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); printf 'PASS %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf 'FAIL %s: %s\n' "$1" "$2"; }
expect_rc() { if [ "$3" -eq "$2" ]; then ok "$1"; else bad "$1" "exit $3, expected $2"; fi; }
expect_contains() { if grep -Fq -- "$3" "$2"; then ok "$1"; else bad "$1" "missing '$3' in $2"; fi; }
expect_not_contains() { if grep -Fq -- "$3" "$2"; then bad "$1" "unexpected '$3' in $2"; else ok "$1"; fi; }

CATPP="$BASE_CATPP"

# ---------------------------------------------------------------- metadata and @entry
mkdir -p "$WORK/proj"
cd "$WORK/proj"
cat >lib.xpp <<'EOF'
@name: "proj";
@version: "0.1.0";
@xpp_std: 2026;
@deps: [];
@c_link: ["m"];
EOF
cat >app.xpp <<'EOF'
@name: "proj";
@version: "0.1.0";
@deps: [];
EOF
cat >main.xpp <<'EOF'
i32 main() { return 4; };
EOF
"$CATPP" run >/dev/null 2>meta.err; rc=$?
expect_rc "app.xpp metadata defaults @entry to main.xpp" 4 "$rc"

cat >start.xpp <<'EOF'
i32 main() { return 9; };
EOF
cat >app.xpp <<'EOF'
@name: "proj";
@version: "0.1.0";
@deps: [];
@entry: "start.xpp";
EOF
"$CATPP" run >/dev/null 2>entry.err; rc=$?
expect_rc "app.xpp @entry selects start.xpp" 9 "$rc"

cat >app.xpp <<'EOF'
@name: 123;
@version: "0.1.0";
@deps: [];
EOF
"$CATPP" check --format agent app.xpp >/dev/null 2>badmeta.err; rc=$?
[ "$rc" -ne 0 ] && ok "bad app.xpp metadata fails" || bad "bad app.xpp metadata fails" "exit 0"
expect_contains "bad metadata names @name" badmeta.err "bad \`@name\` metadata"

cat >app.xpp <<'EOF'
@deps: [];
EOF
"$CATPP" check --format agent app.xpp >/dev/null 2>missingmeta.err; rc=$?
[ "$rc" -ne 0 ] && ok "app.xpp metadata needs name and version" || bad "app.xpp metadata needs name and version" "exit 0"
expect_contains "missing metadata message" missingmeta.err "needs literal \`@name\` and \`@version\`"

cat >app.xpp <<'EOF'
@name: "proj";
@version: "0.1.0";
@deps: [{ "demo", "1.0.0", "https://example.invalid/demo.git", "abc" }];
@entry: "start.xpp";
EOF
"$CATPP" check app.xpp >/dev/null 2>goodmeta.err; rc=$?
expect_rc "app.xpp with @entry, @deps and @xpp_std accepted" 0 "$rc"

# lib.xpp missing version is bad metadata for a library include.
mkdir -p libs/demo/1.0.0/lib
cat >libs/demo/1.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
printf 'pub i32 answer() { return 0; };\n' >libs/demo/1.0.0/lib/demo.xpp
cat >lib.xpp <<'EOF'
@name: "proj";
@deps: [];
EOF
cat >main.xpp <<'EOF'
@static_include: ["@demo"];
i32 main() { return 0; };
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>badlibmeta.err; rc=$?
[ "$rc" -ne 0 ] && ok "bad lib.xpp metadata fails" || bad "bad lib.xpp metadata fails" "exit 0"
expect_contains "bad lib metadata message" badlibmeta.err "needs literal \`@name\` and \`@version\` metadata"

# ---------------------------------------------------------------- library include with @deps
mkdir -p "$WORK/libproj/libs/demo/1.0.0/lib"
cd "$WORK/libproj"
cat >lib.xpp <<'EOF'
@name: "libproj";
@version: "0.1.0";
@xpp_std: 2026;
@deps: [
    { "demo", "1.0.0", "https://example.invalid/demo.git", "abc123" },
];
EOF
cat >libs/demo/1.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
cat >libs/demo/1.0.0/lib/demo.xpp <<'EOF'
pub i32 answer() { return 7; };
EOF
cat >main.xpp <<'EOF'
@static_include: ["@demo"];
i32 main() { return demo::answer(); };
EOF
"$CATPP" run main.xpp >/dev/null 2>inc.err; rc=$?
expect_rc "@deps entry resolves @demo" 7 "$rc"

# Two-field @deps entry for a local/headless library.
cat >lib.xpp <<'EOF'
@name: "libproj";
@version: "0.1.0";
@deps: [{ "demo", "1.0.0" }];
EOF
"$CATPP" run main.xpp >/dev/null 2>inc2.err; rc=$?
expect_rc "@deps two-field entry resolves @demo" 7 "$rc"

# Mixed two-field and four-field @deps entries are accepted.
cat >app.xpp <<'EOF'
@name: "proj";
@version: "0.1.0";
@deps: [{ "demo", "1.0.0" }, { "other", "2.0.0", "https://example.invalid/other.git", "abc" }];
@entry: "main.xpp";
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>mixdeps.err; rc=$?
expect_rc "mixed two-field and four-field @deps accepted" 0 "$rc"
rm -f app.xpp

# Bad @deps entry (three fields).
cat >lib.xpp <<'EOF'
@name: "libproj";
@version: "0.1.0";
@deps: [{ "demo", "1.0.0", "https://example.invalid/demo.git" }];
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>baddeps.err; rc=$?
[ "$rc" -ne 0 ] && ok "bad @deps entry fails" || bad "bad @deps entry fails" "exit 0"
expect_contains "bad @deps message" baddeps.err "bad \`@deps\` entry"

# Unknown library.
cat >lib.xpp <<'EOF'
@name: "libproj";
@version: "0.1.0";
@deps: [];
EOF
cat >main.xpp <<'EOF'
@static_include: ["@missing"];
i32 main() { return 0; };
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>unknown.err; rc=$?
[ "$rc" -ne 0 ] && ok "unknown library fails" || bad "unknown library fails" "exit 0"
expect_contains "unknown library message" unknown.err "was not found in any library root"

# Version conflict: two libraries require different versions of demo.
mkdir -p "$WORK/conflict/libs/other/1.0.0"
cd "$WORK/conflict"
cat >lib.xpp <<'EOF'
@name: "conflict";
@version: "0.1.0";
@deps: [
    { "demo", "1.0.0", "https://example.invalid/demo.git", "a" },
    { "other", "1.0.0", "https://example.invalid/other.git", "b" },
];
EOF
mkdir -p libs/demo/1.0.0 libs/demo/2.0.0
cat >libs/demo/1.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
cat >libs/demo/2.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "2.0.0";
EOF
cat >libs/other/1.0.0/lib.xpp <<'EOF'
@name: "other";
@version: "1.0.0";
@deps: [{ "demo", "2.0.0", "https://example.invalid/demo.git", "c" }];
EOF
printf 'pub i32 value() { return 0; };\n' >libs/other/1.0.0/other.xpp
printf 'pub i32 answer() { return 0; };\n' >libs/demo/1.0.0/demo.xpp
printf 'pub i32 answer() { return 2; };\n' >libs/demo/2.0.0/demo.xpp
cat >main.xpp <<'EOF'
@static_include: ["@other"];
i32 main() { return 0; };
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>vconf.err; rc=$?
[ "$rc" -ne 0 ] && ok "version conflict fails" || bad "version conflict fails" "exit 0"
expect_contains "version conflict message" vconf.err "library version conflict"

# Duplicate name and version: project libs/ wins over CATPP_LIBS, with a warning.
mkdir -p "$WORK/dup/libs/demo/1.0.0/lib" "$WORK/otherlibs/demo/1.0.0/lib"
cd "$WORK/dup"
cat >lib.xpp <<'EOF'
@name: "dup";
@version: "0.1.0";
@deps: [{ "demo", "1.0.0", "https://example.invalid/demo.git", "a" }];
EOF
cat >libs/demo/1.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
printf 'pub i32 answer() { return 1; };\n' >libs/demo/1.0.0/lib/demo.xpp
cat >"$WORK/otherlibs/demo/1.0.0/lib.xpp" <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
mkdir -p "$WORK/otherlibs/demo/1.0.0/lib"
printf 'pub i32 answer() { return 2; };\n' >"$WORK/otherlibs/demo/1.0.0/lib/demo.xpp"
cat >main.xpp <<'EOF'
@static_include: ["@demo"];
i32 main() { return demo::answer(); };
EOF
OTHER_W="$(cd "$WORK/otherlibs" && pwd -W 2>/dev/null)"
if [ -z "$OTHER_W" ]; then OTHER_W="$(cd "$WORK/otherlibs" && pwd)"; fi
OTHER_W="$(printf '%s' "$OTHER_W" | tr -d '\r\n')"
CATPP_LIBS="$OTHER_W" "$CATPP" check --format agent main.xpp >/dev/null 2>dup.err; rc=$?
expect_rc "duplicate library uses first and warns" 0 "$rc"
expect_contains "duplicate warning names both roots" dup.err "found in two roots"
CATPP_LIBS="$OTHER_W" "$CATPP" run main.xpp >/dev/null 2>duprun.err; rc=$?
expect_rc "duplicate library uses project libs version" 1 "$rc"

# No app.xpp or lib.xpp: library includes are rejected.
mkdir -p "$WORK/noproj/libs/demo/1.0.0/lib"
cd "$WORK/noproj"
cat >libs/demo/1.0.0/lib.xpp <<'EOF'
@name: "demo";
@version: "1.0.0";
EOF
printf 'pub i32 answer() { return 0; };\n' >libs/demo/1.0.0/lib/demo.xpp
cat >main.xpp <<'EOF'
@static_include: ["@demo"];
i32 main() { return 0; };
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>noproj.err; rc=$?
[ "$rc" -ne 0 ] && ok "library include without project file fails" || bad "library include without project file fails" "exit 0"
expect_contains "library include needs project file message" noproj.err "requires \`app.xpp\` or \`lib.xpp\`"

# ---------------------------------------------------------------- route rules
mkdir -p "$WORK/route/libs/routed/1.0.0"
cd "$WORK/route"
cat >lib.xpp <<'EOF'
@name: "route";
@version: "0.1.0";
@deps: [{ "routed", "1.0.0", "https://example.invalid/routed.git", "a" }];
EOF
cat >libs/routed/1.0.0/lib.xpp <<'EOF'
@name: "routed";
@version: "1.0.0";
comptime str[] route(xpp::Include inc) {
    if inc.parts.length > 1 && inc.separators[0] == ":/" {
        return ["parts/" + inc.parts[1] + ".xpp"];
    };
    return ["default.xpp"];
};
EOF
mkdir -p libs/routed/1.0.0/parts
printf 'pub i32 one() { return 1; };\n' >libs/routed/1.0.0/default.xpp
printf 'pub i32 two() { return 2; };\n' >libs/routed/1.0.0/parts/Extra.xpp
cat >main.xpp <<'EOF'
@static_include: ["@routed", "@routed:/Extra"];
i32 main() { return default::one() + Extra::two(); };
EOF
"$CATPP" run main.xpp >/dev/null 2>route.err; rc=$?
expect_rc "route gets parts and separators" 3 "$rc"

cat >libs/routed/1.0.0/lib.xpp <<'EOF'
@name: "routed";
@version: "1.0.0";
comptime str[] route(xpp::Include inc) { return ["../outside.xpp"]; };
EOF
printf 'pub i32 bad() { return 0; };\n' >libs/routed/1.0.0/outside.xpp
cat >main.xpp <<'EOF'
@static_include: ["@routed"];
i32 main() { return 0; };
EOF
"$CATPP" check --format agent main.xpp >/dev/null 2>escape.err; rc=$?
[ "$rc" -ne 0 ] && ok "route path outside folder fails" || bad "route path outside folder fails" "exit 0"
expect_contains "route escape message" escape.err "outside the library folder"

cat >app.xpp <<'EOF'
@name: "route";
@version: "0.1.0";
@deps: [];
comptime str[] route(xpp::Include inc) { return ["lib/route.xpp"]; };
i32 main() { return 0; };
EOF
"$CATPP" check --format agent app.xpp >/dev/null 2>approute.err; rc=$?
[ "$rc" -ne 0 ] && ok "app.xpp route is rejected" || bad "app.xpp route is rejected" "exit 0"
expect_contains "app route message" approute.err "must not define \`route\`"

# Include once plus per-file @c_include and @c_link.
mkdir -p "$WORK/once/libs/once/1.0.0"
cd "$WORK/once"
cat >lib.xpp <<'EOF'
@name: "once";
@version: "0.1.0";
@deps: [{ "once", "1.0.0", "https://example.invalid/once.git", "a" }];
EOF
cat >libs/once/1.0.0/lib.xpp <<'EOF'
@name: "once";
@version: "1.0.0";
comptime str[] route(xpp::Include inc) { return ["a.xpp", "b.xpp"]; };
EOF
cat >libs/once/1.0.0/a.xpp <<'EOF'
@static_include: ["b.xpp"];
@c_include: ["math.h"];
pub i32 one() { return 1; };
EOF
cat >libs/once/1.0.0/b.xpp <<'EOF'
@c_link: ["m"];
pub i32 two() { return 2; };
EOF
cat >main.xpp <<'EOF'
@static_include: ["@once", "@once->again"];
i32 main() { return one() + two(); };
EOF
"$CATPP" check --emit c main.xpp >/dev/null 2>once.err; rc=$?
expect_rc "included files load once with c metadata" 0 "$rc"
if [ -f main.c ]; then
    grep -Fq 'math.h' main.c && ok "included file brings @c_include" || bad "included file brings @c_include" "missing math.h"
else
    bad "included file brings @c_include" "main.c missing"
fi
"$CATPP" run --backend c main.xpp >/dev/null 2>once_run.err; rc=$?
expect_rc "included file @c_link links" 3 "$rc"

# ---------------------------------------------------------------- tasks
mkdir -p "$WORK/tasks/sub"
cd "$WORK/tasks"
cat >app.xpp <<'EOF'
@name: "tasks";
@version: "0.1.0";
@deps: [];
extern("C") { void print(c8* fmt, ...); };
i32 main() { return 0; };
namespace tasks {
    pub void hello() { print("task-hello\n"); };
    void hidden() { print("hidden\n"); };
};
EOF
"$CATPP" task hello >task.out 2>task.err; rc=$?
expect_rc "task runs pub function" 0 "$rc"
expect_contains "task prints output" task.out "task-hello"
"$CATPP" task hidden >/dev/null 2>hidden.err; rc=$?
[ "$rc" -ne 0 ] && ok "non-pub function is not a task" || bad "non-pub function is not a task" "exit 0"
"$CATPP" task missing >/dev/null 2>missing.err; rc=$?
[ "$rc" -ne 0 ] && ok "missing task fails" || bad "missing task fails" "exit 0"
expect_contains "missing task message" missing.err "not found in namespace tasks"
cd sub
"$CATPP" task hello >../sub.out 2>../sub.err; rc=$?
expect_rc "task runs from subfolder" 0 "$rc"
expect_contains "task subfolder output" ../sub.out "task-hello"

# Task with parameters is rejected.
cd "$WORK/tasks"
cat >lib.xpp <<'EOF'
@name: "tasks";
@version: "0.1.0";
@deps: [];
namespace tasks { pub void need_arg(i32 x) { }; };
EOF
"$CATPP" task need_arg >/dev/null 2>param.err; rc=$?
[ "$rc" -ne 0 ] && ok "task with parameters fails" || bad "task with parameters fails" "exit 0"
expect_contains "task parameter message" param.err "no parameters"

# ---------------------------------------------------------------- amendment 002: help
"$CATPP" help >help_plain.out 2>help_plain.err; rc=$?
expect_rc "help no argument exits 0" 0 "$rc"
expect_contains "help no argument shows commands" help_plain.out "commands:"
expect_contains "help no argument shows help usage" help_plain.out "help [command]"
for hcmd in run build check test bench fmt lint new init add remove update task doc guide repl explain lsp clean version help; do
    "$CATPP" help "$hcmd" >"help_$hcmd.out" 2>"help_$hcmd.err"; rc=$?
    expect_rc "help $hcmd exits 0" 0 "$rc"
    expect_contains "help $hcmd has usage" "help_$hcmd.out" "usage: catpp"
    expect_contains "help $hcmd has example" "help_$hcmd.out" "example:"
done
"$CATPP" help new >help_new.out 2>help_new.err; rc=$?
expect_contains "help new names --no-git" help_new.out "--no-git"
"$CATPP" help init >help_init.out 2>help_init.err; rc=$?
expect_contains "help init names --no-git" help_init.out "--no-git"
"$CATPP" help add >help_add.out 2>help_add.err; rc=$?
expect_contains "help add names git" help_add.out "git"
"$CATPP" help update >help_update.out 2>help_update.err; rc=$?
expect_contains "help update says stub" help_update.out "not available yet"
"$CATPP" help bogus >help_bad.out 2>help_bad.err; rc=$?
expect_rc "help unknown exits 2" 2 "$rc"
expect_contains "help unknown names error" help_bad.err "unknown command"
expect_contains "help unknown lists commands" help_bad.err "commands: run, build"
expect_not_contains "help list omits publish" help_bad.err "publish"
"$CATPP" help run extra >help_extra.out 2>help_extra.err; rc=$?
expect_rc "help two names exits 2" 2 "$rc"
expect_contains "help two names message" help_extra.err "help takes one command name"
"$CATPP" publish >publish.out 2>publish.err; rc=$?
expect_rc "publish is not implemented" 2 "$rc"
expect_contains "publish unknown message" publish.err "unknown command"

# ---------------------------------------------------------------- summary
printf '\namendment command tests: %d passed, %d failed\n' "$pass" "$fail"
if [ "$fail" -ne 0 ]; then exit 1; fi
exit 0
