# MichaDroid

[![CI](https://github.com/Mbejutactico/michadroid-linux/actions/workflows/ci.yml/badge.svg)](https://github.com/Mbejutactico/michadroid-linux/actions/workflows/ci.yml) [![Release](https://img.shields.io/github/v/release/Mbejutactico/michadroid-linux)](https://github.com/Mbejutactico/michadroid-linux/releases/latest)

**[Español](#español) · [English](#english)**

<p align="center"><img src="screenshots/es-inicio.png" alt="Ventana de MichaDroid" width="520"> <img src="screenshots/es-apps.png" alt="Apps de Android en MichaDroid" width="520"></p>

---

## Español

**Android en tu Linux sin tocar la terminal.** MichaDroid es una ventana para instalar, encender y manejar [Waydroid](https://waydro.id): te guía desde cero (aunque Waydroid no esté instalado) hasta tener tus apps de Android en el menú. Está hecho en **C++ y Qt 6**: liviano y arranca al instante.

### Funciones

- **Asistente de inicio:** revisa lo que Android necesita y, si falta algo, te dice cómo arreglarlo con un botón:
  - Waydroid instalado (en Arch/CachyOS y Fedora lo instala por ti);
  - kernel con **binder** (por ejemplo linux-zen);
  - sesión **Wayland**;
  - aviso si usas el driver propietario de **NVIDIA**;
  - el servicio `waydroid-container` activo;
  - Android descargado, **con Google Play o sin Google**, con barra de avance.
- **Un interruptor** para encender o apagar Android y un botón **Mostrar Android**
- **Apps:** buscar, abrir (doble clic), **instalar APK** y desinstalar
- **Ajustes de Android:** cada app en su propia ventana, pausar Android cuando no se usa, tamaño de la ventana
- **Google Play:** obtiene tu Android ID con un clic y abre la página de registro de Google
- **Mantenimiento:** actualizar Android, reiniciar el contenedor, ver el registro de Waydroid y **borrar Android para empezar de cero** (pide escribir BORRAR)
- **Si Android no enciende, dice por qué** al instante (el error real de Waydroid), sin esperar
- **Junto al reloj:** encender/apagar, abrir tus apps desde el menú y abrir MichaDroid al iniciar sesión
- Interfaz en **español o inglés**
- **Accesible:** los controles tienen nombre para lectores de pantalla y se usan con el teclado (Tab y Espacio)

Las tareas de administrador (instalar, descargar Android, borrar) usan la **ventanita de contraseña del sistema** (pkexec). MichaDroid no instala nada con permisos de root por su cuenta.

### Instalación

**Desde un release** (recomendado: trae el programa ya compilado y firmado). Descarga `michadroid-…-x86_64.tar.gz` de [Releases](https://github.com/Mbejutactico/michadroid-linux/releases/latest):

```bash
tar xzf michadroid-*-x86_64.tar.gz
cd michadroid-*/
bash install.sh
```

**Desde el código:**

```bash
git clone https://github.com/Mbejutactico/michadroid-linux.git
cd michadroid-linux
bash install.sh
```

Si no hay programa ya compilado, o no funciona en tu distro, `install.sh` lo compila (menos de un minuto) e instala lo necesario con `pacman`, `apt`, `dnf` o `zypper`. Todo queda para tu usuario en `~/.local/bin`. Después busca **MichaDroid** en el menú de aplicaciones.

Requisitos de MichaDroid: **Qt 6.4 o más nuevo**. Requisitos de Waydroid (MichaDroid los revisa por ti): kernel con binder, sesión Wayland y una GPU AMD o Intel (NVIDIA con driver propietario no funciona bien).

> Si tu terminal usa **fish**, ejecuta igual `bash install.sh`.

Cada release lo arma GitHub Actions desde `master`, con **SHA-256** y **atestación firmada**:

```bash
sha256sum -c SHA256SUMS
gh attestation verify michadroid-*-x86_64.tar.gz --repo Mbejutactico/michadroid-linux
```

**Desinstalar:** `bash uninstall.sh`. Solo quita MichaDroid: **Waydroid, Android y tus apps quedan como están**. Para borrar Android usa antes *Mantenimiento → Borrar…*.

### Problemas frecuentes

- **«El kernel no tiene binder»:** en Arch/CachyOS instala `linux-zen` (o `binder_linux-dkms`), reinicia y elige ese kernel en el menú de arranque.
- **«No estás en una sesión Wayland»:** cierra sesión y elige *Plasma (Wayland)* en la pantalla de inicio.
- **Android no enciende:** MichaDroid muestra el error de Waydroid arriba de la ventana. Mira también *Mantenimiento → Ver el registro*.
- **Google Play dice «dispositivo no certificado»:** sigue la pestaña *Google Play*; después de registrar el ID espera unos minutos, reinicia Android y, si sigue igual, borra los datos de *Google Play Services* y *Play Store*.
- **Una app no aparece en la lista:** toca *Actualizar*. Con Android apagado se muestran las apps que Waydroid agregó al menú.

### Pruebas

Las pruebas usan un **waydroid falso** y una carpeta temporal que hace de `/`: no tocan tu sistema ni tu Android. Además, CI comprueba contra el paquete `waydroid` real de Arch que existan todas las órdenes que usa MichaDroid.

```bash
bash install.sh --tests
```

El logo es **Micha**, la gata del autor.

Licencia: MIT. Waydroid es un proyecto aparte (GPLv3); MichaDroid solo ejecuta su programa `waydroid`.

---

## English

**Android on your Linux without touching the terminal.** MichaDroid is a window to install, start and manage [Waydroid](https://waydro.id): it guides you from scratch (even if Waydroid isn't installed) to having your Android apps in your menu. Written in **C++ and Qt 6**: lightweight and starts instantly.

### Features

- **Setup assistant:** checks what Android needs and offers a one-click fix for anything missing:
  - Waydroid installed (installed for you on Arch/CachyOS and Fedora);
  - a kernel with **binder** (e.g. linux-zen);
  - a **Wayland** session;
  - a warning for the proprietary **NVIDIA** driver;
  - the `waydroid-container` service running;
  - Android downloaded, **with Google Play or without Google**, with a progress bar.
- **One switch** to turn Android on or off, and a **Show Android** button
- **Apps:** search, open (double-click), **install APKs** and uninstall
- **Android settings:** each app in its own window, pause Android when idle, window size
- **Google Play:** gets your Android ID in one click and opens Google's registration page
- **Maintenance:** update Android, restart the container, view the Waydroid log and **delete Android to start over** (asks you to type DELETE)
- **If Android won't start, it tells you why** right away (Waydroid's real error)
- **In the tray:** turn on/off, open your apps from the menu, open MichaDroid at login
- **Spanish or English** interface
- **Accessible:** every control has a screen-reader name and works with the keyboard (Tab and Space)

Admin tasks (install, download Android, delete) use the **system password dialog** (pkexec). MichaDroid installs nothing with root permissions of its own.

### Install

Download `michadroid-…-x86_64.tar.gz` from [Releases](https://github.com/Mbejutactico/michadroid-linux/releases/latest), or clone the repository, then run `bash install.sh`. Uninstall with `bash uninstall.sh` (Waydroid, Android and your apps are left untouched).

Needs **Qt 6.4+**. Waydroid needs a kernel with binder, a Wayland session and an AMD or Intel GPU — MichaDroid checks all of this for you.

<p align="center"><img src="screenshots/en-home.png" alt="MichaDroid window" width="520"></p>

The logo is **Micha**, the author's cat.

License: MIT. Waydroid is a separate project (GPLv3); MichaDroid only runs its `waydroid` command.
