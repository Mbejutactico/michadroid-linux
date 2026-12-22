#!/usr/bin/env bash
# Pruebas del ayudante de administrador (data/michadroid-root.sh) dentro de una carpeta temporal que hace
# de "/": no toca el sistema, no monta nada ni usa la contraseña (las órdenes del sistema se anotan).
# Uso: tests/root-helper.sh
set -uo pipefail
REPO="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
H="$REPO/data/michadroid-root.sh"
R="$(mktemp -d)"
trap 'rm -rf "$R"' EXIT
export MICHADROID_ROOT="$R" MICHADROID_TEST_USER=yo
U="$R/home/yo"
D="$U/.local/share/waydroid/data"
fallos=0
ok()  { printf '  \033[32mok\033[0m   %s\n' "$*"; }
mal() { printf '  \033[31mMAL\033[0m  %s\n' "$*"; fallos=$((fallos + 1)); }
es() { if "$@"; then ok "${DESC:-$*}"; else mal "${DESC:-$*}"; fi; }
falla() { if "$@" >/dev/null 2>&1; then mal "debía fallar: ${DESC:-$*}"; else ok "falla como debe: ${DESC:-$*}"; fi; }
log() { cat "$R/acciones.log" 2>/dev/null; }

mkdir -p "$U/Descargas" "$U/Imágenes con espacio" "$D/media/0/Download" "$D/data/com.ejemplo" "$R/var/lib/waydroid" "$R/otro"
echo hola > "$U/Descargas/de-linux.txt"
echo "datos de la app" > "$D/data/com.ejemplo/prefs.xml"
echo "foto de android" > "$D/media/0/Download/de-android.jpg"
printf '[waydroid]\nimages_path = /var/lib/waydroid/images\n\n[properties]\n' > "$R/var/lib/waydroid/waydroid.cfg"

echo "== carpetas compartidas"
DESC="compartir Descargas e Imágenes (con espacios)" es bash "$H" carpetas "Download=$U/Descargas" "Pictures=$U/Imágenes con espacio"
es grep -q "^yo	$U/Descargas	Download\$" "$R/etc/michadroid/carpetas.conf"
es grep -q "Imágenes con espacio	Pictures\$" "$R/etc/michadroid/carpetas.conf"
DESC="crea la carpeta Pictures de Android" es test -d "$D/media/0/Pictures"
DESC="monta las dos" es grep -q "mount --bind $U/Descargas $D/media/0/Download" "$R/acciones.log"
DESC="permisos para Android (1023) y para ti" es grep -q "setfacl -R -d -m u:1023:rwX,g:1023:rwX,u:yo:rwX $U/Descargas" "$R/acciones.log"
DESC="servicio para que siga al reiniciar" es grep -q "ExecStart=/usr/local/libexec/michadroid-root montar" "$R/etc/systemd/system/michadroid-carpetas.service"
DESC="copia del ayudante solo del administrador" es test -x "$R/usr/local/libexec/michadroid-root"
DESC="activa el servicio" es grep -q "systemctl enable michadroid-carpetas.service" "$R/acciones.log"
DESC="carpeta fuera de tu carpeta personal" falla bash "$H" carpetas "Download=$R/otro"
DESC="carpeta del sistema" falla bash "$H" carpetas "Download=/etc"
DESC="nombre de Android inventado" falla bash "$H" carpetas "../../system=$U/Descargas"
DESC="carpeta que no existe" falla bash "$H" carpetas "Download=$U/no-existe"
mkdir -p "$U/con
salto"
DESC="carpeta con salto de línea en el nombre" falla bash "$H" carpetas "Download=$U/con
salto"
DESC="lo que falló no cambió nada" es grep -q Pictures "$R/etc/michadroid/carpetas.conf"
printf 'otra\t/home/otra/Música\tMusic\n' >> "$R/etc/michadroid/carpetas.conf"
: > "$R/acciones.log"
DESC="dejar solo Descargas" es bash "$H" carpetas "Download=$U/Descargas"
DESC="desmonta antes de cambiar" es grep -q "umount $D/media/0/Pictures" "$R/acciones.log"
DESC="las de otro usuario quedan" es grep -q "^otra" "$R/etc/michadroid/carpetas.conf"
DESC="Pictures ya no está" es bash -c "! grep -q Pictures '$R/etc/michadroid/carpetas.conf'"
sed -i '/^otra/d' "$R/etc/michadroid/carpetas.conf"
DESC="sin carpetas: quita todo" es bash "$H" carpetas
DESC="borra el servicio y la copia" es bash -c "[[ ! -e '$R/etc/systemd/system/michadroid-carpetas.service' && ! -e '$R/usr/local/libexec/michadroid-root' ]]"
DESC="desactiva el servicio" es grep -q "systemctl disable --now michadroid-carpetas.service" "$R/acciones.log"

echo "== respaldo y restauración"
bash "$H" carpetas "Download=$U/Descargas" >/dev/null
: > "$R/acciones.log"
DESC="respaldar en .tar.gz" es bash "$H" respaldar "$U/respaldo.tar.gz"
DESC="el archivo existe" es test -s "$U/respaldo.tar.gz"
DESC="apaga Android y desmonta las carpetas antes" es bash -c "head -2 '$R/acciones.log' | grep -q 'systemctl stop waydroid-container' && grep -q 'umount' '$R/acciones.log'"
DESC="vuelve a montar y a encender" es bash -c "tail -1 '$R/acciones.log' | grep -q 'systemctl start waydroid-container'"
lista="$(tar -tzf "$U/respaldo.tar.gz")"
DESC="trae los datos de las apps" es grep -q "data/data/com.ejemplo/prefs.xml" <<< "$lista"
DESC="trae la configuración de Waydroid" es grep -qx "waydroid.cfg" <<< "$lista"
DESC="trae el aviso de MichaDroid" es grep -qx "michadroid-respaldo.txt" <<< "$lista"
if command -v zstd >/dev/null; then
  DESC="respaldar en .tar.zst" es bash "$H" respaldar "$U/respaldo.tar.zst"
fi
DESC="respaldo fuera de tu carpeta" falla bash "$H" respaldar "$R/otro/r.tar.gz"
DESC="ruta relativa" falla bash "$H" respaldar "r.tar.gz"
DESC="extensión rara" falla bash "$H" respaldar "$U/r.zip"
DESC="no deja el .part si falla" es bash -c "! ls '$U'/*.part 2>/dev/null"

echo "cambiado" > "$D/data/com.ejemplo/prefs.xml"
echo "nueva" > "$D/data/com.ejemplo/nueva.txt"
DESC="restaurar" es bash "$H" restaurar "$U/respaldo.tar.gz"
DESC="volvió lo del respaldo" es grep -qx "datos de la app" "$D/data/com.ejemplo/prefs.xml"
DESC="lo que no estaba en el respaldo no queda" es test ! -e "$D/data/com.ejemplo/nueva.txt"
DESC="lo anterior quedó en data.anterior" es grep -qx "cambiado" "$U/.local/share/waydroid/data.anterior/data/com.ejemplo/prefs.xml"
DESC="borrar la copia anterior" es bash "$H" borrar-anterior
es test ! -e "$U/.local/share/waydroid/data.anterior"

mkdir -p "$R/malo/etc"; echo x > "$R/malo/etc/passwd"; echo y > "$R/malo/michadroid-respaldo.txt"
tar -czf "$U/malo.tar.gz" -C "$R/malo" michadroid-respaldo.txt etc
DESC="respaldo con archivos de más" falla bash "$H" restaurar "$U/malo.tar.gz"
tar -czf "$U/ajeno.tar.gz" -C "$D/.." data
DESC="un .tar.gz que no es de MichaDroid" falla bash "$H" restaurar "$U/ajeno.tar.gz"
DESC="tras rechazarlo, Android quedó igual" es grep -qx "datos de la app" "$D/data/com.ejemplo/prefs.xml"

echo "== apps ARM y portapapeles"
: > "$R/acciones.log"
DESC="instalar libndk para Android 13" es bash "$H" arm instalar libndk 13
es grep -q "waydroid_script instalar libndk 13" "$R/acciones.log"
DESC="quitar libhoudini" es bash "$H" arm quitar libhoudini 11
DESC="tipo inventado" falla bash "$H" arm instalar magisk 13
DESC="versión de Android no compatible" falla bash "$H" arm instalar libndk 9
DESC="portapapeles con pacman" es bash "$H" portapapeles
es grep -q "pacman -S --needed --noconfirm python-pyclip wl-clipboard" "$R/acciones.log"
DESC="portapapeles con apt" es env MICHADROID_TEST_PM=apt-get bash "$H" portapapeles
es grep -q "apt-get install -y python3-pyclip wl-clipboard" "$R/acciones.log"
DESC="orden desconocida" falla bash "$H" formatear
DESC="manifiesto de waydroid_script completo (22 archivos)" es bash -c "[[ \$(sed -n '/^ws_manifiesto/,/^MANIFEST\$/p' '$H' | grep -cE '^[0-9a-f]{64}  ') -eq 22 ]]"

echo
if [[ $fallos -eq 0 ]]; then echo "RESULTADO: todo bien"; else echo "RESULTADO: $fallos fallo(s)"; exit 1; fi
