# Shared helpers for the project scripts. Dot-source it: . "$PSScriptRoot/Common.ps1"
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$script:RepoRoot = Split-Path -Parent $PSScriptRoot
$script:ProjectFile = Join-Path $RepoRoot 'CenizaYLuz.uproject'

# Logs, reports, captures and packages that must not live inside the repository.
$script:OutputRoot = Join-Path $env:LOCALAPPDATA 'CenizaYLuz-Dev'

function Fail([string]$Message)
{
	Write-Host "ERROR: $Message" -ForegroundColor Red
	exit 1
}

function Get-UERoot
{
	if ([string]::IsNullOrWhiteSpace($env:UE_ROOT))
	{
		Fail 'Falta la variable de entorno UE_ROOT (carpeta de Unreal Engine, por ejemplo C:\Program Files\Epic Games\UE_5.8).'
	}
	$root = $env:UE_ROOT.Trim('"')
	if (-not (Test-Path (Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe')))
	{
		Fail "UE_ROOT apunta a '$root', pero ahi no esta Engine\Binaries\Win64\UnrealEditor-Cmd.exe."
	}
	return $root
}

function Get-BlenderExe
{
	if ([string]::IsNullOrWhiteSpace($env:BLENDER_EXE))
	{
		Fail 'Falta la variable de entorno BLENDER_EXE (ruta completa de blender.exe).'
	}
	$exe = $env:BLENDER_EXE.Trim('"')
	if (-not (Test-Path $exe -PathType Leaf))
	{
		Fail "BLENDER_EXE apunta a '$exe', pero ese archivo no existe."
	}
	return $exe
}

function Get-OutputDir([string]$Name)
{
	$dir = Join-Path $OutputRoot $Name
	New-Item -ItemType Directory -Force -Path $dir | Out-Null
	return $dir
}

function Invoke-Checked([string]$Exe, [string[]]$Arguments, [string]$What)
{
	& $Exe @Arguments
	if ($LASTEXITCODE -ne 0)
	{
		Fail "$What fallo (codigo $LASTEXITCODE)."
	}
}
