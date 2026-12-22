#!/usr/bin/env bash
# Comprueba contra el waydroid DE VERDAD (sin encender Android: no hace falta binder ni Wayland)
# que existen todas las órdenes y opciones que usa MichaDroid, y que su salida se entiende.
# Uso: tests/real-cli.sh [ruta/a/waydroid] [ruta/a/michadroid]
set -uo pipefail
WD="${1:-waydroid}"
DP="${2:-}"
fallos=0
ok()  { printf '  ok   %s\n' "$*"; }
mal() { printf '  MAL  %s\n' "$*"; fallos=$((fallos + 1)); }
ayuda() { "$WD" "$@" -h 2>&1; }
tiene() {   # tiene "texto" orden…
  local texto="$1"; shift
  if ayuda "$@" | grep -qF -- "$texto"; then ok "waydroid $* → $texto"; else mal "waydroid $* no tiene «$texto»"; fi
}

echo "waydroid: $("$WD" -V 2>&1 | head -1)"
for sub in status log init upgrade session container app prop show-full-ui shell logcat; do
  if "$WD" -h 2>&1 | grep -qE "[{,]${sub}[,}]"; then ok "waydroid $sub"; else mal "waydroid no tiene la orden «$sub»"; fi
done
tiene "--system_type" init
tiene "--force" init
tiene "--offline" upgrade
for a in start stop; do tiene "$a" session; done
for a in start stop restart freeze unfreeze; do tiene "$a" container; done
for a in install remove launch list; do tiene "$a" app; done
for a in get set; do tiene "$a" prop; done
tiene "COMMAND" shell
if ayuda init | grep -q "VANILLA, FOSS or GAPPS"; then ok "init -s acepta VANILLA/GAPPS"; else mal "cambiaron los tipos de sistema de init -s"; fi

# Antes de "waydroid init": MichaDroid tiene que entender la respuesta (y no colgarse)
salida="$(timeout 20 "$WD" status 2>&1)"; code=$?
printf '  status → %s (código %s)\n' "${salida//$'\n'/ | }" "$code"
if [[ $code -ne 124 ]]; then ok "status responde"; else mal "status se colgó"; fi

if [[ -n "$DP" ]]; then
  # La ventana con el waydroid real: no debe colgarse ni fallar
  if MICHADROID_WAYDROID="$(command -v "$WD")" QT_QPA_PLATFORM=offscreen MICHADROID_SNAPSHOT=/tmp/michadroid-real.png \
       timeout 30 "$DP" >/dev/null 2>&1 && [[ -s /tmp/michadroid-real.png ]]; then
    ok "MichaDroid abre con el waydroid real (captura en /tmp/michadroid-real.png)"
  else
    mal "MichaDroid no pudo abrir con el waydroid real"
  fi
fi

if [[ $fallos -ne 0 ]]; then echo "$fallos fallos."; exit 1; fi
echo "Todo bien."
