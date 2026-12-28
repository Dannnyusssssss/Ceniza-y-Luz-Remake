# Builds the Blender models from Art/scripts (Blender in --background), saves Art/source/*.blend, exports
# Art/export/*.fbx (+ textures) and checks every FBX against the budget. Logs, reports and previews go to
# %LOCALAPPDATA%\CenizaYLuz-Dev\ (Logs\art_<model>.log, Logs\art_<model>.json, previews\hito2\B\).
#   ./Scripts/art.ps1                     every model, in order: Alba, Ciro, Blade, Dummy, Anims, then the enemies
#   ./Scripts/art.ps1 -Only Ciro          one model (Alba | Ciro | Blade | Dummy | Anims | Brumilla | Acechador |
#                                         Coloso | Tirador | Projectile)
#                                         Anims (the shared A_* clips) needs alba.blend and ciro.blend
#                                         Each enemy exports SK_<Name>.fbx and its clips A_<Name>_<Clip>.fbx;
#                                         Projectile exports SM_TiradorProjectile.fbx. Enemy previews: previews\hito3\B\
#   ./Scripts/art.ps1 -Only Oren          Hito 4 D: Oren | LumbreProps (previews\hito4\D\); Oren is rebuilt with
#                                         the twins' tools and its own painted textures (Hito 5.5), about 2 min
#   ./Scripts/art.ps1 -Only Nature        Hito 4.5 C: tree, grass and hills with their LODs (previews\hito45\C\)
#   ./Scripts/art.ps1 -Only Village       Hito 4.5 D: wall, house, stall, lantern, curbs, shrub, flowers (previews\hito45\D1\)
#   ./Scripts/art.ps1 -Only Sanctuary     Hito 4.5 D2: Sanctuary (columns, altar, crystals, well, gates) | Forest (rocks, ruins,
#                                         standing stone, mushrooms, flowers) | Puzzles (signpost, mural, switch stone,
#                                         push block, fixed stone) | Trees (B and C) | Houses (B, C, D) |
#                                         NpcAnims (A_NpcIdle; needs alba.blend) (previews\hito45\D2\). These export only the
#                                         FBX whose geometry changed, and so does Nature
#   ./Scripts/art.ps1 -Only Swamp         Hito 5 D: Swamp (trees, roots, reeds, lily pads, shore, puzzle torch, ability shrine) |
#                                         Cave (walls, ceiling, cracks, prism, crystals, barrier, shadow gate) (previews\hito5\D\)
#   ./Scripts/art.ps1 -Only Guardian      Hito 5 G: SK_Guardian and SK_GuardianArmor (painted textures), ground spike, flying
#                                         shard and the clips A_Guardian_*; always built from scratch, about 5 min (previews\hito5\G\)
#   ./Scripts/art.ps1 -Only SkillAnims    Hito 5 G: A_Air (dash and airborne) and A_Pulse (torso layer), shared by the twins; needs
#                                         alba.blend and ciro.blend and never writes the other clips (previews\hito5\G2\)
#   ./Scripts/art.ps1 -Only Coloso        Hito 5.5: SK_Coloso with painted textures (T_Coloso_Color, _Masks, _Normal) and its clips;
#                                         always built from scratch, about 3 min (previews\hito55\B\)
#   ./Scripts/art.ps1 -Only Brumilla      Hito 5.5: Brumilla | Acechador | Tirador, painted like the Coloso (T_<Name>_Color, _Masks,
#                                         _Normal) and their clips; always built from scratch, 1 to 4 min each (previews\hito55\D\)
#   ./Scripts/art.ps1 -Only Ilse          Hito 5.5: Ilse | Teo | Mara, each one with its own mesh, face and painted textures
#                                         (T_<Name>_Body, _Hair, _Face), about 2 min each (previews\hito55\D\)
#   ./Scripts/art.ps1 -Only Interface     Hito 6: logo, panels, icons and input prompts (Art/export/ui/T_UI_*.png), about 1 min;
#                                         contact sheets in Captures\ (ui_lamina_*.png). Needs Art/fonts/Philosopher
#   ./Scripts/art.ps1 -PreviewsOnly       only renders the previews from the existing .blend files
#   ./Scripts/art.ps1 -NoPreviews         builds and exports without rendering previews
#   ./Scripts/art.ps1 -OutRoot <dir>      writes .blend/FBX/textures under <dir>\Art\... instead of the repo (trials)
# Models listed in $HandEdited were retouched by hand: their .blend is exported as is, never regenerated.
# Fails with a non-zero exit code if Blender fails or a model breaks its budget or checks.
param(
	[ValidateSet('Alba', 'Ciro', 'Blade', 'Dummy', 'Anims', 'Brumilla', 'Acechador', 'Coloso', 'Tirador', 'Projectile', 'Oren', 'Ilse', 'Teo', 'Mara', 'LumbreProps', 'Nature', 'Village', 'Sanctuary', 'Forest', 'Puzzles', 'Trees', 'Houses', 'Swamp', 'Cave', 'Guardian', 'NpcAnims', 'SkillAnims', 'Interface')]
	[string[]]$Only = @('Alba', 'Ciro', 'Blade', 'Dummy', 'Anims', 'Brumilla', 'Acechador', 'Coloso', 'Tirador', 'Projectile', 'Oren', 'Ilse', 'Teo', 'Mara', 'LumbreProps', 'Nature', 'Village', 'Sanctuary', 'Forest', 'Puzzles', 'Trees', 'Houses', 'Swamp', 'Cave', 'Guardian', 'NpcAnims', 'SkillAnims', 'Interface'),
	[switch]$PreviewsOnly,
	[switch]$NoPreviews,
	[string]$PreviewDir = '',
	[string]$OutRoot = ''
)
. "$PSScriptRoot/Common.ps1"

# Models whose .blend was retouched by hand (export only). Empty: everything comes from the scripts.
$HandEdited = @()

$blender = Get-BlenderExe
$entry = Join-Path $RepoRoot 'Art\scripts\build.py'
if (-not (Test-Path $entry -PathType Leaf)) { Fail "No existe $entry." }
$logDir = Get-OutputDir 'Logs'
$enemyModels = @('Brumilla', 'Acechador', 'Coloso', 'Tirador', 'Projectile')
$lumbreModels = @('Oren', 'LumbreProps')  # Hito 4 D
$folkModels = @('Ilse', 'Teo', 'Mara')  # Hito 5.5
$sceneryModels = @('Sanctuary', 'Forest', 'Puzzles', 'Trees', 'Houses', 'NpcAnims')  # Hito 4.5 D2
$zoneModels = @('Swamp', 'Cave')  # Hito 5 D
$interfaceEntry = Join-Path $RepoRoot 'Art\scripts\ui\build_ui.py'  # Hito 6
$paintedModels = @('Brumilla', 'Acechador', 'Coloso', 'Tirador')  # Hito 5.5: painted textures, no region colours
$customPreviewDir = -not [string]::IsNullOrWhiteSpace($PreviewDir)
if ($customPreviewDir) { New-Item -ItemType Directory -Force -Path $PreviewDir | Out-Null }

$failed = @()
foreach ($model in $Only)
{
	if (-not $customPreviewDir)
	{
		$PreviewDir = if ($model -eq 'Interface') { Get-OutputDir 'Captures' } elseif ($model -eq 'Coloso') { Get-OutputDir 'previews\hito55\B' } elseif ($paintedModels -contains $model -or $folkModels -contains $model) { Get-OutputDir 'previews\hito55\D' } elseif ($enemyModels -contains $model) { Get-OutputDir 'previews\hito3\B' } elseif ($lumbreModels -contains $model) { Get-OutputDir 'previews\hito4\D' } elseif ($model -eq 'Nature') { Get-OutputDir 'previews\hito45\C' } elseif ($model -eq 'Village') { Get-OutputDir 'previews\hito45\D1' } elseif ($sceneryModels -contains $model) { Get-OutputDir 'previews\hito45\D2' } elseif ($zoneModels -contains $model) { Get-OutputDir 'previews\hito5\D' } elseif ($model -eq 'Guardian') { Get-OutputDir 'previews\hito5\G' } elseif ($model -eq 'SkillAnims') { Get-OutputDir 'previews\hito5\G2' } else { Get-OutputDir 'previews\hito2\B' }
	}
	$mode = if ($PreviewsOnly) { 'previews' } elseif ($HandEdited -contains $model) { 'export' } else { 'generate' }
	$log = Join-Path $logDir "art_$($model.ToLower()).log"
	$report = Join-Path $logDir "art_$($model.ToLower()).json"
	Remove-Item $report -ErrorAction SilentlyContinue
	$errLog = Join-Path $logDir "art_$($model.ToLower()).err.log"
	$blArgs = @('--background', '--factory-startup', '--python-exit-code', '1', '--python', $entry, '--',
		'--model', $model, '--mode', $mode, '--repo', $RepoRoot, '--report', $report)
	if ($model -eq 'Interface')
	{
		# Flat images: its own entry point, always rebuilt; the light sheet uses a capture of Lumbre if there is one.
		$blArgs = @('--background', '--factory-startup', '--python-exit-code', '1', '--python', $interfaceEntry, '--',
			'--repo', $RepoRoot, '--report', $report)
		$photo = Get-ChildItem (Join-Path $OutputRoot 'Captures') -Filter '*_Lumbre_High_Hero.png' -ErrorAction SilentlyContinue |
			Sort-Object Name | Select-Object -First 1
		if ($photo) { $blArgs += @('--photo', $photo.FullName) }
	}
	if (-not $NoPreviews -or $PreviewsOnly) { $blArgs += @('--previews', $PreviewDir) }
	if (-not [string]::IsNullOrWhiteSpace($OutRoot)) { $blArgs += @('--out', $OutRoot) }

	Write-Host "Blender: $model ($mode) (log: $log)..."
	$quoted = $blArgs | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }
	$p = Start-Process -FilePath $blender -ArgumentList $quoted -NoNewWindow -Wait -PassThru `
		-RedirectStandardOutput $log -RedirectStandardError $errLog
	$exit = $p.ExitCode

	if (-not (Test-Path $report))
	{
		Select-String -Path $log, $errLog -Pattern 'Traceback|Error' | Select-Object -First 20 | ForEach-Object { Write-Host "  $($_.Line)" }
		$failed += $model
		Write-Host "  $model fallo sin informe (codigo $exit). Revisa $log" -ForegroundColor Red
		continue
	}
	$r = Get-Content $report -Raw -Encoding UTF8 | ConvertFrom-Json
	$props = $r.PSObject.Properties.Name
	if ($mode -ne 'previews' -and $model -ne 'Anims' -and $props -contains 'triangles')
	{
		$size = if ($props -contains 'blade_length_cm') { "largo $($r.blade_length_cm) cm" } else { "alto $($r.size_cm.z) cm" }
		Write-Host ("  triangulos {0}  huesos {1}  materiales {2} ({3})  {4}" -f $r.triangles, $r.bones,
			@($r.materials).Count, (@($r.materials) -join ', '), $size)
		if ($props -contains 'regions_used')
		{
			Write-Host ("  esquinas con region no valida: {0} de {1}; regiones usadas: {2}" -f $r.invalid_region_corners, $r.corners,
				(@($r.regions_used) -join ' '))
		}
		if ($props -contains 'vertex_split') { Write-Host "  vertices $($r.vertex_split.vertices); tras partirlos por normal, UV y color: $($r.vertex_split.split)" }
		if ($props -contains 'textures')
		{
			foreach ($t in @($r.textures)) { Write-Host "  textura $($t.file): $($t.size -join ' x ')" }
		}
		if ($props -contains 'same_skeleton_as_alba') { Write-Host "  mismo esqueleto que Alba (lista y orden): $($r.same_skeleton_as_alba)" }
		if ($props -contains 'same_skeleton_as_twins') { Write-Host "  mismo esqueleto que los gemelos (lista, orden y pose): $($r.same_skeleton_as_twins), diferencia $($r.rest_pose_max_diff_cm) cm" }
	}
	if (($enemyModels -contains $model -or $model -eq 'Guardian') -and $props -contains 'clips')
	{
		foreach ($c in $r.clips.PSObject.Properties)
		{
			$v = $c.Value
			$vp = $v.PSObject.Properties.Name
			$line = "  {0}: {1} fotogramas ({2} s)" -f $c.Name, $v.frames, $v.seconds
			if ($vp -contains 'csv_seconds') { $line += "; CSV $($v.csv_seconds) s" }
			if ($vp -contains 'loop' -and $v.loop) { $line += '; ciclo' }
			if ($vp -contains 'impact_frame') { $line += "; impacto f$($v.impact_frame), fin de Active f$($v.active_end_frame)" }
			if ($vp -contains 'fbx_frames') { $line += "; FBX $($v.fbx_frames) fotogramas" }
			if ($vp -contains 'mesh_lowest_cm') { $line += "; punto mas bajo $($v.mesh_lowest_cm) cm" }
			if ($vp -contains 'foot_slip_cm') { $line += "; pies: patinan $($v.foot_slip_cm) cm por fotograma" }
			if ($vp -contains 'fists_above_ground_cm') { $line += "; punos sobre el suelo, fotograma a fotograma: $($v.fists_above_ground_cm -join ', ') cm" }
			if ($vp -contains 'strike_cm') { $line += "; golpe: $($v.strike_before_cm) cm al acabar el aviso y $($v.strike_cm -join ', ') en Active" }
			if ($vp -contains 'fists_cm') { $line += "; punos en ($($v.fists_cm[0] -join ', ')) y ($($v.fists_cm[1] -join ', ')), dano a $($v.damage_disc_cm[0]) cm con radio $($v.damage_disc_cm[1])" }
			Write-Host $line
		}
	}
	if ($model -eq 'LumbreProps' -and $props -contains 'props')  # Hito 4 D
	{
		foreach ($q in $r.props.PSObject.Properties)
		{
			$v = $q.Value
			Write-Host ("  {0}: triangulos {1}  materiales {2} ({3})  tamano {4} cm" -f $q.Name, $v.triangles, @($v.materials).Count,
				(@($v.materials) -join ', '), ($v.size_cm -join ' x '))
		}
	}
	if (@('Nature', 'Village', 'Sanctuary', 'Forest', 'Puzzles', 'Trees', 'Houses', 'Swamp', 'Cave') -contains $model -and $props -contains 'props')  # Hito 4.5 C y D
	{
		foreach ($q in $r.props.PSObject.Properties)
		{
			$v = $q.Value
			if ($v.PSObject.Properties.Name -notcontains 'normal_error_deg') { continue }
			Write-Host ("  {0}: triangulos {1}  materiales {2}  tamano {3} cm  normales tras el FBX: {4} grados de media" -f $q.Name,
				$v.triangles, (@($v.materials) -join ', '), ($v.size_cm -join ' x '), $v.normal_error_deg.mean)
		}
		if ($props -contains 'written') { Write-Host "  FBX escritos (los demas no cambian): $(@($r.written) -join ', ')" }
	}
	if ($model -eq 'Guardian' -and $props -contains 'props')  # Hito 5 G
	{
		foreach ($q in $r.props.PSObject.Properties)
		{
			Write-Host ("  {0}: triangulos {1}  materiales {2}  de ({3}) a ({4}) cm" -f $q.Name, $q.Value.triangles, (@($q.Value.materials) -join ', '),
				($q.Value.min_cm -join ', '), ($q.Value.max_cm -join ', '))
		}
		foreach ($t in @($r.textures)) { Write-Host "  textura $($t.file): $($t.size -join ' x '), $($t.mb) MB" }
		Write-Host "  malla y coraza juntas: $($r.total_triangles) triangulos; $($r.bones) huesos"
	}
	if ($model -eq 'Interface' -and $props -contains 'ui')  # Hito 6
	{
		foreach ($q in $r.ui.PSObject.Properties)
		{
			$line = "  $($q.Name): $($q.Value.logical -join ' x ')"
			if ($q.Value.margins) { $line += "; margenes $($q.Value.margins -join ', ')" }
			Write-Host $line
		}
		if ($props -contains 'total_mb') { Write-Host "  total: $($r.total_mb) MB" }
	}
	if ($model -eq 'NpcAnims' -and $props -contains 'clips')
	{
		$v = $r.clips.A_NpcIdle
		Write-Host "  A_NpcIdle: $($v.frames) fotogramas ($($v.seconds) s); pies: se mueven $($v.foot_slide_cm) cm; cierre del bucle: $($v.loop_seam_cm) cm; pelvis: $($v.pelvis_travel_cm) cm"
	}
	if ($model -eq 'SkillAnims' -and $props -contains 'fbx_check')  # Hito 5 G
	{
		foreach ($q in $r.fbx_check.PSObject.Properties)
		{
			$v = $q.Value
			Write-Host "  $($q.Name): $($v.frames) fotogramas; $($v.bones) huesos; $($v.kb) KB; error de pose tras el FBX: $($v.max_pose_error_cm) cm; punto mas bajo $($r.clips.($q.Name).mesh_lowest_cm) cm"
		}
	}
	if ($model -eq 'Anims' -and $props -contains 'clips')
	{
		if ($props -contains 'skeleton_bones')
		{
			Write-Host "  esqueleto comun: $($r.skeleton_bones) huesos; Alba y Ciro iguales: $($r.twins_same_bone_list_and_order)"
		}
		foreach ($c in $r.clips.PSObject.Properties)
		{
			$v = $c.Value
			$vp = $v.PSObject.Properties.Name
			$secs = if ($vp -contains 'seconds') { $v.seconds } else { [math]::Round($v.frames / 30.0, 3) }
			$line = "  {0}: {1} fotogramas ({2} s)" -f $c.Name, $v.frames, $secs
			if ($vp -contains 'stride_m') { $line += "; zancada $($v.stride_m) m, patinaje $($v.stance_slip_cm_s) cm/s" }
			if ($vp -contains 'impact_frame') { $line += "; impacto f$($v.impact_frame) a $($v.impact_tip_azimuth_deg) grados, barrido $($v.hit_window_sweep_deg) grados" }
			if ($vp -contains 'mesh_lowest_cm') { $line += "; punto mas bajo $($v.mesh_lowest_cm) cm" }
			Write-Host $line
		}
	}
	if ($r.PSObject.Properties.Name -contains 'previews') { Write-Host "  vistas previas: $PreviewDir" }
	if (-not $r.ok -or $exit -ne 0)
	{
		foreach ($e in @($r.errors)) { Write-Host "  ERROR: $e" -ForegroundColor Red }
		$failed += $model
	}
}
if ($failed.Count -gt 0) { Fail "Fallaron: $($failed -join ', '). Revisa los logs en $logDir" }
Write-Host 'Arte generado y comprobado.' -ForegroundColor Green
