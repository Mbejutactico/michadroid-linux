#!/usr/bin/env bash
# Desinstalador de MichaDroid. Solo quita MichaDroid: Waydroid, Android, tus apps y sus datos
# quedan como están (para borrar Android usa «Mantenimiento → Borrar…» antes de desinstalar).
set -uo pipefail

info() { printf '\033[1;32m==>\033[0m %s\n' "$*"; }

pkill -x michadroid 2>/dev/null && sleep 1

# Carpetas compartidas: el servicio que las conecta al encender la PC es del sistema
if [[ -f /etc/michadroid/carpetas.conf ]] && grep -q "^$(id -un)	" /etc/michadroid/carpetas.conf \
   && [[ -x /usr/local/libexec/michadroid-root ]]; then
  info "Quitando tus carpetas compartidas con Android (pide la contraseña)..."
  pkexec /usr/local/libexec/michadroid-root carpetas \
    || echo "No se quitaron: hazlo luego desde MichaDroid (Linux y Android → desmarcar todo → Aplicar)."
fi

rm -f  "$HOME/.local/bin/michadroid"
rm -f  "$HOME/.local/share/applications/michadroid.desktop"
rm -f  "$HOME/.local/share/icons/hicolor/scalable/apps/michadroid.svg"
rm -f  "${XDG_CONFIG_HOME:-$HOME/.config}/autostart/michadroid.desktop"
rm -rf "${XDG_CONFIG_HOME:-$HOME/.config}/michadroid"
rm -rf "${XDG_CACHE_HOME:-$HOME/.cache}/michadroid" "${XDG_CACHE_HOME:-$HOME/.cache}/michadroid-build"
update-desktop-database "$HOME/.local/share/applications" >/dev/null 2>&1 || true
command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 >/dev/null 2>&1

info "MichaDroid desinstalado. Waydroid, Android y tus apps no se tocaron."
