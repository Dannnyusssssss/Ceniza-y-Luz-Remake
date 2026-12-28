# Builds, cooks and packages the game for Windows into Dist/ (ignored by Git).
#   ./Scripts/package.ps1                     Shipping
#   ./Scripts/package.ps1 -Config Development
param([ValidateSet('Shipping', 'Development')][string]$Config = 'Shipping')
. "$PSScriptRoot/Common.ps1"

$ue = Get-UERoot
$uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'
$dist = Join-Path $RepoRoot "Dist\$Config"
$logDir = Get-OutputDir 'Logs'

Write-Host "Empaquetando Win64 $Config en $dist ..."
Invoke-Checked $uat @(
	'BuildCookRun', "-project=$ProjectFile", '-platform=Win64', "-clientconfig=$Config",
	'-build', '-cook', '-stage', '-pak', '-iostore', '-compressed', '-prereqs',
	'-archive', "-archivedirectory=$dist", '-nop4', '-utf8output', '-unattended', '-nocompileeditor',
	"-UbtArgs=-NoHotReloadFromIDE", "-log=$logDir\package.log"
) 'El empaquetado'

$exe = Get-ChildItem $dist -Recurse -Filter 'CenizaYLuz*.exe' | Select-Object -First 1
if (-not $exe) { Fail "No se encontro el .exe en $dist." }

# The fonts are under the SIL Open Font License: its text must travel with the game.
$licences = Join-Path $exe.DirectoryName 'Licencias'
New-Item -ItemType Directory -Force -Path $licences | Out-Null
foreach ($font in 'Philosopher', 'AtkinsonHyperlegibleNext')
{
	$ofl = Join-Path $RepoRoot "Art\fonts\$font\OFL.txt"
	if (-not (Test-Path $ofl -PathType Leaf)) { Fail "Falta la licencia de la fuente $font ($ofl)." }
	Copy-Item $ofl (Join-Path $licences "$font-OFL.txt") -Force
}
$sizeMB = [math]::Round(((Get-ChildItem $dist -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), 1)
Write-Host "Paquete listo: $($exe.FullName) ($sizeMB MB)" -ForegroundColor Green
