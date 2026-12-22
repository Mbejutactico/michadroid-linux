# Cómo publicar una versión

Los releases los crea GitHub Actions (`.github/workflows/release.yml`) al subir una etiqueta.

1. Cambiar la versión en `CMakeLists.txt`: `project(michadroid VERSION 0.1.1 ...)`.
2. Escribir las notas en `docs/releases/v0.1.1.md` (opcional).
3. Subir a `master` y esperar que **CI** quede en verde.
4. Crear y subir la etiqueta:

   ```bash
   git tag -a v0.1.1 -m "MichaDroid 0.1.1"
   git push origin v0.1.1
   ```

El flujo comprueba que la etiqueta apunte a un commit de `master` y coincida con la versión de `CMakeLists.txt`. Después compila, ejecuta todas las pruebas y arma dos paquetes: solo código (`michadroid-X.tar.gz`) y código más programa ya compilado (`michadroid-X-x86_64.tar.gz`), más el `PKGBUILD` para AUR con el SHA-256 del paquete de código. Prueba que `install.sh` instale ese programa sin compilar, calcula los SHA-256, firma la atestación y crea el release.

Si falla: corregir en `master`, borrar la etiqueta (`git tag -d v0.1.1 && git push origin :refs/tags/v0.1.1`) y volver a crearla.

## Publicar en AUR

El release trae el `PKGBUILD` ya completo. AUR no se actualiza solo: hay que subirlo con tu cuenta.

La primera vez: crea una cuenta en [aur.archlinux.org](https://aur.archlinux.org), agrega tu clave SSH pública en *My Account* y luego:

```bash
git clone ssh://aur@aur.archlinux.org/michadroid.git ~/aur-michadroid   # vacío la primera vez
```

En cada versión (por ejemplo `0.2.0`):

```bash
cd ~/aur-michadroid
gh release download v0.2.0 --repo Mbejutactico/michadroid-linux --pattern PKGBUILD --clobber
makepkg --printsrcinfo > .SRCINFO
makepkg -si                       # probarlo antes de publicar
git add PKGBUILD .SRCINFO
git commit -m "0.2.0"
git push
```

El CI arma el mismo `PKGBUILD` con `makepkg` en Arch en cada cambio, lo instala y lo abre (`scripts/render-pkgbuild.sh` completa `packaging/aur/PKGBUILD.in` igual que el release).
