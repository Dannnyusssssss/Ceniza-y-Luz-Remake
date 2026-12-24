# Arte 3D: personajes, enemigos, objetos y animaciones

Los personajes, los enemigos, la Hoja de Luz, el muñeco de práctica y las animaciones se generan con scripts de
Python de Blender que viven en `Art/scripts/`. Los `.blend` de `Art/source/` y los FBX de `Art/export/` son
resultados: se pueden regenerar en cualquier momento.

## Regenerar

Requisitos: Blender (versión fija del proyecto) y la variable de entorno `BLENDER_EXE` con la ruta completa de
`blender.exe`.

| Comando | Resultado |
|---|---|
| `./Scripts/art.ps1` | Todo, en orden: Alba, Ciro, Blade, Dummy, Anims, Brumilla, Acechador, Coloso, Tirador, Projectile |
| `./Scripts/art.ps1 -Only Ciro` | Un modelo (`Alba`, `Ciro`, `Blade`, `Dummy`, `Anims`, `Brumilla`, `Acechador`, `Coloso`, `Tirador`, `Projectile`) |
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
| `Art/scripts/enemies/brumilla.py` | `SK_Brumilla.fbx`, `A_Brumilla_*.fbx` | Brumilla |
| `Art/scripts/enemies/acechador.py` | `SK_Acechador.fbx`, `A_Acechador_*.fbx` | Acechador |
| `Art/scripts/enemies/coloso.py` | `SK_Coloso.fbx`, `A_Coloso_*.fbx` | Coloso de Bruma |
| `Art/scripts/enemies/tirador.py` | `SK_Tirador.fbx`, `A_Tirador_*.fbx` | Tirador de Ceniza |
| `Art/scripts/enemies/projectile.py` | `SM_TiradorProjectile.fbx` | Bola de brasa del Tirador |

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
(cuerpos de revolución, tubos con punta, ojos, cejas, bocas y piedras). Herramientas de vista previa que no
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
  según la región. La excepción son los gemelos, que llevan texturas pintadas (ver «Texturas de Alba» y «Texturas de Ciro»).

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

En los enemigos y el proyectil, los colores salen de las tres columnas de su fila en `Data/Enemies.csv`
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

Cada enemigo tiene su propio esqueleto, pequeño (objeto `Armature`, `root` en el suelo sin deformar, máximo 4
huesos por vértice):

| Enemigo | Huesos |
|---|---|
| `SK_Brumilla` (7) | `root`, `body`, `tuft`, `arm_l/r`, `foot_l/r` |
| `SK_Acechador` (16) | `root`, `hips`, `spine`, `neck`, `head`, `tail_01..03`, `front_upper_l/r`, `front_lower_l/r`, `back_upper_l/r`, `back_lower_l/r` |
| `SK_Coloso` (16) | `root`, `pelvis`, `spine`, `head`, `upperarm_l/r`, `lowerarm_l/r`, `hand_l/r`, `thigh_l/r`, `calf_l/r`, `foot_l/r` |
| `SK_Tirador` (10) | `root`, `body`, `chest`, `head`, `snout`, `muzzle`, `arm_l/r`, `trail_01..02` |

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

- **Tiempos:** la duración de los ataques y de la esquiva sale de `Data/Balance.csv` (`Combo*.Duration`,
  `Dodge.Duration`, redondeada al fotograma). Cada golpe tiene la anticipación antes de `HitFrom`, el corte entre
  `HitFrom` y `HitTo` (la Hoja pasa por delante del personaje) y el seguimiento después.
- **Desplazamiento:** en `A_Walk` y `A_Run` el pie apoyado retrocede exactamente a la velocidad de los datos
  (`Player.WalkSpeed`, `Player.RunSpeed`) y rueda del talón a la punta sin deslizar. Si cambian esas
  velocidades, se vuelven a generar los clips.
- **Rig por código** (`lib/rig.py`): piernas por IK con el pie apoyado de verdad, brazos por IK en el espacio
  del pecho, la mano derecha siempre cerrada sobre la empuñadura.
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

Las duraciones se redondean al fotograma. En `Attack` el golpe (impacto) es el fotograma 0 y la ventana activa
llega hasta `Active` (fotograma `round(Active × 30)`); las acciones del `.blend` llevan los marcadores
`Impact` y `ActiveEnd` con esos fotogramas, y el juego crea sus notificaciones a partir de los mismos datos del
CSV. Si cambian esos tiempos, se vuelven a generar los clips.

## Presupuestos y comprobaciones

| Modelo | Triángulos | Materiales | Huesos | Texturas |
|---|---|---|---|---|
| `SK_Alba` | ≤ 280 000 | ≤ 6 | ≤ 90 | ≤ 2048² (la cara, 4096 × 1024) |
| `SK_Ciro` | ≤ 280 000 | ≤ 6 | ≤ 90 | ≤ 2048² (la cara, 4096 × 1024) |
| Objetos (`SM_Blade`, `SM_Dummy`, `SM_TiradorProjectile`) | ≤ 5 000 | ≤ 2 | 0 | — |
| Enemigos (`SK_Brumilla`, `SK_Acechador`, `SK_Coloso`, `SK_Tirador`) | ≤ 25 000 | ≤ 4 | ≤ 40 | ≤ 2048² |

Los LOD se generan en Unreal, salvo los de la naturaleza. `./Scripts/art.ps1` reimporta cada FBX y comprueba: triángulos, materiales,
huesos (lista y orden idénticos en los dos gemelos y en cada clip), regiones válidas, todos los vértices con
peso y como mucho 4 influencias, altura, que el modelo mire a +X y que las normales de la cara miren adelante.
En los clips: duración frente a `Data/Balance.csv` (±1 fotograma), raíz quieta, pies que no atraviesan el suelo
ni patinan, punto más bajo de la malla deformada (con 4 cm de margen para el pelo suelto) y que en el fotograma de
impacto la Hoja esté delante.
En los enemigos: ranuras `Body` y `Glow` (cada cara en la suya según su región), huesos del módulo, pesos,
alto, que los ojos miren a +X y, en cada clip, duración frente a los CSV (±1 fotograma), raíz quieta y que la
malla deformada no baje del suelo.

## Lumbre: personajes no jugables y objetos

| Comando | Fuente | Salida |
|---|---|---|
| `./Scripts/art.ps1 -Only Oren` | `npcs/oren.py` | `SK_Oren.fbx`, `T_Oren_Face.png`, `T_Oren_Body.png`, `T_Oren_Hair.png` |
| `./Scripts/art.ps1 -Only Villager` | `npcs/villager.py` | `SK_Villager.fbx`, `T_Villager_Face_<Nombre>.png` (una por aldeano) |
| `./Scripts/art.ps1 -Only LumbreProps` | `props/lumbre_props.py` | `SM_Chest`, `SM_ChestLid`, `SM_Beacon`, `SM_Spark`, `SM_Key`, `SM_Switch`, `SM_PressurePlate` (`.fbx`) |

Los `.blend` son `Art/source/oren.blend`, `villager.blend` y `lumbre_props.blend`; vistas previas en
`previews\hito4\D\`. La parte común de los personajes está en `npcs/npc_kit.py`.

### Oren y el aldeano base

- **Esqueleto:** el de los gemelos, idéntico (79 huesos, misma lista, orden y pose de referencia que `SK_Ciro`; la
  comprobación lo compara hueso a hueso). Se importan sobre `SKEL_Twins` y usan sus clips. El volumen propio (la barriga
  de Oren) solo cambia la malla. Ranuras `Body`, `Hair` y `Face`, regiones como los gemelos (sin `Cloth`, `Blade`,
  `Hilt` ni `Guard`) y oclusión ambiental multiplicada en el canal **G**.
- **Colores:** su fila de `Data/Npcs.csv` (`SkinColor` … `BootsColor`); la columna `HeightScale` la aplica el juego como
  escala de la malla.
- **Oren:** texturas pintadas en las tres ranuras, como Alba (`M_CharPainted`): `T_Oren_Body` (2048², horneada desde
  su paleta con variaciones de pincel), `T_Oren_Hair` (1024², una tira de la raíz a la punta que comparten todos los
  mechones) y el atlas `T_Oren_Face` con bigote y perilla. Si cambian sus colores en `Npcs.csv`, se vuelve a generar.
- **Aldeano:** una sola malla para todas las filas con `Model = Villager`. El cuerpo y el pelo van con colores por
  región (`M_CharBody`): cada aldeano es una instancia de material con los colores de su fila. Solo el atlas de la
  cara cambia por aldeano (iris y cejas): `T_Villager_Face_<Nombre>`.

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

Presupuestos: `SK_Oren` ≤ 60 000 triángulos, `SK_Villager` ≤ 30 000 (≤ 6 materiales, ≤ 90 huesos, texturas ≤ 2048²); cada
objeto ≤ 5 000 triángulos y ≤ 2 materiales. La comprobación de los objetos mira triángulos, ranuras (cada cara en la de su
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

El entorno no lleva contorno. El de los interactuables mide lo mismo en pantalla a cualquier distancia (mínimo 1,25 px del
render) y no parpadea. La curva de tono que usan las bandas está medida sobre el motor: si cambia el mapeador de tonos, hay
que volver a medirla.

## Naturaleza: árbol, hierba y colinas

`./Scripts/art.ps1 -Only Nature` (`props/nature.py`) genera `Art/source/nature.blend` y ocho mallas fijas. Todo es
geometría opaca, sin tarjetas con transparencia ni texturas. Vistas previas en `previews\hito45\C\`.

| Malla | Triángulos (máx.) | Medidas (cm) | Ranuras |
|---|---|---|---|
| `SM_TreeA`, `_LOD1`, `_LOD2` | 12 000 / 3 500 / 900 | 658 × 819 de copa, 695 de alto | `Bark`, `Leaves` |
| `SM_GrassA`, `_LOD1` | 220 / 80 | 65 × 64, 32 de alto | `Grass` |
| `SM_GrassB`, `_LOD1` | 220 / 80 | 67 × 78, 22 de alto | `Grass` |
| `SM_HillsA` | 6 000 | arco de 150°, radios de 90, 132 y 180 m | `Hills` |

- **Origen:** en el suelo y en el centro del tronco o de la mata; la base baja de 4 a 19 cm bajo z = 0. El de las colinas
  es el **centro del arco**: la malla se coloca en el centro de la zona, a la altura del suelo, sin escala, y mira hacia +X.
  Tres copias giradas 120° cierran el horizonte (los extremos bajan hasta el suelo y se solapan). El faldón llega a 29 m bajo
  el origen, así que el borde inferior queda tapado por el terreno.
- **LOD:** las mallas `_LODn` se hacen aquí y se importan como LOD de la principal, sin reductor automático. Los tres LOD del
  árbol comparten tronco, masas y la misma lista ordenada de puntos de hojas; el informe compara sus siluetas.
- **Color de vértice** (bytes sin conversión): **R** peso del viento, de 0 (tronco, uniones, base) a 1 (punta o borde de la
  masa); **G** azar por hoja o brizna, y en las colinas el plano (0, 0,5 y 1, de cerca a lejos); **B** oclusión suave de 0,45
  a 1, y en la hierba la altura (0 en la base, 1 en la punta) para tomar abajo el color del suelo; A = 1.
- **UV0:** en la corteza, metros reales (1 = 100 cm, V a lo largo del tronco o la rama; U repite sin salto cada 0,5 m). En hojas
  y briznas, de 0 a 1 de lado a lado y de la base a la punta.
- **Normales propias:** hojas y núcleo usan la de la forma suave de su masa mezclada con la de la copa; la hierba, hacia arriba
  y algo hacia fuera en las puntas. Hay que importarlas, no recalcularlas. Hojas y briznas se ven por las dos caras: el
  material de dos caras debe anular el cambio de signo de la normal en la cara de atrás.

En el árbol, la comprobación falla si la punta de una rama no queda al menos 30 cm dentro de una masa de follaje o si una hoja
arranca a más de 6 cm del núcleo. Además reimporta cada FBX y mira triángulos, ranuras, alto, que la base se hunda, posición, color y UV iguales, y que
las normales no se desvíen más de 1° de media. El informe guarda una huella (`digest`) por malla: con la misma semilla, dos
ejecuciones dan la misma.

### En Unreal

`./Scripts/import.ps1 -Script import_nature.py` (después de `build_env_materials.py`) importa las mallas a
`/Game/Props/Nature/`, monta sus LOD (pantalla 1 / 0,42 / 0,18 en el árbol; 1 / 0,07 en la hierba), pone una cápsula solo
en el tronco y crea sus materiales y el cielo pintado. LOD propios, sin Nanite.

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

## Lectura de los FBX en Unreal
Las mallas con esqueleto se importan con el lector `ufbx` de Interchange (`Content/Python/fbx_reader.py`). El lector por
defecto rechaza la pose de enlace de estos esqueletos y deja los pies girados alrededor del tobillo; el aviso del registro
habla de poses de vinculación no válidas. Los clips y las mallas estáticas usan el lector por defecto.
