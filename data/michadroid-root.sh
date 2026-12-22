#!/usr/bin/env bash
# MichaDroid — tareas de administrador. MichaDroid lo ejecuta con pkexec (la ventanita de contraseña del
# sistema), una tarea por vez:
#   carpetas [Nombre=/ruta …]   carpetas compartidas entre Linux y Android (sin nombres: las quita)
#   montar | desmontar          lo usa el servicio michadroid-carpetas al encender y al apagar la PC
#   respaldar ARCHIVO           copia de los datos de Android (.tar.zst o .tar.gz)
#   restaurar ARCHIVO           vuelve a esa copia (los datos actuales quedan en data.anterior)
#   borrar-anterior             borra data.anterior
#   arm instalar|quitar libndk|libhoudini VERSIÓN   apps ARM (con waydroid_script, versión fija y verificada)
#   portapapeles                instala python-pyclip y wl-clipboard (copiar y pegar con Android)
#
# Pruebas: con MICHADROID_ROOT=/carpeta/temporal todo pasa dentro de esa carpeta y las órdenes del sistema
# (systemctl, mount, setfacl, gestor de paquetes…) solo se anotan en $MICHADROID_ROOT/acciones.log.
set -euo pipefail
umask 022
export LC_ALL=C

R="${MICHADROID_ROOT:-}"
PRUEBA=0; [[ -n "$R" ]] && PRUEBA=1
CONF="$R/etc/michadroid/carpetas.conf"
COPIA="$R/usr/local/libexec/michadroid-root"
UNIDAD="$R/etc/systemd/system/michadroid-carpetas.service"
CACHE="$R/var/cache/michadroid"
WAYDROID_CFG="$R/var/lib/waydroid/waydroid.cfg"
NOMBRES="Download Pictures Music Movies Documents DCIM"
WS_COMMIT=4a50dabd97fcb632a608b1421105258862a5b994
WS_URL="https://codeload.github.com/casualsnek/waydroid_script/tar.gz/$WS_COMMIT"

fallo() { echo "ERROR: $*" >&2; exit 1; }
paso()  { echo "==> $*"; }
# Órdenes que cambian el sistema: en las pruebas solo se anotan
hacer() {
  if [[ $PRUEBA -eq 1 ]]; then echo "$*" >> "$R/acciones.log"; return 0; fi
  "$@"
}

# ------------------------------------------------------------------ quién pidió la tarea
usuario_pedido() {
  if [[ $PRUEBA -eq 1 ]]; then echo "${MICHADROID_TEST_USER:-$(id -un)}"; return; fi
  [[ -n "${PKEXEC_UID:-}" ]] || fallo "Hay que ejecutarlo desde MichaDroid (pkexec)."
  getent passwd "$PKEXEC_UID" | cut -d: -f1
}
casa_de() {
  if [[ $PRUEBA -eq 1 ]]; then echo "$R/home/$1"; return; fi
  getent passwd "$1" | cut -d: -f6
}
datos_de() { echo "$(casa_de "$1")/.local/share/waydroid/data"; }
uid_de() { if [[ $PRUEBA -eq 1 ]]; then id -u; else id -u "$1"; fi; }

# ------------------------------------------------------------------ carpetas compartidas
nombre_valido() { local n; for n in $NOMBRES; do [[ "$1" == "$n" ]] && return 0; done; return 1; }

# Solo carpetas propias del usuario, dentro de su carpeta personal (nada de /etc ni de otro usuario)
fuente_valida() {
  local u="$1" src="$2" casa real
  casa="$(realpath -e "$(casa_de "$u")")" || return 1
  real="$(realpath -e "$src" 2>/dev/null)" || return 1
  [[ -d "$real" && "$real" == "$casa"/* ]] || return 1
  [[ $PRUEBA -eq 1 || "$(stat -c %U "$real")" == "$u" ]]
}

montar() {
  [[ -f "$CONF" ]] || return 0
  local u src nombre destino falla=0
  while IFS=$'\t' read -r u src nombre; do
    [[ -z "$u" || "$u" == \#* ]] && continue
    nombre_valido "$nombre" || { echo "Nombre no permitido: $nombre" >&2; continue; }
    fuente_valida "$u" "$src" || { echo "Carpeta no válida para $u: $src" >&2; continue; }
    destino="$(datos_de "$u")/media/0/$nombre"
    [[ -d "$(datos_de "$u")/media/0" ]] || { echo "Android todavía no está preparado para $u" >&2; continue; }
    if [[ ! -d "$destino" ]]; then
      mkdir -p "$destino"
      hacer chown 1023:1023 "$destino"
    fi
    # Android escribe como media_rw (1023) y tú como tu usuario: los dos con permiso, también en lo nuevo
    hacer setfacl -R -m "u:1023:rwX,g:1023:rwX,u:$u:rwX" "$src" || true
    hacer setfacl -R -d -m "u:1023:rwX,g:1023:rwX,u:$u:rwX" "$src" || true
    if [[ $PRUEBA -eq 1 ]] || ! mountpoint -q "$destino"; then
      hacer mount --bind "$src" "$destino" || falla=1
    fi
    echo "Compartida: $src → Android/$nombre"
  done < "$CONF"
  return $falla
}

desmontar() {
  [[ -f "$CONF" ]] || return 0
  local u src nombre destino
  while IFS=$'\t' read -r u src nombre; do
    [[ -z "$u" || "$u" == \#* ]] && continue
    nombre_valido "$nombre" || continue
    destino="$(datos_de "$u")/media/0/$nombre"
    if [[ $PRUEBA -eq 1 ]] || mountpoint -q "$destino"; then
      hacer umount "$destino" || hacer umount -l "$destino" || true
    fi
  done < "$CONF"
}

unidad_texto() {
  cat <<UNIT
[Unit]
Description=MichaDroid: carpetas compartidas entre Linux y Android
After=local-fs.target
Before=waydroid-container.service

[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/usr/local/libexec/michadroid-root montar
ExecStop=/usr/local/libexec/michadroid-root desmontar

[Install]
WantedBy=multi-user.target
UNIT
}

carpetas() {
  local u; u="$(usuario_pedido)"
  local nuevas=() par nombre src
  for par in "$@"; do
    nombre="${par%%=*}"; src="${par#*=}"
    [[ "$src" != *$'\t'* && "$src" != *$'\n'* ]] || fallo "Nombre de carpeta no permitido (tiene tabulaciones o saltos de línea)."
    nombre_valido "$nombre" || fallo "Nombre de carpeta de Android no permitido: $nombre"
    fuente_valida "$u" "$src" || fallo "Esa carpeta no es tuya o no está dentro de tu carpeta personal: $src"
    nuevas+=("$u"$'\t'"$(realpath -e "$src")"$'\t'"$nombre")
  done
  desmontar
  mkdir -p "$(dirname "$CONF")"
  # Las de otros usuarios se mantienen; las de este usuario se reemplazan
  local tmp; tmp="$(mktemp)"
  if [[ -f "$CONF" ]]; then awk -F'\t' -v u="$u" '$1 != u' "$CONF" > "$tmp"; fi
  local linea
  for linea in "${nuevas[@]}"; do printf '%s\n' "$linea" >> "$tmp"; done
  if [[ -s "$tmp" ]]; then
    install -m 644 "$tmp" "$CONF"
    mkdir -p "$(dirname "$COPIA")" "$(dirname "$UNIDAD")"
    # El servicio usa una copia de este script que solo puede cambiar el administrador
    install -m 755 "$0" "$COPIA"
    unidad_texto > "$UNIDAD"; chmod 644 "$UNIDAD"
    hacer systemctl daemon-reload
    hacer systemctl enable michadroid-carpetas.service
    montar
    hacer systemctl start michadroid-carpetas.service || true
  else
    hacer systemctl disable --now michadroid-carpetas.service || true
    rm -f "$CONF" "$UNIDAD" "$COPIA"
    hacer systemctl daemon-reload
    echo "Ya no hay carpetas compartidas."
  fi
  rm -f "$tmp"
}

# ------------------------------------------------------------------ apagar y volver a encender Android
CONTENEDOR_ESTABA=0
apagar_android() {
  if [[ $PRUEBA -eq 1 ]]; then hacer systemctl stop waydroid-container.service; CONTENEDOR_ESTABA=1; return; fi
  if systemctl is-active --quiet waydroid-container.service; then
    CONTENEDOR_ESTABA=1
    paso "Apagando Android…"
    systemctl stop waydroid-container.service
  fi
}
encender_android() {
  [[ $CONTENEDOR_ESTABA -eq 1 ]] && hacer systemctl start waydroid-container.service || true
}

archivo_de_usuario() {          # el respaldo va a una carpeta del usuario, nunca a otro lado
  local u="$1" f="$2" casa dir
  [[ "$f" == /* ]] || fallo "Hace falta la ruta completa del archivo."
  casa="$(realpath -e "$(casa_de "$u")")"
  dir="$(realpath -e "$(dirname "$f")" 2>/dev/null)" || fallo "No existe la carpeta $(dirname "$f")"
  [[ "$dir" == "$casa" || "$dir" == "$casa"/* ]] || fallo "El respaldo tiene que estar dentro de tu carpeta personal."
  echo "$dir/$(basename "$f")"
}

# ------------------------------------------------------------------ respaldo y restauración
respaldar() {
  local u; u="$(usuario_pedido)"
  local f; f="$(archivo_de_usuario "$u" "${1:?Falta el archivo}")"
  local datos; datos="$(datos_de "$u")"
  [[ -d "$datos" ]] || fallo "No hay datos de Android para respaldar ($datos)."
  local comp
  case "$f" in
    *.tar.zst) command -v zstd >/dev/null || fallo "Falta zstd"; comp=(zstd -T0 -q -c) ;;
    *.tar.gz)  comp=(gzip -c) ;;
    *) fallo "El archivo tiene que terminar en .tar.zst o .tar.gz" ;;
  esac
  TMP_RESPALDO="$(mktemp -d)"; PARTE="$f.part"
  trap 'rm -rf "$TMP_RESPALDO" "$PARTE"; montar || true; encender_android' EXIT
  apagar_android
  desmontar                       # las carpetas compartidas son tuyas: no van dentro del respaldo
  printf 'MichaDroid %s\nfecha %s\nusuario %s\n' "${MICHADROID_VERSION:-}" "$(date -Is)" "$u" \
    > "$TMP_RESPALDO/michadroid-respaldo.txt"
  local extra=(michadroid-respaldo.txt)
  if [[ -f "$WAYDROID_CFG" ]]; then cp "$WAYDROID_CFG" "$TMP_RESPALDO/waydroid.cfg"; extra+=(waydroid.cfg); fi
  paso "Guardando los datos de Android (puede tardar varios minutos)…"
  tar --numeric-owner --xattrs --acls -C "$TMP_RESPALDO" -cf - "${extra[@]}" -C "$(dirname "$datos")" data \
    | "${comp[@]}" > "$PARTE"
  mv "$PARTE" "$f"
  hacer chown "$u": "$f"
  trap - EXIT
  rm -rf "$TMP_RESPALDO"
  montar || true
  encender_android
  echo "Respaldo listo: $f ($(du -h "$f" | cut -f1))"
}

contenido_valido() {            # solo data/…, el aviso y waydroid.cfg; nada de rutas raras
  local f="$1" linea hay_aviso=0
  while IFS= read -r linea; do
    case "$linea" in
      michadroid-respaldo.txt) hay_aviso=1 ;;
      waydroid.cfg|data|data/*) ;;
      *) echo "Archivo inesperado en el respaldo: $linea" >&2; return 1 ;;
    esac
    case "$linea" in /*|../*|*/../*|*/..) echo "Ruta no permitida en el respaldo: $linea" >&2; return 1 ;; esac
  done < <(tar -tf "$f")
  [[ $hay_aviso -eq 1 ]] || { echo "No es un respaldo de MichaDroid." >&2; return 1; }
}

restaurar() {
  local u; u="$(usuario_pedido)"
  local f; f="$(archivo_de_usuario "$u" "${1:?Falta el archivo}")"
  [[ -f "$f" ]] || fallo "No existe $f"
  paso "Revisando el respaldo…"
  contenido_valido "$f" || fallo "Ese archivo no es un respaldo válido de MichaDroid."
  local datos; datos="$(datos_de "$u")"
  local base; base="$(dirname "$datos")"
  mkdir -p "$base"
  apagar_android
  desmontar
  trap 'montar || true; encender_android' EXIT
  if [[ -d "$datos" ]]; then
    rm -rf "$base/data.anterior"
    mv "$datos" "$base/data.anterior"
  fi
  paso "Restaurando los datos de Android…"
  local dueno=(--same-owner)          # los archivos de Android son de usuarios de Android: se conservan
  [[ $PRUEBA -eq 1 && $EUID -ne 0 ]] && dueno=(--no-same-owner)
  if ! tar --numeric-owner "${dueno[@]}" --xattrs --acls -xpf "$f" -C "$base" data; then
    rm -rf "$datos"
    [[ -d "$base/data.anterior" ]] && mv "$base/data.anterior" "$datos"
    fallo "No se pudo restaurar: Android quedó como estaba."
  fi
  echo "Listo. Lo que tenías antes quedó en $base/data.anterior (se puede borrar desde Mantenimiento)."
}

borrar_anterior() {
  local u; u="$(usuario_pedido)"
  local d; d="$(dirname "$(datos_de "$u")")/data.anterior"
  [[ -d "$d" ]] || { echo "No hay una copia anterior."; return 0; }
  rm -rf "$d"
  echo "Borrada: $d"
}

# ------------------------------------------------------------------ paquetes
instalar_paquetes() {           # $1 = qué: portapapeles | python
  local que="$1" pm
  for pm in pacman apt-get dnf zypper; do command -v "$pm" >/dev/null && break; pm=""; done
  [[ $PRUEBA -eq 1 ]] && pm="${MICHADROID_TEST_PM:-pacman}"
  case "$pm:$que" in
    pacman:portapapeles)  hacer pacman -S --needed --noconfirm python-pyclip wl-clipboard ;;
    pacman:python)        hacer pacman -S --needed --noconfirm python-requests python-tqdm ;;
    apt-get:portapapeles) hacer apt-get install -y python3-pyclip wl-clipboard ;;
    apt-get:python)       hacer apt-get install -y python3-requests python3-tqdm ;;
    dnf:portapapeles)     hacer dnf install -y python3-pyclip wl-clipboard ;;
    dnf:python)           hacer dnf install -y python3-requests python3-tqdm ;;
    zypper:portapapeles)  hacer zypper --non-interactive install python3-pyclip wl-clipboard ;;
    zypper:python)        hacer zypper --non-interactive install python3-requests python3-tqdm ;;
    *) fallo "No reconozco tu gestor de paquetes: instala python-pyclip y wl-clipboard a mano." ;;
  esac
}

# ------------------------------------------------------------------ apps ARM (waydroid_script)
# Archivos de waydroid_script (casualsnek) en el commit $WS_COMMIT: se comprueban antes de ejecutar nada.
ws_manifiesto() {
  cat <<'MANIFEST'
7e59304b8b94cf7a4a53eeb6c8758d833b4aea389def8f68161e69a01e2f0602  main.py
65bd61891a0f3640ab1a6ca1e6dccede7de132718f70d1c41f2c455637f89a6a  stuff/android_id.py
b3040adccf49344f719d413c9893a79bd1df522edd1d4a695f5f8679065eeaa6  stuff/fdroidpriv.py
ba24e5487d2a4504fef36fc74d5232aba8dd2b78d3c7902d0509532b7ac7fa9b  stuff/gapps.py
945b52c7be9339b1f8fff912f79d32aaa9d01ff84a1cc0356848c1b425069787  stuff/general.py
ee4c78886b5676bb1f1928ecc3d1288d38d8b6d8bc1f7e4281a698d4862d7b63  stuff/hidestatusbar.py
b0a5539e15a92e96968cb3af853d8a4357047094f6ac0f4c006b8b926e525a49  stuff/houdini.py
81f05aae5441b0abb783b32165550fbbe0e99aab1d7667660f102ac433937810  stuff/magisk.py
1b4331b700aec325d861b2a7ce269de04106346f81160e35be6eeb81e3b07c34  stuff/microg.py
cb83b02a35f00e171796fc34da6668a0a455b52a9493590a616810050d516e79  stuff/mitm.py
ec153b68c8e6a7413e28e8b6c0c6907257ffbbb5c8fe1661f78a85593be541c2  stuff/ndk.py
05e3e827c996421a13604659e03078c647dfd9617ccf33c48e688659a610fb88  stuff/nodataperm.py
db80b8158ecc8d69ebaa297a5ba644aa9a24ac73bdff2732d390344d1b97b8a8  stuff/smartdock.py
4db2dda9f2b0ae02031901c074ceb7c77ba5ed51aae78b3390e15f56240e38cf  stuff/widevine.py
1ee1fbeb48cd67e6f71fd47b8a4e9283ebd04879079b409564d7309e1d1eeb51  tools/container.py
800f8dac059f24ce1a82da396c7bbcb0a4ea32c7996ff9eed41c59f3da06abbd  tools/helper.py
648f07d6da54cceb29e9e16f4f3a1f906ed3fa81faaade16b1afc6e49b317565  tools/images.py
694e4ec1df0ce3d80348fcdf4ec25f1ad02c3da91e1e9279ff9c8da3345f1ad6  tools/logger.py
a379b7dd71320f015bc8afb83893130258fb508404d1cafb05c86d441ce95d71  bin/arm64-v8a/resetprop
2261db91165a5391846884356b25d8932671f5baa593a890f7f5540430da8c62  bin/armeabi-v7a/resetprop
65b87aa08a4f377aeec9b596b81712f5307504db35f6d91fbf2c315bb07a3953  bin/x86/resetprop
a9db92fcef72e6b6ecc43fa3df51463de0c92e880f4f237dec91ce4254d9f27b  bin/x86_64/resetprop
MANIFEST
}

arm() {
  local accion="${1:-}" tipo="${2:-}" version="${3:-}"
  [[ "$accion" == instalar || "$accion" == quitar ]] || fallo "Uso: arm instalar|quitar libndk|libhoudini 11|13"
  [[ "$tipo" == libndk || "$tipo" == libhoudini ]] || fallo "Tipo desconocido: $tipo"
  [[ "$version" == 11 || "$version" == 13 ]] || fallo "Versión de Android no compatible: $version (sirven 11 y 13)"
  [[ "$(uname -m)" == x86_64 ]] || fallo "Hace falta un procesador x86_64 (Intel o AMD)."
  [[ -f "$WAYDROID_CFG" ]] || fallo "Primero hay que descargar Android."
  local u; u="$(usuario_pedido)"
  if [[ $PRUEBA -eq 1 ]]; then
    hacer waydroid_script "$accion" "$tipo" "$version"
    return 0
  fi
  python3 -c 'import requests, tqdm' 2>/dev/null || { paso "Instalando python-requests y python-tqdm…"; instalar_paquetes python; }
  local dir="$CACHE/waydroid_script-$WS_COMMIT"
  mkdir -p "$CACHE"; chmod 700 "$CACHE"
  if [[ ! -f "$dir/.verificado" ]]; then
    paso "Descargando waydroid_script (versión ${WS_COMMIT:0:7})…"
    rm -rf "$dir" "$CACHE/ws.tar.gz"
    curl -fsSL --retry 3 -o "$CACHE/ws.tar.gz" "$WS_URL" || fallo "No se pudo descargar waydroid_script."
    tar -xzf "$CACHE/ws.tar.gz" -C "$CACHE"
    rm -f "$CACHE/ws.tar.gz"
    [[ -d "$dir" ]] || fallo "El paquete descargado no es el esperado."
    (cd "$dir" && ws_manifiesto | sha256sum -c --quiet -) || { rm -rf "$dir"; fallo "waydroid_script no coincide con la versión verificada: no se ejecuta."; }
    touch "$dir/.verificado"
  fi
  paso "$( [[ $accion == instalar ]] && echo Instalando || echo Quitando ) $tipo (descarga unos 100 MB la primera vez)…"
  cd "$dir"
  # main.py importa InquirerPy (solo para el menú interactivo): se reemplaza por uno vacío
  SUDO_USER="$u" XDG_CACHE_HOME="$CACHE" PYTHONUNBUFFERED=1 PYTHONWARNINGS=ignore python3 - "$accion" "$tipo" "$version" <<'PY'
import argparse, sys, types
for n in ("InquirerPy", "InquirerPy.base", "InquirerPy.base.control", "InquirerPy.separator"):
    sys.modules[n] = types.ModuleType(n)
sys.modules["InquirerPy"].inquirer = None
sys.modules["InquirerPy.base.control"].Choice = object
sys.modules["InquirerPy.separator"].Separator = object
sys.path.insert(0, ".")
import main
accion, tipo, version = sys.argv[1:4]
args = argparse.Namespace(app=[tipo], android_version=version, microg_variant="Standard", ca_cert_file=None)
(main.install_app if accion == "instalar" else main.remove_app)(args)
print("Listo")
PY
}

# ------------------------------------------------------------------
orden="${1:-}"; shift || true
case "$orden" in
  carpetas)        carpetas "$@" ;;
  montar)          montar ;;
  desmontar)       desmontar ;;
  respaldar)       respaldar "$@" ;;
  restaurar)       restaurar "$@" ;;
  borrar-anterior) borrar_anterior ;;
  arm)             arm "$@" ;;
  portapapeles)    instalar_paquetes portapapeles; echo "Listo. Apaga y vuelve a encender Android para usarlo." ;;
  *) fallo "Orden desconocida: ${orden:-(ninguna)}" ;;
esac
