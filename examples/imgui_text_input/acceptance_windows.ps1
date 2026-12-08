# The one machine check of tools line T0 on Windows (tools-port declaration, section 6.1: "Windows real machine
# presses the input method once"). Builds the example alone inside Visual Studio's x64 environment (the dev preset
# without games, every Plugin, examples on: no Go and no game content needed), runs the automatic pass, then the
# interactive one; the logs go to build\evidence\gyo2-tools-imgui-ime\ of this checkout. The first configure fetches
# the pinned third-party sources (network); later runs need none. Needs Visual Studio with "Desktop development with
# C++" (its CMake and Ninja are on the x64 environment's PATH).
#   powershell -ExecutionPolicy Bypass -File examples\imgui_text_input\acceptance_windows.ps1          both passes
#   powershell -ExecutionPolicy Bypass -File examples\imgui_text_input\acceptance_windows.ps1 -Auto    automatic only
param([switch]$Auto)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$evidence = Join-Path $root 'build\evidence\gyo2-tools-imgui-ime'
New-Item -ItemType Directory -Force -Path $evidence | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'

# Visual Studio's x64 environment (as "x64 Native Tools Command Prompt"), taken over into this PowerShell.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw "vswhere.exe not found at $vswhere (Visual Studio installed?)" }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'no Visual Studio with the C++ x64 tools' }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
}

$machine = Join-Path $evidence "machine-$stamp.txt"
@(
    "time=$stamp"
    "commit=$(git -C $root rev-parse HEAD)"
    "branch=$(git -C $root rev-parse --abbrev-ref HEAD)"
    "status=$(@(git -C $root status --porcelain).Count) changed files"
    "os=$([System.Environment]::OSVersion.VersionString)"
    "input_languages=$((Get-WinUserLanguageList | ForEach-Object { $_.LanguageTag + ':' + ($_.InputMethodTips -join '/') }) -join ' ')"
    "display_scale=$((Get-ItemProperty 'HKCU:\Control Panel\Desktop\WindowMetrics' -ErrorAction SilentlyContinue).AppliedDPI) dpi"
) | Set-Content -Encoding utf8 $machine
Get-Content $machine

Push-Location $root
try {
    $build = Join-Path $root 'build\target\_build\ime-check'
    if (-not (Test-Path (Join-Path $build 'CMakeCache.txt'))) {
        cmake --preset dev -B $build -DGYO_BUILD_EXAMPLES=ON -DGYO_GAMES= -DGYO_PLUGINS=ALL -DGYO_FILE_WATCH=OFF `
            -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
        if ($LASTEXITCODE -ne 0) { throw "configure failed ($LASTEXITCODE)" }
    }
    cmake --build $build --target gyo_example_imgui_text_input
    if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
$exe = Join-Path $build 'examples\imgui_text_input\gyo_example_imgui_text_input.exe'

# The program's log is UTF-8 on standard error; kept byte for byte (no console code page in between).
function Run-Pass([string]$name, [string[]]$arguments) {
    $log = Join-Path $evidence "$name-$stamp.log"
    $out = Join-Path $evidence "$name-$stamp.out"
    $process = Start-Process -FilePath $exe -ArgumentList $arguments -NoNewWindow -Wait -PassThru `
        -RedirectStandardError $log -RedirectStandardOutput $out
    Add-Content -Encoding utf8 -Path $log -Value "exit=$($process.ExitCode)"
    Write-Host "== $name exit=$($process.ExitCode) log: $log"
    return $process.ExitCode
}

Write-Host '== automatic pass (about 2 seconds; the window opens and closes by itself)'
$autoExit = Run-Pass 'auto' @('--frames', '120')
if ($Auto) { exit $autoExit }

Write-Host ''
Write-Host '== interactive pass. In the window:'
Write-Host '   1. The "first" field has the caret. Turn on the Japanese IME, type "nihongo", press Space to convert.'
Write-Host '      Check: the composition is drawn at the caret; the candidate window opens just under the field.'
Write-Host '   2. Pick a candidate, press Enter. Check: the text lands in "first".'
Write-Host '   3. Click "second (lower)" and do it again. Check: the candidate window follows the field down.'
Write-Host '   4. Click "lines", type two lines with the IME. Check: the candidate window follows the caret line.'
Write-Host '   5. (Optional) The same with a Chinese input method.'
Write-Host '   6. Press Escape (IME off or no composition) to close.'
Write-Host '   Take a screenshot when the candidate window is open (Win+Shift+S) and put it in the evidence folder.'
$interactiveExit = Run-Pass 'interactive' @()
Write-Host ''
Write-Host "Evidence: $evidence"
Write-Host 'Send back the whole folder (machine-*.txt, auto-*.log, interactive-*.log, screenshots) and say for 1-4 OK or what was seen.'
exit $interactiveExit
