# Runs the game in -game mode (Development) on a look-test map with the fixed camera, takes a HighResShot at the
# requested quality and, optionally, a 30 s CSV performance profile. Output: %LOCALAPPDATA%\CenizaYLuz-Dev\Captures\
#   ./Scripts/capture.ps1 -Quality Low
#   ./Scripts/capture.ps1 -Quality Epic -ShadowMethod Maps -Profile   force virtual shadow maps on (Virtual) or off (Maps) to compare
#   ./Scripts/capture.ps1 -Quality Epic -Route 1 -Profile
#   ./Scripts/capture.ps1 -Quality Epic -Route 1 -Camera Twins    fixed map camera by tag (Cam_<Camera>; Hero = default camera, no switch)
#   ./Scripts/capture.ps1 -Camera CiroFace -Pose Ciro:A_Attack3@0.2 -Expression Alba:1 -Prefix D_   freeze a clip time / face cell
#   ./Scripts/capture.ps1 -Quality Epic -Route Both -Profile -Width 2560 -Height 1440
#   ./Scripts/capture.ps1 -Quality Epic -Map Bosque -Camera Puzzle -Prefix H4_   a zone map (build_zones.py); -Camera Hero = the player's view
#   ./Scripts/capture.ps1 -Motion -Map Lumbre -Camera Start -Quality High [-Variant 'var=BandStrength:0','flat=1'] [-Frames 40]
#       temporal stability: consecutive viewport frames with a fixed time step (camera still, then slow turn and advance)
#       and the change between frames by region. Output: Captures\Motion\<name>\ (options: capture_motion.py).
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
	[ValidateSet('', 'Lumbre', 'Bosque', 'Arena')][string]$Map = '',
	[ValidateSet('Default', 'Virtual', 'Maps')][string]$ShadowMethod = 'Default',
	[switch]$Motion,
	[ValidateRange(2, 300)][int]$Frames = 40,
	[ValidatePattern('^[A-Za-z]+=[A-Za-z0-9_.:+=/~-]*$')][string[]]$Variant = @(),
	[ValidatePattern('^[A-Za-z0-9_]*$')][string]$Name = ''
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

# Change between consecutive frames. Luma of each pixel; regions come from mask.png when it exists (red = sky,
# green = ground, blue = the rest), otherwise from thirds of the height.
$flickerCode = @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices; using System.Globalization;
public static class Flicker {
	static byte[] Load(string path, out int w, out int h) {
		using (var b = new Bitmap(path)) {
			w = b.Width; h = b.Height;
			var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
			var a = new byte[w * h * 4]; Marshal.Copy(d.Scan0, a, 0, a.Length); b.UnlockBits(d); return a;
		}
	}
	// Per region (all, sky, ground, rest): mean absolute luma difference and % of pixels over the thresholds 8 and 24.
	public static string Measure(string[] files, string mask, string heat) {
		int w, h; var prev = Load(files[0], out w, out h);
		var region = new byte[w * h];
		bool masked = mask != null && System.IO.File.Exists(mask);
		if (masked) { int mw, mh; var m = Load(mask, out mw, out mh);
			for (int i = 0; i < w * h; i++) { int r = m[i * 4 + 2], g = m[i * 4 + 1], bl = m[i * 4];
				region[i] = (byte)(r > g && r > bl ? 1 : g > r && g > bl ? 2 : 3); } }
		else for (int i = 0; i < w * h; i++) region[i] = (byte)(i / w < h / 3 ? 1 : i / w > h * 3 / 5 ? 2 : 3);
		var sum = new double[4]; var n = new long[4]; var over8 = new long[4]; var over24 = new long[4]; var hits = new int[w * h];
		for (int f = 1; f < files.Length; f++) {
			int cw, ch; var cur = Load(files[f], out cw, out ch);
			for (int i = 0; i < w * h; i++) {
				int p = i * 4;
				int d = Math.Abs((cur[p + 2] * 77 + cur[p + 1] * 150 + cur[p] * 29) - (prev[p + 2] * 77 + prev[p + 1] * 150 + prev[p] * 29)) >> 8;
				int g = region[i];
				sum[0] += d; n[0]++; sum[g] += d; n[g]++;
				if (d > 8) { over8[0]++; over8[g]++; hits[i]++; }
				if (d > 24) { over24[0]++; over24[g]++; }
			}
			prev = cur;
		}
		if (heat != null) {
			// Where it flickers: the last frame darkened, red where pixels changed by more than 8 (brighter = more often).
			var o = new byte[w * h * 4];
			for (int i = 0; i < w * h; i++) { int p = i * 4; int y = (prev[p + 2] * 77 + prev[p + 1] * 150 + prev[p] * 29) >> 10;
				int red = hits[i] == 0 ? y : Math.Min(255, 120 + 270 * hits[i] / (files.Length - 1));
				o[p] = (byte)y; o[p + 1] = (byte)y; o[p + 2] = (byte)red; o[p + 3] = 255; }
			using (var b = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
				var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
				Marshal.Copy(o, 0, d.Scan0, o.Length); b.UnlockBits(d); b.Save(heat, ImageFormat.Png); }
		}
		var names = new[] { "todo", "cielo", "suelo", "resto" }; var s = "";
		for (int g = 0; g < 4; g++) { double c = Math.Max(1, n[g]);
			s += string.Format(CultureInfo.InvariantCulture, "{0}: media {1:F3}  >8 {2:F3}%  >24 {3:F3}%  ({4:F0}% img)|", names[g], sum[g] / c,
				100.0 * over8[g] / c, 100.0 * over24[g] / c, 100.0 * n[g] / Math.Max(1, n[0])); }
		return s + (masked ? "regiones: mascara" : "regiones: tercios");
	}
}
'@

# A paused game gives false pictures and timings (-NoFocusPause should prevent it).
function Assert-NotPaused([string]$Log, [string]$What)
{
	if (Select-String -Path $Log -Pattern 'lost the focus' -Quiet) { Fail "$What no vale: el juego se pauso al perder el foco la ventana. Repite sin tocar otras ventanas; revisa $Log" }
}

if ($Motion)
{
	if (-not $Map -and $Route -eq 'Both') { $Route = '1' }
	$key = if ($Map) { 'Z' } else { $Route }
	$mapName = if ($Map) { $Map } else { "Route$Route" }
	if (-not $Name) { $Name = "${Prefix}${mapName}_${Quality}_$Camera" }
	if (-not $PSBoundParameters.ContainsKey('Width')) { $Width = 1920 }
	if (-not $PSBoundParameters.ContainsKey('Height')) { $Height = 1080 }
	$dir = Join-Path (Get-OutputDir 'Captures') "Motion\$Name"
	New-Item -ItemType Directory -Force -Path $dir | Out-Null
	Get-ChildItem $dir -File | Remove-Item -Force
	$log = Join-Path $logDir "motion_$Name.log"
	$camTag = if ($Camera -eq 'Hero' -and $Map) { 'Cam_Start' } else { "Cam_$Camera" }
	$py = (Join-Path $RepoRoot 'Content\Python\capture_motion.py').Replace('\', '/')
	$pyArgs = "$py $($dir.Replace('\','/')) $Width $Height $WarmupSeconds $Frames $($mapDirs[$key])/$($maps[$key]).$($maps[$key]) $camTag $($Variant -join ' ')"
	$execCmds = "$quals,sg.ResolutionQuality $resQuality,r.ScreenPercentage $resQuality$shadowCmd,py $pyArgs"
	$args = @($ProjectFile, "$($mapDirs[$key])/$($maps[$key])", '-game', '-windowed', "-ResX=$Width", "-ResY=$Height", '-ForceRes',
		'-benchmark', '-fps=60', '-nosplash', '-NoSound', '-unattended', '-nohmd', '-NoFocusPause', "-Character=$Character", "-abslog=$log", "-ExecCmds=$execCmds")
	if ($Variant | Where-Object { $_ -like 'profile=*' }) { $args = @($args | Where-Object { $_ -ne '-benchmark' -and $_ -ne '-fps=60' }) }
	Write-Host "Capturando en movimiento $Name ($Width x $Height, $Quality)..."
	$sw = [Diagnostics.Stopwatch]::StartNew()
	$p = Start-Process -FilePath $exe -ArgumentList ($args | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }) -PassThru
	if (-not $p.WaitForExit(420000)) { $p.Kill(); Fail "La captura $Name no termino en el tiempo previsto; revisa $log" }
	$bad = @(Select-String -Path $log -Pattern 'Traceback|LogPython: Error|CAPTURE motion failed' | Select-Object -First 8 -ExpandProperty Line)
	if ($bad.Count) { $bad | ForEach-Object { Write-Host "  $_" }; Fail "Errores de Python en $log" }
	Assert-NotPaused $log "La captura $name"

	if ($Variant | Where-Object { $_ -like 'profile=*' })
	{
		$csv = Get-ChildItem (Join-Path $RepoRoot 'Saved\Profiling\CSV') -Filter '*.csv' -ErrorAction SilentlyContinue |
			Where-Object { $_.LastWriteTime -gt (Get-Date).AddSeconds(-($sw.Elapsed.TotalSeconds + 5)) } | Sort-Object LastWriteTime | Select-Object -Last 1
		if (-not $csv) { Fail "No se genero el CSV. Revisa $log" }
		Copy-Item $csv.FullName (Join-Path $dir 'profile.csv') -Force
		Write-Host "  CSV: $(Join-Path $dir 'profile.csv')"
		return
	}

	# Shot appends a five digit counter to the name it is given.
	Get-ChildItem $dir -Filter '*00000.png' | ForEach-Object { Move-Item $_.FullName (Join-Path $dir ($_.BaseName -replace '00000$', '.png')) -Force }
	Add-Type -TypeDefinition $flickerCode -ReferencedAssemblies System.Drawing
	$lines = @("$Name $Width x $Height $Quality (res $resQuality%) $($Variant -join ' ')")
	foreach ($seq in 'still', 'move')
	{
		$files = @(Get-ChildItem $dir -Filter "${seq}_*.png" | Sort-Object Name | Select-Object -ExpandProperty FullName)
		if ($files.Count -eq 0) { continue }
		# Consecutive for real: the engine frame numbers of the requests must advance one by one.
		$nums = @(Select-String -Path $log -Pattern "CAPTURE frame ${seq}_\d+\.png engine (\d+)" | ForEach-Object { [long]$_.Matches[0].Groups[1].Value })
		$gaps = @(for ($i = 1; $i -lt $nums.Count; $i++) { if ($nums[$i] - $nums[$i - 1] -ne 1) { $i } }).Count
		if ($files.Count -ne $Frames -or $gaps -gt 0) { $lines += "AVISO ${seq}: $($files.Count) de $Frames fotogramas, $gaps saltos" }
		if ($files.Count -lt 2) { continue }
		# A window that stops redrawing (locked or covered screen) repeats one picture: the measure would be worthless.
		if ($seq -eq 'move' -and (Get-FileHash $files[0]).Hash -eq (Get-FileHash $files[-1]).Hash) { $lines += 'AVISO move: fotogramas identicos, repite la captura' }
		$r = [Flicker]::Measure([string[]]$files, (Join-Path $dir 'mask.png'), (Join-Path $dir "heat_$seq.png"))
		$lines += "${seq}: " + ($r -replace '\|', "`n    ")
	}
	$lines | ForEach-Object { Write-Host $_ }
	$lines | Set-Content (Join-Path $dir 'metrics.txt') -Encoding utf8
	return
}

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
		'-nosplash', '-NoSound', '-unattended', '-nohmd', '-NoFocusPause', "-Character=$Character", "-abslog=$log", "-ExecCmds=$execCmds")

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
	Assert-NotPaused $log "La captura $name"
	Write-Host "  Imagen: $shot ($([math]::Round((Get-Item $shot).Length / 1KB)) KB)"

	if ($Profile)
	{
		$csv = Get-ChildItem (Join-Path $RepoRoot 'Saved\Profiling\CSV') -Filter '*.csv' -ErrorAction SilentlyContinue |
			Where-Object { $_.LastWriteTime -gt (Get-Date).AddSeconds(-($sw.Elapsed.TotalSeconds + 5)) } |
			Sort-Object LastWriteTime | Select-Object -Last 1
		if (-not $csv) { Fail "No se genero el CSV de rendimiento de $name. Revisa $log" }
		$dest = Join-Path $outDir "$name.csv"
		Copy-Item $csv.FullName $dest -Force
		# The last lines of the file are the header again and a metadata row ([...]), which can hold a number in any column.
		$rows = Import-Csv $dest | Where-Object { $d = 0.0; -not ([string]@($_.PSObject.Properties)[0].Value).StartsWith('[') -and [double]::TryParse([string]$_.FrameTime, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$d) }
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
