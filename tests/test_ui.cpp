// Pruebas de la ventana sin pantalla, con un Waydroid falso.
#include "i18n.h"
#include "mainwindow.h"
#include "switch.h"
#include "taskdialog.h"
#include <QAccessible>
#include <QAccessibleActionInterface>
#include <QElapsedTimer>
#include <QInputDialog>
#include <QListWidget>
#include <QTimer>
#include <QToolButton>
#include <QLabel>
#include "icons.h"
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QCheckBox>
#include <QMessageBox>
#include <QPushButton>
#include <QScopeGuard>
#include <QSpinBox>
#include <QtTest>
#include "checks.h"

// Contesta la próxima ventanita de pregunta (QMessageBox) con el botón indicado
static void contestar(QMessageBox::StandardButton b)
{
    QTimer::singleShot(300, [b] {
        for (QWidget *w : QApplication::topLevelWidgets())
            if (auto *m = qobject_cast<QMessageBox *>(w); m && m->isVisible()) {
                if (QAbstractButton *btn = m->button(b))
                    btn->click();
                else
                    m->accept();
            }
    });
}

static void escribir(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(data);
}

// Una línea de comando como en /proc/PID/cmdline: cada argumento termina en \0
static QByteArray cmd(std::initializer_list<const char *> args)
{
    QByteArray out;
    for (const char *a : args)
        out.append(a).append('\0');
    return out;
}

class TestUi : public QObject {
    Q_OBJECT
    QTemporaryDir root, state, home;
    MainWindow *win = nullptr;
    // Espera a que MichaDroid termine de preguntar. Hace falta antes de "pausar" a Android en una prueba: leer los
    // ajustes o las apps lo despierta un instante, igual que con el Waydroid de verdad
    void quieto()
    {
        for (int seguidas = 0, i = 0; seguidas < 3 && i < 1000; ++i) {
            seguidas = win->busy() ? 0 : seguidas + 1;
            QTest::qWait(20);
        }
        QVERIFY(!win->busy());
    }
private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        I18n::setLanguage(QStringLiteral("es"));
        qputenv("MICHADROID_ROOT", root.path().toUtf8());
        qputenv("MICHADROID_WAYDROID", MICHADROID_FAKE);
        qputenv("MICHADROID_FAKE_STATE", state.path().toUtf8());
        qputenv("MICHADROID_NO_PKEXEC", "1");
        qputenv("MICHADROID_CONTAINER", "active enabled");
        qputenv("MICHADROID_WAKE", "echo RUNNING > \"$MICHADROID_FAKE_STATE/container\"; e=\"$MICHADROID_ROOT/sys/fs/cgroup/lxc.payload.waydroid/cgroup.events\"; "
                                   "if [ -f \"$e\" ]; then echo 'frozen 0' > \"$e\"; fi");
        qputenv("MICHADROID_INSTALL_WAIT", "5000");
        qputenv("MICHADROID_STATUS_EVERY", "4000");        // pregunta igual cada 4 s (en vez de 30)
        qputenv("XDG_SESSION_TYPE", "wayland");
        qputenv("XDG_CONFIG_HOME", (home.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_DATA_HOME", (home.path() + QStringLiteral("/data")).toUtf8());
        QDir().mkpath(root.path() + QStringLiteral("/proc"));
        QFile fs(root.path() + QStringLiteral("/proc/filesystems"));
        QVERIFY(fs.open(QIODevice::WriteOnly));
        fs.write("nodev\tbinder\n");
        fs.close();
        win = new MainWindow;
        win->show();
        QAccessible::setActive(true);
    }

    void sinAndroidDescargado()
    {
        QTRY_VERIFY_WITH_TIMEOUT(win->stateText().contains(QStringLiteral("Falta preparar")), 5000);
        QVERIFY(!win->androidSwitch()->isEnabled());
    }

    void descargarAndroid()
    {
        // Lo que hace el botón "Descargar…", sin el diálogo de elección
        Waydroid wd;
        bool done = false;
        TaskDialog dlg(QStringLiteral("x"), QStringLiteral("y"));
        dlg.startAsRoot(&wd, {Waydroid::binary(), QStringLiteral("init"), QStringLiteral("-s"), QStringLiteral("GAPPS")}, 20000,
                        [&](bool ok, const QString &) { done = ok; });
        QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
        win->refreshAll();
        QTRY_VERIFY_WITH_TIMEOUT(win->stateText() == QStringLiteral("Android apagado"), 5000);
        QVERIFY(win->androidSwitch()->isEnabled());
        QVERIFY(win->tabs()->widget(3)->isEnabled());                 // Google Play: se descargó con GAPPS
    }

    void encenderConToggleDeAccesibilidad()
    {
        // Ajuste guardado dentro de Android (no en waydroid.cfg): tiene que aparecer al encender
        QFile props(state.path() + QStringLiteral("/props"));
        QVERIFY(props.open(QIODevice::WriteOnly));
        props.write("persist.waydroid.multi_windows=true\npersist.waydroid.width=1280\n");
        props.close();
        QVERIFY(!win->settingSwitch(QStringLiteral("multi_windows"))->isChecked());
        Switch *sw = win->androidSwitch();
        QAccessibleInterface *i = QAccessible::queryAccessibleInterface(sw);
        QVERIFY(!i->text(QAccessible::Name).isEmpty());
        i->actionInterface()->doAction(QAccessibleActionInterface::toggleAction());
        QVERIFY(win->stateText().contains(QStringLiteral("Encendiendo")));
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->stateText() == QStringLiteral("Android encendido")), 15000);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(win->settingSwitch(QStringLiteral("multi_windows"))->isChecked(), 5000);
    }

    void ajustesDeAndroid()
    {
        const QString props = state.path() + QStringLiteral("/props");
        Switch *pausa = win->settingSwitch(QStringLiteral("suspend"));
        Switch *ventanas = win->settingSwitch(QStringLiteral("multi_windows"));
        QSpinBox *ancho = nullptr;
        for (QSpinBox *b : win->findChildren<QSpinBox *>())
            if (b->accessibleName().startsWith(QStringLiteral("Ancho")))
                ancho = b;
        QVERIFY(ancho);
        // Android no dice nada de la pausa: Waydroid la tiene activada por defecto, y así se tiene que ver
        QVERIFY(!Checks::detect().properties.contains(QStringLiteral("persist.waydroid.suspend")));
        QTRY_COMPARE_WITH_TIMEOUT(ancho->value(), 1280, 5000);
        QVERIFY(pausa->isChecked());

        // Volver a revisar todo con Android encendido (pasa al terminar una instalación, por ejemplo) no cambia
        // lo que muestran los ajustes: los de waydroid.cfg son solo los de la primera vez
        win->refreshAll();
        QTest::qWait(1500);
        QVERIFY(ventanas->isChecked());
        QVERIFY(pausa->isChecked());
        QCOMPARE(ancho->value(), 1280);

        // Con Android en pausa también se leen todos (cada lectura lo despierta y lo vuelve a pausar)
        quieto();
        ancho->setValue(0);
        escribir(state.path() + QStringLiteral("/container"), "FROZEN\n");
        win->loadAndroidProps();
        QTRY_COMPARE_WITH_TIMEOUT(ancho->value(), 1280, 5000);
        QTest::qWait(600);
        QFile::remove(state.path() + QStringLiteral("/container"));

        // Desactivada dentro de Android: se ve desactivada
        escribir(props, "persist.waydroid.multi_windows=true\npersist.waydroid.width=1280\npersist.waydroid.suspend=false\n");
        win->loadAndroidProps();
        QTRY_VERIFY_WITH_TIMEOUT(!pausa->isChecked(), 5000);
        escribir(props, "persist.waydroid.multi_windows=true\npersist.waydroid.width=1280\n");
        win->loadAndroidProps();
        QTRY_VERIFY_WITH_TIMEOUT(pausa->isChecked(), 5000);

        // Cambiar solo el ancho y guardar no desactiva la pausa
        ancho->setValue(1000);
        for (QPushButton *b : win->findChildren<QPushButton *>())
            if (b->text() == QStringLiteral("Guardar y reiniciar Android"))
                b->click();
        const auto guardado = [&] {
            QFile f(props);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        QTRY_VERIFY_WITH_TIMEOUT(guardado().contains("persist.waydroid.width=1000"), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(guardado().contains("persist.waydroid.suspend="), 5000);
        QVERIFY2(guardado().contains("persist.waydroid.suspend=true"), guardado().constData());
        QTRY_VERIFY_WITH_TIMEOUT(win->stateText().contains(QStringLiteral("Encendiendo")), 10000);
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->stateText() == QStringLiteral("Android encendido")), 15000);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 10000);
    }

    void encendidoPorFuera()
    {
        // Android apagado desde otra terminal: MichaDroid se entera y avisa en la lista de apps
        QFile st(state.path() + QStringLiteral("/session"));
        QVERIFY(st.open(QIODevice::WriteOnly));
        st.write("STOPPED\n");
        st.close();
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->stateText() == QStringLiteral("Android apagado")), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 0, 5000);
        // …y encendido de nuevo por fuera: las apps aparecen solas
        QVERIFY(st.open(QIODevice::WriteOnly));
        st.write("RUNNING\n");
        st.close();
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->stateText() == QStringLiteral("Android encendido")), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 5000);
    }

    void soloPreguntaSiAlgoCambia()
    {
        // Sin el reloj de la ventana: si preguntara justo antes, la prueba creería que no hacía falta preguntar
        auto *reloj = win->findChild<QTimer *>(QStringLiteral("reloj"));
        QVERIFY(reloj && reloj->isActive());
        reloj->stop();

        // Procesos de Waydroid de mentira en el /proc falso: el servicio del contenedor, la sesión y lxc-start
        // con Android adentro, en un cgroup que se puede poner en pausa
        const QString proc = root.path() + QStringLiteral("/proc");
        const QString events = root.path() + QStringLiteral("/sys/fs/cgroup/lxc.payload.waydroid/cgroup.events");
        const auto proceso = [&](int pid, const QByteArray &cmdline) {
            escribir(proc + QStringLiteral("/%1/cmdline").arg(pid), cmdline);
            escribir(proc + QStringLiteral("/%1/stat").arg(pid), QByteArray::number(pid) + " (x) S 1 1 1 0");
        };
        const auto sesion = [&](bool on) {
            if (on) {
                proceso(300, cmd({"python3", "/usr/bin/waydroid", "session", "start"}));
                proceso(310, cmd({"lxc-start", "-n", "waydroid", "-F"}));
                escribir(proc + QStringLiteral("/310/task/310/children"), "400 ");
                escribir(proc + QStringLiteral("/400/cgroup"), "0::/lxc.payload.waydroid\n");
                escribir(proc + QStringLiteral("/400/cmdline"), cmd({"/init"}));
                escribir(events, "populated 1\nfrozen 0\n");
            } else {
                for (const char *pid : {"300", "310", "400"})
                    QDir(proc + QLatin1Char('/') + QLatin1String(pid)).removeRecursively();
            }
        };
        const auto estado = [&](const char *path, const QByteArray &data) {
            escribir(state.path() + QLatin1Char('/') + QLatin1String(path), data);
        };
        const auto preguntas = [&] {
            QFile calls(state.path() + QStringLiteral("/calls"));
            return calls.open(QIODevice::ReadOnly) ? int(calls.readAll().split('\n').count("status")) : -1;
        };
        const auto esperar = [&] { quieto(); };
        // Pase lo que pase, las pruebas que siguen encuentran a Android encendido y sin procesos de mentira
        const auto alSalir = qScopeGuard([&] {
            sesion(false);
            QDir(proc + QStringLiteral("/200")).removeRecursively();
            QFile::remove(state.path() + QStringLiteral("/container"));
            estado("session", "RUNNING\n");
            reloj->start();
        });
        // Recién preguntado y sin cambios, no vuelve a preguntar (se pregunta antes para que la prueba no
        // dependa de cuánto tardó la PC en llegar hasta aquí)
        const auto firme = [&] {
            esperar();
            win->pollStatus();
            esperar();
            return !win->pollStatusIfChanged();
        };
        proceso(200, cmd({"python3", "/usr/bin/waydroid", "-w", "container", "start"}));
        sesion(true);
        esperar();                       // si ya estaba preguntando, pollStatus() no hace nada
        win->pollStatus();
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android encendido"));

        // Nada cambió: no se ejecuta waydroid
        int n = preguntas();
        for (int i = 0; i < 5; ++i)
            QVERIFY(!win->pollStatusIfChanged());
        QCOMPARE(preguntas(), n);

        // En pausa: se nota en la siguiente vuelta, y en pausa también queda firme
        estado("container", "FROZEN\n");
        escribir(events, "populated 1\nfrozen 1\n");
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android en pausa (se reanuda al abrir una app)"));
        QVERIFY(!win->pollStatusIfChanged());

        // Lo que se ve no coincide con lo que dice Waydroid: pregunta en cada vuelta, como antes
        escribir(events, "populated 1\nfrozen 0\n");
        for (int i = 0; i < 3; ++i) {
            QVERIFY(win->pollStatusIfChanged());
            esperar();
        }
        // …hasta que coincide
        QFile::remove(state.path() + QStringLiteral("/container"));
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android encendido"));
        QVERIFY(!win->pollStatusIfChanged());

        // Sin poder ver la pausa (sin cgroup): pregunta en cada vuelta, como antes
        QFile::remove(events);
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        escribir(events, "populated 1\nfrozen 0\n");
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QVERIFY(!win->pollStatusIfChanged());

        // Apagado por fuera: el proceso de la sesión desaparece
        estado("session", "STOPPED\n");
        sesion(false);
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android apagado"));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 0, 5000);
        QVERIFY(firme());

        // Encendido por fuera
        estado("session", "RUNNING\n");
        sesion(true);
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android encendido"));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 5000);
        QVERIFY(firme());

        // Waydroid contesta STOPPED cuando no logra hablar con su servicio, aunque Android siga encendido:
        // como los procesos siguen ahí, se vuelve a preguntar en la siguiente vuelta y se corrige solo
        estado("session", "STOPPED\n");
        win->pollStatus();
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android apagado"));
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        estado("session", "RUNNING\n");
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(win->stateText(), QStringLiteral("Android encendido"));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 5000);
        QVERIFY(firme());

        // Y cada tanto pregunta igual, por las dudas (aquí cada 4 s)
        n = preguntas();
        QTest::qWait(4200);
        QCOMPARE(preguntas(), n);
        QVERIFY(win->pollStatusIfChanged());
        esperar();
        QCOMPARE(preguntas(), n + 1);
    }

    void instalarYDesinstalar()
    {
        QTemporaryDir d;
        const QString apk = d.path() + QStringLiteral("/juego.apk");
        QFile f(apk);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.close();
        win->installApk(apk);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 3, 10000);
        win->uninstallApp(QStringLiteral("com.ejemplo.juego"));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 10000);
        win->uninstallApp(QStringLiteral("com.x; rm -rf ~"));            // nombre inválido: no se ejecuta nada
        QFile calls(state.path() + QStringLiteral("/calls"));
        QVERIFY(calls.open(QIODevice::ReadOnly));
        QVERIFY(!calls.readAll().contains("rm -rf"));
    }

    void instalarDeVerdad()
    {
        // "waydroid app install" vuelve antes de que Android termine: MichaDroid tiene que esperar a que termine
        QTemporaryDir d;
        const auto apk = [&](const char *name) {
            const QString p = d.path() + QLatin1Char('/') + QLatin1String(name);
            escribir(p, "x");
            return p;
        };
        const auto leer = [&](const char *name) {
            QFile f(state.path() + QLatin1Char('/') + QLatin1String(name));
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const auto espera = [&](const QString &text) { return QTest::qWaitFor([&] { return win->messageText().contains(text); }, 15000); };
        const QString container = state.path() + QStringLiteral("/container");

        // 1. Con Android en pausa
        quieto();
        escribir(container, "FROZEN\n");
        win->installApk(apk("tienda.apk"));
        QVERIFY(win->messageText().contains(QStringLiteral("Instalando tienda.apk")));
        QVERIFY2(espera(QStringLiteral("Instalado: ")), qPrintable(win->messageText()));
        QCOMPARE(win->messageText(), QStringLiteral("Instalado: App tienda."));
        QCOMPARE(win->lastNotice(), QStringLiteral("App lista en Android\nInstalado: App tienda."));   // y en el escritorio
        QVERIFY(leer("apps").contains("com.ejemplo.tienda"));            // cuando lo dice, ya está
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 3, 5000);

        // 2. Se vuelve a pausar a mitad de la instalación: lo despierta otra vez
        const QString proc = root.path() + QStringLiteral("/proc");
        const QString events = root.path() + QStringLiteral("/sys/fs/cgroup/lxc.payload.waydroid/cgroup.events");
        escribir(proc + QStringLiteral("/310/cmdline"), cmd({"lxc-start", "-n", "waydroid"}));
        escribir(proc + QStringLiteral("/310/stat"), "310 (x) S 1 1 1 0");
        escribir(proc + QStringLiteral("/310/task/310/children"), "400 ");
        escribir(proc + QStringLiteral("/400/cgroup"), "0::/lxc.payload.waydroid\n");
        escribir(events, "populated 1\nfrozen 0\n");
        win->installApk(apk("mapa.apk"));
        QTRY_VERIFY_WITH_TIMEOUT(leer("calls").contains("mapa.apk"), 5000);
        QTest::qWait(400);
        escribir(container, "FROZEN\n");
        escribir(events, "populated 1\nfrozen 1\n");
        QVERIFY2(espera(QStringLiteral("Instalado: App mapa.")), qPrintable(win->messageText()));
        QDir(proc + QStringLiteral("/310")).removeRecursively();
        QDir(proc + QStringLiteral("/400")).removeRecursively();
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 4, 5000);

        // 3. Actualizar una app que ya estaba: también avisa, y no la repite
        win->installApk(apk("mapa.apk"));
        QVERIFY(win->messageText().contains(QStringLiteral("Instalando")));
        QVERIFY2(espera(QStringLiteral("Instalado: App mapa.")), qPrintable(win->messageText()));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 4, 5000);

        // 4. Dos seguidos: de a uno, y al final dice cómo salió cada uno. Android rechaza el segundo sin avisar
        const qsizetype desde = leer("calls").size();
        win->installApk(apk("radio.apk"));
        win->installApk(apk("soloarm.apk"));
        QTRY_VERIFY_WITH_TIMEOUT(leer("calls").mid(desde).contains("radio.apk"), 5000);
        QTest::qWait(600);
        QVERIFY(!leer("calls").contains("soloarm.apk"));                 // todavía no: espera a que termine el primero
        QVERIFY2(espera(QStringLiteral("no confirmó que soloarm.apk")), qPrintable(win->messageText()));
        QVERIFY(win->messageText().contains(QStringLiteral("Instalado: App radio.")));
        QVERIFY(win->lastNotice().startsWith(QStringLiteral("Hubo un problema al instalar\n")));
        QVERIFY(win->lastNotice().contains(QStringLiteral("soloarm.apk")));

        for (const char *pkg : {"com.ejemplo.tienda", "com.ejemplo.mapa", "com.ejemplo.radio"}) {
            win->uninstallApp(QLatin1String(pkg));
            QTRY_VERIFY_WITH_TIMEOUT(!leer("apps").contains(pkg), 5000);
        }
        win->reloadApps();
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 5000);
    }

    void appsCambiadasPorFuera()
    {
        // Google Play, F-Droid, una terminal…: Waydroid cambia el acceso del menú, y la lista se actualiza sola
        const QString menu = home.path() + QStringLiteral("/data/applications/");
        const auto lecturas = [&] {
            QFile f(state.path() + QStringLiteral("/calls"));
            return f.open(QIODevice::ReadOnly) ? int(f.readAll().split('\n').count("app list")) : -1;
        };
        QTest::qWait(1500);                                      // que terminen los cambios de la prueba anterior
        quieto();
        QCOMPARE(win->appList()->count(), 2);
        escribir(state.path() + QStringLiteral("/apps"), "Ajustes|com.android.settings\nNavegador|org.lineageos.jelly\nMapas|org.mapas\n");
        escribir(menu + QStringLiteral("waydroid.org.mapas.desktop"), "[Desktop Entry]\nType=Application\nName=Mapas\n");
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 3, 6000);
        // Quitada desde Android
        escribir(state.path() + QStringLiteral("/apps"), "Ajustes|com.android.settings\nNavegador|org.lineageos.jelly\n");
        QFile::remove(menu + QStringLiteral("waydroid.org.mapas.desktop"));
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 6000);
        // El acceso de otro programa no tiene nada que ver
        QTest::qWait(500);
        const int n = lecturas();
        escribir(menu + QStringLiteral("firefox.desktop"), "[Desktop Entry]\nType=Application\nName=Firefox\n");
        QTest::qWait(2500);
        QCOMPARE(lecturas(), n);
        QFile::remove(menu + QStringLiteral("firefox.desktop"));
        // Si algo cambia mientras se está leyendo la lista, se vuelve a leer: no queda vieja
        win->reloadApps();
        escribir(state.path() + QStringLiteral("/apps"), "Ajustes|com.android.settings\nNavegador|org.lineageos.jelly\nRadio|org.radio\n");
        win->reloadApps();
        QTRY_COMPARE_WITH_TIMEOUT(lecturas(), n + 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 3, 5000);
        escribir(state.path() + QStringLiteral("/apps"), "Ajustes|com.android.settings\nNavegador|org.lineageos.jelly\n");
        win->reloadApps();
        QTRY_COMPARE_WITH_TIMEOUT(win->appList()->count(), 2, 5000);
    }

    void apagar()
    {
        win->androidSwitch()->click();
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->stateText() == QStringLiteral("Android apagado")), 15000);
    }

    void fallaAlEncender()
    {
        QFile fail(state.path() + QStringLiteral("/fail-session"));
        QVERIFY(fail.open(QIODevice::WriteOnly));
        fail.close();
        QElapsedTimer t;
        t.start();
        win->androidSwitch()->click();
        // El error real aparece enseguida (no a los 2 minutos)
        QTRY_VERIFY_WITH_TIMEOUT((win->pollStatus(), win->messageText().contains(QStringLiteral("Wayland socket"))), 10000);
        QVERIFY(t.elapsed() < 10000);
        QCOMPARE(win->stateText(), QStringLiteral("Android apagado"));
        QVERIFY(!win->androidSwitch()->isChecked());
        QFile::remove(fail.fileName());
    }

    void sinWaydroid()
    {
        const QByteArray old = qgetenv("MICHADROID_WAYDROID");
        qputenv("MICHADROID_WAYDROID", "/no/existe/waydroid");
        win->refreshAll();
        QTRY_COMPARE_WITH_TIMEOUT(win->stateText(), QStringLiteral("Waydroid no está instalado"), 5000);
        QVERIFY(!win->androidSwitch()->isEnabled());
        qputenv("MICHADROID_WAYDROID", old);
        win->refreshAll();
        QTRY_COMPARE_WITH_TIMEOUT(win->stateText(), QStringLiteral("Android apagado"), 5000);
    }

    void contrasenaCancelada()
    {
        Waydroid wd;
        int result = -1;
        TaskDialog dlg(QStringLiteral("x"), QStringLiteral("y"));
        dlg.startAsRoot(&wd, {QStringLiteral("/bin/sh"), QStringLiteral("-c"), QStringLiteral("exit 126")}, 5000,
                        [&](bool ok, const QString &) { result = ok; });
        QTRY_COMPARE_WITH_TIMEOUT(result, 0, 5000);
    }

    void interruptoresConNombre()
    {
        for (Switch *s : win->findChildren<Switch *>()) {
            QAccessibleInterface *i = QAccessible::queryAccessibleInterface(s);
            QVERIFY2(!i->text(QAccessible::Name).isEmpty(), "interruptor sin nombre accesible");
            QCOMPARE(s->focusPolicy(), Qt::StrongFocus);
        }
    }

    void inicioConLaSesion()
    {
        Switch *sw = win->settingSwitch(QStringLiteral("autostart"));
        QFile::remove(MainWindow::autostartFile());
        sw->click();
        QFile f(MainWindow::autostartFile());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(QString::fromUtf8(f.readAll()).contains(QStringLiteral("\" --tray")));
        f.close();
        sw->click();
        QVERIFY(!QFile::exists(MainWindow::autostartFile()));
    }

    void linuxYAndroidPestana()
    {
        QCOMPARE(win->tabs()->tabText(4), QStringLiteral("Linux y Android"));
        QCOMPARE(win->tabs()->tabText(5), QStringLiteral("Mantenimiento"));
        QCOMPARE(win->tabs()->tabText(3), QStringLiteral("Google Play"));
        for (const QString &n : Checks::androidFolders()) {
            QVERIFY(win->folderCheck(n));
            QVERIFY(!QAccessible::queryAccessibleInterface(win->folderCheck(n))->text(QAccessible::Name).isEmpty());
        }
    }

    void carpetasCompartidas()
    {
        // El ayudante, en modo prueba, trabaja dentro de MICHADROID_ROOT: casa en <raíz>/home/<usuario>
        const QString casa = root.path() + QStringLiteral("/home/") + Checks::userName();
        QVERIFY(QDir().mkpath(casa + QStringLiteral("/Descargas")));
        QVERIFY(QDir().mkpath(casa + QStringLiteral("/Música")));
        QVERIFY(QDir().mkpath(casa + QStringLiteral("/.local/share/waydroid/data/media/0/Download")));
        win->refreshAll();
        QVERIFY(win->folderCheck(QStringLiteral("Download"))->isEnabled());
        QVERIFY(win->linuxStateText().contains(QStringLiteral("Ninguna compartida")));
        win->setFolderPath(QStringLiteral("Download"), casa + QStringLiteral("/Descargas"));
        win->folderCheck(QStringLiteral("Download"))->setChecked(true);
        win->setFolderPath(QStringLiteral("Music"), casa + QStringLiteral("/Música"));
        win->folderCheck(QStringLiteral("Music"))->setChecked(true);
        TaskDialog *dlg = win->applySharedFolders();
        QVERIFY(dlg);
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 10000);
        QFile conf(root.path() + QStringLiteral("/etc/michadroid/carpetas.conf"));
        QVERIFY(conf.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(conf.readAll());
        QVERIFY2(text.contains(casa + QStringLiteral("/Descargas\tDownload")), qPrintable(text));
        QVERIFY(text.contains(casa + QStringLiteral("/Música\tMusic")));
        QTRY_VERIFY_WITH_TIMEOUT(win->linuxStateText().contains(QStringLiteral("Compartidas: Descargas, Música")), 5000);
        QVERIFY(win->folderCheck(QStringLiteral("Download"))->isChecked());
        dlg->close();
        // Ninguna marcada: se quitan todas
        for (const QString &n : Checks::androidFolders())
            win->folderCheck(n)->setChecked(false);
        dlg = win->applySharedFolders();
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(root.path() + QStringLiteral("/etc/michadroid/carpetas.conf")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(win->linuxStateText().contains(QStringLiteral("Ninguna compartida")), 5000);
        dlg->close();
    }

    void copiarYPegar()
    {
        qputenv("MICHADROID_PYTHON", "/bin/false");
        win->refreshAll();
        QVERIFY(win->linuxStateText().contains(QStringLiteral("Falta instalar python-pyclip")));
        QFile::remove(root.path() + QStringLiteral("/acciones.log"));
        TaskDialog *dlg = win->installClipboard();
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 10000);
        QFile log(root.path() + QStringLiteral("/acciones.log"));
        QVERIFY(log.open(QIODevice::ReadOnly));
        QVERIFY(log.readAll().contains("python-pyclip wl-clipboard"));
        dlg->close();
        qputenv("MICHADROID_PYTHON", "/bin/true");
        qputenv("MICHADROID_WLCOPY", "/bin/true");
        win->refreshAll();
        QVERIFY(win->linuxStateText().contains(QStringLiteral("Funciona")));
        qunsetenv("MICHADROID_PYTHON");
        qunsetenv("MICHADROID_WLCOPY");
    }

    void traduccionArm()
    {
        const QString cfgPath = root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg");
        QFile cfg(cfgPath);
        QVERIFY(cfg.open(QIODevice::ReadOnly));
        const QByteArray original = cfg.readAll();
        cfg.close();
        win->refreshAll();
        QVERIFY(win->linuxStateText().contains(QStringLiteral("No instalada")));
        // Sin saber la versión de Android, avisa y no hace nada
        QSettings st(QStringLiteral("michadroid"), QStringLiteral("michadroid"));
        st.remove(QStringLiteral("androidRelease"));
        contestar(QMessageBox::Ok);
        QVERIFY(!win->armAction(QStringLiteral("instalar"), QStringLiteral("libndk")));
        st.setValue(QStringLiteral("androidRelease"), QStringLiteral("9"));
        contestar(QMessageBox::Ok);
        QVERIFY(!win->armAction(QStringLiteral("instalar"), QStringLiteral("libndk")));
        // Android 13: pregunta y ejecuta waydroid_script con lo elegido
        st.setValue(QStringLiteral("androidRelease"), QStringLiteral("13"));
        QFile::remove(root.path() + QStringLiteral("/acciones.log"));
        contestar(QMessageBox::No);
        QVERIFY(!win->armAction(QStringLiteral("instalar"), QStringLiteral("libndk")));
        contestar(QMessageBox::Yes);
        TaskDialog *dlg = win->armAction(QStringLiteral("instalar"), QStringLiteral("libndk"));
        QVERIFY(dlg);
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 15000);
        QFile log(root.path() + QStringLiteral("/acciones.log"));
        QVERIFY(log.open(QIODevice::ReadOnly));
        QVERIFY(log.readAll().contains("waydroid_script instalar libndk 13"));
        dlg->close();
        // Instalada (waydroid_script lo anota en waydroid.cfg)
        escribir(cfgPath, original + "ro.dalvik.vm.native.bridge = libndk_translation.so\n");
        win->refreshAll();
        QVERIFY(win->linuxStateText().contains(QStringLiteral("Instalada: libndk")));
        // No se pueden tener las dos
        contestar(QMessageBox::Ok);
        QVERIFY(!win->armAction(QStringLiteral("instalar"), QStringLiteral("libhoudini")));
        escribir(cfgPath, original);
        win->refreshAll();
    }

    void respaldoYRestauracion()
    {
        const QString casa = root.path() + QStringLiteral("/home/") + Checks::userName();
        const QString datos = casa + QStringLiteral("/.local/share/waydroid/data");
        escribir(datos + QStringLiteral("/data/com.ejemplo/prefs.xml"), "original");
        const QString archivo = casa + QStringLiteral("/respaldo.tar.gz");
        TaskDialog *dlg = win->backupTo(archivo);
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 20000);
        QVERIFY(QFileInfo(archivo).size() > 0);
        QTRY_VERIFY_WITH_TIMEOUT(win->messageText().contains(QStringLiteral("Respaldo listo")), 5000);
        dlg->close();
        escribir(datos + QStringLiteral("/data/com.ejemplo/prefs.xml"), "cambiado");
        dlg = win->restoreFrom(archivo);
        QTRY_VERIFY_WITH_TIMEOUT(dlg->finished(), 20000);
        QFile f(datos + QStringLiteral("/data/com.ejemplo/prefs.xml"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("original"));
        QVERIFY(QFile::exists(casa + QStringLiteral("/.local/share/waydroid/data.anterior/data/com.ejemplo/prefs.xml")));
        dlg->close();
    }

    void borrarTodo()
    {
        const QString data = qEnvironmentVariable("XDG_DATA_HOME");
        QVERIFY(QDir().mkpath(data + QStringLiteral("/waydroid/data/media")));
        QVERIFY(QDir().mkpath(data + QStringLiteral("/applications")));
        for (const QString &f : {QStringLiteral("/applications/waydroid.com.whatsapp.desktop"), QStringLiteral("/applications/otra-app.desktop")}) {
            QFile d(data + f);
            QVERIFY(d.open(QIODevice::WriteOnly));
        }
        QVERIFY(QFile::exists(root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg")));
        // Primero una palabra equivocada: no se borra nada
        auto answer = [](const QString &text) {
            QTimer::singleShot(200, [text] {
                for (QWidget *w : QApplication::topLevelWidgets())
                    if (auto *d = qobject_cast<QInputDialog *>(w)) {
                        d->setTextValue(text);
                        d->accept();
                    }
            });
        };
        answer(QStringLiteral("no"));
        win->resetEverything();
        QTest::qWait(1500);
        QVERIFY(QFile::exists(root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg")));
        answer(QStringLiteral("borrar"));
        win->resetEverything();
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(root.path() + QStringLiteral("/var/lib/waydroid")), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(data + QStringLiteral("/waydroid")), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!QFile::exists(data + QStringLiteral("/applications/waydroid.com.whatsapp.desktop")), 10000);
        QVERIFY(QFile::exists(data + QStringLiteral("/applications/otra-app.desktop")));     // lo demás no se toca
        QTRY_VERIFY_WITH_TIMEOUT(win->stateText().contains(QStringLiteral("Falta preparar")), 5000);
        QVERIFY(QDir(root.path()).exists());
    }

    void sorpresaDeMicha()
    {
        QToolButton *logo = win->logoButton();
        QVERIFY(!QAccessible::queryAccessibleInterface(logo)->text(QAccessible::Name).isEmpty());
        // 6 clics no alcanzan
        for (int i = 0; i < 6; ++i)
            logo->click();
        QVERIFY(!win->findChild<QDialog *>(QStringLiteral("micha")));
        // Con una pausa larga se empieza a contar de nuevo
        QTest::qWait(1700);
        logo->click();
        QVERIFY(!win->findChild<QDialog *>(QStringLiteral("micha")));
        for (int i = 0; i < 6; ++i)
            logo->click();
        auto *dlg = win->findChild<QDialog *>(QStringLiteral("micha"));
        QVERIFY(dlg);
        QVERIFY(dlg->isVisible());
        auto *photo = dlg->findChild<QLabel *>(QStringLiteral("michaPhoto"));
        QVERIFY(photo);
        QVERIFY(!photo->pixmap().isNull());                  // la foto viene dentro del programa
        QCOMPARE(photo->pixmap().width(), 480);
        QVERIFY(!photo->accessibleName().isEmpty());
        QVERIFY(dlg->findChild<QLabel *>(QStringLiteral("michaText"))->text().contains(QStringLiteral("Micha")));
        // Otra vez 7 clics: no abre una segunda ventana
        for (int i = 0; i < 7; ++i)
            logo->click();
        QCOMPARE(win->findChildren<QDialog *>(QStringLiteral("micha")).size(), 1);
        dlg->close();
        QTRY_VERIFY(!win->findChild<QDialog *>(QStringLiteral("micha")));
    }

    void logoDibujado()
    {
        // El logo tiene a Micha (negro y blanco) sobre el teléfono verde, también en 16 px
        for (int size : {16, 48, 256}) {
            const QImage img = Icons::app().pixmap(size, size).toImage();
            QCOMPARE(img.width(), size);
            int green = 0, dark = 0;
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x) {
                    const QColor c = img.pixelColor(x, y);
                    if (c.alpha() < 200) continue;
                    if (c.green() > c.red() + 60) ++green;
                    if (c.lightness() < 50) ++dark;
                }
            QVERIFY2(green > size * size / 10 && dark > size * size / 20, qPrintable(QString::number(size)));
        }
        QVERIFY(!Icons::tray(QStringLiteral("mono-dark")).pixmap(22, 22).isNull());
    }

    void avanceDeDescarga()
    {
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("[Downloading] 45%\r")), 45);
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("12.5 % … 13.9 %")), 13);
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("sin números")), -1);
        // Formato real de "waydroid init" (con \r y espacios de relleno)
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("\r[Downloading]  360.50 MB/801.75 MB       2.50 MB/s(approx.) ")), 44);
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("\r[Downloading] 10.0 MB/800.0 MB  1 MB/s \r[Downloading] 800.0 MB/800.0 MB  1 MB/s")), 100);
        QCOMPARE(TaskDialog::percentIn(QStringLiteral("2.50 MB/s")), -1);
    }

    void cleanupTestCase() { delete win; }
};

QTEST_MAIN(TestUi)
#include "test_ui.moc"
