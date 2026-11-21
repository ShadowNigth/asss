# Counter-Strike 1.5 — Port Completo Standalone en C++17

Reimplementación **standalone en C++17 desde cero** (sin dependencias externas obligatorias) de **Counter-Strike 1.5** (`cs15_retail`, junio 2002) basado en el repositorio de preservación [`Ch0wW/counterstrike-betas`](https://github.com/Ch0wW/counterstrike-betas).

Incluye un **motor 3D por software propio**, **cargadores binarios nativos de formatos GoldSrc** (`.bsp` v30, `.wad` WAD3, `.mdl` StudioMDL v10, `.pak`, `.wav`), física `PM_Move`, el arsenal completo de CS 1.5, economía, modos de juego, bots tácticos, servidor dedicado UDP y vista previa jugable en vivo.

---

## Características Implementadas

### 1. Motor 3D y Cargadores GoldSrc (100% C++17)
- **Renderizador 3D por Software (`renderer.cpp`)**: Rasterizador de triángulos texturizados con corrección de perspectiva (`1/z`, `u/z`, `v/z`), Z-buffer, recorte contra plano cercano, frustum culling, niebla por distancia, iluminación direccional + lightmaps, modelos 3D articulados (CT / T / VIP / Rehenes), viewmodels 3D en primera persona, trazadoras, partículas, humo volumétrico, mira telescópica, visión nocturna y efecto flashbang.
- **Cargador GoldSrc BSP v30 (`bsp_loader.cpp`)**: Parsea los 15 lumps originales de Half-Life 1 / CS 1.5 (`ENTITIES`, `PLANES`, `TEXTURES`, `VERTICES`, `VISIBILITY`, `NODES`, `TEXINFO`, `FACES`, `LIGHTING`, `CLIPNODES`, `LEAVES`, `MARKSURFACES`, `EDGES`, `SURFEDGES`, `MODELS`) con colisión y raycasting sobre el árbol BSP.
- **Cargador WAD3 (`wad_loader.cpp`)**: Decodifica texturas `MipTex` (0x43) con paletas indexadas de 256 colores y transparencia alfa (`{`).
- **Cargador StudioMDL v10 (`mdl_loader.cpp`)**: Parsea huesos, hitboxes, secuencias de animación, texturas embebidas y bodyparts de modelos `.mdl`.
- **Cargadores PAK y WAV (`pak_loader.cpp`, `wav_loader.hpp`)**: Lectura directa de archivos `.pak` y audio PCM `.wav`.
- **Mapas integrados + Mapas originales**: Incluye versiones jugables integradas de `de_dust2`, `cs_office`, `de_aztec` y `as_oilrig`, y además permite cargar directamente cualquier `.bsp` + `.wad` real de la rama `cs15_retail`.

### 2. Jugabilidad Auténtica de Counter-Strike 1.5
- **Física GoldSrc `PM_Move` (`player.cpp`)**: Aceleración en tierra y aire (air-strafing), fricción, agachado con verificación de techo, subida automática de escaleras, stamina al saltar/aterrizar y daño por caída.
- **Arsenal completo de CS 1.5 (23 armas + C4 + Granadas + Equipo)**:
  - **Cuchillo**: corte rápido (`Click Izq`) y puñalada pesada / backstab (`Click Der`).
  - **Pistolas**: Glock 18 (semi + ráfaga de 3 tiros), USP .45 (silenciador acoplable), P228, Desert Eagle .50C, Five-SeveN (CT), Dual Elites (T).
  - **Escopetas**: M3 Super 90, XM1014 Auto (recarga cartucho por cartucho).
  - **Subfusiles**: TMP (CT), MAC-10 (T), MP5 Navy, UMP-45, P90.
  - **Rifles**: AK-47 (T), M4A1 Carbine (CT, silenciador acoplable), Scout, SG-552 (T), Steyr AUG (CT), AWP Magnum, G3/SG-1 (T), SG-550 (CT).
  - **Ametralladora**: M249 Para.
  - **Granadas y Equipo**: HE Grenade, Flashbang, Smoke Grenade, Kevlar, Kevlar + Casco, Defusal Kit (CT), NightVision, C4.
- **Balística y Hitboxes**: Retroceso dinámico, dispersión según movimiento/salto/agachado, hitboxes diferenciados (`Head` 4x, `Stomach` 1.25x, `Chest` 1x, `Limb` 0.75x), penetración de armadura y *wallbang* a través de cajas y puertas de madera.
- **Economía y Menú de Compra (`B`)**: Dinero inicial `$800` (máx. `$16000`), recompensas por kill (`+$300`), victoria de ronda, racha de derrotas y menú numérico clásico `1-8`.
- **Modos de Juego**:
  - **Bomb Defusal (`de_`)**: Plantado de C4 (3s), temporizador con pitidos (45s), desactivación (`E`: 10s o 5s con kit) y explosión.
  - **Hostage Rescue (`cs_`)**: 4 rehenes interactivos (`E` para escoltar hasta la zona de rescate CT).
  - **VIP Assassination (`as_`)**: Escolta del VIP (200 de armadura + USP) hasta el helipuerto.
- **Bots Tácticos (`bot.cpp`)**: Compra automática, navegación por grafo de waypoints, combate con cobertura/strafe, plantado/desactivación de C4 y rescate de rehenes.
- **HUD Clásico CS 1.5 + Consola (`\``)**: Radar circular, killfeed, marcador (`Tab`), menú de equipos (`M`), menú de compra (`B`) y consola con CVars (`sv_gravity`, `mp_startmoney`, `mp_freezetime`, `bot_quota`, `map`, `give`, `god`, `noclip`, `impulse 101`, `restart`, `status`).

### 3. Múltiples Frontends y Servidor Dedicado
- **`--web` (Cero dependencias)**: Servidor HTTP + WebSocket (RFC-6455) embebido en C++17 con codificador Baseline JPEG propio (`jpeg_encoder.cpp`) y cliente HTML5 Canvas + Pointer Lock + sintetizador WebAudio SFX.
- **`--sdl`**: Ventana de escritorio nativa con SDL2 (compilable con `make sdl2` o `cmake -DENABLE_SDL2=ON`).
- **`--dedicated`**: Servidor dedicado UDP con soporte de consultas estilo GoldSrc (`A2S_INFO`) y snapshots binarios de estado.
- **`--terminal`**: Vista previa 24-bit ANSI directa en consola.

---

## Compilación y Ejecución

### Inicio automático en 1 comando (`play.sh`)
```bash
chmod +x play.sh
./play.sh                 # Compila y lanza el juego automáticamente en http://localhost:8080
./play.sh --real          # Descarga cs15_retail y juega en el de_dust2.bsp real con texturas .wad
./play.sh --sdl           # Compila y abre ventana nativa de escritorio con SDL2
./play.sh --dedicated     # Compila y lanza el servidor dedicado UDP (puerto 27015)
./play.sh --test          # Compila y corre la suite completa de tests
```

### Build rápido (GNU Make — cero dependencias externas)
```bash
make -j4
make test
```

### Build con CMake
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

### Build con ventana nativa SDL2 (escritorio Linux/macOS/Windows)
```bash
make sdl2
./build/cs15_engine_sdl --sdl --map de_dust2
```

### Ejecutar el juego (Live Web Frontend embebido en C++)
```bash
./build/cs15_engine --web --port 8080 --map de_dust2
```
Luego abrí `http://localhost:8080` en tu navegador.

### Cargar mapas, texturas y modelos originales de `Ch0wW/counterstrike-betas` (`cs15_retail`)
```bash
# 1. Descargar la rama cs15_retail del repositorio original
./tools/fetch_cs15_assets.sh

# 2. Inspeccionar archivos GoldSrc reales
./build/cs15_engine --inspect-bsp assets/cs15_retail/cstrike/maps/de_dust2.bsp
./build/cs15_engine --inspect-wad assets/cs15_retail/cstrike/cs_dust.wad
./build/cs15_engine --inspect-mdl assets/cs15_retail/cstrike/models/player/urban/urban.mdl

# 3. Jugar directamente dentro del mapa .bsp original con sus texturas .wad
./build/cs15_engine --web --port 8080 \
  --gamedir assets/cs15_retail/cstrike \
  --map assets/cs15_retail/cstrike/maps/de_dust2.bsp
```

### Servidor Dedicado UDP
```bash
./build/cs15_engine --dedicated --port 27015 --map de_dust2 --bots 9
```

---

## Controles

| Tecla / Acción | Función |
| --- | --- |
| `W A S D` | Moverse |
| `Mouse` (Pointer Lock) | Apuntar |
| `Click Izquierdo` | Disparar / Plantar C4 / Lanzar granada |
| `Click Derecho` | Zoom / Silenciador (USP, M4A1) / Ráfaga (Glock) / Puñalada pesada |
| `R` | Recargar |
| `Space` / `Ctrl` / `Shift` | Saltar / Agacharse / Caminar en silencio |
| `1`–`5` / `Q` / Rueda | Cambiar arma / Última arma |
| `G` | Soltar arma o C4 |
| `E` | Desactivar bomba / Escoltar rehén |
| `B` | Menú de compra (teclas `1`–`8`, `0` salir) |
| `M` | Cambiar de equipo (Terrorist / Counter-Terrorist) |
| `N` | Visión nocturna (si fue comprada) |
| `Tab` | Tabla de puntuaciones |
| `` ` `` o `F1` | Consola de desarrollador |
