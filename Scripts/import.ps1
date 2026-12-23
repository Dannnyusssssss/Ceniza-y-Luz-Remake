# Imports assets and builds the test content by running Python scripts inside the editor (UnrealEditor-Cmd).
#   ./Scripts/import.ps1                     everything (Content/Python/import_all.py)
#   ./Scripts/import.ps1 -Script build_looktest.py
#   ./Scripts/import.ps1 -Art                only the FBX of Art/export (Alba, Blade) with their materials (Content/Python/import_art.py)
#   ./Scripts/import.ps1 -Lumbre              only the Lumbre characters and props (import_lumbre.py) and the environment materials and
#                                            fireflies (build_lumbre_materials.py); needs the master materials and the twins
#   ./Scripts/import.ps1 -DataOnly           validates Data/*.csv and imports DataTables and the String Table (Content/Python/import_data.py)
# Fails with a non-zero exit code if the editor fails or the log has errors.
param(
	[switch]$DataOnly,
	[switch]$Art,
	[switch]$Lumbre,
	[ValidatePattern('^[A-Za-z0-9_]+\.py$')][string]$Script = 'import_all.py'
)
. "$PSScriptRoot/Common.ps1"

if ($DataOnly)
{
	# Validates Data/*.csv and imports DataTables + String Table (CENIZA_DATA_DIR replaces the data folder).
	$Script = 'import_data.py'
}

if ($Art)
{
	# FBX from Blender (Art/export) -> SK_Alba, SKEL_Twins, SM_Blade, face atlas and materials; needs the master materials.
	$Script = 'import_art.py'
}

$scripts = @($Script)
if ($Lumbre) { $scripts = @('import_lumbre.py', 'build_lumbre_materials.py') }

$ue = Get-UERoot
$cmd = Join-Path $ue 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
foreach ($s in $scripts)
{
	$py = Join-Path $RepoRoot "Content\Python\$s"
	if (-not (Test-Path $py -PathType Leaf)) { Fail "No existe el script $py." }
	$logFile = Join-Path (Get-OutputDir 'Logs') 'import.log'

	Write-Host "Importando con $s (log: $logFile)..."
	& $cmd $ProjectFile -run=pythonscript "-script=$py" -unattended -nosplash -NoSound -nopause "-abslog=$logFile" | Out-Null
	$exit = $LASTEXITCODE

	# Real errors only: Python exceptions and engine lines with the Error verbosity.
	$errors = @(Select-String -Path $logFile -Pattern 'Traceback|: Error: |LogPython: Error' | Select-Object -ExpandProperty Line)
	if ($errors.Count -gt 0)
	{
		$errors | Select-Object -First 25 | ForEach-Object { Write-Host "  $_" }
		Fail "La importacion tiene $($errors.Count) errores en el log."
	}
	if ($exit -ne 0) { Fail "El editor termino con codigo $exit. Revisa el log: $logFile" }
}
Write-Host 'Importacion correcta.' -ForegroundColor Green
