# Arquitectura de Ceniza y Luz

Ceniza y Luz es una aventura de acción en tercera persona para Windows, hecha con Unreal Engine 5.8 y C++. Este documento
explica cómo está organizado el proyecto, por dónde pasan los datos y qué hay que tocar para ampliarlo.

Otros documentos: [arte 3D](ART.md), [depuración](DEBUG.md) y [licencias](LICENSES.md).

## Visión general

El proyecto se apoya en tres ideas:

1. **Las reglas no dependen del motor.** El combate, los enemigos, los puzzles, la economía o el guardado son C++ sin
   objetos de Unreal, así que se prueban sin abrir un mapa.
2. **El contenido es texto.** Zonas, enemigos, objetos, diálogos y números de juego viven en `Data/`, en CSV y JSON.
3. **Los assets se pueden regenerar.** Los modelos salen de scripts de Blender, y los materiales y mapas, de scripts de
   Python del editor.

```mermaid
flowchart LR
  subgraph Fuentes
    D["Data/ (CSV y JSON)"]
    A["Art/scripts/ (Blender)"]
  end
  A -->|Scripts/art.ps1| F["Art/export/ (FBX)"]
  D -->|Scripts/import.ps1| P["Content/Python/ (editor)"]
  F -->|Scripts/import.ps1| P
  P --> C["Content/ (tablas, mallas, materiales y mapas)"]
  C --> G["CenizaYLuz (juego)"]
  L["CenizaLogic (reglas)"] --> G
  L --> T["CenizaLogicTests"]
```

## Carpetas

| Carpeta | Contenido |
|---|---|
| `Source/` | Los tres módulos de C++ |
| `Data/` | Datos y textos del juego: la fuente de verdad |
| `Art/` | Scripts de Blender (`scripts/`), archivos `.blend` (`source/`) y FBX (`export/`) |
| `Content/` | Assets de Unreal, casi todos generados. `Content/Python/` guarda los scripts del editor |
| `Config/` | Configuración del motor, del juego, de los controles y de la escalabilidad gráfica |
| `Scripts/` | Órdenes de PowerShell para compilar, probar, importar, capturar y empaquetar |
| `docs/` | Esta documentación |

Los binarios (`.uasset`, `.umap`, `.fbx`, `.blend` y texturas) se guardan con Git LFS.

## Módulos

| Módulo | Depende de | Responsabilidad |
|---|---|---|
| `CenizaLogic` | solo `Core` | Las reglas: combo, daño, esquiva, Pulso, Impulso, enemigos, Guardián, oleadas, inventario, tienda, puzzles, diálogos, progreso, cámara, viaje entre zonas, orden de las pantallas, cuándo se ve el HUD y formato de la partida y de los ajustes |
| `CenizaYLuz` | `CenizaLogic` y el motor | El juego: personaje, enemigos en el mundo, controles, interfaz, lectura de datos y disco |
| `CenizaLogicTests` | `CenizaLogic` | Pruebas de las reglas; solo existe en el editor |

La dependencia va siempre en la misma dirección: `CenizaLogic` no conoce al juego.

### Cómo se comunican

- **Paso fijo.** La lógica avanza a 60 pasos por segundo sea cual sea la tasa de imagen (`Ceniza::FFixedStepper`), y la
  imagen interpola entre pasos.
- **Eventos.** Las reglas no reproducen efectos ni tocan la interfaz: devuelven eventos (`Ceniza::FLogicEvent`), como
  «golpe recibido» o «chispas soltadas», y el juego decide cómo mostrarlos.
- **Azar con semilla.** Las reglas reciben el generador (`Ceniza::FRng`) desde fuera; con la misma semilla dan el mismo
  resultado.

### Subsistemas del juego

| Clase | Qué hace |
|---|---|
| `UCenizaSettingsSubsystem` | Carga, valida y guarda los ajustes |
| `UCenizaTextSubsystem` | Entrega los textos |
| `UCenizaSessionSubsystem` | Recuerda el personaje elegido y a dónde se entra al cambiar de nivel |
| `UCenizaAdventureSubsystem` | Mantiene el progreso de la aventura y su archivo |
| `UCenizaZoneSubsystem` | Da comportamiento a lo que hay en el mapa: vecinos, cofres, faros, portones, puzzles y salidas; también las habilidades, los altares donde se aprenden y las grietas |
| `UCenizaBossSubsystem` | Lleva el combate contra el Guardián de Cristal: avisos, golpes, fragmentos, coraza y barra de vida |
| `UCenizaArenaSubsystem` | Dirige a los enemigos activos, sus proyectiles y las oleadas de la arena de práctica |
| `UCenizaTravelSubsystem` | Único que cambia de nivel: salidas, partidas nuevas y guardadas, regreso tras caer, arena y vuelta al inicio |
| `UCenizaCombatSubsystem` | Reparte los golpes del jugador entre los objetivos registrados y decide si un muro cubre de un golpe, venga de quien venga |
| `UCenizaFeedbackSubsystem` | Único paso para destellos, sacudidas y pausas de golpe: aplica los límites de seguridad visual y los ajustes de accesibilidad |
| `UCenizaAmbientSubsystem` | Transmite «Reducir parpadeo» y «Reducir movimiento» a los materiales del escenario |
| `UCenizaInputSubsystem` | Controles y su reasignación |

La interfaz se construye en C++ con Slate (ver [Interfaz](#interfaz)). La animación mezcla los clips en clases nativas
(`UCenizaAnimInstance`, `UCenizaEnemyAnimInstance` y `UCenizaGuardianAnimInstance`), sin grafos de animación.

### Viaje entre zonas

`Ceniza::FTravelTimeline` es la línea de tiempo del viaje, sin motor: el personaje sale andando, la pantalla se cierra a tinta,
una tarjeta nombra el destino mientras cambia el nivel y la zona nueva se abre con el personaje ya en marcha y su nombre. La
tarjeta se puede saltar cuando lleva un momento legible y el destino está listo. `UCenizaTravelSubsystem` le da el reloj,
sujeta al personaje y los controles mientras dura y, si el destino no se abre, lo dice y devuelve al jugador a donde estaba.
Con «Reducir movimiento» las transiciones son solo fundidos.

### Habilidades y Guardián

- **Pulso e Impulso.** `Ceniza::FAbilityRunner` decide cuándo se pueden usar y avanza el disparo (`Ceniza::FPulse`) y la carrera
  (`Ceniza::FDash`). La carrera se planea antes de empezar: no atraviesa muros ni portones y nunca termina sobre una grieta.
  Si el Pulso alcanza a un enemigo o al Guardián, la espera hasta el siguiente es más larga (`Pulse.CombatCooldown`); en los puzzles
  no cambia.
- **Grietas.** Cierran el paso al caminar. Si el jugador queda dentro de una, `Ceniza::FCrackGuard` lo devuelve al último borde seguro.
- **Guardián.** `Ceniza::FGuardian` tiene las reglas: dos fases, tres ataques en orden fijo y una coraza que solo rompe el Impulso.
  `UCenizaBossSubsystem` lo conecta con el jugador y `ACenizaGuardian` lo dibuja. Cada ataque marca en el suelo la zona de peligro
  antes de golpear. Si el jugador se aleja más de `farDistance`, el Guardián se acerca más deprisa y elige sus ataques a distancia
  (`far` en `Guardian.json`).
- **Sala del jefe.** Mientras el Guardián sigue en pie, los demás enemigos no entran en su sala (`bossRoom` en `Zones.json`) y pierden de
  vista a quien esté dentro.
- **Reintentar.** Tras una derrota se vuelve al último faro encendido o, si no hay ninguno, a la entrada por la que se llegó a la zona.
- **Destellos.** Los de las habilidades y los del Guardián piden permiso a `UCenizaFeedbackSubsystem`, igual que los demás.

## Interfaz

Todo lo que no es el escenario se dibuja con Slate desde `Source/CenizaYLuz/Private/UI/`. Qué pantalla sigue a cuál lo decide
`Ceniza::FScreenFlow`; `FCenizaScreenHost` pone la que toca y alterna los controles entre menú y juego.

| Carpeta o archivo | Contenido |
|---|---|
| `CenizaUiStyle` | Colores, medidas, tipografías y tiempos. Las pantallas no llevan colores propios |
| `Kit/` | Piezas comunes: página, pila de páginas, fila, selector, lista con barra, panel, modal, barra de acciones y lector de entrada |
| `Front/` | Intro, tarjeta «Antes de empezar», portada, selección y créditos |
| `Pause/` | Pausa, panel de controles y derrota |
| `Settings/` | Ajustes en cuatro pestañas y reasignación de teclas y botones |
| `Panels/` | Diálogos y letreros, tienda e inventario |
| `Travel/` | Tarjeta de viaje y nombre de la zona |
| `CenizaHud*`, `SCenizaHearts`, `SCenizaAbilityDial`, `SCenizaBossBar` | HUD |

- **Foco y entrada.** Solo la página de arriba recibe órdenes y siempre hay un elemento con el foco. Las teclas, los botones y
  las palancas se traducen en órdenes de menú (`Ceniza::EUiCommand`), y los avisos de la barra de acciones cambian con el último
  dispositivo usado.
- **Intro.** Cada arranque empieza con el logotipo sobre tinta, que se puede saltar (`Ceniza::FBootIntro`). La tarjeta «Antes de
  empezar» aparece completa la primera vez y se puede volver a abrir desde Accesibilidad.
- **Portada y selección.** Son escenas de Lumbre: `ACenizaMenuStage` coloca a los gemelos y usa las cámaras y marcas que pone
  `Content/Python/zones_menu.py`. La portada está en el Santuario de la Hoja de Luz.
- **HUD.** `Ceniza::FHudVisibility` decide qué se ve: la vida se atenúa sin peligro y las chispas y el objetivo aparecen al
  cambiar, salvo con «HUD siempre visible».
- **Diálogos, tienda e inventario.** El texto se corta en páginas que aparecen letra a letra y nunca avanzan solas; las cuentas de
  la tienda y las casillas del inventario son reglas de `CenizaLogic`.
- **Pausa y derrota.** El juego se pausa también si la ventana pierde el foco o se desconecta el mando en uso, y la pausa dice por
  qué. La derrota ignora la confirmación durante el primer momento, para que un ataque pulsado al caer no reintente solo.
- **Ajustes.** Se aplican y se guardan al cambiarlos.

## Datos

`Data/` se importa como tablas de datos y una tabla de textos en `/Game/Data`:

```powershell
./Scripts/import.ps1 -DataOnly
```

El importador valida primero columnas, rangos, identificadores y referencias entre archivos; si algo falla, no crea ninguna
tabla. Los `.uasset` de `/Game/Data` no se editan a mano: se cambia el texto y se vuelve a importar.

| Archivo | Contenido |
|---|---|
| `Balance.csv` | Números de juego, con su mínimo y su máximo |
| `Characters.csv`, `Enemies.csv`, `Npcs.csv` | Personajes, enemigos y vecinos |
| `Items.csv`, `Shop.csv`, `Chests.csv` | Objetos, tienda y cofres |
| `Zones.json`, `Puzzles.json` | Disposición de cada zona y sus puzzles |
| `Guardian.json` | Vida, tiempos, patrones y ataques del Guardián de Cristal |
| `Waves.csv`, `Arena.json` | Arena de práctica |
| `Texts.csv`, `Dialogues.csv` | Textos y diálogos |
| `Quality.csv` | Valores de referencia de cada nivel de calidad |

## Arte y mapas

1. `./Scripts/art.ps1` ejecuta los scripts de Blender y escribe los `.blend` y los FBX. Las convenciones de nombres,
   escala y color de vértice están en [ART.md](ART.md).
2. `./Scripts/import.ps1` importa los FBX y crea materiales y mapas. Con `-Script <archivo.py>` ejecuta un solo paso.
3. `Content/Python/build_zones.py` monta los mapas de las zonas a partir de `Zones.json` y `Puzzles.json`: suelo con
   relieve, caminos, edificios, vegetación, objetos, luz y navegación.
   La Ciénaga y la Cueva se montan desde `zones_wilds.py` y sus módulos. Con `CENIZA_ZONES=Cueva` se rehace solo ese mapa.
   Si algún punto de la zona queda fuera de la navegación, el mapa no se guarda.

**Los mapas de las zonas no se editan a mano:** el script los reconstruye enteros y se perderían los cambios. El juego
reconoce los objetos del mapa por dos etiquetas, su identificador y su tipo.

Las piezas repetidas (árboles, hierba, flores, bordillos) se agrupan en mallas instanciadas.

## Partida y ajustes

Los dos se guardan como texto en `%LOCALAPPDATA%\CenizaYLuz\Saved\`: la partida en `SaveGames\Partida.sav` y los ajustes en
`Settings\Settings.txt`.

- Cada archivo lleva versión, y las versiones antiguas se migran al cargarlas.
- El contenido se valida campo por campo. Lo que no es válido se sustituye por un valor correcto; si el archivo entero es
  inservible, se guarda una copia `.bak` y se empieza con valores por defecto.
- Se escribe primero en un archivo `.tmp` y después se renombra. Si la escritura se interrumpe y no queda archivo
  principal, el `.tmp` se recupera solo cuando está completo y supera la misma validación.

El juego funciona sin conexión: no usa servicios en línea ni envía datos.

## Pruebas

```powershell
./Scripts/format.ps1 -Check
./Scripts/build.ps1
./Scripts/test.ps1
```

| Dónde | Qué prueba |
|---|---|
| `Source/CenizaLogicTests/` | Las reglas, sin motor |
| `Source/CenizaYLuz/Private/*Tests.cpp` | Lo que necesita el motor: datos importados, assets, mapas frente a `Data/`, disco y colisiones |

El aspecto, el sonido y el rendimiento no se cubren con pruebas automáticas: `./Scripts/capture.ps1` toma fotos con cámaras
fijas y perfiles de rendimiento, que se revisan a mano.

## Cómo ampliar el juego

### Un objeto

1. Añadir la fila a `Data/Items.csv` y sus textos a `Data/Texts.csv`.
2. Colocarlo en `Data/Chests.csv` o en `Data/Shop.csv`.
3. Importar con `./Scripts/import.ps1 -DataOnly` y pasar las pruebas.

Un **tipo** de objeto nuevo necesita código: `Ceniza::EItemType` en `CenizaItems.h`, sus reglas y la lista `ITEM_TYPES` de
`Content/Python/world_data.py`.

### Un enemigo

1. Añadir la fila a `Data/Enemies.csv` con uno de los comportamientos que existen (`Charger`, `Circler`, `Brute` o
   `Shooter`) y su nombre a `Data/Texts.csv`.
2. Crear el modelo en `Art/scripts/enemies/` con seis clips (`Idle`, `Move`, `Windup`, `Attack`, `Stagger` y `Spawn`), y
   darlo de alta en `Art/scripts/build.py` y en `Scripts/art.ps1`.
3. Añadirlo a la lista `ENEMIES` de `Content/Python/import_enemies.py` e importarlo. El juego busca sus assets por
   nombre en `/Game/Characters/Enemies/<Nombre>`.
4. Situarlo en `Data/Zones.json` o en `Data/Waves.csv`.

Un comportamiento nuevo es una regla: va en `CenizaLogic`, con sus pruebas.

### Una zona

1. Describirla en `Data/Zones.json`, con sus cofres, vecinos, diálogos y puzzles en los archivos correspondientes.
2. Añadirla a `ZONES`, `DEFAULT_ENTRY` y las cámaras de captura en `Content/Python/build_zones.py`, y a `MOODS`, que
   define su luz, en `Content/Python/zones_common.py`.
3. Añadir a `Data/Texts.csv` sus nombres (`Zone.<Id>.Name`, `.To`, `.The` y `.Subtitle`), que usan el viaje y la pausa.
4. Importar los datos, ejecutar `./Scripts/import.ps1 -Script build_zones.py` y añadir el mapa `L_<Zona>` a `MapsToCook` en
   `Config/DefaultGame.ini`.
5. Pasar las pruebas, que comparan el mapa con los datos.

Los identificadores de zonas, cofres, portones y puzzles quedan escritos en las partidas: cambiarlos exige una migración.

## Límites conocidos

- Hay cuatro zonas jugables (Lumbre, el Bosque, la Ciénaga de Ecos y la Cueva de Prisma), además de la arena de práctica. El paso a la
  Fortaleza está cerrado.
- El Guardián es el único jefe y sus reglas son propias: otro jefe necesita su clase en `CenizaLogic` y su actor.
- El juego todavía no tiene sonido.
- Solo se compila y se prueba en Windows de 64 bits.
- El alcance de los golpes cuerpo a cuerpo se calcula en el plano del suelo, sin tener en cuenta la diferencia de altura.
- Muros, troncos y portones cerrados cubren de los golpes cuerpo a cuerpo, tanto de la Hoja como de los enemigos. Esa cobertura
  se mide a 120 cm del suelo, así que un obstáculo más bajo no protege.
