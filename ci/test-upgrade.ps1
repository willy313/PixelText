# Checks that the built extension opens an object of an older version without losing its text areas (tests/windows/upgrade.cpp).
#
#   pwsh ci/test-upgrade.ps1 -Extension "sdk/MFX/Extensions/Unicode/Pixel Text.mfx"
#
# The extension needs a library of Fusion, mmfs2.dll. This script makes a stand-in that has the same functions, but they only
# end the test with an error: converting an object needs none of them, except for one at the start.
param([Parameter(Mandatory)][string]$Extension)
$ErrorActionPreference = "Stop"

$source = Split-Path $PSScriptRoot
$folder = Join-Path $source "build/upgrade"
New-Item $folder -ItemType Directory -Force | Out-Null
Copy-Item $Extension "$folder/extension.dll"

$visualStudio = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -property installationPath
function Invoke-Tool([string]$Command) {
	cmd /c "`"$visualStudio\VC\Auxiliary\Build\vcvars32.bat`" >nul && cd /d `"$folder`" && $Command"
	if ($LASTEXITCODE -ne 0) { throw "'$Command' ended with $LASTEXITCODE" }
}

Invoke-Tool "dumpbin /nologo /imports:mmfs2.dll extension.dll > imports.txt"
$functions = Get-Content "$folder/imports.txt" | ForEach-Object { if ($_ -match '^\s+Ordinal\s+(\d+)') { $Matches[1] } } | Sort-Object -Unique
if (!$functions) { Get-Content "$folder/imports.txt"; throw "The list of functions of mmfs2.dll was not understood" }
$getSurfacePrototype = "172"   # mmfs2.lib of the SDK has the names for these numbers
@"
#include <windows.h>
#include <cstdio>
extern "C" void unexpected() { std::printf("FAILED: a function of Fusion was called\n"); std::fflush(stdout); TerminateProcess(GetCurrentProcess(), 1); }
extern "C" BOOL WINAPI surfacePrototype(void**, int, int, int) { return TRUE; }
"@ | Set-Content "$folder/mmfs2.cpp"
$exports = $functions | ForEach-Object { "  function$_=" + ($_ -eq $getSurfacePrototype ? "_surfacePrototype@16" : "_unexpected") + " @$_ NONAME" }
"LIBRARY mmfs2`nEXPORTS`n" + ($exports -join "`n") | Set-Content "$folder/mmfs2.def"

Invoke-Tool "cl /nologo /LD mmfs2.cpp /link /def:mmfs2.def"
Invoke-Tool "cl /nologo /EHsc /std:c++17 `"$source\tests\windows\upgrade.cpp`" user32.lib"
Invoke-Tool "upgrade.exe extension.dll `"$source\tests\windows\object-of-beta-1.bin`""
