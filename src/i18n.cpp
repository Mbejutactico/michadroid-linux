// Traducciones al inglés. Clave: el texto en español tal como aparece en el código.
// La prueba "traducciones" (tests/test_core.cpp) falla si algún T("...") del código no está acá.
#include "i18n.h"
#include <QHash>
#include <QLocale>
#include <QSettings>

namespace {
QString g_setting;          // "auto", "es", "en"
QString g_lang;             // ya resuelto: "es" o "en"

const QHash<QString, QString> &english()
{
    static const QHash<QString, QString> dict = {
        {QStringLiteral("abre la ventana"), QStringLiteral("opens the window")},
        {QStringLiteral("arranca directo junto al reloj"), QStringLiteral("starts straight in the tray")},
        {QStringLiteral("Opción desconocida: %1"), QStringLiteral("Unknown option: %1")},
        {QStringLiteral("Mostrar Android"), QStringLiteral("Show Android")},
        {QStringLiteral("Mostrar Android en una ventana"), QStringLiteral("Show Android in a window")},
        {QStringLiteral("Encender o apagar Android"), QStringLiteral("Turn Android on or off")},
        {QStringLiteral("Inicio"), QStringLiteral("Home")},
        {QStringLiteral("Apps"), QStringLiteral("Apps")},
        {QStringLiteral("Ajustes"), QStringLiteral("Settings")},
        {QStringLiteral("Mantenimiento"), QStringLiteral("Maintenance")},
        {QStringLiteral("Android está listo"), QStringLiteral("Android is ready")},
        {QStringLiteral("Instalar APK…"), QStringLiteral("Install APK…")},
        {QStringLiteral("Elegir un APK"), QStringLiteral("Choose an APK")},
        {QStringLiteral("Aplicaciones de Android (*.apk)"), QStringLiteral("Android apps (*.apk)")},
        {QStringLiteral("Ver mis apps"), QStringLiteral("See my apps")},
        {QStringLiteral("Requisitos"), QStringLiteral("Requirements")},
        {QStringLiteral("Volver a revisar"), QStringLiteral("Check again")},
        {QStringLiteral("Buscar…"), QStringLiteral("Search…")},
        {QStringLiteral("Buscar apps"), QStringLiteral("Search apps")},
        {QStringLiteral("Actualizar"), QStringLiteral("Refresh")},
        {QStringLiteral("Apps de Android instaladas"), QStringLiteral("Installed Android apps")},
        {QStringLiteral("Abrir"), QStringLiteral("Open")},
        {QStringLiteral("Desinstalar…"), QStringLiteral("Uninstall…")},
        {QStringLiteral("¿Desinstalar «%1»? Se borran también sus datos."), QStringLiteral("Uninstall “%1”? Its data is deleted too.")},
        {QStringLiteral("Doble clic para abrir"), QStringLiteral("Double-click to open")},
        {QStringLiteral("Android"), QStringLiteral("Android")},
        {QStringLiteral("Cada app en su propia ventana (en vez de todo Android en una)"), QStringLiteral("Each app in its own window (instead of all of Android in one)")},
        {QStringLiteral("Pausar Android cuando no hay ninguna app abierta (ahorra batería y CPU)"), QStringLiteral("Pause Android when no app is open (saves battery and CPU)")},
        {QStringLiteral("Tamaño de la ventana de Android:"), QStringLiteral("Android window size:")},
        {QStringLiteral("auto"), QStringLiteral("auto")},
        {QStringLiteral("Ancho de Android en píxeles (0 = automático)"), QStringLiteral("Android width in pixels (0 = automatic)")},
        {QStringLiteral("Alto de Android en píxeles (0 = automático)"), QStringLiteral("Android height in pixels (0 = automatic)")},
        {QStringLiteral("Estos ajustes se guardan en Android: hace falta que esté encendido, y se aplican al reiniciarlo."), QStringLiteral("These settings are stored in Android: it must be on, and they apply after restarting it.")},
        {QStringLiteral("Guardar y reiniciar Android"), QStringLiteral("Save and restart Android")},
        {QStringLiteral("Encender Android al abrir MichaDroid"), QStringLiteral("Turn Android on when MichaDroid opens")},
        {QStringLiteral("Abrir MichaDroid junto al reloj al iniciar sesión"), QStringLiteral("Open MichaDroid in the tray when I log in")},
        {QStringLiteral("Al cerrar, seguir junto al reloj si Android está encendido"), QStringLiteral("When closing, stay in the tray if Android is on")},
        {QStringLiteral("Ícono junto al reloj:"), QStringLiteral("Tray icon:")},
        {QStringLiteral("Monocromo (según el panel)"), QStringLiteral("Monochrome (matches the panel)")},
        {QStringLiteral("Monocromo claro (panel oscuro)"), QStringLiteral("Light monochrome (dark panel)")},
        {QStringLiteral("Monocromo oscuro (panel claro)"), QStringLiteral("Dark monochrome (light panel)")},
        {QStringLiteral("A color"), QStringLiteral("Color")},
        {QStringLiteral("Idioma:"), QStringLiteral("Language:")},
        {QStringLiteral("Según el sistema"), QStringLiteral("System default")},
        {QStringLiteral("El idioma se aplica al volver a abrir MichaDroid. ¿Reiniciarlo ahora?"), QStringLiteral("The language applies when MichaDroid is reopened. Restart it now?")},
        {QStringLiteral("Para usar Google Play en Waydroid, Google pide registrar el dispositivo una vez:"), QStringLiteral("To use Google Play on Waydroid, Google asks you to register the device once:")},
        {QStringLiteral("1. Enciende Android.\n2. Toca «Obtener mi Android ID» (pide la contraseña).\n3. Toca «Abrir la página de registro», inicia sesión con tu cuenta de Google, pega el número y confirma.\n4. Espera unos minutos y reinicia Android. Si Play Store sigue diciendo que el dispositivo no está certificado, borra los datos de «Google Play Services» y «Play Store» desde Ajustes de Android."), QStringLiteral("1. Turn Android on.\n2. Press “Get my Android ID” (asks for your password).\n3. Press “Open the registration page”, sign in with your Google account, paste the number and confirm.\n4. Wait a few minutes and restart Android. If Play Store still says the device isn't certified, clear the data of “Google Play Services” and “Play Store” in Android's Settings.")},
        {QStringLiteral("Obtener mi Android ID"), QStringLiteral("Get my Android ID")},
        {QStringLiteral("Android ID"), QStringLiteral("Android ID")},
        {QStringLiteral("Copiar"), QStringLiteral("Copy")},
        {QStringLiteral("Abrir la página de registro"), QStringLiteral("Open the registration page")},
        {QStringLiteral("Actualizar Android"), QStringLiteral("Update Android")},
        {QStringLiteral("Descarga la última versión de Android para Waydroid (waydroid upgrade)."), QStringLiteral("Downloads the latest Android version for Waydroid (waydroid upgrade).")},
        {QStringLiteral("Actualizar…"), QStringLiteral("Update…")},
        {QStringLiteral("Reiniciar el contenedor"), QStringLiteral("Restart the container")},
        {QStringLiteral("Útil si Android no arranca o se quedó trabado."), QStringLiteral("Useful if Android won't start or got stuck.")},
        {QStringLiteral("Reiniciar"), QStringLiteral("Restart")},
        {QStringLiteral("Ver el registro de Waydroid"), QStringLiteral("View the Waydroid log")},
        {QStringLiteral("Lo que Waydroid fue anotando: sirve para encontrar errores."), QStringLiteral("What Waydroid has been logging: useful to find errors.")},
        {QStringLiteral("Ver…"), QStringLiteral("View…")},
        {QStringLiteral("No se pudo leer %1."), QStringLiteral("Couldn't read %1.")},
        {QStringLiteral("Registro de Waydroid"), QStringLiteral("Waydroid log")},
        {QStringLiteral("Cerrar"), QStringLiteral("Close")},
        {QStringLiteral("Borrar Android y empezar de cero"), QStringLiteral("Delete Android and start over")},
        {QStringLiteral("Borra Android, sus apps y sus datos. Waydroid queda instalado y puedes volver a descargar Android."), QStringLiteral("Deletes Android, its apps and their data. Waydroid stays installed and you can download Android again.")},
        {QStringLiteral("Borrar…"), QStringLiteral("Delete…")},
        {QStringLiteral("Tu Android no trae Google Play (se descargó sin Google)."), QStringLiteral("Your Android doesn't include Google Play (it was downloaded without Google).")},
        {QStringLiteral("Listo"), QStringLiteral("Done")},
        {QStringLiteral("Falta"), QStringLiteral("Missing")},
        {QStringLiteral("Aviso"), QStringLiteral("Warning")},
        {QStringLiteral("Waydroid instalado"), QStringLiteral("Waydroid installed")},
        {QStringLiteral("Waydroid no está instalado"), QStringLiteral("Waydroid isn't installed")},
        {QStringLiteral("Se instala desde los repositorios oficiales de tu distro (%1)."), QStringLiteral("It's installed from your distro's official repositories (%1).")},
        {QStringLiteral("Instalar"), QStringLiteral("Install")},
        {QStringLiteral("En tu distro se instala desde el repositorio oficial de Waydroid. Sigue la guía."), QStringLiteral("On your distro it's installed from Waydroid's official repository. Follow the guide.")},
        {QStringLiteral("Ver la guía"), QStringLiteral("View the guide")},
        {QStringLiteral("El kernel es compatible"), QStringLiteral("The kernel is compatible")},
        {QStringLiteral("Tu kernel (%1) trae binder, que Android necesita."), QStringLiteral("Your kernel (%1) includes binder, which Android needs.")},
        {QStringLiteral("Tu kernel (%1) tiene el módulo binder_linux; Waydroid lo carga al iniciar."), QStringLiteral("Your kernel (%1) has the binder_linux module; Waydroid loads it on start.")},
        {QStringLiteral("El kernel no tiene binder"), QStringLiteral("The kernel doesn't have binder")},
        {QStringLiteral("Android necesita «binder», y tu kernel (%1) no lo trae. En Arch/CachyOS: instala linux-zen (o binder_linux-dkms) y reinicia eligiendo ese kernel."), QStringLiteral("Android needs “binder”, and your kernel (%1) doesn't include it. On Arch/CachyOS: install linux-zen (or binder_linux-dkms) and reboot into that kernel.")},
        {QStringLiteral("Ver cómo"), QStringLiteral("See how")},
        {QStringLiteral("Sesión Wayland"), QStringLiteral("Wayland session")},
        {QStringLiteral("Waydroid necesita Wayland, y la estás usando."), QStringLiteral("Waydroid needs Wayland, and you're using it.")},
        {QStringLiteral("No estás en una sesión Wayland"), QStringLiteral("You're not in a Wayland session")},
        {QStringLiteral("Waydroid necesita Wayland. Cierra sesión y, en la pantalla de inicio, elige «Plasma (Wayland)» (o la sesión Wayland de tu escritorio)."), QStringLiteral("Waydroid needs Wayland. Log out and, on the login screen, choose “Plasma (Wayland)” (or your desktop's Wayland session).")},
        {QStringLiteral("Driver propietario de NVIDIA"), QStringLiteral("Proprietary NVIDIA driver")},
        {QStringLiteral("Waydroid no funciona bien con él. Si tienes otra GPU (integrada), úsala; si no, Android puede ir lento."), QStringLiteral("Waydroid doesn't work well with it. If you have another (integrated) GPU, use it; otherwise Android may be slow.")},
        {QStringLiteral("Servicio de Waydroid"), QStringLiteral("Waydroid service")},
        {QStringLiteral("Revisando…"), QStringLiteral("Checking…")},
        {QStringLiteral("Servicio de Waydroid activo"), QStringLiteral("Waydroid service running")},
        {QStringLiteral("Se inicia solo al encender la PC."), QStringLiteral("It starts by itself when the PC boots.")},
        {QStringLiteral("Pero no se iniciará solo al encender la PC."), QStringLiteral("But it won't start by itself when the PC boots.")},
        {QStringLiteral("Activar siempre"), QStringLiteral("Always enable")},
        {QStringLiteral("Servicio de Waydroid detenido"), QStringLiteral("Waydroid service stopped")},
        {QStringLiteral("Hace falta para encender Android."), QStringLiteral("It's needed to turn Android on.")},
        {QStringLiteral("Activar"), QStringLiteral("Enable")},
        {QStringLiteral("con Google Play"), QStringLiteral("with Google Play")},
        {QStringLiteral("sin Google"), QStringLiteral("without Google")},
        {QStringLiteral("Android descargado"), QStringLiteral("Android downloaded")},
        {QStringLiteral("Versión %1."), QStringLiteral("Version %1.")},
        {QStringLiteral("Descargar de nuevo…"), QStringLiteral("Download again…")},
        {QStringLiteral("Falta descargar Android"), QStringLiteral("Android isn't downloaded yet")},
        {QStringLiteral("Se descarga una sola vez (unos 800 MB)."), QStringLiteral("It's downloaded only once (about 800 MB).")},
        {QStringLiteral("Descargar…"), QStringLiteral("Download…")},
        {QStringLiteral("Android no pudo encender. Mira el registro en Mantenimiento."), QStringLiteral("Android couldn't start. Check the log in Maintenance.")},
        {QStringLiteral("Android no pudo encender: %1"), QStringLiteral("Android couldn't start: %1")},
        {QStringLiteral("Android no terminó de encender. Mira el registro en Mantenimiento."), QStringLiteral("Android didn't finish starting. Check the log in Maintenance.")},
        {QStringLiteral("Android no terminó de apagarse."), QStringLiteral("Android didn't finish shutting down.")},
        {QStringLiteral("Falta preparar Waydroid (mira «Inicio»)"), QStringLiteral("Waydroid still needs setting up (see “Home”)")},
        {QStringLiteral("El servicio de Waydroid está detenido"), QStringLiteral("The Waydroid service is stopped")},
        {QStringLiteral("Encendiendo Android…"), QStringLiteral("Turning Android on…")},
        {QStringLiteral("Apagando Android…"), QStringLiteral("Turning Android off…")},
        {QStringLiteral("Android en pausa (se reanuda al abrir una app)"), QStringLiteral("Android paused (resumes when you open an app)")},
        {QStringLiteral("Android encendido"), QStringLiteral("Android on")},
        {QStringLiteral("Android apagado"), QStringLiteral("Android off")},
        {QStringLiteral("Estado: %1"), QStringLiteral("Status: %1")},
        {QStringLiteral("Android con Google Play"), QStringLiteral("Android with Google Play")},
        {QStringLiteral("Android sin Google"), QStringLiteral("Android without Google")},
        {QStringLiteral("encendido"), QStringLiteral("on")},
        {QStringLiteral("apagado"), QStringLiteral("off")},
        {QStringLiteral("IP %1"), QStringLiteral("IP %1")},
        {QStringLiteral("Android se apagó"), QStringLiteral("Android turned off")},
        {QStringLiteral("No se pudo ejecutar waydroid."), QStringLiteral("Couldn't run waydroid.")},
        {QStringLiteral("Primero instala Waydroid (pestaña «Inicio»)."), QStringLiteral("Install Waydroid first (“Home” tab).")},
        {QStringLiteral("Enciende Android para ver tus apps."), QStringLiteral("Turn Android on to see your apps.")},
        {QStringLiteral("Android está apagado: al abrir una app se enciende solo."), QStringLiteral("Android is off: opening an app turns it on.")},
        {QStringLiteral("Leyendo las apps…"), QStringLiteral("Reading the apps…")},
        {QStringLiteral("No hay apps instaladas."), QStringLiteral("No apps installed.")},
        {QStringLiteral("No se pudieron leer las apps: %1"), QStringLiteral("Couldn't read the apps: %1")},
        {QStringLiteral("%1 apps instaladas."), QStringLiteral("%1 apps installed.")},
        {QStringLiteral("Encendiendo Android para abrir la app…"), QStringLiteral("Turning Android on to open the app…")},
        {QStringLiteral("No encontré el archivo %1."), QStringLiteral("Couldn't find the file %1.")},
        {QStringLiteral("Para instalar un APK, primero enciende Android."), QStringLiteral("To install an APK, turn Android on first.")},
        {QStringLiteral("Instalando %1…"), QStringLiteral("Installing %1…")},
        {QStringLiteral("App lista en Android"), QStringLiteral("App ready in Android")},
        {QStringLiteral("Hubo un problema al instalar"), QStringLiteral("There was a problem installing")},
        {QStringLiteral("Instalado: %1."), QStringLiteral("Installed: %1.")},
        {QStringLiteral("Android se apagó antes de terminar de instalar %1."), QStringLiteral("Android turned off before %1 finished installing.")},
        {QStringLiteral("Android no confirmó que %1 quedara instalado. Toca «Mostrar Android» y prueba otra vez. Si sigue igual, puede que Android lo haya rechazado (por ejemplo, un APK solo para ARM)."),
         QStringLiteral("Android didn't confirm that %1 was installed. Click “Show Android” and try again. If it still fails, Android may have rejected it (an ARM-only APK, for example).")},
        {QStringLiteral("No se pudo instalar %1: %2"), QStringLiteral("Couldn't install %1: %2")},
        {QStringLiteral("Para desinstalar una app, primero enciende Android."), QStringLiteral("To uninstall an app, turn Android on first.")},
        {QStringLiteral("Desinstalada: %1."), QStringLiteral("Uninstalled: %1.")},
        {QStringLiteral("No se pudo desinstalar %1: %2"), QStringLiteral("Couldn't uninstall %1: %2")},
        {QStringLiteral("Para guardar estos ajustes, primero enciende Android."), QStringLiteral("To save these settings, turn Android on first.")},
        {QStringLiteral("No se pudieron guardar: %1"), QStringLiteral("Couldn't save: %1")},
        {QStringLiteral("Guardado. Reiniciando Android…"), QStringLiteral("Saved. Restarting Android…")},
        {QStringLiteral("Instalar Waydroid"), QStringLiteral("Install Waydroid")},
        {QStringLiteral("Se instala el paquete «waydroid» de tu distro. Te va a pedir la contraseña."), QStringLiteral("Your distro's “waydroid” package is installed. It will ask for your password.")},
        {QStringLiteral("Waydroid instalado. Sigue con los pasos que faltan en «Inicio»."), QStringLiteral("Waydroid installed. Continue with the remaining steps in “Home”.")},
        {QStringLiteral("Activar el servicio de Waydroid"), QStringLiteral("Enable the Waydroid service")},
        {QStringLiteral("Se activa «waydroid-container», que Android necesita, y queda encendido al iniciar la PC."), QStringLiteral("“waydroid-container”, which Android needs, is enabled and will start when the PC boots.")},
        {QStringLiteral("Se apaga Android y se reinicia el servicio de Waydroid."), QStringLiteral("Android is turned off and the Waydroid service restarted.")},
        {QStringLiteral("Descargar Android"), QStringLiteral("Download Android")},
        {QStringLiteral("¿Qué versión de Android quieres? Se descarga una sola vez (unos 800 MB) desde los servidores de Waydroid."), QStringLiteral("Which Android do you want? It's downloaded only once (about 800 MB) from Waydroid's servers.")},
        {QStringLiteral("Con Google Play (GAPPS): Play Store y servicios de Google. Hay que registrar el dispositivo una vez (pestaña Google Play)."), QStringLiteral("With Google Play (GAPPS): Play Store and Google services. The device must be registered once (Google Play tab).")},
        {QStringLiteral("Sin Google (VANILLA): más liviano; las apps se instalan con APK o con tiendas como F-Droid o Aurora."), QStringLiteral("Without Google (VANILLA): lighter; apps are installed from APKs or stores like F-Droid or Aurora.")},
        {QStringLiteral("Ya tienes Android descargado: se vuelve a descargar y se reemplaza el sistema (tus apps y datos se mantienen)."), QStringLiteral("You already have Android: it's downloaded again and the system replaced (your apps and data are kept).")},
        {QStringLiteral("Descargar"), QStringLiteral("Download")},
        {QStringLiteral("Cancelar"), QStringLiteral("Cancel")},
        {QStringLiteral("Descargando Android (%1). Puede tardar varios minutos según tu conexión."), QStringLiteral("Downloading Android (%1). It may take several minutes depending on your connection.")},
        {QStringLiteral("Android descargado. Ya puedes encenderlo con el interruptor de arriba."), QStringLiteral("Android downloaded. You can now turn it on with the switch at the top.")},
        {QStringLiteral("Se busca y descarga la última versión de Android para Waydroid."), QStringLiteral("Looks for and downloads the latest Android version for Waydroid.")},
        {QStringLiteral("Primero enciende Android."), QStringLiteral("Turn Android on first.")},
        {QStringLiteral("leyendo…"), QStringLiteral("reading…")},
        {QStringLiteral("Se canceló: no se ingresó la contraseña."), QStringLiteral("Canceled: no password was entered.")},
        {QStringLiteral("No encontré el Android ID. ¿Android tiene Google Play y terminó de encender? Espera un minuto y prueba de nuevo."), QStringLiteral("Couldn't find the Android ID. Does Android have Google Play and has it finished starting? Wait a minute and try again.")},
        {QStringLiteral("Android ID listo: cópialo y pégalo en la página de registro."), QStringLiteral("Android ID ready: copy it and paste it on the registration page.")},
        {QStringLiteral("Borrar Android"), QStringLiteral("Delete Android")},
        {QStringLiteral("Esto borra Android, todas sus apps y sus datos (fotos, cuentas, partidas…). No se puede deshacer.\n\nEscribe BORRAR para confirmar:"), QStringLiteral("This deletes Android, all its apps and their data (photos, accounts, saved games…). It can't be undone.\n\nType DELETE to confirm:")},
        {QStringLiteral("BORRAR"), QStringLiteral("DELETE")},
        {QStringLiteral("Se apaga Android y se borra todo lo de Waydroid. Waydroid queda instalado."), QStringLiteral("Android is turned off and everything from Waydroid deleted. Waydroid stays installed.")},
        {QStringLiteral("Listo: Android se borró. Para volver a usarlo, descárgalo desde «Inicio»."), QStringLiteral("Done: Android was deleted. To use it again, download it from “Home”.")},
        {QStringLiteral("MichaDroid ya no se abrirá al iniciar sesión."), QStringLiteral("MichaDroid won't open when you log in anymore.")},
        {QStringLiteral("No pude crear %1."), QStringLiteral("Couldn't create %1.")},
        {QStringLiteral("Android en tu Linux con Waydroid"), QStringLiteral("Android on your Linux with Waydroid")},
        {QStringLiteral("Listo: MichaDroid se abrirá junto al reloj al iniciar sesión."), QStringLiteral("Done: MichaDroid will open in the tray when you log in.")},
        {QStringLiteral("Abrir MichaDroid"), QStringLiteral("Open MichaDroid")},
        {QStringLiteral("Salir"), QStringLiteral("Quit")},
        {QStringLiteral("MichaDroid sigue junto al reloj"), QStringLiteral("MichaDroid is still in the tray")},
        {QStringLiteral("Android sigue encendido. Desde ahí lo apagas o abres tus apps."), QStringLiteral("Android is still on. From there you can turn it off or open your apps.")},
        {QStringLiteral("Trabajando… (puede pedirte la contraseña)"), QStringLiteral("Working… (it may ask for your password)")},
        {QStringLiteral("Avance"), QStringLiteral("Progress")},
        {QStringLiteral("Detalle de la tarea"), QStringLiteral("Task details")},
        {QStringLiteral("Listo."), QStringLiteral("Done.")},
        {QStringLiteral("Falló (código %1). Mira el detalle de abajo."), QStringLiteral("Failed (code %1). See the details below.")},
        {QStringLiteral("Foto de Micha, una gata blanca y negra de pelo largo, mirando a la cámara con cara de sorpresa"), QStringLiteral("Photo of Micha, a long-haired black and white cat, looking at the camera with a surprised face")},
        {QStringLiteral("¡Miau! Soy Micha, la jefa de este proyecto."), QStringLiteral("Meow! I'm Micha, the boss of this project.")},
        // --- 0.2.0: Linux y Android, respaldo
        {QStringLiteral("Linux y Android"), QStringLiteral("Linux and Android")},
        {QStringLiteral("Hacer un respaldo de Android"), QStringLiteral("Back up Android")},
        {QStringLiteral("Guarda en un archivo tus apps, sus datos y tus cuentas. Android se apaga mientras se guarda."), QStringLiteral("Saves your apps, their data and your accounts to a file. Android is turned off while saving.")},
        {QStringLiteral("Respaldar…"), QStringLiteral("Back up…")},
        {QStringLiteral("Restaurar un respaldo"), QStringLiteral("Restore a backup")},
        {QStringLiteral("Vuelve Android a como estaba en un respaldo. Lo que tienes ahora se guarda aparte por si acaso."), QStringLiteral("Brings Android back to how it was in a backup. What you have now is kept aside, just in case.")},
        {QStringLiteral("Restaurar…"), QStringLiteral("Restore…")},
        {QStringLiteral("Borrar la copia de antes de restaurar"), QStringLiteral("Delete the copy from before restoring")},
        {QStringLiteral("Al restaurar, lo que tenías quedó guardado aparte. Si todo anda bien, puedes borrarlo."), QStringLiteral("When you restored, what you had was kept aside. If everything works, you can delete it.")},
        {QStringLiteral("Borrar copia…"), QStringLiteral("Delete copy…")},
        {QStringLiteral("Descargas"), QStringLiteral("Downloads")},
        {QStringLiteral("Imágenes"), QStringLiteral("Pictures")},
        {QStringLiteral("Música"), QStringLiteral("Music")},
        {QStringLiteral("Videos"), QStringLiteral("Videos")},
        {QStringLiteral("Documentos"), QStringLiteral("Documents")},
        {QStringLiteral("Carpetas compartidas"), QStringLiteral("Shared folders")},
        {QStringLiteral("Lo que guardas en estas carpetas de Linux aparece en Android, y al revés. Por ejemplo, lo que descargas en Android queda en tu carpeta Descargas."), QStringLiteral("What you save in these Linux folders shows up in Android, and the other way around. For example, what you download in Android ends up in your Downloads folder.")},
        {QStringLiteral("Compartir %1 con Android"), QStringLiteral("Share %1 with Android")},
        {QStringLiteral("Cambiar…"), QStringLiteral("Change…")},
        {QStringLiteral("Elegir otra carpeta para %1"), QStringLiteral("Choose another folder for %1")},
        {QStringLiteral("Elegir la carpeta de Linux"), QStringLiteral("Choose the Linux folder")},
        {QStringLiteral("Aplicar…"), QStringLiteral("Apply…")},
        {QStringLiteral("Aplicar las carpetas compartidas"), QStringLiteral("Apply the shared folders")},
        {QStringLiteral("Copiar y pegar"), QStringLiteral("Copy and paste")},
        {QStringLiteral("Instalar…"), QStringLiteral("Install…")},
        {QStringLiteral("Instalar lo necesario para copiar y pegar"), QStringLiteral("Install what copy and paste needs")},
        {QStringLiteral("Apps y juegos para ARM"), QStringLiteral("Apps and games for ARM")},
        {QStringLiteral("Muchos juegos de Android solo existen para procesadores ARM (los de los celulares). Con la traducción ARM también funcionan en tu PC."), QStringLiteral("Many Android games only exist for ARM processors (the ones in phones). With ARM translation they also work on your PC.")},
        {QStringLiteral("Usa waydroid_script (una versión fija y verificada) y descarga unos 100 MB. Android se reinicia."), QStringLiteral("Uses waydroid_script (a fixed, verified version) and downloads about 100 MB. Android restarts.")},
        {QStringLiteral("Primero descarga Android (pestaña «Inicio»)."), QStringLiteral("First download Android (“Home” tab).")},
        {QStringLiteral("Ninguna compartida todavía. Pide la contraseña una vez y queda así al reiniciar."), QStringLiteral("None shared yet. It asks for your password once and stays that way after rebooting.")},
        {QStringLiteral("Compartidas: %1. Siguen así al reiniciar la PC."), QStringLiteral("Shared: %1. They stay that way after rebooting.")},
        {QStringLiteral("✔ Funciona: lo que copias en Linux se puede pegar en Android, y al revés."), QStringLiteral("✔ Working: what you copy in Linux can be pasted in Android, and the other way around.")},
        {QStringLiteral("Falta instalar python-pyclip y wl-clipboard para copiar y pegar entre Linux y Android."), QStringLiteral("python-pyclip and wl-clipboard are needed to copy and paste between Linux and Android.")},
        {QStringLiteral(" (recomendado para tu procesador %1)"), QStringLiteral(" (recommended for your %1 processor)")},
        {QStringLiteral("✔ Instalada: %1. Las apps y juegos para ARM ya funcionan."), QStringLiteral("✔ Installed: %1. Apps and games for ARM now work.")},
        {QStringLiteral("No instalada: las apps y juegos que solo existen para ARM no abren o se cierran solos."), QStringLiteral("Not installed: apps and games that only exist for ARM won't open or close by themselves.")},
        {QStringLiteral("Quitar %1…"), QStringLiteral("Remove %1…")},
        {QStringLiteral("Quitar la traducción ARM %1"), QStringLiteral("Remove the %1 ARM translation")},
        {QStringLiteral("Instalar %1%2…"), QStringLiteral("Install %1%2…")},
        {QStringLiteral("Instalar la traducción ARM %1"), QStringLiteral("Install the %1 ARM translation")},
        {QStringLiteral("Instalar %1…"), QStringLiteral("Install %1…")},
        {QStringLiteral("No se pudo preparar el ayudante de administrador."), QStringLiteral("Could not prepare the administrator helper.")},
        {QStringLiteral("Se conectan las carpetas elegidas con Android y quedan así al reiniciar la PC."), QStringLiteral("The chosen folders are connected to Android and stay that way after rebooting.")},
        {QStringLiteral("Listo: ya no hay carpetas compartidas."), QStringLiteral("Done: no folders are shared anymore.")},
        {QStringLiteral("Listo: las carpetas quedaron compartidas con Android."), QStringLiteral("Done: the folders are now shared with Android.")},
        {QStringLiteral("Se instalan python-pyclip y wl-clipboard, que Waydroid usa para compartir el portapapeles."), QStringLiteral("python-pyclip and wl-clipboard are installed; Waydroid uses them to share the clipboard.")},
        {QStringLiteral("Listo. Apaga y vuelve a encender Android para copiar y pegar entre los dos."), QStringLiteral("Done. Turn Android off and on again to copy and paste between them.")},
        {QStringLiteral("Enciende Android una vez para que MichaDroid sepa qué versión tiene, y prueba de nuevo."), QStringLiteral("Turn Android on once so MichaDroid knows which version it has, then try again.")},
        {QStringLiteral("La traducción ARM sirve para Android 11 y 13, y tu Android es %1."), QStringLiteral("ARM translation works with Android 11 and 13, and your Android is %1.")},
        {QStringLiteral("Primero quita %1: no se pueden tener las dos."), QStringLiteral("First remove %1: you can't have both.")},
        {QStringLiteral("¿Instalar %1? Se descarga de internet (unos 100 MB) y Android se reinicia."), QStringLiteral("Install %1? It's downloaded from the internet (about 100 MB) and Android restarts.")},
        {QStringLiteral("¿Quitar %1? Las apps y juegos para ARM dejan de funcionar."), QStringLiteral("Remove %1? Apps and games for ARM will stop working.")},
        {QStringLiteral("Instalar la traducción ARM"), QStringLiteral("Install ARM translation")},
        {QStringLiteral("Quitar la traducción ARM"), QStringLiteral("Remove ARM translation")},
        {QStringLiteral("Se descarga e instala %1 con waydroid_script. Puede tardar unos minutos."), QStringLiteral("%1 is downloaded and installed with waydroid_script. It can take a few minutes.")},
        {QStringLiteral("Se quita %1 de Android."), QStringLiteral("%1 is removed from Android.")},
        {QStringLiteral("Listo: enciende Android y prueba tus apps para ARM."), QStringLiteral("Done: turn Android on and try your ARM apps.")},
        {QStringLiteral("Listo: se quitó la traducción ARM."), QStringLiteral("Done: ARM translation was removed.")},
        {QStringLiteral("Respaldo de Android"), QStringLiteral("Android backup")},
        {QStringLiteral("Android se apaga y se guardan sus apps y datos en %1."), QStringLiteral("Android is turned off and its apps and data are saved to %1.")},
        {QStringLiteral("Respaldo listo: %1"), QStringLiteral("Backup ready: %1")},
        {QStringLiteral("Android se apaga y vuelve a como estaba en %1."), QStringLiteral("Android is turned off and goes back to how it was in %1.")},
        {QStringLiteral("Listo: Android volvió a como estaba en el respaldo. Lo anterior quedó guardado aparte (Mantenimiento)."), QStringLiteral("Done: Android is back to how it was in the backup. What you had before was kept aside (Maintenance).")},
        {QStringLiteral("Todavía no hay Android para respaldar."), QStringLiteral("There's no Android to back up yet.")},
        {QStringLiteral("Guardar el respaldo"), QStringLiteral("Save the backup")},
        {QStringLiteral("Respaldo de MichaDroid (*.tar.zst *.tar.gz)"), QStringLiteral("MichaDroid backup (*.tar.zst *.tar.gz)")},
        {QStringLiteral("Guarda el respaldo dentro de tu carpeta personal (o en un disco montado dentro de ella)."), QStringLiteral("Save the backup inside your home folder (or on a drive mounted inside it).")},
        {QStringLiteral("Elegir un respaldo"), QStringLiteral("Choose a backup")},
        {QStringLiteral("Las apps y datos que tiene Android ahora se reemplazan por los del respaldo.\n\nLo que tienes ahora no se pierde: queda guardado aparte y lo puedes borrar después desde Mantenimiento.\n\n¿Restaurar?"), QStringLiteral("The apps and data Android has now are replaced by the ones in the backup.\n\nWhat you have now isn't lost: it's kept aside and you can delete it later from Maintenance.\n\nRestore?")},
        {QStringLiteral("¿Borrar la copia de Android de antes de restaurar? No se puede deshacer."), QStringLiteral("Delete the Android copy from before restoring? This can't be undone.")},
        {QStringLiteral("Borrar la copia anterior"), QStringLiteral("Delete the previous copy")},
        {QStringLiteral("Se borra la copia de Android de antes de restaurar."), QStringLiteral("The Android copy from before restoring is deleted.")},
    };
    return dict;
}

void resolve()
{
    if (!g_lang.isEmpty())
        return;
    QString s = qEnvironmentVariable("MICHADROID_LANG");
    if (s.isEmpty())
        s = QSettings(QStringLiteral("michadroid"), QStringLiteral("michadroid")).value(QStringLiteral("language"), QStringLiteral("auto")).toString();
    I18n::setLanguage(s);
}
} // namespace

namespace I18n {

void setLanguage(const QString &lang)
{
    g_setting = (lang == QLatin1String("es") || lang == QLatin1String("en")) ? lang : QStringLiteral("auto");
    if (g_setting == QLatin1String("auto"))
        g_lang = QLocale::system().language() == QLocale::Spanish ? QStringLiteral("es") : QStringLiteral("en");
    else
        g_lang = g_setting;
}

QString language()
{
    resolve();
    return g_lang;
}

QString setting()
{
    resolve();
    return g_setting;
}

QStringList keys()
{
    return english().keys();
}

} // namespace I18n

QString T(const char *spanish)
{
    const QString es = QString::fromUtf8(spanish);
    if (I18n::language() != QLatin1String("en"))
        return es;
    return english().value(es, es);
}
