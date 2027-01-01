# Clean-copy check for the Catpp headless Windows snapshot.
# Copies this folder to a new temporary folder, runs all compiler modes there,
# checks the results, and deletes the temporary folder.
# Usage (from this folder):
#   powershell -NoProfile -ExecutionPolicy Bypass -File .\verify.ps1

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("catpp_verify_" + [guid]::NewGuid().ToString("N"))
Copy-Item -Recurse -Force $root $tmp

Push-Location $tmp
try {
    if (-not (Test-Path ".\catpp.exe")) { throw "catpp.exe is missing" }
    if (-not (Test-Path ".\include\csupport.h")) { throw "include folder is missing" }
    if (-not (Test-Path ".\libs\libAether")) { throw "libs folder is missing" }

    $hello = @"
i32 main() {
    return 7;
};
"@
    Set-Content -Encoding ascii -Path "verify_hello.xpp" -Value $hello

    # 1. Token and AST dumps (no -g).
    & .\catpp.exe check --emit tokens,ast verify_hello.xpp
    if ($LASTEXITCODE -ne 0) { throw "dump run failed: $LASTEXITCODE" }
    if (-not (Test-Path "verify_hello.tokens.txt")) { throw "token dump missing" }
    if (-not (Test-Path "verify_hello.ast.txt")) { throw "AST dump missing" }
    Write-Host "PASS dumps"

    # 2. Interpreter.
    & .\catpp.exe run --interp verify_hello.xpp
    if ($LASTEXITCODE -ne 7) { throw "interp exit code: $LASTEXITCODE (expected 7)" }
    Write-Host "PASS interp"

    $gcc = Get-Command gcc -ErrorAction SilentlyContinue
    if (-not $gcc) {
        throw "gcc not found on PATH; install MinGW-w64 gcc to test native builds"
    }
    Write-Host ("gcc: " + (& gcc --version | Select-Object -First 1))

    # 3. Native build.
    & .\catpp.exe build verify_hello.xpp -o verify_hello.exe
    if ($LASTEXITCODE -ne 0) { throw "build failed: $LASTEXITCODE" }
    if (-not (Test-Path "verify_hello.exe")) { throw "built executable missing" }
    & .\verify_hello.exe
    if ($LASTEXITCODE -ne 7) { throw "built executable exit code: $LASTEXITCODE (expected 7)" }
    Write-Host "PASS build"

    # 4. Build and run through catpp.
    & .\catpp.exe run --backend c verify_hello.xpp -o verify_run.exe
    if ($LASTEXITCODE -ne 7) { throw "--backend c exit code: $LASTEXITCODE (expected 7)" }
    Write-Host "PASS run"

    # 5. Library include from the shipped libs folder.
    $lib = @"
@static_include: ["@libAether:v0"];

i32 main() {
    libAether::v0::print::print("hello from Catpp\n");
    return 0;
};
"@
    Set-Content -Encoding ascii -Path "verify_lib.xpp" -Value $lib
    & .\catpp.exe build verify_lib.xpp -o verify_lib.exe
    if ($LASTEXITCODE -ne 0) { throw "library build failed: $LASTEXITCODE" }
    $out = & .\verify_lib.exe
    if ($LASTEXITCODE -ne 0) { throw "library executable failed: $LASTEXITCODE" }
    if (($out -join "`n") -notmatch "hello from Catpp") { throw "library output mismatch: $out" }
    Write-Host "PASS include library"

    Write-Host "ALL PASS"
} finally {
    Pop-Location
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
