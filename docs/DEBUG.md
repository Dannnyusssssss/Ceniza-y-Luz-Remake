# Depuración

Las herramientas de depuración solo existen en las compilaciones **Development**. La versión **Shipping** (la que se publica) no tiene consola de comandos, trucos ni parámetros de depuración.

## Compilaciones
| Comando | Resultado |
|---|---|
| `./Scripts/build.ps1` | Editor, Development |
| `./Scripts/build.ps1 -Target Game -Config Development` | Juego con consola y registro completo |
| `./Scripts/package.ps1 -Config Development` | Paquete Development en `Dist/Development/` |
| `./Scripts/package.ps1` | Paquete Shipping en `Dist/Shipping/` |

## Tests
`./Scripts/test.ps1` ejecuta los tests de Automation sin ventana. Con `-Filter CenizaYLuz.Logic` se limita a una parte. El informe y el registro quedan en `%LOCALAPPDATA%\CenizaYLuz-Dev\` (fuera del repositorio).

## Registros
- Editor y compilaciones Development: `Saved/Logs/` dentro del proyecto.
- Scripts del proyecto: `%LOCALAPPDATA%\CenizaYLuz-Dev\Logs\`.

## Parámetros de línea de comandos (solo Development)
| Parámetro | Efecto |
|---|---|
| `-Character=Alba` o `-Character=Ciro` | Empieza con ese personaje y salta el aviso inicial, el inicio y la selección. Un valor que no existe en los datos se ignora y se usa Alba. |
| `-ColorBlind=0..3` | Sustituye al filtro para daltonismo guardado en Ajustes (0 desactivado, 1 deuteranopía, 2 protanopía, 3 tritanopía). Un valor fuera de rango se ignora. |
| `-ColorBlindSeverity=1..10` | Sustituye la intensidad de la corrección del filtro (por defecto 3). Sirve para comparar intensidades en capturas. |
| `-ForceRes`, `-ResX`, `-ResY`, `-Windowed`, `-Fullscreen` | Con cualquiera de ellos no se aplican al arrancar la resolución ni el modo de ventana guardados en Ajustes (lo usa `./Scripts/capture.ps1`). |
| `-unattended` | Del motor. El juego deja de dibujar los píxeles reales si Windows escala la pantalla: para ver o medir en 4K, arranca sin él. |

Ejemplo: `UnrealEditor.exe CenizaYLuz.uproject -game -Character=Ciro -windowed -ResX=1280 -ResY=720`

## Panel de depuración (solo Development)
**F3** muestra u oculta un panel con: FPS, personaje, estado (locomoción, esquiva, combo y número de golpe), si es invulnerable y la vida del muñeco de práctica. F3 no es una acción reasignable y no aparece en Ajustes → Controles.

## Comandos de consola (solo Development)
| Comando | Efecto |
|---|---|
| `Ceniza.Overlay` | Igual que F3. |
| `Ceniza.Camera <giro> <inclinación> [settle]` | Orienta la cámara, en grados. Con `settle` la coloca de inmediato a su distancia, como si llevara un rato quieta. |
| `Ceniza.Key <Tecla>` | Pulsa y suelta una tecla como lo haría el jugador: en los menús llega como pulsación de interfaz y en juego como entrada del personaje. Nombres del motor, por ejemplo `Enter`, `Down`, `PageDown`, `Escape`, `SpaceBar`, `J`. |
| `Ceniza.Zone <Zona> [Entrada]` | Viaja a una zona, por ejemplo `Ceniza.Zone Cueva`. |
| `Ceniza.Goto <Tipo> <Id> [dx dy]` | Coloca al personaje junto a un objeto de la zona. |
| `Ceniza.Place <x> <y> [giro]` | Coloca al personaje en un punto del suelo, en centímetros. |
| `Ceniza.Learn <Pulse\|Dash>` | Aprende el Pulso o el Impulso (dentro de una zona). |
| `Ceniza.Solve <Puzzle>` | Resuelve un puzzle de la zona en la que está el personaje. |
| `Ceniza.Boss [damage <puntos>]` | Escribe en el registro el estado del combate con el Guardián; con `damage`, le quita vida. Una segunda línea dice si la sala está sellada (`seal`), cuántos enemigos invocados quedan (`summons`) y en cuántos puntos de la sala puede aparecer uno (`walkable`, y cuáles no en `blocked`). |
| `Ceniza.Charges <quedan>` | Empieza un combate con ese número de cargas de Luz (dentro de una partida). Se rellenan al acabar, como al jugar. |
| `Ceniza.Counter` | Concede el Contraataque de una Esquiva Perfecta. |
| `Ceniza.DefeatEnemies`, `Ceniza.DefeatPlayer` | Vence a los enemigos activos o deja al personaje sin vida. |
| `Ceniza.Give <Objeto> <cantidad>` | Mete objetos en la bolsa (dentro de una zona), por ejemplo `Ceniza.Give Sparks 400`. |
| `Ceniza.State` | Escribe en el registro el progreso de la aventura. |
| `Ceniza.Shot <nombre>` | Captura con la interfaz en `%LOCALAPPDATA%\CenizaYLuz-Dev\Captures\`. |
| `Ceniza.GamepadLost` | Actúa como si se desconectara el mando en uso, para ver la pausa que abre. |

### Interfaz y viaje
| Comando | Efecto |
|---|---|
| `Ceniza.UiShot <archivo.png>` | Captura con la interfaz en el archivo que se indique. |
| `Ceniza.UiTest <Pieces\|Modal\|Close> [0\|1\|2] [Keyboard\|Mouse\|Gamepad]` | Pantalla de muestra de las piezas de interfaz, con un tamaño de texto y un dispositivo. |
| `Ceniza.Front <pantalla> [0\|1\|2]` | Abre una pantalla de inicio con datos inventados: `Notice`, `Brief`, `Menu`, `MenuNoSave`, `MenuBad`, `Credits`, `NewGame`, `Quit`, `Veils`, `Settings` y las de selección (`Select`, `SelectCiro`, `SelectRapid`, `SelectModal`, `SelectArena`, `SelectVeils`, `SelectBack`). Necesita `-userdir`. |
| `Ceniza.Intro <segundos\|off>` | Deja la intro quieta en un instante. |
| `Ceniza.TextSize <0\|1\|2>` | Cambia el tamaño del texto (solo con `-userdir`). |
| `Ceniza.MenuDrift <-1..1\|off>` | Deja quieta la cámara de los menús en un punto de su vaivén. |
| `Ceniza.Travel.Cross <Salida>` | Lleva al personaje a una salida de la zona para que la cruce. |
| `Ceniza.Travel.Delay <segundos>` | Alarga los siguientes cambios de nivel (0 lo quita). |
| `Ceniza.Travel.Fail <0\|1\|2>` | Hace que el siguiente destino no se abra: 1 se detecta antes de abrirlo, 2 lo rechaza el motor. |
| `Ceniza.Travel.Show <Card\|Failed\|Banner\|Off> [Origen\|-] [Destino] [tamaño]` | Deja quieta en pantalla una pieza del viaje. |
| `Ceniza.Travel.Walk` | Recorre todos los tipos de viaje, los comprueba y cierra el juego. Necesita `-userdir`. |

Los comandos cambian el progreso y el juego lo guarda: para probar sin tocar la partida propia, arranca con `-userdir=<carpeta>`.

Los del motor más útiles para medir rendimiento son `stat fps`, `stat unit`, `stat gpu` y `stat rhi`. Para una captura con la interfaz: `Shot showui` (se guarda en `Saved/Screenshots/`).
