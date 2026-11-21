#!/usr/bin/env bash
# Counter-Strike 1.5 (C++17 Standalone Port) — Compilador y Lanzador Automático
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT_DIR"

MODE="web"
USE_REAL_ASSETS=0
PORT="8080"
EXTRA_ARGS=()

print_help() {
    cat <<EOF
Counter-Strike 1.5 (C++17 Port) — Script de compilación y lanzamiento automático

Uso:
  ./play.sh                    Compila y abre el juego en el navegador (http://localhost:8080)
  ./play.sh --sdl              Compila con SDL2 y abre ventana nativa de escritorio
  ./play.sh --real             Descarga los assets reales de CS 1.5 (cs15_retail) y lanza de_dust2.bsp
  ./play.sh --dedicated        Compila y lanza servidor dedicado UDP (puerto 27015)
  ./play.sh --test             Compila y ejecuta la suite de tests en C++17
  ./play.sh --map <mapa>       Cambia el mapa inicial (de_dust2, cs_office, de_aztec, as_oilrig o ruta .bsp)
  ./play.sh --port <puerto>    Cambia el puerto (por defecto: 8080 en web, 27015 en dedicated)
  ./play.sh --help             Muestra esta ayuda

Ejemplos:
  ./play.sh --map cs_office
  ./play.sh --sdl --map de_dust2
  ./play.sh --real --port 8080
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --help|-h)
            print_help
            exit 0
            ;;
        --sdl|--desktop)
            MODE="sdl"
            shift
            ;;
        --dedicated)
            MODE="dedicated"
            shift
            ;;
        --test)
            MODE="test"
            shift
            ;;
        --real|--fetch-assets)
            USE_REAL_ASSETS=1
            shift
            ;;
        --port)
            PORT="${2:-8080}"
            EXTRA_ARGS+=("--port" "$PORT")
            shift 2
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

# Verificar compilador C++17
CXX_BIN=""
if command -v g++ >/dev/null 2>&1; then
    CXX_BIN="g++"
elif command -v clang++ >/dev/null 2>&1; then
    CXX_BIN="clang++"
else
    echo "[ERROR] No se encontró g++ ni clang++."
    echo "        Instalalo en Debian/Ubuntu con: sudo apt install build-essential"
    exit 1
fi

NPROC="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
mkdir -p build

CORE_SRCS=(
    src/cvar.cpp
    src/pak_loader.cpp
    src/wad_loader.cpp
    src/bsp_loader.cpp
    src/mdl_loader.cpp
    src/model_manager.cpp
    src/map.cpp
    src/weapons.cpp
    src/player.cpp
    src/entities.cpp
    src/bot.cpp
    src/game.cpp
    src/renderer.cpp
    src/jpeg_encoder.cpp
    src/network.cpp
    src/web_server.cpp
    src/sdl_frontend.cpp
)

build_core() {
    echo "[CS 1.5] Compilando motor C++17 con $CXX_BIN..."
    if command -v make >/dev/null 2>&1; then
        make CXX="$CXX_BIN" -j"$NPROC"
    else
        "$CXX_BIN" -std=c++17 -O3 -Wall -Wextra -Iinclude "${CORE_SRCS[@]}" src/main.cpp -o build/cs15_engine -pthread
    fi
}

if [[ "$MODE" == "test" ]]; then
    echo "[CS 1.5] Compilando y ejecutando tests..."
    if command -v make >/dev/null 2>&1; then
        make CXX="$CXX_BIN" -j"$NPROC" test
    else
        "$CXX_BIN" -std=c++17 -O3 -Wall -Wextra -Iinclude "${CORE_SRCS[@]}" tests/test_suite.cpp -o build/cs15_tests -pthread
        ./build/cs15_tests
    fi
    exit 0
fi

if [[ "$USE_REAL_ASSETS" -eq 1 ]]; then
    if [[ ! -d "assets/cs15_retail/cstrike" ]]; then
        echo "[CS 1.5] Descargando assets reales de Counter-Strike 1.5 (cs15_retail)..."
        bash tools/fetch_cs15_assets.sh assets/cs15_retail cs15_retail
    fi
    EXTRA_ARGS=("--gamedir" "assets/cs15_retail/cstrike" "--map" "assets/cs15_retail/cstrike/maps/de_dust2.bsp" "${EXTRA_ARGS[@]}")
fi

if [[ "$MODE" == "sdl" ]]; then
    if ! command -v sdl2-config >/dev/null 2>&1; then
        echo "[ERROR] No se encontró sdl2-config."
        echo "        Instalalo con: sudo apt install libsdl2-dev  (o ejecutá ./play.sh sin --sdl para modo web cero dependencias)"
        exit 1
    fi
    echo "[CS 1.5] Compilando cliente nativo SDL2..."
    # shellcheck disable=SC2046
    "$CXX_BIN" -std=c++17 -O3 -Wall -Wextra -Iinclude -DCS15_USE_SDL2 \
        "${CORE_SRCS[@]}" src/main.cpp -o build/cs15_engine_sdl -pthread $(sdl2-config --cflags --libs)
    echo "[CS 1.5] Lanzando Counter-Strike 1.5 (SDL2)..."
    exec ./build/cs15_engine_sdl --sdl "${EXTRA_ARGS[@]}"
fi

build_core

if [[ "$MODE" == "dedicated" ]]; then
    echo "[CS 1.5] Lanzando servidor dedicado UDP..."
    exec ./build/cs15_engine --dedicated "${EXTRA_ARGS[@]}"
fi

# Modo web por defecto (cero dependencias)
URL="http://localhost:${PORT}"
echo ""
echo "=============================================================="
echo "  Counter-Strike 1.5 (C++17) listo en: $URL"
echo "  Presioná Ctrl+C para detener el juego."
echo "=============================================================="
echo ""

# Abrir el navegador automáticamente en segundo plano si hay entorno gráfico
(
    sleep 1
    if command -v xdg-open >/dev/null 2>&1 && [[ -n "${DISPLAY:-}" || -n "${WAYLAND_DISPLAY:-}" ]]; then
        xdg-open "$URL" >/dev/null 2>&1 || true
    elif command -v open >/dev/null 2>&1; then
        open "$URL" >/dev/null 2>&1 || true
    fi
) &

exec ./build/cs15_engine --web --port "$PORT" "${EXTRA_ARGS[@]}"
