#!/usr/bin/env bash
# Instalador de MichaDroid — https://github.com/Mbejutactico/michadroid-linux
# Instala la app (C++/Qt 6) para tu usuario. No necesita ejecutarse con sudo: solo pide la contraseña
# si faltan paquetes. Si el paquete trae el programa ya compilado (bin/michadroid, en los releases
# "x86_64"), lo usa; si no, lo compila (menos de un minuto).
#
# Uso: bash install.sh [--compilar] [--tests]
#   --compilar   compila aunque venga el programa ya compilado
#   --tests      compila y ejecuta también las pruebas
set -euo pipefail

REPO_DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
BIN_DIR="$HOME/.local/bin"
APP_DIR="$HOME/.local/share/applications"
ICON_DIR="$HOME/.local/share/icons/hicolor/scalable/apps"
BUILD_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/michadroid-build"
RUN_TESTS=0
FORCE_BUILD=0
for a in "$@"; do
  case "$a" in
    --tests) RUN_TESTS=1; FORCE_BUILD=1 ;;
    --compilar|--build) FORCE_BUILD=1 ;;
    *) printf 'Opción desconocida: %s\n' "$a" >&2; exit 2 ;;
  esac
done

info()  { printf '\033[1;32m==>\033[0m %s\n' "$*"; }
aviso() { printf '\033[1;33mAVISO:\033[0m %s\n' "$*"; }
error() { printf '\033[1;31mERROR:\033[0m %s\n' "$*" >&2; exit 1; }

[[ $EUID -eq 0 ]] && error "No ejecutes el instalador con sudo; se instala para tu usuario."
[[ -f "$REPO_DIR/CMakeLists.txt" ]] || error "No encuentro CMakeLists.txt junto a install.sh."

# ------------------------------------------------------------ ¿programa ya compilado?
PREBUILT="$REPO_DIR/bin/michadroid"
faltan_libs() { ldd "$PREBUILT" 2>/dev/null | grep -q 'not found'; }
instalar_qt_runtime() {
  if   command -v pacman  >/dev/null; then sudo pacman -S --needed --noconfirm qt6-base
  elif command -v apt-get >/dev/null; then
    sudo apt-get install -y qt6-qpa-plugins libqt6widgets6t64 libqt6network6t64 2>/dev/null \
      || sudo apt-get install -y qt6-qpa-plugins libqt6widgets6 libqt6network6
  elif command -v dnf     >/dev/null; then sudo dnf install -y qt6-qtbase qt6-qtbase-gui
  elif command -v zypper  >/dev/null; then sudo zypper --non-interactive install libQt6Widgets6 libQt6Network6
  else return 1
  fi
}
USE_PREBUILT=0
if [[ $FORCE_BUILD -eq 0 && -x "$PREBUILT" && "$(uname -m)" == x86_64 ]]; then
  if faltan_libs; then
    info "Instalando las bibliotecas de Qt 6 que usa MichaDroid..."
    instalar_qt_runtime || true
  fi
  if ! faltan_libs && "$PREBUILT" --version >/dev/null 2>&1; then
    USE_PREBUILT=1
    info "Uso el programa ya compilado del paquete (armado y firmado por GitHub Actions)."
  else
    aviso "El programa ya compilado no funciona en este sistema (¿distro más vieja?); lo compilo."
  fi
fi

# ------------------------------------------------------------ dependencias para compilar
qt_ok() {
  command -v cmake >/dev/null && command -v c++ >/dev/null || return 1
  local d
  for d in /usr/lib/cmake/Qt6 /usr/lib64/cmake/Qt6 /usr/lib/x86_64-linux-gnu/cmake/Qt6 /usr/lib/aarch64-linux-gnu/cmake/Qt6; do
    [[ -f "$d/Qt6Config.cmake" && -d "${d}Widgets" && -d "${d}Network" ]] && return 0
  done
  return 1
}
if [[ $USE_PREBUILT -eq 0 ]] && ! qt_ok; then
  info "Instalando lo necesario para compilar (C++, CMake y Qt 6)..."
  if   command -v pacman  >/dev/null; then sudo pacman -S --needed --noconfirm base-devel cmake qt6-base
  elif command -v apt-get >/dev/null; then sudo apt-get install -y build-essential cmake qt6-base-dev
  elif command -v dnf     >/dev/null; then sudo dnf install -y gcc-c++ cmake qt6-qtbase-devel
  elif command -v zypper  >/dev/null; then sudo zypper --non-interactive install gcc-c++ cmake qt6-base-devel
  else error "No reconozco tu gestor de paquetes. Instala: compilador C++, CMake y Qt 6 (base)."
  fi
  qt_ok || error "Sigo sin encontrar CMake y Qt 6. Revisa los mensajes de arriba."
fi

# ------------------------------------------------------------ compilar
BINARY="$PREBUILT"
if [[ $USE_PREBUILT -eq 0 ]]; then
  info "Compilando MichaDroid..."
  # Una compilación hecha desde otra carpeta (otra descarga de MichaDroid) no sirve: CMake se niega a usarla
  if [[ -f "$BUILD_DIR/CMakeCache.txt" ]] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$REPO_DIR" "$BUILD_DIR/CMakeCache.txt"; then
    rm -rf "$BUILD_DIR"
  fi
  tests=OFF
  [[ $RUN_TESTS -eq 1 ]] && tests=ON
  cmake -S "$REPO_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DMICHADROID_TESTS=$tests >/dev/null \
    || error "CMake no pudo preparar la compilación (¿Qt 6.4 o más nuevo?)."
  cmake --build "$BUILD_DIR" -j "$(nproc)" >/dev/null || cmake --build "$BUILD_DIR" -j1 \
    || error "Falló la compilación. Copia el error de arriba en un issue."
  if [[ $RUN_TESTS -eq 1 ]]; then
    info "Ejecutando las pruebas..."
    (cd "$BUILD_DIR" && QT_QPA_PLATFORM=offscreen MICHADROID_LANG=es ctest --output-on-failure) || error "Fallaron las pruebas."
  fi
  BINARY="$BUILD_DIR/michadroid"
fi

# ------------------------------------------------------------ instalar
pkill -x michadroid 2>/dev/null && { info "Cerré MichaDroid para actualizarlo."; sleep 1; } || true
mkdir -p "$BIN_DIR" "$APP_DIR" "$ICON_DIR"
install -m 755 "$BINARY" "$BIN_DIR/michadroid"
install -m 644 "$REPO_DIR/data/michadroid.svg" "$ICON_DIR/michadroid.svg"
cat > "$APP_DIR/michadroid.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=MichaDroid
GenericName=Android en Linux
GenericName[en]=Android on Linux
Comment=Instalar, encender y manejar Android (Waydroid) sin terminal
Comment[en]=Install, start and manage Android (Waydroid) without a terminal
Exec=$BIN_DIR/michadroid
Icon=michadroid
Terminal=false
Categories=System;Utility;
Keywords=android;waydroid;apk;apps;google play;emulador;emulator;móvil;mobile;
StartupWMClass=michadroid
DESKTOP
update-desktop-database "$APP_DIR" >/dev/null 2>&1 || true
command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 >/dev/null 2>&1 || true

echo
info "Listo: MichaDroid $("$BIN_DIR/michadroid" --version | cut -d' ' -f2)"
echo "    Busca \"MichaDroid\" en el menú de aplicaciones."
if command -v waydroid >/dev/null; then
  echo "    Waydroid ya está instalado; la pestaña «Inicio» te dice si falta algo."
else
  echo "    Waydroid todavía no está instalado: MichaDroid te guía para instalarlo (pestaña «Inicio»)."
fi
