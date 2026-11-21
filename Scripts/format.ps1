# Formats the C++ sources with clang-format and the repository .clang-format.
#   ./Scripts/format.ps1          rewrites the files
#   ./Scripts/format.ps1 -Check   only checks; non-zero exit code if a file needs formatting
param([switch]$Check)
. "$PSScriptRoot/Common.ps1"

function Find-ClangFormat
{
	$onPath = Get-Command clang-format -ErrorAction SilentlyContinue
	if ($onPath) { return $onPath.Source }
	$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
	if (Test-Path $vswhere)
	{
		foreach ($vs in & $vswhere -products * -property installationPath)
		{
			$candidate = Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang-format.exe'
			if (Test-Path $candidate) { return $candidate }
		}
	}
	Fail 'No se encontro clang-format. Instala el componente "Herramientas de C++ Clang" de Visual Studio o pon clang-format en el PATH.'
}

$clang = Find-ClangFormat
$files = Get-ChildItem (Join-Path $RepoRoot 'Source') -Recurse -File -Include *.h, *.cpp
if (-not $files) { Write-Host 'No hay archivos C++.'; exit 0 }

$bad = @()
foreach ($f in $files)
{
	if ($Check)
	{
		& $clang --dry-run --Werror "--style=file:$RepoRoot\.clang-format" $f.FullName 2>$null
		if ($LASTEXITCODE -ne 0) { $bad += $f.FullName.Substring($RepoRoot.Length + 1) }
	}
	else
	{
		Invoke-Checked $clang @('-i', "--style=file:$RepoRoot\.clang-format", $f.FullName) "clang-format en $($f.Name)"
	}
}

if ($Check)
{
	if ($bad.Count -gt 0)
	{
		Write-Host 'Archivos sin formato:' -ForegroundColor Red
		$bad | ForEach-Object { Write-Host "  $_" }
		Fail 'Ejecuta ./Scripts/format.ps1 para corregirlos.'
	}
	Write-Host "Formato correcto ($($files.Count) archivos)." -ForegroundColor Green
}
else
{
	Write-Host "Formateados $($files.Count) archivos." -ForegroundColor Green
}
