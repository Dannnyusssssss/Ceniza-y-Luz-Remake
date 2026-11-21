# Opens the project in the Unreal editor (compile first with ./Scripts/build.ps1).
. "$PSScriptRoot/Common.ps1"

$ue = Get-UERoot
$editor = Join-Path $ue 'Engine\Binaries\Win64\UnrealEditor.exe'
Start-Process -FilePath $editor -ArgumentList "`"$ProjectFile`""
