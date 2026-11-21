# Runs the Automation tests without a window. Returns a non-zero exit code if any test fails.
#   ./Scripts/test.ps1                         all project tests (CenizaYLuz.*)
#   ./Scripts/test.ps1 -Filter CenizaYLuz.Logic
param([string]$Filter = 'CenizaYLuz')
. "$PSScriptRoot/Common.ps1"

if ($Filter -notmatch '^[A-Za-z0-9_.]+$') { Fail "Filtro de tests no valido: '$Filter'." }

$ue = Get-UERoot
$cmd = Join-Path $ue 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$reportDir = Get-OutputDir 'TestReport'
$logFile = Join-Path (Get-OutputDir 'Logs') 'test.log'
Remove-Item (Join-Path $reportDir 'index.json') -ErrorAction SilentlyContinue

Write-Host "Ejecutando tests '$Filter' (informe en $reportDir)..."
& $cmd $ProjectFile "-ExecCmds=Automation RunTests $Filter" '-TestExit=Automation Test Queue Empty' `
	-unattended -nullrhi -nosplash -NoSound -nopause "-ReportExportPath=$reportDir" "-abslog=$logFile" | Out-Null

$index = Join-Path $reportDir 'index.json'
if (-not (Test-Path $index)) { Fail "No se genero el informe de tests (ningun test coincide con '$Filter' o el editor fallo). Revisa el log: $logFile" }

# The report is UTF-8 with a BOM on some engine versions.
$report = [System.IO.File]::ReadAllText($index, [System.Text.Encoding]::UTF8) | ConvertFrom-Json
$passed = [int]$report.succeeded + [int]$report.succeededWithWarnings
$failed = [int]$report.failed
$total = @($report.tests).Count

foreach ($t in $report.tests)
{
	if ($t.state -ne 'Success')
	{
		Write-Host "  FALLA: $($t.fullTestPath)" -ForegroundColor Red
		foreach ($e in $t.entries) { if ($e.event.type -eq 'Error') { Write-Host "    $($e.event.message)" } }
	}
}

Write-Host "Tests: $total en total, $passed correctos, $failed fallidos."
if ($total -eq 0) { Fail "No se encontro ningun test con el filtro '$Filter'." }
if ($failed -gt 0) { Fail 'Hay tests fallidos.' }
Write-Host 'Tests correctos.' -ForegroundColor Green
