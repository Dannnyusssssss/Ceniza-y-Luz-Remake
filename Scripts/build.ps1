# Compiles the project. Default: editor target, Development.
#   ./Scripts/build.ps1                       editor (Development)
#   ./Scripts/build.ps1 -Target Game -Config Shipping
param(
	[ValidateSet('Editor', 'Game')][string]$Target = 'Editor',
	[ValidateSet('Development', 'DebugGame', 'Shipping')][string]$Config = 'Development'
)
. "$PSScriptRoot/Common.ps1"

$ue = Get-UERoot
$targetName = if ($Target -eq 'Editor') { 'CenizaYLuzEditor' } else { 'CenizaYLuz' }
if ($Target -eq 'Editor' -and $Config -eq 'Shipping') { Fail 'El editor no se compila en Shipping.' }

$buildBat = Join-Path $ue 'Engine\Build\BatchFiles\Build.bat'
Write-Host "Compilando $targetName Win64 $Config..."
Invoke-Checked $buildBat @($targetName, 'Win64', $Config, "-Project=$ProjectFile", '-WaitMutex', '-NoHotReloadFromIDE') 'La compilacion'
Write-Host 'Compilacion correcta.' -ForegroundColor Green
