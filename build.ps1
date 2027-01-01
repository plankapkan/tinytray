[CmdletBinding()]
param(
    [string]$Output = 'TinyTray.exe',
    [string]$ZigPath,
    [switch]$Tests,
    [switch]$OverlayTests,
    [ValidateRange(0,80)][int]$MeasureSeconds = 0
)
$ErrorActionPreference = 'Stop'
if ($ZigPath) { $ZigPath = (Resolve-Path -LiteralPath $ZigPath).Path }
Push-Location $PSScriptRoot
try {
    if (!$ZigPath) {
        $localZig = '.tools\zig-build\ziglang\zig.exe'
        if (Test-Path -LiteralPath $localZig) { $ZigPath = (Resolve-Path -LiteralPath $localZig).Path }
        else { $ZigPath = (Get-Command zig.exe -ErrorAction Stop).Source }
    }
    $version = & $ZigPath version
    if ($LASTEXITCODE) { throw 'Could not run Zig' }
    if ($version -ne '0.13.0') { Write-Warning "Tested with Zig 0.13.0, using $version" }

    $module = Get-FileHash -LiteralPath 'vendor\PawnIO\AMDFamily17.bin' -Algorithm SHA256
    if ($module.Hash -ne 'DAE74615761B78BDF064DFB3E136252DDCC6FC727D88F14738D0E5800D427A91') {
        throw 'Unexpected PawnIO module'
    }
    $lpc = Get-FileHash -LiteralPath 'vendor\PawnIO\LpcIO.bin' -Algorithm SHA256
    if ($lpc.Hash -ne 'B3896A1CAB0D808FCA31FE2EBCAE045D59DAC690DA87B17C858BB8DA357EB45E') {
        throw 'Unexpected PawnIO LPC module'
    }
    New-Item -ItemType Directory -Force -Path '.build' | Out-Null
    & $ZigPath rc /fo .build/tiny.res tiny.rc
    if ($LASTEXITCODE) { throw 'Resource compilation failed' }
    $flags = @(
        '-target','x86_64-windows-gnu','-mcpu=baseline','-U_WIN32_WINNT','-D_WIN32_WINNT=0x0A00','-DWINVER=0x0A00','-Oz','-s','-municode',
        '-Wall','-Wno-unused-function','-lcomdlg32','-lmsimg32','-lpdh','-ltdh',
        '-luser32','-lgdi32','-lshell32','-lpowrprof','-ladvapi32','-lpsapi','-lole32','-loleaut32','-luuid'
    )
    & $ZigPath cc src/main.c .build/tiny.res -o $Output '-Wl,--subsystem,windows' @flags
    if ($LASTEXITCODE) { throw 'Application build failed' }
    $exe = Get-Item -LiteralPath $Output
    Write-Output ("Built {0} ({1} bytes)" -f $exe.FullName,$exe.Length)

    if ($Tests -or $OverlayTests -or $MeasureSeconds) {
        New-Item -ItemType Directory -Force -Path '.build\tests','.build\previews' | Out-Null
    }
    if ($Tests) {
        & $ZigPath cc tests/check.c .build/tiny.res -o .build/tests/check.exe @flags
        if ($LASTEXITCODE) { throw 'Tests did not compile' }
        Push-Location .build
        try {
            & .\tests\check.exe
            if ($LASTEXITCODE) { throw "Tests failed: $LASTEXITCODE" }
        } finally { Pop-Location }
    }
    if ($OverlayTests -or $MeasureSeconds) {
        & $ZigPath cc tests/presents.c .build/tiny.res -o .build/tests/presents.exe @flags -ld3d11 -ldxgi
        if ($LASTEXITCODE) { throw 'Direct3D fixture build failed' }
        & $ZigPath cc tests/overlay.c .build/tiny.res -o .build/tests/overlay.exe @flags
        if ($LASTEXITCODE) { throw 'Overlay tests did not compile' }
        Push-Location .build
        try {
            if ($MeasureSeconds) { & .\tests\overlay.exe $MeasureSeconds }
            else { & .\tests\overlay.exe }
            if ($LASTEXITCODE) { throw "Overlay tests failed: $LASTEXITCODE" }
        } finally { Pop-Location }
    }
} finally { Pop-Location }
