# Puts Pixel Text into a checkout of the DarkEdif SDK (https://github.com/SortaCore/MMF2Exts), as a project beside the SDK's
# own template, so that Visual Studio's compiler can build it:
#
#   pwsh ci/assemble.ps1 -Sdk <folder of the SDK>
#
# The template's files are used where they can be. This script changes a few lines in them, and stops with an error when a line
# is not there any more, for example after an update of the SDK.
param([Parameter(Mandatory)][string]$Sdk)
$ErrorActionPreference = "Stop"

$name = "Pixel Text"
$source = Split-Path $PSScriptRoot
$template = Join-Path $Sdk "DarkEdif/DarkEdif Template"
$project = Join-Path $Sdk "DarkEdif/$name"

# Replaces a text (a regular expression) in a file, exactly once
function Edit-File([string]$Path, [string]$Find, [string]$Replace) {
	$text = [IO.File]::ReadAllText($Path)
	$pattern = [regex]::new($Find, "Multiline")
	$found = $pattern.Matches($text).Count
	if ($found -ne 1) { throw "'$Find' is $found times in $Path, and should be there once" }
	[IO.File]::WriteAllText($Path, $pattern.Replace($text, $Replace), [Text.UTF8Encoding]::new($true))
}

# ---- A copy of the template, for Windows only, with our name ----

if (Test-Path $project) { Remove-Item $project -Recurse -Force }
Copy-Item $template $project -Recurse
Get-ChildItem $project | Where-Object Name -Match "\.(Android|iOS|Mac)\.|^(HTML5|Wua)$" | Remove-Item -Recurse -Force
Get-ChildItem $project -Filter "DarkEdif Template.*" | Rename-Item -NewName { $_.Name -replace "DarkEdif Template", $name }
foreach ($file in Get-ChildItem $project -File -Recurse -Include *.vcxproj, *.vcxitems, *.filters, *.rc, *.h, *.hpp, *.cpp) {
	$text = [IO.File]::ReadAllText($file)
	[IO.File]::WriteAllText($file, $text.Replace("DarkEdif Template", $name), [Text.UTF8Encoding]::new($true))
}

# ---- Our files ----

Copy-Item (Join-Path $source "extension/*") $project -Recurse -Force -Exclude *.py, released_ids.json
Copy-Item (Join-Path $source "core") $project -Recurse
$ours = Get-ChildItem $project -Recurse -Filter *.cpp |
	ForEach-Object { [IO.Path]::GetRelativePath($project, $_.FullName).Replace("/", "\") } |
	Where-Object { $_ -notin "Actions.cpp", "Conditions.cpp", "Expressions.cpp", "Extension.cpp", "Edittime.cpp", "Runtime.cpp" }
$items = ($ours | ForEach-Object { "    <ClCompile Include=`"`$`$(MSBuildThisFileDirectory)$_`" />`r`n" }) -join ""
Edit-File "$project/$name.Shared.vcxitems" '^(?=    <ClCompile Include="\$\(MSBuildThisFileDirectory\)Actions\.cpp" />)' $items

# FUSION_INTERNAL_ACCESS: fields such as the size of the game window. Log level 6: only errors, because the SDK logs a
# warning for almost every picture that is drawn.
Edit-File "$project/$name.Windows.vcxproj" '(<Import Project="\.\.\\Lib\\FusionSDK_AfterMSPropSheets\.props"[^>]*/>)' ('$1' +
	"<ItemDefinitionGroup><ClCompile><PreprocessorDefinitions>FUSION_INTERNAL_ACCESS;DARKEDIF_LOG_MIN_LEVEL=6;%(PreprocessorDefinitions)</PreprocessorDefinitions></ClCompile></ItemDefinitionGroup>")

# ---- Fusion's editor: the template shows the icon in the frame editor, and Edit opens our window (extension/Editor.hpp) ----

$editor = "$project/Edittime.cpp"
Edit-File $editor '^#include "Common\.hpp"' '#include "Editor.hpp"'
Edit-File $editor '// Init any custom EDITDATA stuff here.*$' 'edPtr->projectStart = edPtr->projectSize = 0;   // no text areas saved yet'
Edit-File $editor '^.*#error Add your drawing tech here.*\r?\n.*FillImageWith.*\r?\n' ''
Edit-File $editor '^\s*DarkEdif::SDKUpdater::RunUpdateNotifs\(mV, edPtr\);' '	// DarkEdif::SDKUpdater::RunUpdateNotifs: not used, the SDK''s list of updates does not know Pixel Text'
# This function is a comment in the template
Edit-File $editor '^/\*\s*(?=^BOOL FusionAPI EditObject)' ''
Edit-File $editor '^\s*// do stuff\r?\n\s*return TRUE;\r?\n}\r?\n\*/' "`treturn editTextAreas(mV, edPtr);`r`n}"

# ---- Three changes in the SDK itself ----

# The buttons in the Properties panel. The SDK only knows buttons that add something to a list of properties. The title comes
# from DarkExt.json, because the object's own data has none for a button.
$sdkCode = Join-Path $Sdk "DarkEdif/Lib/Shared"
Edit-File "$sdkCode/DarkEdif.cpp" '^BOOL DarkEdif::DLL::DLL_EditProp\(' "bool editProperty(mv* mV, EDITDATA*& edPtr, const std::string& title);`r`n`$0"
Edit-File "$sdkCode/DarkEdif.cpp" 'return FALSE; // Not a prop set' 'return editProperty(mV, edPtr, jsonProp["Title"sv].c_str());'

# When DarkEdif makes new data for an object of an older version, it needs room for our block behind the properties. Then
# EDITDATA::MigrateMiddle copies the block (extension/ObjectData.cpp).
Edit-File "$sdkCode/DarkEdif.cpp" 'GlobalAlloc\(GPTR, newEdPtrSize\)' 'GlobalAlloc(GPTR, newEdPtrSize + EDITDATA::RoomBehindProps(oldEdPtr))'

# Fusion asks for collision masks with flags that the SDK does not expect, and it would stop the game with an error
Edit-File "$sdkCode/Edif.General.cpp" 'if \(\(flags & 1\) != flags\)\s*LOGF\(_T\("Unexpected flags passed to GetRunObjectCollisionMask[^\r\n]*' 'flags &= 1;'

# ---- The SDK's settings ----

@"
[Global]
WindowsXPCompatibility = false
FavorSizeOrSpeed = speed
MakePDBDuringReleaseBuild = false
"@ | Set-Content (Join-Path $Sdk "FusionSDKConfig.ini")

Write-Host "Ready to build: $project/$name.Windows.vcxproj"
