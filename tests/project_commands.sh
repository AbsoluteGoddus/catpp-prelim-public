#!/usr/bin/env bash
# Tests for task 28 step 2 project commands: new, init, add, remove, update,
# task, and project file resolution. Everything runs in a temporary folder.
# Git repositories are local bare repositories under that folder; no test
# touches the network.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BASE_CATPP="${CATPP:-$ROOT/build/catpp.exe}"
if [ ! -x "$BASE_CATPP" ]; then
    echo "missing $BASE_CATPP; run bash build.sh first" >&2
    exit 2
fi

WORK="$(mktemp -d 2>/dev/null || mktemp -d -t catpp_proj)"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT
WORK_W="$(cd "$WORK" && pwd -W 2>/dev/null)"
if [ -z "$WORK_W" ]; then WORK_W="$(cd "$WORK" && pwd)"; fi
WORK_W="$(printf '%s' "$WORK_W" | tr -d '

')"

# Copy the compiler into the test temp folder so the global store lives under
# this folder and tests never touch build/libs next to the real compiler.
mkdir -p "$WORK/bin"
cp "$BASE_CATPP" "$WORK/bin/catpp.exe"
CATPP="$WORK/bin/catpp.exe"

pass=0
fail=0
ok() { pass=$((pass + 1)); printf 'PASS %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf 'FAIL %s: %s\n' "$1" "$2"; }
expect_rc() { # name expected actual
    if [ "$3" -eq "$2" ]; then ok "$1"; else bad "$1" "exit $3, expected $2"; fi
}
expect_contains() { # name file needle
    if grep -Fq -- "$3" "$2"; then ok "$1"; else bad "$1" "missing '$3' in $2"; fi
}
expect_not_contains() { # name file needle
    if grep -Fq -- "$3" "$2"; then bad "$1" "unexpected '$3' in $2"; else ok "$1"; fi
}

# ---------------------------------------------------------------- new
cd "$WORK"
"$CATPP" new demo_app >new.out 2>new.err; rc=$?
expect_rc "new succeeds" 0 "$rc"
expect_contains "new message" new.out "created project demo_app in demo_app/"
[ -f demo_app/lib.xpp ] && ok "new creates lib.xpp" || bad "new creates lib.xpp" "missing file"
[ -f demo_app/app.xpp ] && ok "new creates app.xpp" || bad "new creates app.xpp" "missing file"
expect_contains "new lib.xpp name" demo_app/lib.xpp '@name: "demo_app";'
expect_contains "new lib.xpp version" demo_app/lib.xpp '@version: "0.1.0";'
expect_contains "new lib.xpp deps" demo_app/lib.xpp '@deps: [];'
expect_contains "new app.xpp name" demo_app/app.xpp '@name: "demo_app";'
expect_not_contains "new lib.xpp has no old requires" demo_app/lib.xpp '@requires'
[ -d demo_app/.git ] && ok "new creates git repository" || bad "new creates git repository" "missing .git"
[ -f demo_app/.gitignore ] && ok "new creates .gitignore" || bad "new creates .gitignore" "missing .gitignore"
expect_contains "new .gitignore cache output" demo_app/.gitignore ".catpp/"
expect_contains "new .gitignore exe output" demo_app/.gitignore "*.exe"
expect_contains "new .gitignore object output" demo_app/.gitignore "*.o"
"$CATPP" new demo_nogit --no-git >new_nogit.out 2>new_nogit.err; rc=$?
expect_rc "new --no-git succeeds" 0 "$rc"
[ -f demo_nogit/lib.xpp ] && ok "new --no-git writes lib.xpp" || bad "new --no-git writes lib.xpp" "missing lib.xpp"
[ ! -d demo_nogit/.git ] && ok "new --no-git skips git repository" || bad "new --no-git skips git repository" ".git exists"
[ ! -f demo_nogit/.gitignore ] && ok "new --no-git skips .gitignore" || bad "new --no-git skips .gitignore" ".gitignore exists"
mkdir -p "$WORK/outerrepo"
cd "$WORK/outerrepo"
git init -q
"$CATPP" new nested >nested.out 2>nested.err; rc=$?
expect_rc "new inside existing repository succeeds" 0 "$rc"
[ ! -d nested/.git ] && ok "new inside existing repository creates no nested git" || bad "new inside existing repository creates no nested git" "nested .git exists"
[ -f nested/.gitignore ] && ok "new inside existing repository creates .gitignore" || bad "new inside existing repository creates .gitignore" "missing .gitignore"
git -C nested rev-parse --show-toplevel >nested_top.txt 2>nested_top.err
expect_contains "new inside repo stays in outer repository" nested_top.txt "outerrepo"
cd "$WORK"
"$CATPP" new demo_app >new2.out 2>new2.err; rc=$?
[ "$rc" -ne 0 ] && ok "new existing folder fails" || bad "new existing folder fails" "exit 0"
expect_contains "new existing message" new2.err "already exists"
"$CATPP" new "bad/name" >newbad.out 2>newbad.err; rc=$?
[ "$rc" -ne 0 ] && ok "new bad name fails" || bad "new bad name fails" "exit 0"

# ---------------------------------------------------------------- init
mkdir -p init_proj
cd "$WORK/init_proj"
"$CATPP" init >init.out 2>init.err; rc=$?
expect_rc "init succeeds" 0 "$rc"
expect_contains "init message" init.out "initialized project init_proj in"
[ -f lib.xpp ] && ok "init creates lib.xpp" || bad "init creates lib.xpp" "missing file"
[ -f app.xpp ] && ok "init creates app.xpp" || bad "init creates app.xpp" "missing file"
expect_contains "init lib.xpp name" lib.xpp '@name: "init_proj";'
[ -d .git ] && ok "init creates git repository" || bad "init creates git repository" "missing .git"
[ -f .gitignore ] && ok "init creates .gitignore" || bad "init creates .gitignore" "missing .gitignore"
expect_contains "init .gitignore cache output" .gitignore ".catpp/"
"$CATPP" init >init2.out 2>init2.err; rc=$?
[ "$rc" -ne 0 ] && ok "init again fails" || bad "init again fails" "exit 0"
expect_contains "init again message" init2.err "already initialized"

mkdir -p "$WORK/init_main"
cd "$WORK/init_main"
printf 'i32 main() { return 0; };\n' >main.xpp
"$CATPP" init >init3.out 2>init3.err; rc=$?
expect_rc "init with main.xpp succeeds" 0 "$rc"
[ -f lib.xpp ] && ok "init with main creates lib.xpp" || bad "init with main creates lib.xpp" "missing file"
[ ! -f app.xpp ] && ok "init with main keeps main.xpp and makes no app.xpp" || bad "init with main keeps main.xpp and makes no app.xpp" "app.xpp was created"

mkdir -p "$WORK/init_nogit"
cd "$WORK/init_nogit"
"$CATPP" init --no-git >init4.out 2>init4.err; rc=$?
expect_rc "init --no-git succeeds" 0 "$rc"
[ -f lib.xpp ] && ok "init --no-git writes lib.xpp" || bad "init --no-git writes lib.xpp" "missing lib.xpp"
[ ! -d .git ] && ok "init --no-git skips git repository" || bad "init --no-git skips git repository" ".git exists"
[ ! -f .gitignore ] && ok "init --no-git skips .gitignore" || bad "init --no-git skips .gitignore" ".gitignore exists"

mkdir -p "$WORK/init_keep"
cd "$WORK/init_keep"
printf 'keepme\n' >.gitignore
"$CATPP" init >init5.out 2>init5.err; rc=$?
expect_rc "init with existing .gitignore succeeds" 0 "$rc"
expect_contains "init keeps existing .gitignore" .gitignore "keepme"
[ -d .git ] && ok "init with existing .gitignore creates git repository" || bad "init with existing .gitignore creates git repository" "missing .git"

mkdir -p "$WORK/init_outer/sub"
cd "$WORK/init_outer"
git init -q
cd "$WORK/init_outer/sub"
"$CATPP" init >init6.out 2>init6.err; rc=$?
expect_rc "init inside existing repository succeeds" 0 "$rc"
[ ! -d .git ] && ok "init inside existing repository creates no nested git" || bad "init inside existing repository creates no nested git" "nested .git exists"
[ -f .gitignore ] && ok "init inside existing repository creates .gitignore" || bad "init inside existing repository creates .gitignore" "missing .gitignore"
git rev-parse --show-toplevel >../init_top.txt 2>../init_top.err
expect_contains "init inside repo stays in outer repository" ../init_top.txt "init_outer"
cd "$WORK"
"$CATPP" check --no-git >nogit_bad.out 2>nogit_bad.err; rc=$?
expect_rc "--no-git outside new/init exits 2" 2 "$rc"
expect_contains "--no-git outside new/init message" nogit_bad.err "--no-git is only valid"

# ---------------------------------------------------------------- project file resolution
mkdir -p "$WORK/resolve/sub"
cd "$WORK/resolve"
printf '@name: "resolve";\n@version: "0.1.0";\n@deps: [];\ni32 main() { return 3; };\n' >lib.xpp
printf 'i32 main() { return 5; };\n' >main.xpp
printf '@name: "resolve";\n@version: "0.1.0";\n@deps: [];\n@entry: "app.xpp";\ni32 main() { return 7; };\n' >app.xpp
"$CATPP" run >/dev/null 2>res.err; rc=$?
expect_rc "run uses @entry in app.xpp" 7 "$rc"
rm app.xpp
"$CATPP" run >/dev/null 2>res.err; rc=$?
expect_rc "run uses main.xpp when app is absent" 5 "$rc"
rm main.xpp
"$CATPP" run >/dev/null 2>res.err; rc=$?
expect_rc "run falls back to lib.xpp" 3 "$rc"
printf '@name: "resolve";\n@version: "0.1.0";\n@deps: [];\n@entry: "app.xpp";\ni32 main() { return 7; };\n' >app.xpp
cd "$WORK/resolve/sub"
"$CATPP" run >/dev/null 2>res.err; rc=$?
expect_rc "run from subfolder finds project root app.xpp" 7 "$rc"
cd "$WORK/resolve"
"$CATPP" check >/dev/null 2>check.err; rc=$?
expect_rc "check resolves project file" 0 "$rc"
"$CATPP" build -o resolved.exe >/dev/null 2>build.err; rc=$?
expect_rc "build resolves project file" 0 "$rc"
if [ -f resolved.exe ]; then
    ./resolved.exe; rc=$?
    expect_rc "built resolved program runs" 7 "$rc"
else
    bad "built resolved program runs" "resolved.exe missing"
fi
cd "$WORK/demo_app"
"$CATPP" run >/dev/null 2>demo_run.err; rc=$?
expect_rc "new project app runs with run" 0 "$rc"

# ---------------------------------------------------------------- task
mkdir -p "$WORK/taskproj/sub"
cd "$WORK/taskproj"
cat >lib.xpp <<'EOF'
@name: "taskproj";
@version: "0.1.0";
@deps: [];
extern("C") { void print(c8* fmt, ...); };
namespace tasks {
    pub void hello() { print("hello-task\n"); };
    void hidden() { print("hidden\n"); };
};
EOF
"$CATPP" task hello >task.out 2>task.err; rc=$?
expect_rc "task runs function" 0 "$rc"
expect_contains "task output" task.out "hello-task"
"$CATPP" task hidden >/dev/null 2>taskhidden.err; rc=$?
[ "$rc" -ne 0 ] && ok "non-pub task is not a task" || bad "non-pub task is not a task" "exit 0"
"$CATPP" task missing >/dev/null 2>taskmissing.err; rc=$?
[ "$rc" -ne 0 ] && ok "missing task fails" || bad "missing task fails" "exit 0"
expect_contains "missing task message" taskmissing.err "not found in namespace tasks"
cd "$WORK/taskproj/sub"
"$CATPP" task hello >../task_sub.out 2>../task_sub.err; rc=$?
expect_rc "task works from subfolder" 0 "$rc"
expect_contains "task subfolder output" ../task_sub.out "hello-task"
cd "$WORK/taskproj"
cd "$WORK"
mkdir -p "$WORK/notask"
cd "$WORK/notask"
"$CATPP" task hello >/dev/null 2>notask.err; rc=$?
[ "$rc" -ne 0 ] && ok "task without project fails" || bad "task without project fails" "exit 0"
expect_contains "task without project names lib.xpp" notask.err "lib.xpp"

# ---------------------------------------------------------------- remove/update stubs
cd "$WORK/demo_app"
"$CATPP" remove mathlib >/dev/null 2>remove.err; rc=$?
expect_rc "remove stub exit" 2 "$rc"
expect_contains "remove stub names later task" remove.err "later task"
"$CATPP" update >/dev/null 2>update.err; rc=$?
expect_rc "update stub exit" 2 "$rc"
expect_contains "update stub names later task" update.err "later task"

# ---------------------------------------------------------------- add fixture
mkdir -p "$WORK/libsrc"
cd "$WORK/libsrc"
git init -q
git config user.email "catpp-test@example.invalid"
git config user.name "Catpp Test"
cat >lib.xpp <<'EOF'
@name: "mathlib";
@version: "v1.0.0";
@deps: [];
EOF
printf 'i32 main() { return 0; };\n' >main.xpp
git add lib.xpp main.xpp
git commit -q -m "version v1.0.0"
git tag v1.0.0
TAG_HASH="$(git rev-parse 'v1.0.0^{commit}')"
sed -i.bak 's/v1.0.0/1.1.0/' lib.xpp
rm -f lib.xpp.bak
git add lib.xpp
git commit -q -m "version 1.1.0"
HEAD_HASH="$(git rev-parse HEAD)"
cd "$WORK"
git clone -q --bare "$WORK/libsrc" "$WORK/mathlib.git"

# ---------------------------------------------------------------- add --local with tag
cd "$WORK"
"$CATPP" new addlocal >/dev/null 2>addlocal_new.err
cd "$WORK/addlocal"
"$CATPP" add "$WORK_W/mathlib.git" v1.0.0 --local >add.out 2>add.err; rc=$?
expect_rc "add --local tag succeeds" 0 "$rc"
[ -f libs/mathlib/v1.0.0/lib.xpp ] && ok "add --local stores tag folder" || bad "add --local stores tag folder" "missing libs/mathlib/v1.0.0/lib.xpp"
expect_contains "add local pins deps" lib.xpp '{ "mathlib", "v1.0.0", '
expect_contains "add local pins commit hash" lib.xpp "\"$TAG_HASH\""
expect_contains "add local pins url" lib.xpp "mathlib.git"
expect_not_contains "add local uses no old requires" lib.xpp '@requires'
expect_contains "add local reports added" add.out "added mathlib@v1.0.0"

# Already there: scan/store must skip fetching even when the URL is gone.
mv "$WORK/mathlib.git" "$WORK/mathlib.hidden.git"
"$CATPP" add "$WORK_W/mathlib.git" v1.0.0 --local >add2.out 2>add2.err; rc=$?
expect_rc "add already-there skips fetch" 0 "$rc"
expect_contains "add already-there message" add2.out "already there"
expect_contains "add already-there keeps pin" lib.xpp '{ "mathlib", "v1.0.0", '
mv "$WORK/mathlib.hidden.git" "$WORK/mathlib.git"

# ---------------------------------------------------------------- add --local default branch HEAD
"$CATPP" add "$WORK_W/mathlib.git" 1.1.0 --local >add3.out 2>add3.err; rc=$?
expect_rc "add --local default HEAD succeeds" 0 "$rc"
[ -f libs/mathlib/1.1.0/lib.xpp ] && ok "add --local stores HEAD folder" || bad "add --local stores HEAD folder" "missing libs/mathlib/1.1.0/lib.xpp"
expect_contains "add HEAD uses HEAD hash" lib.xpp "\"$HEAD_HASH\""
expect_contains "add keeps one deps entry" lib.xpp '{ "mathlib", "1.1.0", '
if grep -Fq '"mathlib", "v1.0.0"' lib.xpp; then bad "add replaces old pin" "old pin still present"; else ok "add replaces old pin"; fi

# ---------------------------------------------------------------- add global store
cd "$WORK"
"$CATPP" new addglobal >/dev/null 2>addglobal_new.err
cd "$WORK/addglobal"
"$CATPP" add "$WORK_W/mathlib.git" v1.0.0 >addg.out 2>addg.err; rc=$?
expect_rc "add global succeeds" 0 "$rc"
[ -f "$WORK/bin/libs/mathlib/v1.0.0/lib.xpp" ] && ok "add global stores next to compiler" || bad "add global stores next to compiler" "missing global store folder"
[ ! -d libs ] && ok "add global does not create project libs" || bad "add global does not create project libs" "project libs exists"
expect_contains "add global pins deps" lib.xpp '{ "mathlib", "v1.0.0", '
"$CATPP" add "$WORK_W/mathlib.git" v1.0.0 >addg2.out 2>addg2.err; rc=$?
expect_rc "add global already there" 0 "$rc"
expect_contains "add global already-there message" addg2.out "already there"

# ---------------------------------------------------------------- add file:// URL
cd "$WORK"
"$CATPP" new addfile >/dev/null 2>addfile_new.err
cd "$WORK/addfile"
FILE_URL="file:///$WORK_W/mathlib.git"
"$CATPP" add "$FILE_URL" v1.0.0 --local >addfile.out 2>addfile.err; rc=$?
expect_rc "add file:// URL succeeds" 0 "$rc"
[ -f libs/mathlib/v1.0.0/lib.xpp ] && ok "add file:// stores folder" || bad "add file:// stores folder" "missing libs/mathlib/v1.0.0/lib.xpp"
expect_contains "add file:// pins deps" lib.xpp '{ "mathlib", "v1.0.0", '
"$CATPP" add "$FILE_URL" v1.0.0 --local >addfile2.out 2>addfile2.err; rc=$?
expect_rc "add file:// already there" 0 "$rc"
expect_contains "add file:// already-there message" addfile2.out "already there"

# ---------------------------------------------------------------- add failures leave state unchanged
cd "$WORK"
"$CATPP" new addfail >/dev/null 2>addfail_new.err
cd "$WORK/addfail"
cp lib.xpp before_lib.xpp
"$CATPP" add "http://example.invalid/lib.tar.gz" v1.0.0 --local >bad.out 2>bad.err; rc=$?
[ "$rc" -ne 0 ] && ok "add rejects tarball/http URL" || bad "add rejects tarball/http URL" "exit 0"
expect_contains "add bad URL message" bad.err "bad URL"
"$CATPP" add "$WORK_W/does_not_exist.git" v1.0.0 --local >bad2.out 2>bad2.err; rc=$?
[ "$rc" -ne 0 ] && ok "add rejects missing local path" || bad "add rejects missing local path" "exit 0"
expect_contains "add missing local path says bad URL" bad2.err "bad URL"
"$CATPP" add "$WORK_W/mathlib.git" >missingver.out 2>missingver.err; rc=$?
expect_rc "add missing version is usage error" 2 "$rc"
expect_contains "add missing version message" missingver.err "missing version"
diff -q before_lib.xpp lib.xpp >/dev/null && ok "failed add leaves project lib.xpp unchanged" || bad "failed add leaves project lib.xpp unchanged" "lib.xpp changed"
[ ! -d libs/mathlib ] && ok "failed add leaves local store unchanged" || bad "failed add leaves local store unchanged" "libs/mathlib exists"

# add in a folder with no project lib.xpp
mkdir -p "$WORK/nolib"
cd "$WORK/nolib"
"$CATPP" add "$WORK_W/mathlib.git" v1.0.0 --local >nolib.out 2>nolib.err; rc=$?
[ "$rc" -ne 0 ] && ok "add without project lib.xpp fails" || bad "add without project lib.xpp fails" "exit 0"
expect_contains "add without project names lib.xpp" nolib.err "lib.xpp"
expect_contains "add without project names init" nolib.err "catpp init"

# invalid lib.xpp: missing @version
mkdir -p "$WORK/badsrc"
cd "$WORK/badsrc"
git init -q
git config user.email "catpp-test@example.invalid"
git config user.name "Catpp Test"
printf '@name: "badlib";\n@deps: [];\n' >lib.xpp
git add lib.xpp
git commit -q -m "missing version"
cd "$WORK"
git clone -q --bare "$WORK/badsrc" "$WORK/badlib.git"
cd "$WORK/addfail"
"$CATPP" add "$WORK_W/badlib.git" 1.0.0 --local >badsrc.out 2>badsrc.err; rc=$?
[ "$rc" -ne 0 ] && ok "add invalid lib.xpp fails" || bad "add invalid lib.xpp fails" "exit 0"
expect_contains "add invalid lib.xpp message" badsrc.err "invalid lib.xpp"
expect_contains "add missing @version message" badsrc.err "missing @version"
[ ! -d libs/badlib ] && ok "invalid lib.xpp leaves store unchanged" || bad "invalid lib.xpp leaves store unchanged" "libs/badlib exists"
diff -q before_lib.xpp lib.xpp >/dev/null && ok "invalid lib.xpp leaves project unchanged" || bad "invalid lib.xpp leaves project unchanged" "lib.xpp changed"

# version mismatch
mkdir -p "$WORK/mismsrc"
cd "$WORK/mismsrc"
git init -q
git config user.email "catpp-test@example.invalid"
git config user.name "Catpp Test"
printf '@name: "mismatch";\n@version: "2.0.0";\n' >lib.xpp
git add lib.xpp
git commit -q -m "version 2"
cd "$WORK"
git clone -q --bare "$WORK/mismsrc" "$WORK/mismatch.git"
cd "$WORK/addfail"
"$CATPP" add "$WORK_W/mismatch.git" 1.0.0 --local >mism.out 2>mism.err; rc=$?
[ "$rc" -ne 0 ] && ok "add version mismatch fails" || bad "add version mismatch fails" "exit 0"
expect_contains "add version mismatch message" mism.err "version mismatch"
[ ! -d libs/mismatch ] && ok "version mismatch leaves store unchanged" || bad "version mismatch leaves store unchanged" "libs/mismatch exists"
diff -q before_lib.xpp lib.xpp >/dev/null && ok "version mismatch leaves project unchanged" || bad "version mismatch leaves project unchanged" "lib.xpp changed"

# bad @name (path separator)
mkdir -p "$WORK/badname"
cd "$WORK/badname"
git init -q
git config user.email "catpp-test@example.invalid"
git config user.name "Catpp Test"
printf '@name: "bad/name";\n@version: "1.0.0";\n' >lib.xpp
git add lib.xpp
git commit -q -m "bad name"
cd "$WORK"
git clone -q --bare "$WORK/badname" "$WORK/badname.git"
cd "$WORK/addfail"
"$CATPP" add "$WORK_W/badname.git" 1.0.0 --local >badname.out 2>badname.err; rc=$?
[ "$rc" -ne 0 ] && ok "add bad @name fails" || bad "add bad @name fails" "exit 0"
expect_contains "add bad @name message" badname.err "invalid lib.xpp"

# missing lib.xpp in repository
mkdir -p "$WORK/nolibsrc"
cd "$WORK/nolibsrc"
git init -q
git config user.email "catpp-test@example.invalid"
git config user.name "Catpp Test"
printf 'i32 main() { return 0; };\n' >main.xpp
git add main.xpp
git commit -q -m "no lib"
cd "$WORK"
git clone -q --bare "$WORK/nolibsrc" "$WORK/nolibsrc.git"
cd "$WORK/addfail"
"$CATPP" add "$WORK_W/nolibsrc.git" 1.0.0 --local >nolsrc.out 2>nolsrc.err; rc=$?
[ "$rc" -ne 0 ] && ok "add repo without lib.xpp fails" || bad "add repo without lib.xpp fails" "exit 0"
expect_contains "add missing lib.xpp message" nolsrc.err "invalid lib.xpp"

# ---------------------------------------------------------------- summary
printf '\nproject command tests: %d passed, %d failed\n' "$pass" "$fail"
if [ "$fail" -ne 0 ]; then exit 1; fi
exit 0
