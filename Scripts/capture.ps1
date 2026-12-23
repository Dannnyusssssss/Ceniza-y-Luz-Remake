# Runs the game in -game mode (Development) on a look-test map with the fixed camera, takes a HighResShot at the
# requested quality and, optionally, a 30 s CSV performance profile. Output: %LOCALAPPDATA%\CenizaYLuz-Dev\Captures\
#   ./Scripts/capture.ps1 -Quality Low
#   ./Scripts/capture.ps1 -Quality Epic -ShadowMethod Maps -Profile   force virtual shadow maps on (Virtual) or off (Maps) to compare
#   ./Scripts/capture.ps1 -Quality Epic -Route 1 -Profile
#   ./Scripts/capture.ps1 -Quality Epic -Route 1 -Camera Twins    fixed map camera by tag (Cam_<Camera>; Hero = default camera, no switch)
#   ./Scripts/capture.ps1 -Camera CiroFace -Pose Ciro:A_Attack3@0.2 -Expression Alba:1 -Prefix D_   freeze a clip time / face cell
#   ./Scripts/capture.ps1 -Quality Epic -Route Both -Profile -Width 2560 -Height 1440
#   ./Scripts/capture.ps1 -Quality Epic -Map Bosque -Camera Puzzle -Prefix H4_   a zone map (build_zones.py); -Camera Hero = the player's view
#   ./Scripts/capture.ps1 -Quality Epic -Enemies -Prefix H3_    enemies, projectile and lock-on marker spawned at run time on L_LookTest (needs ./Scripts/import.ps1 -Script build_enemy_shots.py first; no definitive map is touched): <Prefix>Enemies_<Quality>_lineup|windup|dissolve|hit.png
param(
	[ValidateSet('Low', 'Medium', 'High', 'Epic')][string]$Quality = 'Epic',
	[ValidateSet('1', '2', 'Both')][string]$Route = 'Both',
	[switch]$Profile,
	[int]$ProfileSeconds = 30,
	[ValidateRange(640, 7680)][int]$Width = 2560,
	[ValidateRange(360, 4320)][int]$Height = 1440,
	[int]$WarmupSeconds = 25,
	[ValidatePattern('^[A-Za-z0-9_]+$')][string]$Camera = 'Hero',
	[ValidatePattern('^$|^[A-Za-z]+:A_[A-Za-z0-9]+@[0-9.]+$')][string]$Pose = '',
	[ValidatePattern('^$|^[A-Za-z]+:[0-9]$')][string]$Expression = '',
	[ValidatePattern('^[A-Za-z0-9_]*$')][string]$Prefix = '',
	[ValidateSet('Alba', 'Ciro')][string]$Character = 'Alba',
	[switch]$Enemies,
	[ValidateSet('', 'Lumbre', 'Bosque')][string]$Map = '',
	[ValidateSet('Default', 'Virtual', 'Maps')][string]$ShadowMethod = 'Default'
)
. "$PSScriptRoot/Common.ps1"

$ue = Get-UERoot
$exe = Join-Path $ue 'Engine\Binaries\Win64\UnrealEditor.exe'
$outDir = Get-OutputDir 'Captures'
$logDir = Get-OutputDir 'Logs'
$level = @{ Low = 0; Medium = 1; High = 2; Epic = 3 }[$Quality]
$resQuality = @(67, 77, 87, 100)[$level]
$maps = @{ '1' = 'L_LookTest'; '2' = 'L_LookTest_Mat'; 'E' = 'L_EnemyShots'; 'Z' = "L_$Map" }
$mapDirs = @{ '1' = '/Game/Maps'; '2' = '/Game/Maps'; 'E' = '/Game/Developers/EnemyShots'; 'Z' = '/Game/Maps' }
$routes = if ($Enemies) { @('E') } elseif ($Map) { @('Z') } elseif ($Route -eq 'Both') { @('1', '2') } else { @($Route) }

# Quality groups of the engine (sg.*); the map and the camera come from the project.
$groups = 'ViewDistance', 'AntiAliasing', 'Shadow', 'GlobalIllumination', 'Reflection', 'PostProcess', 'Texture', 'Effects', 'Foliage', 'Shading'
$quals = ($groups | ForEach-Object { "sg.${_}Quality $level" }) -join ','

# Console priority: wins over the value of the quality group. Only for comparisons.
$shadowCmd = switch ($ShadowMethod) { 'Virtual' { ',r.Shadow.Virtual.Enable 1' } 'Maps' { ',r.Shadow.Virtual.Enable 0' } default { '' } }

foreach ($r in $routes)
{
	$name = if ($Enemies) { "${Prefix}Enemies_$Quality" } elseif ($Camera -eq 'Hero') { "${Prefix}Route${r}_$Quality" } else { "${Prefix}Route${r}_${Quality}_$Camera" }
	if ($Map) { $name = "${Prefix}${Map}_${Quality}_$Camera" }
	if ($ShadowMethod -ne 'Default') { $name = "${name}_$ShadowMethod" }
	$shot = Join-Path $outDir "$name.png"
	if ($Enemies) { $shot = Join-Path $outDir "${name}_lineup.png" }
	$log = Join-Path $logDir "capture_$name.log"
	Remove-Item $shot -ErrorAction SilentlyContinue
	$prof = if ($Profile) { $ProfileSeconds } else { 0 }
	$script = if ($Enemies) { 'capture_enemies.py' } else { 'capture_shots.py' }
	$shotArg = if ($Enemies) { (Join-Path $outDir $name) } else { $shot }
	$pyArgs = "$((Join-Path $RepoRoot "Content\Python\$script").Replace('\','/')) $($shotArg.Replace('\','/')) $Width $Height $WarmupSeconds $prof $($mapDirs[$r])/$($maps[$r]).$($maps[$r])$(if ($Camera -ne 'Hero') { " Cam_$Camera" })$(if ($Expression) { " expr=$Expression" })$(if ($Pose) { " pose=$Pose" })"
	$execCmds = "$quals,sg.ResolutionQuality $resQuality,r.ScreenPercentage $resQuality$shadowCmd,py $pyArgs"
	$args = @($ProjectFile, "$($mapDirs[$r])/$($maps[$r])", '-game', '-windowed', "-ResX=$Width", "-ResY=$Height", '-ForceRes',
		'-nosplash', '-NoSound', '-unattended', '-nohmd', "-Character=$Character", "-abslog=$log", "-ExecCmds=$execCmds")

	Write-Host "Capturando $name ($Width x $Height, ruta $r)..."
	$sw = [Diagnostics.Stopwatch]::StartNew()
	$p = Start-Process -FilePath $exe -ArgumentList ($args | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }) -PassThru
	$limit = ($WarmupSeconds + $prof + 120) * 1000
	if (-not $p.WaitForExit($limit))
	{
		$p.Kill()
		Fail "La captura $name no termino en el tiempo previsto; revisa $log"
	}

	if (-not (Test-Path $shot)) { Fail "No se genero $shot. Revisa $log" }
	Write-Host "  Imagen: $shot ($([math]::Round((Get-Item $shot).Length / 1KB)) KB)"

	if ($Profile)
	{
		$csv = Get-ChildItem (Join-Path $RepoRoot 'Saved\Profiling\CSV') -Filter '*.csv' -ErrorAction SilentlyContinue |
			Where-Object { $_.LastWriteTime -gt (Get-Date).AddSeconds(-($sw.Elapsed.TotalSeconds + 5)) } |
			Sort-Object LastWriteTime | Select-Object -Last 1
		if (-not $csv) { Fail "No se genero el CSV de rendimiento de $name. Revisa $log" }
		$dest = Join-Path $outDir "$name.csv"
		Copy-Item $csv.FullName $dest -Force
		$rows = Import-Csv $dest | Where-Object { $d = 0.0; [double]::TryParse([string]$_.FrameTime, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$d) }
		$cols = 'FrameTime', 'GameThreadTime', 'RenderThreadTime', 'GPUTime'
		# Skip the first 2 s of the profile (state changes right after starting the capture).
		$rows = @($rows | Select-Object -Skip 60)
		foreach ($c in $cols)
		{
			if (-not ($rows[0].PSObject.Properties.Name -contains $c)) { continue }
			$v = @($rows | ForEach-Object { [double]::Parse([string]$_.$c, [Globalization.CultureInfo]::InvariantCulture) } | Sort-Object)
			$avg = [math]::Round(($v | Measure-Object -Average).Average, 2)
			$p95 = [math]::Round($v[[int][math]::Floor(($v.Count - 1) * 0.95)], 2)
			Write-Host ("  {0,-17} media {1,6} ms   p95 {2,6} ms   ({3} cuadros)" -f $c, $avg, $p95, $v.Count)
		}
	}
}
Write-Host 'Capturas terminadas.' -ForegroundColor Green
