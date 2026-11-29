[CmdletBinding()]
param(
    [switch]$CoreOnly,
    [switch]$Portable,
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",
    [string]$QtPrefix = $env:QT_PREFIX,
    [string]$MinGwRoot = ""
)

$ErrorActionPreference = "Stop"
$workspace = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot ".."))
$buildRelative = if ($CoreOnly) { "out\core" } else { "out\app-qt-mingw-v2" }
$buildDirectory = Join-Path $workspace $buildRelative
$configure = @("-S", $workspace, "-B", $buildDirectory, "-DCMAKE_BUILD_TYPE=$Configuration", "-DMOTION_BRIDGE_BUILD_GUI=$(-not $CoreOnly)")
if (-not $CoreOnly) {
    if ([string]::IsNullOrWhiteSpace($QtPrefix)) {
        $candidate = Join-Path $workspace ".toolchain\qt\6.8.3\mingw_64"
        if (Test-Path -LiteralPath $candidate) { $QtPrefix = $candidate }
        else { throw "QtPrefix is required for the GUI build. Run Install-MotionBridgeToolchain.ps1 first, then pass -QtPrefix <Qt kit>." }
    }
    $configure += "-DCMAKE_PREFIX_PATH=$QtPrefix"
    # Keep the Qt runtime visible to CTest and to binaries launched while the
    # build is still in progress. This prevents misleading missing-DLL errors
    # for Qt-based integration tests and smoke runs.
    $env:PATH = "$(Join-Path $QtPrefix 'bin');$env:PATH"
}

if ([string]::IsNullOrWhiteSpace($MinGwRoot)) {
    $MinGwRoot = Join-Path $workspace ".toolchain\qt-tools\Tools\mingw1310_64\bin"
}
$compiler = Join-Path $MinGwRoot "g++.exe"
if (Test-Path -LiteralPath $compiler) {
    $env:PATH = "$MinGwRoot;$env:PATH"
    $configure += "-G"
    $configure += "MinGW Makefiles"
    $configure += "-DCMAKE_CXX_COMPILER=$compiler"
    $resourceCompiler = Join-Path $MinGwRoot "windres.exe"
    if (Test-Path -LiteralPath $resourceCompiler) {
        # windres crashes while launching its preprocessor when its own
        # executable path contains spaces. Preserve support for ordinary
        # Windows checkout paths by giving CMake the equivalent 8.3 path.
        $shortResourceCompiler = (& $env:ComSpec /d /c "for %I in (`"$resourceCompiler`") do @echo %~sI").Trim()
        if (-not [string]::IsNullOrWhiteSpace($shortResourceCompiler)) {
            $shortResourceCompiler = $shortResourceCompiler.Replace("\", "/")
            $configure += "-DCMAKE_RC_COMPILER=$shortResourceCompiler"
        }
    }
}

cmake @configure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $buildDirectory --config $Configuration
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir $buildDirectory -C $Configuration --output-on-failure --interactive-debug-mode 0
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($Portable -and -not $CoreOnly) {
    & python (Join-Path $workspace "tools\Package-MotionBridge.py") `
        --build $buildDirectory --qt $QtPrefix --compiler-bin $MinGwRoot
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
