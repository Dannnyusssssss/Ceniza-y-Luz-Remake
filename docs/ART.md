# Arte 3D: personajes, enemigos, objetos y animaciones

Los personajes, los enemigos, la Hoja de Luz, el muñeco de práctica y las animaciones se generan con scripts de
Python de Blender que viven en `Art/scripts/`. Los `.blend` de `Art/source/` y los FBX de `Art/export/` son
resultados: se pueden regenerar en cualquier momento.

## Regenerar

Requisitos: Blender (versión fija del proyecto) y la variable de entorno `BLENDER_EXE` con la ruta completa de
`blender.exe`.

| Comando | Resultado |
|---|---|
| `./Scripts/art.ps1` | Todo, en el orden de la lista `Only` del script: personajes, enemigos, vecinos, objetos, escenario y clips |
| `./Scripts/art.ps1 -Only Ciro` | Un modelo (`Alba`, `Ciro`, `Blade`, `Dummy`, `Anims`, `Brumilla`, `Acechador`, `Coloso`, `Tirador`, `Projectile`) |
| `./Scripts/art.ps1 -Only Sanctuary` | Escenario: `Nature`, `Village`, `Sanctuary`, `Forest`, `Puzzles`, `Trees`, `Houses`; y `NpcAnims`, el reposo de los vecinos |
| `./Scripts/art.ps1 -Only Swamp` | Entorno por zonas: `Swamp` (Ciénaga de Ecos) y `Cave` (Cueva de Prisma) |
| `./Scripts/art.ps1 -Only Guardian` | El Guardián de Cristal, con su coraza, la púa, el fragmento, las texturas y los clips |
| `./Scripts/art.ps1 -Only SkillAnims` | Los clips de habilidad de los gemelos, `A_Air` y `A_Pulse`; no vuelve a escribir los demás |
| `./Scripts/art.ps1 -Only Interface` | Logotipo, piezas e iconos de la interfaz |
| `./Scripts/art.ps1 -NoPreviews` | Sin vistas previas (más rápido) |
| `./Scripts/art.ps1 -PreviewsOnly` | Solo las vistas previas, desde los `.blend` existentes |
| `./Scripts/art.ps1 -OutRoot <carpeta>` | Escribe `.blend`, FBX y texturas en `<carpeta>\Art\...` (pruebas) |
| `./Scripts/art.ps1 -PreviewDir <carpeta>` | Otra carpeta para las vistas previas |

`Anims` necesita `alba.blend` y `ciro.blend` (se generan antes en el orden por defecto). Cada enemigo genera
su malla y sus clips en una sola pasada; sus vistas previas van a una subcarpeta de `previews\` (vistas fijas y una hoja
con fotogramas de cada clip).
Blender se ejecuta en segundo plano. Registros e informes JSON: `%LOCALAPPDATA%\CenizaYLuz-Dev\Logs\art_<modelo>.*`;
vistas previas (Eevee): dentro de `%LOCALAPPDATA%\CenizaYLuz-Dev\previews\`. Nada de eso entra en el repositorio.
El script termina con error si Blender falla o si un modelo no pasa sus comprobaciones.

### Modelos retocados a mano

Si un `.blend` se retoca a mano, se añade su modelo a la lista `$HandEdited` de `Scripts/art.ps1`. A partir de
ahí el script ya no lo regenera: abre el `.blend` tal cual, lo exporta y lo verifica (para `Anims`, exporta cada
acción `A_*` de `anims.blend`).

**Lista actual de `$HandEdited`: vacía** (todo sale de los scripts).

## Archivos

| Fuente | Salida | Contenido |
|---|---|---|
| `Art/scripts/characters/alba.py` | `SK_Alba.fbx`, `T_Alba_Face.png`, `T_Alba_Body.png`, `T_Alba_Hair.png` | Alba |
| `Art/scripts/characters/ciro.py` | `SK_Ciro.fbx`, `T_Ciro_Face.png`, `T_Ciro_Body.png`, `T_Ciro_Hair.png` | Ciro |
| `Art/scripts/props/blade.py` | `SM_Blade.fbx` | La Hoja de Luz |
| `Art/scripts/props/dummy.py` | `SM_Dummy.fbx` | Muñeco de práctica |
| `Art/scripts/characters/anim.py` | `A_Idle.fbx` … `A_Fall.fbx` | Clips compartidos de los gemelos |
| `Art/scripts/characters/skill_anims.py` | `A_Air.fbx`, `A_Pulse.fbx` | Clips de habilidad de los gemelos (`skill_anims.blend`) |
| `Art/scripts/enemies/brumilla.py` | `SK_Brumilla.fbx`, `A_Brumilla_*.fbx`, `T_Brumilla_*.png` | Brumilla |
| `Art/scripts/enemies/acechador.py` | `SK_Acechador.fbx`, `A_Acechador_*.fbx`, `T_Acechador_*.png` | Acechador |
| `Art/scripts/enemies/coloso.py`, `coloso_rig.py`, `coloso_moves.py` | `SK_Coloso.fbx`, `A_Coloso_*.fbx`, `T_Coloso_Color.png`, `T_Coloso_Masks.png`, `T_Coloso_Normal.png` | Coloso de Bruma |
| `Art/scripts/enemies/tirador.py` | `SK_Tirador.fbx`, `A_Tirador_*.fbx`, `T_Tirador_*.png` | Tirador de Ceniza |
| `Art/scripts/enemies/projectile.py` | `SM_TiradorProjectile.fbx` | Bola de brasa del Tirador |
| `Art/scripts/enemies/guardian_*.py` | `SK_Guardian*.fbx`, `SM_Guardian*.fbx`, `T_Guardian*_*.png`, `A_Guardian_*.fbx` | Guardián de Cristal (ver su apartado) |

Los `.blend` de los enemigos son `Art/source/<nombre>.blend` (el proyectil, `tirador_projectile.blend`).

Piezas comunes: `characters/body.py` (cuerpo), `head.py` (cabeza), `hair.py` (peinados), `outfit.py` y
`outfit_ciro.py` (ropa), `lib/skeleton.py` (esqueleto y posturas), `lib/rig.py` (rig de animación por código),
`lib/secondary.py` (movimiento secundario horneado), `lib/facepaint.py` (atlas de la cara), `lib/preview.py`
(vistas previas), `build.py` (punto de entrada y comprobaciones). Alba tiene sus propias piezas, `alba_*.py`: cabeza
esculpida con los ojos hundidos y las pestañas con volumen (`alba_head`), cara pintada (`alba_face`), manos al aire
(`alba_hands`), peinado por masas que se apoyan unas en otras (`alba_hair`), con los mechones de delante en su propia tabla
(`alba_hair_front`) y su textura (`alba_hair_paint`), rosas (`alba_rose`), traje (`alba_outfit`) y pintura de la ropa
(`alba_cloth_paint`); pintan con `lib/paint.py` (trazos, degradados y manchas) y reparten la textura con `lib/atlas.py`.
Para los enemigos: `enemies/enemy_kit.py`
(paleta, pesos por pieza, esqueleto, poses, horneado de clips, exportación y comprobaciones) y `lib/creature.py`
(cuerpos de revolución, tubos con punta, ojos, cejas, bocas y piedras); para la piedra del Coloso, `enemies/stone_sculpt.py`
(bloques, tambores y cantos rodados tallados, con una normal por vértice) y `enemies/stone_paint.py` (pintura y mapas); para la
Brumilla, el Acechador y el Tirador, `enemies/beast_kit.py` (piel de bruma a partir de volúmenes fundidos, mechones, lascas de ceniza,
ojos y piezas de torno), `enemies/beast_paint.py` (pelaje, mechones, marfil, barro y ojos) y `enemies/beast_rig.py` (poses por canales,
clips, exportación, comprobaciones y vistas previas). Herramientas de vista previa que no
exportan nada: `enemies/brumilla_variants.py` (las variantes de diseño de la Brumilla) y `enemies/lineup.py`
(foto de grupo de los enemigos con una silueta de 170 cm; se ejecuta a mano con `--repo` y `--out`).

## Convenciones

- **Escala y ejes:** 1 unidad = 1 cm, +X adelante, +Z arriba. Los FBX se exportan sin escala en ningún nodo; el
  origen de los personajes y del muñeco está en el suelo, entre los pies o en el centro del poste.
- **Nombres:** `SK_` malla con esqueleto, `SM_` malla fija, `A_` animación, `T_` textura; en Unreal, además,
  `SKEL_` esqueleto, `M_` material maestro y `MI_` instancia de material.
- **Objeto del esqueleto:** se llama `Armature`, así Unreal no lo añade como hueso.
- **Materiales (ranuras):** personajes `Body`, `Hair` y `Face`; la Hoja `Blade` y `Hilt`; el muñeco `Body`;
  enemigos y proyectil `Body` y `Glow` (`Glow` lleva todo lo que brilla: ojos, brasas y su brillo blanco; es la
  ranura que se enciende como aviso de ataque). Los colores no van horneados: los pone el material del motor
  según la región. Las excepciones llevan texturas pintadas: los gemelos (ver «Texturas de Alba» y «Texturas de Ciro») y los
  enemigos (ver «Texturas de los enemigos»).

### Regiones en el color de vértice

Cada cara lleva un índice de región en el canal **R** del color de vértice (`R = índice × 16`, en bytes) y un
tono en el canal **G** (255 = normal; menos en caras interiores, como el forro de la capa o del pelo). El canal **B**
vale 255 en lo que no lleva contorno (el globo del ojo y las pestañas de los gemelos) y 0 en lo demás. A = 255.

| Índice | Región | Índice | Región |
|---|---|---|---|
| 0 | Skin | 7 | Cloth |
| 1 | Hair | 8 | Pants |
| 2 | Eyes | 9 | Boots |
| 3 | Iris | 10 | Blade |
| 4 | Outfit | 11 | Hilt |
| 5 | OutfitDark | 12 | Guard |
| 6 | Accent | | |

En los gemelos y la Hoja, el color de cada región es la columna `<Región>Color` de su fila en
`Data/Characters.csv`. El muñeco reutiliza los índices con un significado propio:

| Índice | Parte del muñeco | Color sugerido |
|---|---|---|
| 4 | Paja | `#e3c27a` |
| 5 | Paja oscura | `#c39a52` |
| 6 | Diana (claro) | `#f3e6c8` |
| 7 | Diana (rojo) | `#c8553d` |
| 8 | Madera oscura | `#6b4430` |
| 9 | Cuerda | `#7b4e2f` |
| 11 | Madera | `#8a5a3b` |

En el proyectil (y en cualquier enemigo sin textura), los colores salen de tres columnas de `Data/Enemies.csv`
(`BodyColor`, `AccentColor`, `GlowColor`; el proyectil usa la fila `Tirador`). Mezclas en sRGB:

| Índice | Parte | Color | Ranura |
|---|---|---|---|
| 0 | Brillo del ojo / punto caliente | `#fff8e6` | Glow |
| 1 | Piedra (placas, cuernos, collar) | Body × 0,78 | Body |
| 2 | Ojos (aviso) | Glow | Glow |
| 3 | Pupila y boca | `#1a1226` | Body |
| 4 | Cuerpo | Body | Body |
| 5 | Vientre y bajos | Body × 0,62 | Body |
| 6 | Parte alta, más clara | Body + 22 % hacia blanco | Body |
| 7 | Mechones, máscara, aro del cañón | Accent | Body |
| 8 | Puntas de los mechones | Accent + 35 % hacia blanco | Body |
| 9 | Brasas (núcleo, nudillos, cola, fondo del cañón, proyectil) | Glow | Glow |
| 10 | Colmillos | `#e8dfcf` | Body |
| 11 | Cejas y nariz | Body × 0,45 | Body |
| 12 | Rubor | Body + 35 % hacia `#c070a0` | Body |

### Texturas de los enemigos

Los cuatro enemigos comunes no usan regiones: sus dos ranuras (`Body` y `Glow`) comparten un juego de texturas propio, pintado
punto a punto sobre la malla (`enemies/stone_paint.py`, y `enemies/beast_paint.py` para lo que no es piedra).

| Textura | Espacio | Contenido |
|---|---|---|
| `T_<Nombre>_Color` | sRGB | Pintura con luz de canto y sombra de contacto violeta: piedra, musgo y runas (Coloso); bruma en lengüetas, mechones, lascas, marfil y barro (los demás) |
| `T_<Nombre>_Masks` (mitad de tamaño) | lineal | **R** brillo propio en reposo · **G** brillo que se suma con el aviso de ataque · **B** pulido |
| `T_<Nombre>_Normal` | normales | Relieve fino, con el canal verde hacia abajo |

| Enemigo | Color y normal | Triángulos | Vértices (tras partirlos) |
|---|---|---|---|
| `SK_Brumilla` | 1024² | 11 628 | 5 900 (9 305) |
| `SK_Acechador` | 1024² | 20 970 | 10 639 (16 804) |
| `SK_Tirador` | 1024² | 22 026 | 11 157 (17 516) |
| `SK_Coloso` | 2048² | 23 332 | 11 896 (20 190) |

Las tres de 1024² se pintan al doble y se promedian; por su tamaño tienen tanto detalle por centímetro como el Coloso. Las mallas llevan
una sola normal por vértice y las aristas marcadas van en el mapa de normales: así solo se parten los vértices de las costuras de la
textura y el archivo importado pesa mucho menos que con normales por cara. Las piezas que se destapan al moverse (la chimenea y el fuelle
del Tirador, la boca de la Brumilla, la cola del Acechador) no pintan sombra negra debajo.

### Material de los enemigos en el motor

`Content/Python/build_enemy_materials.py` crea las instancias `MI_<Nombre>_Body`, `_Glow` y `_Outline` de cada enemigo, sobre
`M_Enemy` (colores por región) o sobre `M_EnemyPainted` (texturas pintadas: los enemigos de la lista `PAINTED`). Los dos maestros tienen los mismos parámetros para el juego: `WindupGlow` (aviso), `Dissolve` (ceniza, y de 1 a 0 al
surgir) y `HitFlash` (tinte suave, como mucho al 45 %); el contorno (`M_OutlineEnemy`) lleva `Dissolve`. Nada depende del
tiempo: no parpadea por sí mismo. `CENIZA_ENEMIES=<nombres>` limita el script a esos enemigos sin reescribir los demás.

`M_EnemyPainted`: color sRGB, máscaras lineales y normal con el verde hacia abajo. En reposo brilla `Color × R × GlowRest`
(1,6); el aviso suma `Color × G × GlowPeak` (4,5), tiñe el cuerpo con el color de aviso siguiendo la pintura (`BodyWarn` 0,55)
y enciende un filo (`RimWarn` 2,4). El brillo del pulido es la rugosidad, de 0,85 (mate) a 0,42. El borde en reposo usa
`RimRest` 2 y la normal de la malla, para que la talla no lo rompa.

En los dos:

- **Borde en reposo:** un filo claro y constante en la silueta para separarla del suelo. Se mezcla en el color base, no es
  emisivo: se ve donde da la luz y en sombra el cuerpo sigue oscuro. `RimRest` (4) es la intensidad,
  `RimRestExponent` (3) la estrechez y `RimRestColor` el color del cuerpo mezclado un 70 % con blanco. No parpadea;
  se apaga según sube el aviso de ataque (`WindupGlow`) y no toca la ranura `Glow`.
- **Aviso de ataque:** `BodyWarn` (0,8 en `M_Enemy`) es cuánto se enciende el cuerpo con el aviso.

### Importación de las texturas pintadas

Las texturas de los enemigos (`import_enemies.py`), de Oren (`import_lumbre.py`) y del Guardián (`import_guardian.py`) entran con el
importador clásico desde una copia temporal junto al asset, para que no guarden ninguna carpeta del equipo. Compresión: color
por defecto en sRGB (las de Oren, BC7), `TC_MASKS` y `TC_NORMALMAP` lineales. Si cambia el número de huesos de un enemigo,
`import_enemies.py` sustituye su malla, su esqueleto y sus clips. `CENIZA_LUMBRE=Oren` importa solo a Oren.

### Atlas de la cara

`T_<Personaje>_Face.png`, 2048 × 512, RGBA, sRGB: cuatro celdas cuadradas en horizontal. 0 neutra, 1 ojos
cerrados (parpadeo), 2 esfuerzo o daño, 3 libre (copia de la neutra). RGB es el color del rasgo y A su
cobertura: el material mezcla la piel con RGB según A. Las caras del material `Face` tienen una UV plana que
apunta a la celda 0; para cambiar de expresión se desplaza U en `celda / 4`.

La celda de los gemelos mide 1024 (4096 × 1024 en total). La franja de arriba de cada celda, que siempre tapa el pelo,
lleva pintados el cuello y el escote: van en la ranura `Face` para que la piel tenga el mismo tono que la cara.

### Texturas de Alba

`T_Alba_Body.png` y `T_Alba_Hair.png`, 2048 × 2048, sRGB: ropa, manos y botas, y pelo con rosas y hojas. Cada prenda
tiene su recorte (`ATLAS` en `alba_cloth_paint.py`) y cada masa de pelo usa una tira pintada de la raíz a la punta, con el
brillo en anillo siempre a la misma altura. Las normales del pelo mezclan las de la malla con las del volumen del peinado
(la luz lo recorre en zonas amplias), así que al importar hay que conservar las del FBX. El canal **G** del color de vértice lleva además la oclusión ambiental
calculada en reposo: el material (`M_CharPainted`) multiplica la textura por ese tono. La región sigue en **R**: la usa
el contorno y permite ver a Alba con colores planos (`M_CharBody`) si faltan las texturas. `EdgeAmount` regula el filo de luz
que llega por detrás, desde arriba a la izquierda de la pantalla (0 lo apaga).

### Texturas de Ciro

`T_Ciro_Body.png` y `T_Ciro_Hair.png`, 2048 × 2048, sRGB, con las mismas reglas que las de Alba. Las piezas propias
son `ciro_face.py` (medidas de la cabeza y pintura de la cara), `ciro_hair.py` y `ciro_hair_paint.py` (pelo), `ciro_outfit.py` (ropa
y equipo) y `ciro_cloth_paint.py` (reparto y pintura de la ropa). La construcción de la cabeza, las manos y las costuras es la de
`alba_*.py`: Ciro pone en uso sus tablas con `in_use()` y al terminar deja las de Alba. `outfit_ciro.py` es la ropa anterior y ya no
se usa. Los huesos `scarf_*` se conservan sin pesos: su bufanda nueva no lleva colas.

### Esqueleto común

Alba y Ciro comparten **el mismo esqueleto**: la misma lista de huesos, en el mismo orden y con la misma pose de
referencia (pose A). Por eso un solo juego de animaciones sirve para los dos. La altura de Ciro
(`HeightScale` en `Data/Characters.csv`) la aplica el juego como escala de la malla; su cuerpo mide lo mismo
que el de Alba y el pelo suma unos 5 cm (174,5 cm en total sin escalar).

79 huesos:

- `root` (no deforma, en el suelo), `pelvis`, `spine_01`…`spine_03`, `neck`, `head`.
- Brazos `clavicle`, `upperarm`, `lowerarm`, `hand` y dedos `thumb_01..03`, `index_01..03`, `middle_01..03`
  (anular y meñique siguen a `middle`), con sufijo `_l` / `_r`.
- Piernas `thigh`, `calf`, `foot`, `ball`, con sufijo `_l` / `_r`.
- `weapon_r` (no deforma), hijo de `hand_r`: origen en el centro de la empuñadura, eje X local a lo largo de la
  hoja, Z hacia el filo que sigue a los nudillos e Y como normal de la palma. `SM_Blade` está construida en esos
  ejes: se acopla al hueso sin desplazamiento.
- Pelo: `hair_side_l/r_01..02`, `hair_back_l/c/r_01..03`, `hair_top_01`.
- Ropa: `cape_l/c/r_01..03` (capa de Alba), `scarf_l/r_01..04` (sin pesos) y
  `skirt_front|side|back_l/r` (falda de Alba y faldones del chaleco de Ciro, un hueso por panel, de la cintura al bajo).

Cada gemelo solo pesa los huesos de su ropa; los demás existen sin pesos para mantener el esqueleto común.
Máximo 4 huesos por vértice, pesos normalizados.

### Esqueletos de los enemigos

Cada enemigo tiene su propio esqueleto (objeto `Armature`, `root` en el suelo sin deformar, máximo 4 huesos por vértice). Solo los
huesos sin hijos se estiran o se aplastan de forma desigual:

| Enemigo | Huesos |
|---|---|
| `SK_Brumilla` (36) | `root`, `body`, `tuft`, `arm_l/r`, `foot_l/r`; `belly`, `hand_l/r`, `eye_l/r`, `brow_l/r`, `mouth`, `smile`, `fangs`, `tail_01..02`, `flame_1..3_01..03`, `flame_4..7_01..02` |
| `SK_Acechador` (37) | `root`, `hips`, `spine`, `neck`, `head`, `tail_01..03`, `front_upper_l/r`, `front_lower_l/r`, `back_upper_l/r`, `back_lower_l/r`; `front_paw_l/r`, `back_paw_l/r`, `ear_l/r`, `mane_01..13`, `tail_04`, `lantern` |
| `SK_Coloso` (26) | `root`, `pelvis`, `spine`, `head`, `upperarm_l/r`, `lowerarm_l/r`, `hand_l/r`, `thigh_l/r`, `calf_l/r`, `foot_l/r`, `jaw`, `core`, `clavicle_l/r`, `mist_l/c/r_01..02` |
| `SK_Tirador` (39) | `root`, `body`, `chest`, `head`, `snout`, `muzzle`, `arm_l/r`, `trail_01..02`; `belly`, `bellows`, `lip`, `ember`, `petal_1..6`, `hand_l/r`, `crown`, `plate_1..5`, `plume_1..3_01..02`, `brow_l/r`, `trail_03`, `cloak_01..02` |

`muzzle` (Tirador) no deforma: está en la boca del cañón y marca de dónde sale `SM_TiradorProjectile`.
`SM_TiradorProjectile` es una malla fija con el origen en su centro.

## Animaciones

Clips a 30 fps, sin root motion (la raíz no se mueve; la cápsula la mueve el código del juego). Cada clip es un
FBX propio que solo contiene el esqueleto y la animación: se importa en Unreal como animación del esqueleto
común. Las curvas se hornean con una clave por fotograma en todos los huesos.

| Clip | Fotogramas | Notas |
|---|---|---|
| `A_Idle` | 90, ciclo | Respiración suave y la Hoja en la mano |
| `A_Walk` | 22, ciclo | Paso ligero, casi trote (2,4 m/s no se cubre andando sin patinar), para `Player.WalkSpeed`; zancada 1,76 m |
| `A_Run` | 16, ciclo | Carrera para `Player.RunSpeed`; zancada 3,20 m |
| `A_Dodge` | 13 | Voltereta hacia delante (`Dodge.Duration`) |
| `A_Attack1` | 13 | Corte horizontal de derecha a izquierda (`Combo1`) |
| `A_Attack2` | 13 | Revés de izquierda a derecha, algo ascendente (`Combo2`) |
| `A_Attack3` | 19 | Tajo vertical con paso al frente (`Combo3`) |
| `A_Hurt` | 15 | Retroceso al recibir un golpe |
| `A_Fall` | 60 | Cae de rodillas y queda tendido de lado |
| `A_Air` | 24, por tramos | Impulso y tiempo en el aire: vuelo bajo e inclinado, con la Hoja atrás |
| `A_Pulse` | 12 | Lanza el Pulso con la mano izquierda; capa del torso desde `spine_01` |
| `A_NpcIdle` | 150, ciclo | Reposo de los vecinos y del mercader: brazos sueltos, sin la Hoja (`npcs/npc_anims.py`) |

- **Tiempos:** la duración de los ataques y de la esquiva sale de `Data/Balance.csv` (`Combo*.Duration`,
  `Dodge.Duration`, redondeada al fotograma). Cada golpe tiene la anticipación antes de `HitFrom`, el corte entre
  `HitFrom` y `HitTo` (la Hoja pasa por delante del personaje) y el seguimiento después.
- **Desplazamiento:** en `A_Walk` y `A_Run` el pie apoyado retrocede exactamente a la velocidad de los datos
  (`Player.WalkSpeed`, `Player.RunSpeed`) y rueda del talón a la punta sin deslizar. Si cambian esas
  velocidades, se vuelven a generar los clips.
- **Rig por código** (`lib/rig.py`): piernas por IK con el pie apoyado de verdad, brazos por IK en el espacio
  del pecho, la mano derecha cerrada sobre la empuñadura (o suelta, si la pose trae `palm_r` y `curl_r`).
- **Reposo de los vecinos** (`./Scripts/art.ps1 -Only NpcAnims`): tiene su propio `npc_anims.blend`, así que los clips de los
  gemelos no se vuelven a exportar. Una respiración y un cambio de peso por ciclo de 5 s, con los pies clavados. La comprobación
  mide el deslizamiento de los pies, el cierre del ciclo, el alcance de brazos y piernas y que los huesos sean los de `SK_Alba`,
  `SK_Oren` y `SK_Ilse`. El FBX lleva una clave cada dos fotogramas.
- **Clips de habilidad** (`./Scripts/art.ps1 -Only SkillAnims`): tienen su propio `skill_anims.blend`, así que los demás clips no
  se vuelven a exportar.
  - `A_Air`: entrada de f0 a f6 (la pose plena llega en f2; el pelo y la capa, en f6), tramo en bucle de f6 a f18 (los dos
    extremos son el mismo fotograma) y salida de f18 a f24, que acaba en el primer fotograma de `A_Idle`. Lleva la pierna derecha
    delante: para salir corriendo enlaza con la mitad del ciclo de `A_Run`.
  - `A_Pulse`: el brazo está extendido en f1, se mantiene hasta f3 y recupera hasta f12. La palma queda a unos 60 cm por delante y
    115 cm de alto en reposo (de 98 a 105 cm en carrera, porque el torso se inclina). La cadera no gira respecto al
    reposo: la capa se mezcla en el espacio local de cada hueso, con las piernas y la falda en manos de la locomoción.
  - Además de lo común, se comprueba el cierre del bucle, el final sobre `A_Idle`, la posición de la palma, que cada hueso del FBX
    quede a menos de 0,1 cm de la pose horneada y que pelo, capa y falda no crucen el cuerpo, también con `A_Pulse` como capa
    sobre `A_Idle`, `A_Walk`, `A_Run` y `A_Air` en todas las fases del paso.
- **Movimiento secundario horneado** (`lib/secondary.py`): pelo, capa, bufanda y falda se simulan como cadenas
  con inercia, gravedad, viento al correr y choques contra el cuerpo; en los ciclos se corrige la deriva para
  que enlacen.

### Clips de los enemigos

Cada enemigo tiene `A_<Nombre>_Idle`, `_Move`, `_Windup`, `_Attack`, `_Stagger` y `_Spawn` (FBX con solo su
esqueleto y la animación, a 30 fps, una clave por fotograma, sin root motion). No hay clip de muerte: el
enemigo se deshace en ceniza con el material.

| Clip | Duración |
|---|---|
| `Idle`, `Move` | Ciclos: Brumilla 60 / 18 fotogramas, Acechador 60 / 16, Coloso 72 / 36, Tirador 60 / 30 |
| `Windup` | Columna `Windup` de `Data/Enemies.csv` |
| `Attack` | `Active` + `Recover` de `Data/Enemies.csv`; empieza justo al empezar `Active` |
| `Stagger` | `Enemy.Stagger` de `Data/Balance.csv` |
| `Spawn` | `Enemy.SpawnTime` de `Data/Balance.csv` |

Las duraciones se redondean al fotograma. En `Attack` el golpe (impacto) cae en `ImpactDelay` (fotograma
`round(ImpactDelay × 30)`: 2 en el Coloso, 0 en los demás) y la ventana activa llega hasta `Active` (fotograma `round(Active × 30)`); las acciones del `.blend` llevan los marcadores
`Impact` y `ActiveEnd` con esos fotogramas, y el juego crea sus notificaciones a partir de los mismos datos del
CSV. Si cambian esos tiempos, se vuelven a generar los clips.

Cada `Windup` se tiene que entender solo por la silueta, sin color ni brillo: la Brumilla se aplasta con los brazos
en alto y las llamas de punta, el Acechador se agazapa
(pecho al suelo, codos abiertos, grupa y cola arriba; las patas se resuelven fotograma a fotograma para no patinar), el
Tirador se arquea hacia atrás, sube el cañón, abre sus seis pétalos y los codos y se hincha, y el Coloso levanta los dos brazos por encima de la cabeza y abre el pecho.
En el Coloso la comprobación mide además que los pies no patinen al andar y dónde caen los puños en `Impact` frente al centro y el radio
del daño, y que en ese fotograma estén a ras de suelo (4 cm como mucho). En los otros tres mide el avance del golpe (garras, zarpas o
retroceso del cañón): en `Impact` tiene que haber llegado al menos al 80 % de su recorrido.

## Presupuestos y comprobaciones

| Modelo | Triángulos | Materiales | Huesos | Texturas |
|---|---|---|---|---|
| `SK_Alba` | ≤ 280 000 | ≤ 6 | ≤ 90 | ≤ 2048² (la cara, 4096 × 1024) |
| `SK_Ciro` | ≤ 280 000 | ≤ 6 | ≤ 90 | ≤ 2048² (la cara, 4096 × 1024) |
| Objetos (`SM_Blade`, `SM_Dummy`, `SM_TiradorProjectile`) | ≤ 5 000 | ≤ 2 | 0 | — |
| Enemigos (`SK_Brumilla`, `SK_Acechador`, `SK_Coloso`, `SK_Tirador`) | ≤ 25 000 | ≤ 4 | ≤ 40 | ≤ 2048² |
| Jefe (`SK_Guardian` con `SK_GuardianArmor`) | ≤ 40 000 | ≤ 4 | ≤ 40 | ≤ 2048² |

Los LOD se generan en Unreal, salvo los de la naturaleza, el pueblo, las zonas y la púa y el fragmento del Guardián. Los cuatro enemigos comunes tienen tres; los que perderían las
pupilas o los rasgos de la cara conservan más triángulos (tabla `LOD_OVERRIDES` de `Content/Python/import_enemies.py`,
como parte del LOD 0): Coloso 45 % y 25 % en LOD 1 y 2; Acechador y Tirador 25 % en LOD 2 (por defecto, 25 % y 12,5 %). Los
vecinos usan 22 % en LOD 2 (`LOD_SHARES` de `import_lumbre.py`). Cada LOD reducido se guarda dentro del asset y pesa en disco, así que no
se conservan más triángulos de los que hagan falta.
`CENIZA_LODS_ONLY=1` rehace solo los LOD de las mallas ya importadas. `./Scripts/art.ps1` reimporta cada FBX y comprueba: triángulos, materiales,
huesos (lista y orden idénticos en los dos gemelos y en cada clip), regiones válidas, todos los vértices con
peso y como mucho 4 influencias, altura, que el modelo mire a +X y que las normales de la cara miren adelante.
En los clips: duración frente a `Data/Balance.csv` (±1 fotograma), raíz quieta, pies que no atraviesan el suelo
ni patinan, punto más bajo de la malla deformada (con 4 cm de margen para el pelo suelto) y que en el fotograma de
impacto la Hoja esté delante.
En los enemigos: ranuras `Body` y `Glow` sin aristas abiertas ni piezas del revés, una normal por vértice, huesos del módulo, pesos,
alto, que los ojos miren a +X y, en cada clip, duración frente a los CSV (±1 fotograma), raíz quieta y que la
malla deformada no baje del suelo.

## Lumbre: personajes no jugables y objetos

| Comando | Fuente | Salida |
|---|---|---|
| `./Scripts/art.ps1 -Only Oren` | `npcs/oren.py`, `oren_face.py`, `oren_hair.py`, `oren_outfit.py`, `oren_cloth_paint.py` | `SK_Oren.fbx`, `T_Oren_Face.png`, `T_Oren_Body.png`, `T_Oren_Hair.png` |
| `./Scripts/art.ps1 -Only Ilse` (o `Teo`, `Mara`) | `npcs/ilse.py` y `ilse_outfit.py` (o los de `teo`, `mara`); comunes: `folk_kit.py`, `folk_face.py` | `SK_<Nombre>.fbx`, `T_<Nombre>_Face.png`, `T_<Nombre>_Body.png`, `T_<Nombre>_Hair.png` |
| `./Scripts/art.ps1 -Only LumbreProps` | `props/lumbre_props.py` | `SM_Chest`, `SM_ChestLid`, `SM_Beacon`, `SM_Spark`, `SM_Key`, `SM_Switch`, `SM_PressurePlate` (`.fbx`) |

Los `.blend` son `Art/source/oren.blend`, `ilse.blend`, `teo.blend`, `mara.blend` y `lumbre_props.blend`. La parte común de los personajes está en `npcs/npc_kit.py`.

### Oren, Ilse, Teo y Mara

- **Esqueleto:** el de los gemelos, idéntico (79 huesos, misma lista, orden y pose de referencia que `SK_Ciro`; la
  comprobación lo compara hueso a hueso). Se importan sobre `SKEL_Twins` y usan sus clips. El volumen propio
  solo cambia la malla. Ranuras `Body`, `Hair` y `Face`, regiones como los gemelos (sin `Cloth`, `Blade`,
  `Hilt` ni `Guard`) y oclusión ambiental multiplicada en el canal **G**.
- **Colores:** su fila de `Data/Npcs.csv` (`SkinColor` … `BootsColor`); la columna `HeightScale` la aplica el juego como
  escala de la malla.
- **Oren:** modelo propio hecho con las herramientas de los gemelos (cabeza por curvas, mechones, costura y pintura), con sus medidas,
  su cara y su ropa. Los módulos de los gemelos solo se usan, no se modifican: cada tabla propia se pone al empezar y se quita al
  acabar. Lleva camisa remangada, delantal de lona con bolsillos, pañuelo, morral con el libro de cuentas, monedero y balanza de mano.
  Texturas pintadas en las tres ranuras, como Alba (`M_CharPainted`): `T_Oren_Body` (2048²), `T_Oren_Hair` (1024², ocho mechones) y el
  atlas `T_Oren_Face` (4096 × 1024, cuatro expresiones). La piel, el pelo y el iris salen de su fila de `Npcs.csv`; si cambian, se
  vuelve a generar. El resto de la paleta está en `oren_cloth_paint.py` y `oren_hair.py`.
- **Ilse, Teo y Mara:** un modelo por vecino, con el mismo esqueleto, ranuras, tamaños de textura y convenciones que Oren (`T_<Nombre>_Body`
  2048², `T_<Nombre>_Hair` 1024², `T_<Nombre>_Face` 4096 × 1024). `<nombre>.py` tiene la cara y el peinado; `<nombre>_outfit.py`, la
  ropa: su malla y su pintura comparten las funciones de pliegue, así la luz pintada cae sobre el relieve.
  - **Cara:** cada uno trae sus tablas de medidas (`HEAD`: perfil, mandíbula, anchuras y relieves; `FACE`: ojo, nariz y boca) y su aspecto
    pintado (`LOOK`: iris, cejas, labios, arrugas o pecas). `folk_face.py` las pone en la construcción de los gemelos y las quita al acabar.
    Las cuatro celdas del atlas son las de siempre: neutra, ojos cerrados, esfuerzo y neutra. En estas caras la celda cubre también la
    frente alta (algo comprimida) para que quepa el nacimiento del pelo.
  - **Nacimiento del pelo:** una sola línea (`HAIRLINE`) sirve para pintar las raíces en la piel y para colocar el pelo de malla, que nace
    a ras de esa misma línea. Donde el pelo roza la piel, el canal **B** apaga el contorno, así no hay borde de casco.
  - **Pelo:** `comb` hace láminas peinadas sin huecos (Ilse y Mara); `braid`, trenzas; `rope`, rizos y puntas. Teo lleva mechones cortos.
  - **Reducción:** `KEEP` simplifica las piezas que se ven poco (manos, botas, revés de las telas). La cara no se simplifica.

### Objetos de Lumbre

Mallas fijas con ranuras `Body` y `Glow` (`SM_Spark`, solo `Glow`); `Glow` lleva lo que brilla y es la ranura que el
juego enciende o apaga (interruptor, placa, faro). La región va en el canal **R** con significado propio:

| Índice | Parte | Color sugerido | Ranura |
|---|---|---|---|
| 0 | Brillo blanco | `#fff4d6` | Glow |
| 1 | Madera | `#8a5a3b` | Body |
| 2 | Brasa | `#ffad4a` | Glow |
| 3 | Interior / hierro oscuro | `#2b2228` | Body |
| 4 | Madera clara | `#a8744a` | Body |
| 5 | Madera oscura | `#5e3b27` | Body |
| 6 | Latón | `#d4a24c` | Body |
| 7 | Piedra | `#9a958f` | Body |
| 8 | Piedra oscura | `#6b6670` | Body |
| 9 | Hierro | `#4d4852` | Body |

| Malla | Medidas (cm) | Origen y notas |
|---|---|---|
| `SM_Chest` | 83 × 56 × 40 | Suelo, centro. Hueco con fondo de brasa |
| `SM_ChestLid` | 80 × 55 × 24 | Bisagra (arista trasera de arriba), a (-26,2; 0; 40) del origen del cofre. Se abre girando sobre su eje Y local (en Unreal, cabeceo positivo, unos 105°) |
| `SM_Beacon` | 81 × 81 × 183 | Suelo, centro. La luz va en (0; 0; 152), en el centro del cristal |
| `SM_Spark` | 8 × 13 × 14 | Centro (flota y gira) |
| `SM_Key` | 20 × 3 × 8 | Centro |
| `SM_Switch` | 40 × 40 × 102 | Suelo, centro |
| `SM_PressurePlate` | 100 × 100 × 8 | Suelo, centro |

Presupuestos: `SK_Oren`, `SK_Ilse`, `SK_Teo` y `SK_Mara` ≤ 60 000 triángulos (los tres últimos rondan los 45 000)
(≤ 6 materiales, ≤ 90 huesos, texturas ≤ 2048² y las caras pintadas, 4096 × 1024); cada objeto ≤ 5 000 triángulos y ≤ 2 materiales. La comprobación de los objetos mira triángulos, ranuras (cada cara en la de su
región), regiones válidas, que no haya esqueleto y el origen de cada malla.

### Luciérnagas
`NS_Fireflies` (`/Game/VFX`, Niagara) lo crea `Content/Python/build_fireflies.py`, que `build_lumbre_materials.py` lanza como
segunda fase: puntos cálidos que flotan dentro de una caja de 12 × 12 × 2 m (unos 60 a la vez, en CPU). Usa el material
`M_Firefly`. El plugin oficial `CascadeToNiagaraConverter` solo se activa en esa sesión del editor; el juego no lo necesita.

## Entorno: superficies, suelo y contornos

`./Scripts/import.ps1 -Script build_env_materials.py` genera las texturas (con el numpy de Blender,
`Art/scripts/env_maps.py`, semilla fija) y los materiales; `-Script build_zones.py` rehace las máscaras de suelo y los mapas.

| Asset | Contenido |
|---|---|
| `T_EnvNoise` (512²), `T_EnvStone`, `T_EnvBuild` (1024²) | Máscaras que se repiten sin costura, con mipmaps: manchas, piedras y juntas, tablones y tejas |
| `T_EnvMask_Lumbre`, `T_EnvMask_Bosque` (1024²) | Distancia con signo a caminos, losas y losas con musgo, sacada de `Data/Zones.json` |
| `M_EnvSurface`, `M_EnvFoliage` | Superficies en espacio de mundo; las paletas son parámetros de las instancias `MI_Env_*` |
| `M_EnvGround` | Suelo y lomas de una zona: hierba, caminos, losas y la cuadrícula del puzzle de bloques |
| `M_OutlineProp` | Casco invertido (material superpuesto) de cofres, faros, piezas de puzzle, carteles, puertas y muñeco |
| `M_PP_Anime` | Solo bandas, en HDR y antes del reescalado temporal; el cielo y lo muy lejano quedan sin bandas |

**Suelo:** texturas propias generadas por script (`T_GroundPave`, `T_GroundSoil`, `T_GroundGrass`, semilla fija): adoquín en
hiladas irregulares, tierra compacta con piedrecitas y hierba a pinceladas, con altura, normal suave y oclusión. El material
mezcla por altura en los bordes y apaga la normal con la distancia y con el tamaño del píxel en el suelo. El color de juntas,
tonos, trazos y piedrecitas va aparte: se mide por el lado corto del píxel (las texturas ya se filtran con mipmaps y
anisotropía en el largo) y llega a su color medio entre dos y tres veces más lejos que la normal (parámetros `Color*`).
Las matas toman el tono del suelo en la base. `CENIZA_ENV=ground` reconstruye solo el suelo y sus texturas, y
`CENIZA_ENV=ground_material`, solo el material.

El entorno no lleva contorno. El de los interactuables mide lo mismo en pantalla a cualquier distancia (mínimo 1,25 px del
render) y no parpadea. La curva de tono que usan las bandas está medida sobre el motor: si cambia el mapeador de tonos, hay
que volver a medirla.

## Naturaleza: árbol, hierba y colinas

`./Scripts/art.ps1 -Only Nature` (`props/nature.py`) genera `Art/source/nature.blend` y nueve mallas fijas. Todo es
geometría opaca, sin tarjetas con transparencia ni texturas.

| Malla | Triángulos (máx.) | Medidas (cm) | Ranuras |
|---|---|---|---|
| `SM_TreeA`, `_LOD1`, `_LOD2`, `_LOD3` | 12 000 / 6 600 / 3 300 / 1 500 | 658 × 819 de copa, 695 de alto | `Bark`, `Leaves` |
| `SM_GrassA`, `_LOD1` | 220 / 80 | 65 × 64, 32 de alto | `Grass` |
| `SM_GrassB`, `_LOD1` | 220 / 80 | 67 × 78, 22 de alto | `Grass` |
| `SM_HillsA` | 6 000 | arco de 150°, cinco lomas entre 83 y 180 m | `Hills` |

- **Origen:** en el suelo y en el centro del tronco o de la mata; la base baja de 4 a 19 cm bajo z = 0. El de las colinas
  es el **centro del arco**: la malla se coloca en el centro de la zona, a la altura del suelo, sin escala, y mira hacia +X.
  Tres copias giradas 120° cierran el horizonte (los extremos bajan hasta el suelo y se solapan). El faldón llega a 29 m bajo
  el origen, así que el borde inferior queda tapado por el terreno.
- **LOD:** las mallas `_LODn` se hacen aquí y se importan como LOD de la principal, sin reductor automático. Los cuatro LOD
  del árbol tienen el mismo tronco, las mismas ramas y **las mismas hojas**: 4, 2 y 1 triángulo por hoja, con la misma área, y en
  el último un abanico de 2 por grupo. Nada desaparece al alejarse. El informe compara cada silueta con la del LOD anterior
  (`lod_match`): 0,98 en el primer salto, 0,96 en el segundo y 0,91 en el tercero.
- **Color de vértice** (bytes sin conversión): **R** peso del viento, de 0 (tronco, uniones, base) a 1 (punta o borde de la
  masa); **G** azar por hoja o brizna, y en las colinas el plano (0, 0,5 y 1, de cerca a lejos); **B** oclusión suave de 0,45
  a 1, y en la hierba la altura (0 en la base, 1 en la punta) para tomar abajo el color del suelo; A = 1.
- **UV0:** en la corteza, metros reales (1 = 100 cm, V a lo largo del tronco o la rama; U repite sin salto cada 0,5 m). En hojas
  y briznas, de 0 a 1 de lado a lado y de la base a la punta.
- **Normales propias:** hojas y núcleo usan la de la forma suave de su masa mezclada con la de la copa; la hierba, hacia arriba
  y algo hacia fuera en las puntas. Hay que importarlas, no recalcularlas. Hojas y briznas se ven por las dos caras: el
  material de dos caras debe anular el cambio de signo de la normal en la cara de atrás.

En el árbol, la comprobación falla si la punta de una rama no queda al menos 30 cm dentro de una masa de follaje o si una hoja
arranca a más de 6 cm del núcleo (22 y 16 cm en los dos LOD lejanos, de núcleo más tosco). Además reimporta cada FBX y mira triángulos, ranuras, alto, que la base se hunda, posición, color y UV iguales, y que
las normales no se desvíen más de 1° de media. El informe guarda una huella (`digest`) por malla: con la misma semilla, dos
ejecuciones dan la misma. Solo se escriben los FBX cuya geometría cambia, redondeados por debajo de lo que se ve para que pesen menos.

### Otras especies

`./Scripts/art.ps1 -Only Trees` (`props/trees.py`) hace dos árboles más con el mismo sistema, ranuras, colores y LOD. Cada especie
es una tabla (`nature.Species`): masas de la copa, ramas, raíces, eje y perfil del tronco.

| Malla | Triángulos (LOD 0 a 3) | Medidas (cm) | Silueta | Parecido entre LOD |
|---|---|---|---|---|
| `SM_TreeB` | 11 980 / 6 552 / 3 047 / 1 436 | 443 × 440, 1 131 de alto | Alto y esbelto, copa estrecha por pisos | 0,97 / 0,95 / 0,88 |
| `SM_TreeC` | 11 968 / 6 588 / 3 084 / 1 462 | 1 073 × 945, 647 de alto | Viejo y retorcido, copa plana y abierta | 0,97 / 0,94 / 0,88 |

### En Unreal

`./Scripts/import.ps1 -Script import_nature.py` (después de `build_env_materials.py`) importa las mallas a
`/Game/Props/Nature/`, monta sus LOD, pone una cápsula solo en el tronco (ajustada al eje y al grosor medidos) y crea sus
materiales y el cielo pintado. LOD propios, sin Nanite.

- **Cambio de LOD de los tres árboles:** 20, 38 y 60 m a escala 1 (con la escala del árbol crecen o menguan), medidos con la
  cámara del juego (100° de campo de visión). El cambio es directo, **sin tramado** (*Dithered LOD Transition*) ni ruido. Las
  calidades no mueven estas distancias. Valen para árboles **instanciados** (HISM), medidas desde el centro de la instancia;
  un árbol suelto cambiaría bastante antes. La hierba cambia en pantalla 0,07.
- **Bosque:** `MI_Forest_Leaves`, `MI_Forest_Bark` (verdiazules, iluminadas desde el sol del Bosque) y `MI_Forest_LeavesAutumn`.
  `SM_TreeB` y `SM_TreeC` las llevan por defecto; `SM_TreeA` lleva las de Lumbre y en el Bosque se cambian por ranura.

- **Hojas:** dos caras con la normal de vértice en espacio de mundo (el motor no la voltea atrás), tres tonos por G,
  oclusión por B y luz a contraluz como emisivo.
- **Hierba:** la base usa el mismo código y textura que el suelo en ese punto; sin sombra proyectada. Las matas lejanas
  se hunden en el suelo antes de dejar de dibujarse.
- **Viento:** desplazamiento lento por R; `MPC_Ambient.ReduceMotion` = 1 lo detiene.
- **Colinas y cielo:** sin iluminación; los colores se dan como se ven en pantalla (se invierte la curva de tono). Las
  colinas se colocan al 75 % en tres copias de tamaño algo distinto, con un faldón de suelo debajo.
- **Colocación (`zones_corner.py`):** instancias (`HierarchicalInstancedStaticMeshComponent`) con la semilla de la zona,
  solo en el rincón de Oren (X > 300, Y > 400). `CENIZA_ZONES=Lumbre` rehace solo ese mapa.
- **Lumbre** usa `MI_Env_*_Lumbre` y `MI_PP_Anime_Lumbre` (bandas suavizadas en el escenario, enteras en los personajes).

## Arquitectura y pueblo

`./Scripts/art.ps1 -Only Village` genera `Art/source/village.blend` y las mallas fijas del pueblo de Lumbre. Es geometría opaca
con normales propias, sin texturas. Las vistas previas son una lámina por pieza y una escena
conjunta con una silueta de 170 cm.

| Malla | Triángulos (máx.) | Medidas (cm: X × Y × alto) | Ranuras |
|---|---|---|---|
| `SM_WallA` | 3 500 / 1 950 / 750 | 341 × 101 × 194 | `Stone` |
| `SM_WallB` | 3 500 / 1 950 / 750 | 340 × 128 × 192 | `Stone` |
| `SM_WallEnd` | 3 500 / 950 / 420 | 132 × 128 × 260 | `Stone` |
| `SM_HouseA` | 16 000 / 5 000 / 1 200 | 892 × 731 × 694 | `Stone`, `Wood`, `WoodDark`, `Plaster`, `Roof`, `Glow`, `Leaves`, `Petals` |
| `SM_Stall` | 8 000 / 2 000 / 400 | 258 × 535 × 324 | `Wood`, `WoodDark`, `Cloth` |
| `SM_StallGoods` | 5 000 / 1 200 | 171 × 410 × 273 | `Wood`, `Metal`, `Cloth`, `Glass`, `Leaves` |
| `SM_Lantern` | 2 500 / 600 | 75 × 75 × 324 | `Stone`, `WoodDark`, `Roof`, `Glow` |
| `SM_CurbA` | 120 / 40 | 37 × 18 × 8 | `Stone` |
| `SM_CurbB` | 120 / 40 | 29 × 21 × 8 | `Stone` |
| `SM_CurbC` | 120 / 40 | 40 × 18 × 9 | `Stone` |
| `SM_ShrubA` | 900 / 250 | 98 × 108 × 68 | `Leaves` |
| `SM_FlowersA` | 260 / 80 | 46 × 42 × 39 | `Leaves`, `Petals` |
| `SM_FlowersB` | 260 / 80 | 40 × 42 × 38 | `Leaves`, `Petals` |

Módulos en `Art/scripts/props/`: `village.py` (muro, bordillos, arbusto, flores, exportación y comprobaciones),
`village_house.py` (casa), `village_stall.py` (puesto, mercancía y farola), `village_kit.py` (piezas básicas: piedra, tablón,
viga, teja, tela, torno, hoja y flor) y `village_preview.py` (vistas previas).

- **Origen y frente:** en el suelo, en el centro de la huella. El importador invierte el eje Y, así que los frentes se dan ya
  **en Unreal, sin rotación**: la casa tiene la puerta y dos ventanas en -Y y la cumbrera a lo largo de X; el puesto atiende por
  -X; los muros y los bordillos corren a lo largo de X.
- **Muro:** los tramos miden 320 cm entre orígenes y encajan en cualquier orden, porque las hiladas y las juntas del borde son
  las mismas en todos. Las piedras del extremo sobresalen hasta 12 cm como dientes; `SM_WallEnd` los tapa si su origen queda
  unos 40 cm hacia dentro del final del último tramo.
- **Casa:** `house(width, depth, variant, seed)` da casas distintas con el mismo código; `SM_HouseA` es la de 800 × 600 con la
  variante 0. El alero y los escalones salen de esa huella.
- **Mercancía:** `SM_StallGoods` usa el mismo origen que `SM_Stall`; se colocan en el mismo punto y con el mismo giro.
- **Farola:** la llama está en z = 244 cm; ahí va la luz.
- **LOD:** las mallas `_LODn` comparten medidas y masas con la principal y se importan como sus LOD, sin reductor automático.
- **Color de vértice** (bytes sin conversión), según la ranura:

| Ranura | R | G | B |
|---|---|---|---|
| `Stone`, `Wood`, `WoodDark`, `Plaster`, `Roof`, `Metal`, `Glow` | tono de cada pieza | desgaste de los cantos | oclusión, de 0,45 a 1 |
| `Cloth` | raya: 0 clara, 1 de color | desgaste | oclusión |
| `Glass` | color de la poción: 0,1, 0,3, 0,5, 0,7 o 0,9 | desgaste | oclusión |
| `Leaves` en `SM_ShrubA` | viento | azar por hoja | oclusión |
| `Leaves` en las demás mallas | tono de cada hoja | viento | oclusión |
| `Petals` | tono (hasta 0,95); 1 es el botón central | viento | oclusión |

- **UV0:** en metros (1 = 100 cm), con U a lo largo de la veta, la hilada o la caída de la tela. En hojas y pétalos, de 0 a 1.
- **Caras:** hojas y pétalos se ven por los dos lados; el resto, solo por fuera.

La comprobación reimporta cada FBX y mira triángulos, ranuras, medidas, color, UV y normales. Falla si una pieza queda flotando,
si una cara mira al revés o si las juntas de los extremos de los tramos de muro no coinciden. El informe guarda también el
parecido entre las siluetas de los LOD (`lod_match`) y la huella (`digest`) de cada malla.

### En Unreal

`./Scripts/import.ps1 -Script import_village.py` (después de `build_env_materials.py` e `import_nature.py`) importa las mallas
a `/Game/Props/Village/`, monta sus LOD, reimporta `SM_HillsA` y crea los materiales. Sin Nanite, sin colisión (la dan los
`blocks` de la zona), sin lightmaps. Las mallas admiten instancias (ISM/HISM).

- **Materiales maestros** (`/Game/Materials/Env/`): `M_Village` (piedra, maderas, yeso, teja, metal, tela y vidrio opaco),
  `M_VillageFoliage` (hojas del arbusto, hojas pequeñas y pétalos, dos caras, viento lento que `ReduceMotion` detiene) y
  `M_VillageGlow` (cristales encendidos, sin iluminación y sin parpadeo). Las paletas son instancias `MI_Village_*`; el
  detalle pintado (vetas, moteado, manchas) sale de `T_EnvNoise` en la UV en metros.
- **Cambio de LOD** (distancia a la cámara del juego): muro 25 y 42 m; casa 35 y 75 m; puesto 28 y 60 m; mercancía 22 m;
  farola 25 m; bordillos 18 m; arbusto 25 m; flores 32 m. Valen para mallas sueltas; instanciadas cambian algo más lejos.
  Las del árbol, arriba. `CENIZA_LODS_ONLY=1` con `import_village.py` o `import_scenery.py` rehace solo estas distancias.
- **Estabilidad a distancia:** lo que es más fino que un píxel parpadea al mover la cámara. Hojas, pétalos, puntas de
  hierba, piedra, madera y yeso funden su contraste en el color medio según el tamaño del píxel en el mundo (distancia y
  resolución); las normales de las copas se juntan. El tono de cada teja se conserva más lejos (`TileNear`, `TileFar`) que el
  desgaste de canto y la oclusión. Las flores se hunden en la hierba y dejan de dibujarse entre 25 y 34 m, las matas entre 22
  y 32 m y las setas entre 45 y 55 m (`M_VillageSink`, el mismo material que `M_Village` más el hundimiento). Bajo, Medio y
  Alto dibujan la decoración a la misma distancia que Épico.
- **Densidad en calidades bajas:** Bajo dibuja la mitad de las matas, flores y arbustos bajos sin colisión, y Medio tres de
  cada cuatro, a la misma distancia que Alto y Épico, que los dibujan todos. Cada malla se reparte en tres grupos de
  instancias con distinto modo de detalle (`Level.thinned`), alternados sobre una rejilla de 1 m para que la reducción sea
  pareja; `r.DetailMode` se fija por nivel en `Config/DefaultScalability.ini`. Los arbustos grandes de fuera de los muros,
  los árboles, las rocas y la colisión no cambian.
- **Sombras del sol en Bajo y Medio:** alcanzan 100 m (`r.Shadow.DistanceScale=0.25`) y sus cascadas se funden
  (`r.Shadow.CSM.TransitionScale=1`): con los 400 m de la luz, las sombras cercanas cambiaban de forma al caminar.
- **Árbol del pozo:** más estrecho y con la copa alta, para que la primera vista del pueblo muestre el puesto y la casa.

Medidas y orientación comprobadas tras importar, sin rotación ni escala (cm, mínimo y máximo desde el origen):

| Malla | X | Y | Z |
|---|---|---|---|
| `SM_WallA` | -170 / 170 | -50 / 52 | -13 / 194 |
| `SM_WallB` | -169 / 170 | -50 / 78 | -13 / 192 |
| `SM_WallEnd` | -66 / 66 | -65 / 64 | -15 / 260 |
| `SM_HouseA` | -444 / 448 | -367 / 365 | -15 / 694 |
| `SM_Stall` | -161 / 98 | -267 / 267 | -8 / 324 |
| `SM_StallGoods` | -88 / 83 | -201 / 209 | 107 / 273 |
| `SM_Lantern` | -38 / 38 | -38 / 38 | -13 / 324 |
| `SM_CurbA`, `B`, `C` | -20 / 19 | -11 / 10 | -9 / 9 |
| `SM_ShrubA` | -48 / 50 | -55 / 53 | -4 / 68 |
| `SM_FlowersA`, `B` | -24 / 22 | -23 / 20 | -4 / 39 |

## Santuario, pozo, ruinas y casas

Mismas reglas que el pueblo: geometría opaca con normales propias, origen en el suelo y en el centro de la huella, UV0 en metros,
sin texturas y con sus LOD. Piezas básicas en `props/scenery_kit.py` (piedra tallada a partir de planos, cristal, musgo y
enredadera) y vistas previas en `props/scenery_preview.py`. Todo baja unos 28 cm bajo z = 0 para que el
terreno pueda ondular; el `.blend` guarda el LOD 0 y el guion rehace los demás.

| Orden | Malla | Triángulos por LOD | Medidas (cm: X × Y × alto) | Ranuras |
|---|---|---|---|---|
| `Sanctuary` | `SM_SanctuaryColumn` | 2 300 / 924 / 218 | 119 × 119 × 392 | `Stone`, `Leaves` |
| | `SM_SanctuaryBeam` | 4 668 / 1 464 / 280 | 143 × 1 000, de z 385 a 452 | `Stone`, `WoodDark`, `Leaves` |
| | `SM_Altar` | 2 815 / 974 / 240 | 226 × 225 × 146 | `Stone`, `Crystal` |
| | `SM_CrystalA`, `SM_CrystalB` | 1 270 / 370 / 250 | 143 × 112 × 162 y 158 × 114 × 136 | `Stone`, `Crystal` |
| | `SM_Well` | 4 762 / 1 191 / 414 | 213 × 252 × 311 | `Stone`, `WoodDark`, `Roof` |
| | `SM_WellWater` | 16 | 126 × 126, en z 62 | `Water` |
| | `SM_GatePlank`, `S`, `L` | 3 180 / 864 / 284 | 480, 300 y 640 de ancho × 32 × 290 | `Wood`, `WoodDark`, `Metal` |
| `Forest` | `SM_RockA`, `B`, `C` | 224, 467 y 709 / 69, 135 y 210 / —, 87 y 101 | 50, 101 y 175 de ancho; 27, 67 y 110 de alto | `Stone` |
| | `SM_RuinWallA`, `SM_RuinWallB` | 1 754 / 975 / 399 | módulo de 250 × 106 × 182 | `Stone`, `Leaves` |
| | `SM_RuinEnd`, `SM_RuinPillar` | 874 / 546 / 227 y 1 778 / 658 / 178 | 136 × 136 × 227 y 159 × 133 × 436 | `Stone`, `Leaves` |
| | `SM_StandingStone` | 620 / 199 / 48 | 73 × 105 × 194 | `Stone`, `Leaves` |
| | `SM_MushroomsA` | 948 / 228 | 76 × 64 × 50 | `Mushroom` |
| | `SM_FlowersC` | 212 / 90 | 52 × 46 × 30 | `Leaves`, `Petals` |
| `Puzzles` | `SM_Signpost` | 981 / 232 / 102 | 47 × 125 × 176 | `Stone`, `Wood`, `WoodDark` |
| | `SM_MuralStone` | 1 860 / 525 / 192 | 277 × 88 × 242 | `Stone`, `Leaves` |
| | `SM_SwitchStone` | 744 / 215 / 52 | 106 × 68 × 154 | `Stone` |
| | `SM_PushBlock` | 1 142 / 426 / 212 | 160 × 160 × 160 | `Wood`, `WoodDark`, `Metal` |
| | `SM_PuzzleSolid` | 1 056 / 338 / 96 | 190 × 188 × 165 | `Stone`, `Leaves` |
| `Houses` | `SM_HouseB` | 13 728 / 4 338 / 1 354 | 893 × 734 × 814 | las de `SM_HouseA` |
| | `SM_HouseC` | 14 176 / 4 264 / 1 468 | 893 × 631 × 628 | las de `SM_HouseA` |
| | `SM_HouseD` | 13 761 / 4 133 / 1 213 | 893 × 733 × 725 | las de `SM_HouseA` |

- **Color de vértice:** como en el pueblo, con tres ranuras nuevas y el musgo en el canal A.

| Ranura | R | G | B | A |
|---|---|---|---|---|
| `Stone` | tono de cada pieza | desgaste de los cantos | oclusión | 1 − musgo (1 = piedra limpia) |
| `Crystal` | altura en el cristal: 0 base, 1 punta | cantos | oclusión y claridad de cada faceta | 1 |
| `Water` | 0,5 | 0 | orilla 0,6, centro 0,85 | 1 |
| `Mushroom` | 0 pie y láminas, 0,55 borde, cerca de 1 sombrero | 0 | oclusión | 1 |

- **Santuario:** la viga corre a lo largo de Y y se apoya en dos capiteles (z 385) separados 900 cm; columna y viga llevan el
  origen en el suelo. El motivo tallado, una hoja con tres trazos a cada lado, es propio y se repite en columna, altar, pilar y portón.
- **Pozo:** la cumbrera y el torno van a lo largo de Y. El agua es otra malla con el mismo origen.
- **Portón:** una pieza a lo largo de X, igual por las dos caras.
- **Ruinas:** módulos de 250 cm a lo largo de X. Las juntas del borde coinciden en los dos, así que valen en cualquier orden con el
  mismo giro; `SM_RuinEnd` tapa el extremo con su origen 55 cm hacia dentro.
- **Letrero y puzzles** (`props/puzzles.py`): el letrero mira a +X y sus trazos no son letras. El mural y la piedra de los
  interruptores tienen la cara lisa en Y +30 (en Unreal), donde el juego pinta los símbolos: en el mural, x ±117 y z 75 a 187; en el
  interruptor, un círculo de 40 cm de radio con centro en z 100. El bloque que se empuja no sale nunca de su cubo y tiene las cuatro
  caras iguales; la piedra fija es de sillares con musgo para que no se confundan. Letrero, interruptor y bloque llevan contorno: la
  comprobación lanza rayos desde 26 rumbos y falla si se ve el revés de alguna cara.
- **Casas** (`props/houses.py`, con las piezas de `village_house.py`): B, tejado empinado y pies derechos juntos; C, baja, con aspas y
  dos buhardillas; D, pared alta con frontón y arcos de madera. La puerta mira a -Y como en `SM_HouseA`.

La comprobación añade a la del pueblo que ninguna pieza sobresalga más de 15 cm del bloque de colisión hasta 180 cm de alto (ruinas,
pilares y piedra hincada).

### En Unreal

`./Scripts/import.ps1 -Script import_scenery.py` (después de `build_env_materials.py`, `import_art.py`, `import_nature.py` e
`import_village.py`) importa estas mallas, los tres árboles y el clip `A_NpcIdle`. Sin Nanite ni lightmaps; materiales por
**nombre** de ranura.

| Carpeta | Mallas |
|---|---|
| `/Game/Props/Village/` | `SM_SanctuaryColumn`, `SM_SanctuaryBeam`, `SM_Altar`, `SM_CrystalA/B`, `SM_Well`, `SM_WellWater`, `SM_GatePlank`, `SM_HouseB/C/D`, `SM_Signpost` |
| `/Game/Props/Forest/` | `SM_GatePlankS/L`, `SM_RockA/B/C`, `SM_RuinWallA/B`, `SM_RuinEnd`, `SM_RuinPillar`, `SM_StandingStone`, `SM_MushroomsA`, `SM_FlowersC`, `SM_MuralStone`, `SM_SwitchStone`, `SM_PushBlock`, `SM_PuzzleSolid` |

- **Materiales:** los de `Village/` usan `MI_Village_*`; los de `Forest/` usan `MI_Forest_Stone`, `MI_Forest_Vine`
  (`Leaves`), `MI_Forest_Petals` y `MI_Forest_Mushroom` (maderas y metal, los del pueblo). En Lumbre, a una roca se le pone
  `MI_Village_Stone`. `SM_HouseB` lleva `MI_Village_RoofB` (más oscuro) y `SM_HouseD`, `MI_Village_RoofD` (ocre).
- **Musgo:** `M_Village` mezcla la piedra con `MossA`/`MossB` según 1 − A del color de vértice; en las mallas del pueblo A = 1.
- **Nuevos:** `M_Crystal` / `MI_Crystal` (degradado y brillo fijo, sin tiempo en el sombreador) y `M_VillageWater` /
  `MI_Village_Water` (opaca y quieta).
- **Cambio de LOD** (cámara del juego, 100°): casas 35 y 75 m; columna, dintel, altar, pozo, ruinas, pilar, mural y piedra
  fija 25 y 50 m; portones 25 y 55 m; cristales, rocas, piedra hincada e interruptor 20 y 40 m; bloque 22 y 45 m; letrero 18
  y 40 m; setas 30 m; `SM_FlowersC` 32 m. Valen para mallas sueltas; instanciadas cambian algo más lejos.
- **Colisión:** solo las rocas (una envolvente convexa ceñida; la malla sobresale como mucho 4 cm) y los troncos. El resto
  no tiene: la dan los `blocks`.
- **`A_NpcIdle`:** en `/Game/Characters/Shared/Anims/`, sobre `SKEL_Twins`, en bucle y sin movimiento de raíz.

## Ciénaga y Cueva

Mismas reglas que las ruinas: geometría opaca con normales propias, UV0 en metros, sin texturas. Piezas comunes en `props/zone_kit.py`
(madera viva, pieles de terreno, peñas, símbolos y LOD lejanos) y vistas previas en `props/zone_preview.py`. El `.blend` guarda el
LOD 0. El importador invierte el eje Y: aquí las orientaciones son ya las de Unreal.

| Orden | Malla | Triángulos por LOD | Medidas (cm: X × Y y alturas) | Ranuras |
|---|---|---|---|---|
| `Swamp` | `SM_SwampTreeA` | 9 853 / 5 959 / 2 819 / 1 400 | 713 × 766, z −19 a 740 | `Bark`, `Leaves` |
| | `SM_SwampTreeB` | 6 804 / 3 716 / 1 767 / 835 | 651 × 610, z −16 a 1052 | `Bark`, `Leaves` |
| | `SM_SwampRootsA` | 632 / 304 | 240 × 171, z −28 a 91 | `Bark` |
| | `SM_SwampRootsB` | 732 / 344 | 138 × 137, z −21 a 64 | `Bark` |
| | `SM_ReedsA` | 452 / 220 | 172 × 141, z −12 a 158 | `Leaves`, `Petals` |
| | `SM_ReedsB` | 168 | 124 × 132, z −12 a 52 | `Leaves` |
| | `SM_LilyPadsA` | 266 | 171 × 134, z 1 a 14 | `Leaves`, `Petals` |
| | `SM_LilyPadsB` | 156 | 126 × 108, z 0 a 6 | `Leaves` |
| | `SM_SwampShoreA` | 1 084 / 286 | 200 × 124, z −56 a 16 | `Stone`, `Bark`, `Mud` |
| | `SM_SwampShoreB` | 1 057 / 299 | 200 × 117, z −56 a 14 | `Stone`, `Mud` |
| | `SM_SwampShoreCorner` | 953 / 248 | 182 × 182, z −56 a 14 | `Stone`, `Bark`, `Mud` |
| | `SM_SwampWater` | 18 | 800 × 1400, z 0 | `Water` |
| | `SM_PuzzleTorch` | 3 314 / 718 | 161 × 144, z −74 a 252 | `Stone`, `Metal` |
| | `SM_TorchFlame` | 360 | 48 × 45, z 191 a 266 | `Glow` |
| | `SM_MarkSun` | 220 | 64 × 7, z −32 a 32 | `Glow` |
| | `SM_MarkMoon` | 148 | 51 × 7, z −32 a 32 | `Glow` |
| | `SM_MarkStar` | 80 | 64 × 7, z −32 a 32 | `Glow` |
| | `SM_AbilityShrine` | 2 424 / 604 | 193 × 194, z −29 a 217 | `Stone`, `Glow`, `Crystal` |
| `Cave` | `SM_CaveWallA` | 1 823 / 464 | 506 × 185, z −103 a 1490 | `Stone` |
| | `SM_CaveWallB` | 1 995 / 580 | 507 × 181, z −124 a 1472 | `Stone`, `Crystal` |
| | `SM_CaveWallC` | 1 537 / 401 | 633 × 224, z −95 a 1541 | `Stone` |
| | `SM_CaveWallD` | 1 984 / 503 | 563 × 221, z −95 a 1504 | `Stone` |
| | `SM_CaveBoulder` | 969 / 259 | 320 × 176, z −24 a 93 | `Stone` |
| | `SM_CaveFloorSlabA` | 734 / 183 | 240 × 191, z −13 a 3,5 | `Stone` |
| | `SM_CaveFloorSlabB` | 346 / 87 | 157 × 146, z −13 a 3,5 | `Stone` |
| | `SM_CaveFloorSlabC` | 326 / 81 | 141 × 108, z −13 a 3,5 | `Stone` |
| | `SM_CaveWallCorner` | 2 307 / 596 | 358 × 361, z −119 a 1518 | `Stone` |
| | `SM_CaveWallEnd` | 1 594 / 362 | 298 × 278, z −94 a 1515 | `Stone` |
| | `SM_CaveArch` | 3 621 / 965 | 980 × 435, z −98 a 1524 | `Stone` |
| | `SM_CaveRidge` | 1 330 / 319 | 412 × 140, z −107 a 328 | `Stone` |
| | `SM_CaveCeilingA` | 1 268 / 360 | 872 × 846, z −110 a 14 | `Stone` |
| | `SM_CaveCeilingB` | 1 269 / 355 | 875 × 866, z −110 a 14 | `Stone` |
| | `SM_CaveColumn` | 1 844 / 431 | 324 × 344, z −66 a 1448 | `Stone` |
| | `SM_StalagmitesA` | 1 115 | 170 × 144, z −29 a 292 | `Stone` |
| | `SM_StalagmitesB` | 975 | 152 × 127, z −29 a 98 | `Stone` |
| | `SM_StalactitesA` | 905 | 170 × 158, z −186 a 14 | `Stone` |
| | `SM_StalactitesB` | 1 060 | 225 × 153, z −140 a 14 | `Stone` |
| | `SM_CrackEdgeA` | 1 082 / 302 | 265 × 129, z −473 a 4 | `Stone` |
| | `SM_CrackEdgeB` | 1 512 / 456 | 268 × 137, z −475 a 4 | `Stone`, `Crystal` |
| | `SM_CrackCorner` | 1 527 / 390 | 235 × 234, z −476 a 5 | `Stone` |
| | `SM_PuzzlePrism` | 2 616 / 672 | 246 × 227, z −488 a 300 | `Stone`, `Metal`, `Crystal` |
| | `SM_CaveCrystalS` | 606 | 53 × 47, z −21 a 61 | `Stone`, `Glow`, `Crystal` |
| | `SM_CaveCrystalM` | 1 097 / 359 | 158 × 128, z −48 a 182 | `Stone`, `Glow`, `Crystal` |
| | `SM_CaveCrystalL` | 1 363 / 432 | 288 × 262, z −84 a 336 | `Stone`, `Glow`, `Crystal` |
| | `SM_CrystalBarrier` | 1 794 / 662 | 630 × 182, z −31 a 325 | `Glow`, `Crystal` |
| | `SM_CrystalBarrierP1` a `P8` | 120 a 390 | 70 a 210 de ancho | `Crystal` |
| | `SM_ShadowGate` | 2 576 / 740 | 609 × 76, z −22 a 310 | `Glow`, `Shadow` |

- **Ranuras nuevas**, con el contrato de `Stone` salvo lo que se indica:

| Ranura | R | G | B | A |
|---|---|---|---|---|
| `Bark` (árboles y raíces) | viento (0 en raíces) | 0,5 | oclusión | 1 |
| `Mud` (orilla) | tono | 0 | oclusión | 1 − musgo |
| `Shadow` (puerta de sombra) | altura en la lengua: 0 pie, 1 punta | 0 | oclusión | 1 |
| `Glow` (llama, símbolos, sello, corazón de los racimos, fisuras de la barrera) | altura o claridad | canto | oclusión | 1 |

Las hojas de los dos árboles siguen el contrato de los demás árboles; las de juncos y nenúfares, el de las flores (R tono, G viento).

- **Orilla y grieta:** tramos de 200 cm a lo largo de X con el origen en el límite del rectángulo y el agua o el vacío hacia +Y. Giro:
  0° en el lado de Y mínima, 90° en el de X máxima, 180° en el de Y máxima y −90° en el de X mínima. Las esquinas ocupan 100 cm de
  cada lado, con el origen en el vértice: 0° en (X mín., Y mín.), 90° en (X máx., Y mín.), 180° en (X máx., Y máx.) y 270° en (X mín., Y máx.).
  Entre esquinas van los tramos que quepan, estirados a lo largo de X. El hueco del suelo llega hasta el rectángulo, con un margen de
  0 a 12 cm hacia fuera, y ahí el terreno es llano. El agua (`SM_SwampWater`) va en z −28; el fondo de las grietas, en z −440, negro y sin luz.
- **Extremos de la orilla:** los tres perfiles coinciden en todos los LOD (0,0 cm). Las losas de la grieta asoman como mucho 10 cm
  sobre el vacío y 6 cm sobre el suelo.
- **Símbolos:** `SM_MarkSun`, `SM_MarkMoon` y `SM_MarkStar` son relieves de 64 cm que se reconocen por la forma. Valen para la antorcha y
  el prisma: cuatro copias en z 122, a 40 cm del eje, una por cara (en (0, 40) con giro 0, (40, 0) con −90, (0, −40) con 180 y (−40, 0)
  con 90). Apagado y encendido son dos materiales de la ranura `Glow`; la llama, otra malla con el origen de la antorcha.
- **Pared de la Cueva:** tramos de 400 cm; la sala queda hacia +Y y la esquina ocupa 200 cm de cada pared (sala hacia +X +Y). `SM_CaveArch`
  sustituye a dos tramos y deja una boca de 640 × 385 con un túnel ciego: es para las salidas del perímetro. `SM_CaveRidge` (400 × 120 × 300) separa salas
  y se ve por las dos caras. `SM_CaveWallEnd` remata una pared suelta.
- **Variantes de pared:** `SM_CaveWallC` (estratos inclinados que cortan las hiladas) y `SM_CaveWallD` (contrafuerte) sustituyen a A o B en
  cualquier tramo. El contrafuerte de la D sale hasta 125 cm a la altura del jugador (las demás, 65 como mucho) y pide una caja de colisión propia:
  230 de ancho, 130 hacia la sala y 270 de alto. No conviene poner dos D seguidas.
- **Peñasco y losas:** `SM_CaveBoulder` se apoya al pie de la pared, con el origen a unos 55 cm de ella y lo alto hacia la roca. Las tres losas van a
  z 0 con cualquier giro, sin colisión; sobresalen 3,5 cm y el faldón baja a −13 para tapar el terreno ondulado. No deben montarse unas sobre otras.
- **Techo:** losetas de 800 × 800 con el origen en z 1 400, giradas de 90 en 90. Lo más bajo queda a 1 290 (losetas) y a 1 213 (estalactitas).
- **Barrera:** al romperse se cambia `SM_CrystalBarrier` por sus ocho trozos, cada uno con el origen en su centro y sin giro. Posición respecto a la barrera
  (X, Y, Z en Unreal): `P1` (−210, 3, 80); `P2` (−76, −13, 80); `P3` (36, 0, 88); `P4` (206, 0, 79); `P5` (−222, 1, 203); `P6` (−46, −2, 218); `P7` (97, −13, 195); `P8` (221, −1, 204).
- **Cambio de LOD** (cámara del juego, 100°): árboles 20, 38 y 60 m; juncos altos 22 m; raíces 25 m; orilla, grieta y racimo mediano 35 m;
  antorcha, altar, prisma, columna, barrera, puerta y racimo grande 40 m; paredes y techo 45 m; peñasco 35 m; losas 25 m. Las láminas de vista previa miden la diferencia de cada cambio.

La comprobación añade: encaje de los extremos de la orilla, altura libre bajo el techo, saliente de paredes y losas (las del suelo, 4 cm como mucho), boca del arco despejada y
que los trozos rehagan la barrera (3 cm).

### Ciénaga y Cueva en Unreal

Se construyen con scripts, en este orden: `build_zone_materials.py`, `import_zone_props.py` y `build_zone_corners.py` (mapas de
prueba en `Content/Developers`, sin versionar). Los efectos se crean con `build_zone_fx.py` (editor completo, con el complemento
oficial de conversión de partículas activado solo en esa sesión). `zones_modular.py`, `zones_swamp.py` y `zones_cave.py` tienen
las piezas reutilizables para montar los mapas.

- **Materiales:** instancias de los maestros del pueblo y del bosque (piedra, corteza, barro, hojas, pétalos, metal, agua y
  cristal). Nuevos: `M_ZoneGlow` (brillo fijo), `M_CrystalShatter` (la barrera se deshace una sola vez) y `M_ZoneFx` (partículas
  translúcidas, no aditivas).
- **Ciénaga:** sol bajo y pálido con relleno sin sombras, niebla exponencial en dos capas y bancos de bruma quietos (niebla
  local). Sin niebla volumétrica: no mejoraba el aspecto y costaba más.
- **Cueva:** sin sol visible ni Lumen; dos luces direccionales suaves (una sin sombras), luz de cielo casi neutra y pocas luces
  puntuales sin sombra junto a los cristales. El brillo de los cristales es constante. Techo a 14 m. Roca gris pizarra con tres matices: los únicos
  acentos saturados son los cristales azules y magenta. Sombras neutras (`MI_PP_Anime_Cueva`) y una luz de relleno y contorno sobre los personajes
  (`M_PP_CharLight`). Las paredes mezclan las piezas A a D con distinto matiz, fondo y altura, con peñascos al pie; puentes y caminos llevan losas y empedrado.
- **Puzzles:** antorchas y prismas en piedra oscura con contorno de tinta. Apagados, símbolos claros mates y sin llama; encendidos, símbolos brillantes, llama
  o cristal y una luz fija. Los símbolos se distinguen por la forma, no solo por el color.
- **Altares de habilidad:** gema flotante, aro de piedras y haz de luz quieto (`M_ZoneBeam`), visibles desde lejos; aprendida la habilidad queda una gema
  apagada. El haz se desvanece con la cámara entre 8 y 3 m, para no velar la pantalla. `SM_ZoneGem`, `SM_ZoneHalo` y `SM_ZoneBeam` se generan en
  `build_zone_materials.py`.
- **Instancias:** todo lo repetido va en ISM o HISM; la hierba se reduce en las calidades bajas.
- **Efectos:** `NS_PulseCast`, `NS_PulseFlight`, `NS_PulseImpact`, `NS_DashTrail`, `NS_DashTrail_Reduced` (para «Reducir
  movimiento») y `NS_BarrierBreak`. Cada acción es un destello suave que solo se apaga; el juego debe pasarlo por el limitador de
  destellos y quitarlo con «Reducir parpadeo».
- **Pulso de Luz:** cometa cálido (cabeza en estrella y estela continua), aro y estrella al lanzar y al impactar. Núcleo claro y borde oscuro, para leerse
  sobre fondo claro u oscuro. Cada efecto sube y baja una sola vez.
- **Importación sin regrabados:** `import_zone_props.py` solo importa las mallas que faltan o cuyo FBX es más nuevo (`CENIZA_MESHES` fuerza las que se
  indiquen); `build_zone_materials.py` rehace maestros y mallas de marcas solo si cambia su código (`zone_material_signatures.json`;
  `CENIZA_ZONE_REBUILD=1` lo rehace todo) y las instancias solo si cambia un valor.

## Guardián de Cristal

Jefe de la Cueva: un capullo de cristal que flota, con cinco pétalos de dos tramos, núcleo dorado en el pecho y una sola rendija encendida por
mirada. `./Scripts/art.ps1 -Only Guardian` lo construye entero (unos cinco minutos): malla, texturas, esqueleto, clips, LOD y comprobaciones.
No admite el modo de solo exportar.

| Módulo | Qué hace |
|---|---|
| `guardian_kit.py` | Piezas talladas: hojas con nervio, muescas y grosor, agujas biseladas, tubos, aros y gemas; reparto de la UV |
| `guardian_body.py` | Volúmenes del cuerpo, de la coraza, de la púa y del fragmento, con sus pesos |
| `guardian_paint.py` | Pintura y horneado de las texturas, punto a punto sobre la malla |
| `guardian_rig.py` | Esqueleto, clips, LOD, exportación y comprobaciones |
| `guardian_preview.py` | Material de prueba y vistas previas; no exporta nada |

| Malla | Triángulos por LOD (los de las dos `SK_`, por reducción en Unreal al 50 %, aproximados) | Ranuras | Texturas (color y normal; máscaras a la mitad) |
|---|---|---|---|
| `SK_Guardian` | 33 939 / 16 968 | `Body`, `Petal`, `Glow` | `T_Guardian_*`, 2048² |
| `SK_GuardianArmor` | 6 017 / 3 007 | `Armor` | `T_GuardianArmor_*`, 1024² |
| `SM_GuardianSpike` | 3 816 / 1 525 | `Crystal` | `T_GuardianSpike_*`, 1024² |
| `SM_GuardianShard` | 578 / 230 | `Crystal` | `T_GuardianShard_*`, 256² |

El cuerpo y la coraza llevan un solo LOD reducido: con menos triángulos se abrían huecos en la cabeza y en las valvas, visibles en la calidad
baja, que siempre dibuja el último LOD.

Presupuesto: 40 000 triángulos con la coraza puesta, 4 materiales y 40 huesos (usa 38). Alto: 4 m, del suelo a la cresta; flota a 18 cm. Los pétalos en reposo abarcan
4,25 m; el radio de combate es de 1,3 m.

- **Color** (sRGB): ya lleva pintados el degradado de cada placa, las facetas, los cantos claros, las vetas, la sombra de las juntas y el
  rebote cálido del núcleo. No usa regiones ni color de vértice.
- **Máscaras** (lineal): R emisivo (núcleo, rendija y grietas; el brillo es color × R), G translucidez (filos y cristales finos: ensancha el contraluz),
  B brillo (cada faceta, el suyo).
- **Normal** (tangente, verde hacia abajo): facetas pintadas, chaflanes y labios de las grietas.
- **Material:** sombreado en tres bandas; contraluz = fresnel³ × (0,16 + 0,62 × G); reflejo de un cielo de tres tonos según la dirección reflejada, teñido
  con el color y multiplicado por B elevado a 1,6; destello duro donde B es alto. Las caras van a una sola cara. Es la receta de
  la vista previa: en el motor (`build_guardian_materials.py`) va iluminado como los demás enemigos, con las bandas de `M_PP_Anime`, y suma contraluz, reflejo
  tallado, destello y emisivo. Parámetros: `CoreGlow`, `HitFlash` y `Dissolve` (de arriba abajo).
- **Esqueleto:** `root`, `body`, `hips`, `chest`, `neck`, `head`, `core`, `tail_01` a `04`, `petal_<front|left|right|backleft|backright>_01` a `03` y
  `armor_01` a `12`. La coraza usa el mismo esqueleto y sigue la pose del cuerpo. `core` admite escala para el latido.
- **Coraza:** doce valvas que encajan entre los pétalos y los dejan libres, porque el Guardián ataca con ella puesta. Una valva por hueso: así
  llegan de una en una en `Shield` y saltan por separado en `Stagger`.
- **Púa:** origen a ras de suelo; baja a −42 cm para poder brotar. **Fragmento:** apunta a +X, origen en su centro.

| Clip | Fotogramas | Impacto y fin del golpe | Contenido |
|---|---|---|---|
| `Idle` | 90, ciclo | | Flota y respira |
| `Move` | 36, ciclo | | Una brazada de pétalos |
| `Awaken` | 54 | | De capullo cerrado (su primer fotograma sirve de reposo dormido) a abierto |
| `Sweep` | 93 | 35 y 48 | Aviso: los pétalos se estiran a un lado. Golpe: gira una vuelta entera |
| `Spikes` | 89 | 41 y 56 | Aviso: pétalos clavados hacia el suelo |
| `Shards` | 69 | 30 y 39 | Aviso: abanico completo. Golpe: latigazo hacia delante |
| `Shield` | 54 | | Llega y se cierra la coraza |
| `Stagger` | 96 | | La coraza salta y el cuerpo queda colgando, con el núcleo a la vista |
| `Hurt` | 12 | | Sacudida corta |
| `Defeat` | 78 | | Los pétalos se sueltan y el núcleo se apaga; la disolución la pone el material |

Los tiempos salen de `Data/Guardian.json`. Todos los clips, salvo el final de `Defeat` y el principio de `Awaken`, empiezan y acaban en la pose de
reposo. Se comprueban triángulos, ranuras, UV, huesos, pesos (cuatro como mucho), duración, raíz quieta, cierre de los ciclos y que la malla no
baje del suelo (en `Spikes` los pétalos se clavan 10 cm).

## Lectura de los FBX en Unreal
Las mallas con esqueleto se importan con el lector `ufbx` de Interchange (`Content/Python/fbx_reader.py`). El lector por
defecto rechaza la pose de enlace de estos esqueletos y deja los pies girados alrededor del tobillo; el aviso del registro
habla de poses de vinculación no válidas. Los clips y las mallas estáticas usan el lector por defecto.

## Interfaz: logotipo, piezas e iconos

`./Scripts/art.ps1 -Only Interface` dibuja todas las imágenes de la interfaz por código y las deja en
`Art/export/ui/T_UI_<Nombre>.png` (65 imágenes, 0,64 MB; tope 2,5 MB). Scripts en `Art/scripts/ui/`: `sdf.py` (formas por
campos de distancia y PNG sin metadatos), `glyphs.py` (contornos de letra), `logo.py`, `pieces.py`, `items.py` (objetos y corazón de vida), `talismans.py` (talismanes que se equipan y contraataque) y `sheet.py` (láminas de
revisión, que se guardan en `%LOCALAPPDATA%\CenizaYLuz-Dev\Captures\ui_*.png`). El resultado es idéntico en cada ejecución.

- Medidas en píxeles lógicos (1080p); cada PNG tiene el **doble** de píxeles.
- Salvo el logotipo, los objetos y `CorazonContorno`, son blancas o grises con la forma en la transparencia: el color lo pone el juego al teñirlas.
- El logotipo parte de los contornos de Philosopher Bold (OFL 1.1, `docs/LICENSES.md`), retocados: la C se abre y se convierte
  en la hebra de luz, y la última A se deshace en ceniza que se enciende hasta llegar a la chispa.
- Teclas, ratón y mando son dibujos genéricos, sin letras, colores ni marcas de fabricante; las letras las escribe el juego.

| Pieza (`T_UI_…`) | Tamaño | Márgenes izq., arr., der., ab. | En fracción de la imagen |
|---|---|---|---|
| `PanelRelleno`, `PanelBorde` (cortes de 28 y 12, borde de 2) | 64 × 64 | 16, 32, 32, 16 | 0,25 · 0,5 · 0,5 · 0,25 |
| `PlacaRelleno`, `PlacaContorno` (cortes de 16 y 8, contorno de 3) | 48 × 48 | 12, 20, 20, 12 | 0,25 · 0,4167 · 0,4167 · 0,25 |
| `TeclaRelleno`, `TeclaBorde` | 48 × 48 | 12, 14, 14, 14 | 0,25 · 0,2917 · 0,2917 · 0,2917 |
| `TeclaAnchaRelleno`, `TeclaAnchaBorde` | 96 × 48 | 12, 14, 14, 14 | 0,125 · 0,2917 · 0,1458 · 0,2917 |
| `Hebra` (se afina en los dos extremos) | 512 × 16 | 170, 0, 170, 0 | 0,332 · 0 · 0,332 · 0 |
| `HebraMitad` (se afina a la izquierda; en espejo para el otro lado) | 256 × 16 | 200, 0, 8, 0 | 0,7813 · 0 · 0,0313 · 0 |
| `Logo` | 640 × 200 | — | — |
| `Chispa`, `ChispaHueca` | 32 × 32 | — | — |
| `PuntaBrasa` (Lumbre; la cola, a la izquierda, a media altura) | 48 × 32 | — | — |
| `Luciernaga` (Bosque; se posa a 43 px del borde de arriba) | 48 × 48 | — | — |
| `SegmentoPrisma` (Cueva) | 128 × 16 | — | — |
| `IconoCandado`, `IconoAviso`, `IconoCorazon`, `IconoMoneda`, `IconoFlecha{Arriba, Abajo, Izquierda, Derecha}`, `IconoMenos`, `IconoGuardado` | 64 × 64 | — | — |
| `Raton`, `RatonIzquierdo`, `RatonDerecho`, `RatonRueda` | 64 × 64 | — | — |
| `Mando{Boton, Gatillo, Hombro}{Relleno, Borde}` | 64 × 64 | — | — |
| `MandoCruceta`, `MandoCruceta{Arriba, Abajo, Izquierda, Derecha}`, `MandoStick`, `MandoMenu` | 64 × 64 | — | — |
| `Objeto…` (tabla siguiente; en color, con contorno oscuro propio) | 96 × 96 | — | — |
| `CorazonRelleno`, `CorazonContorno` | 48 × 48 | — | — |

Los iconos de 64 se dibujan a menudo a 32 o 40, y los objetos y el corazón de vida también se reducen: necesitan mipmaps.
Las piezas de cortes, no.

| Objeto o habilidad | Imagen | Silueta |
|---|---|---|
| `Potion` | `ObjetoPocion` | Frasco en facetas con tapón |
| `Temple` | `ObjetoTemple` | Yunque y chispa |
| `Temple`, niveles 2 a 5 de la tienda | `ObjetoTemple2` … `ObjetoTemple5` | Igual, con cinco engastes: encendidos, tantos como el nivel |
| `Talisman` | `ObjetoTalisman` | Medallón con cordón y brasa |
| `SparkAmulet` | `ObjetoAmuletoChispa` | Collar abierto con cuatro rombos en abanico |
| `FirmStone` | `ObjetoPiedraFirmeza` | Peñasco ancho con una gota engastada |
| `SeekerPendant` | `ObjetoColganteBuscador` | Horquilla de dos ramas con una chispa colgada |
| `EchoSeal` | `ObjetoSelloEco` | Sello de seis lados y dos ecos sueltos de su canto |
| `BreakShard` | `ObjetoFragmentoRuptura` | Cristal partido en zigzag y dos esquirlas |
| `HeartFragment` | `ObjetoFragmentoCorazon` | Corazón con un cuarto lleno |
| `KeyClaro` | `ObjetoLlaveClaro` | Llave con dos hojas |
| `SealLight` | `ObjetoSelloLuz` | Disco de canto dentado |
| `Sparks` | `ObjetoChispas` | Tres lascas y su mota |
| Hoja de Luz | `ObjetoHojaLuz` | La Hoja del modelo, en diagonal |
| Pulso de Luz | `ObjetoPulso` | Dos ondas partidas y su centro |
| Impulso | `ObjetoImpulso` | Punta de cristal, dos lascas y tres estelas |
| Contraataque | `ObjetoContraataque` | Estallido, giro en U y la Hoja hacia arriba |

Los objetos se dibujan con tinte blanco; para apagarlos basta un tinte gris.

**Corazón de vida.** Las dos imágenes comparten lienzo y coinciden al píxel. Los cuartos se cortan por la mitad exacta del
lienzo en los dos ejes (píxel 48 de 96; 0,5 y 0,5 de la imagen). Orden de dibujo: `CorazonRelleno` entero en tono oscuro
translúcido (el hueco), encima los cuartos llenos de `CorazonRelleno` con su color y, al final, `CorazonContorno` sin teñir.
