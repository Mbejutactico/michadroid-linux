// Pruebas del núcleo de MichaDroid (sin pantalla ni Waydroid de verdad).
#include "checks.h"
#include "i18n.h"
#include "waydroid.h"
#include <QDir>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class TestCore : public QObject {
    Q_OBJECT
    QTemporaryDir tmp;
    void write(const QString &rel, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(tmp.path() + rel).path());
        QFile f(tmp.path() + rel);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    static void writeAbs(const QString &path, const QByteArray &data)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
private Q_SLOTS:
    void estado()
    {
        WaydroidStatus s = WaydroidParse::status(QStringLiteral(
            "Session:\tRUNNING\nContainer:\tRUNNING\nVendor type:\tMAINLINE\nIP address:\t192.168.240.112\n"
            "Session user:\tyo(1000)\nWayland display:\twayland-0\n"));
        QVERIFY(s.known && s.running);
        QCOMPARE(s.container, QStringLiteral("RUNNING"));
        QCOMPARE(s.ip, QStringLiteral("192.168.240.112"));
        s = WaydroidParse::status(QStringLiteral("Session:\tSTOPPED\nVendor type:\tMAINLINE\n"));
        QVERIFY(s.known && !s.running);
        QCOMPARE(s.container, QStringLiteral("STOPPED"));
        s = WaydroidParse::status(QStringLiteral("Session:\tRUNNING\nContainer:\tFROZEN\nIP address:\tUNKNOWN\n"));
        QCOMPARE(s.container, QStringLiteral("FROZEN"));
        QVERIFY(s.ip.isEmpty());
        QVERIFY(!WaydroidParse::status(QStringLiteral("Traceback (most recent call last):\n")).known);
    }

    void listaDeApps()
    {
        const auto apps = WaydroidParse::appList(QStringLiteral(
            "Name: Navegador\npackageName: org.lineageos.jelly\ncategories:\n\tandroid.intent.category.LAUNCHER\n"
            "Name: Ajustes\npackageName: com.android.settings\ncategories:\n\tandroid.intent.category.LAUNCHER\n"
            "\tandroid.intent.category.DEFAULT\n"));
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps[0].name, QStringLiteral("Ajustes"));            // ordenadas por nombre
        QCOMPARE(apps[0].categories.size(), 2);
        QCOMPARE(apps[1].package, QStringLiteral("org.lineageos.jelly"));
        QVERIFY(WaydroidParse::appList(QStringLiteral("[12:00] WayDroid session is stopped\n")).isEmpty());
    }

    void appsDelMenu()
    {
        write(QStringLiteral("/icons/com.whatsapp.png"), "PNG");
        write(QStringLiteral("/apps/waydroid.com.whatsapp.desktop"),
              QStringLiteral("[Desktop Entry]\nType=Application\nName=WhatsApp\nExec=waydroid app launch com.whatsapp\nIcon=%1/icons/com.whatsapp.png\n")
                  .arg(tmp.path()).toUtf8());
        write(QStringLiteral("/apps/waydroid.mal nombre.desktop"), "[Desktop Entry]\nName=X\n");
        write(QStringLiteral("/apps/otra.desktop"), "[Desktop Entry]\nName=Otra\n");
        const auto apps = WaydroidParse::desktopApps(tmp.path() + QStringLiteral("/apps"));
        QCOMPARE(apps.size(), 1);
        QCOMPARE(apps[0].package, QStringLiteral("com.whatsapp"));
        QCOMPARE(apps[0].name, QStringLiteral("WhatsApp"));
        QVERIFY(apps[0].icon.endsWith(QLatin1String("com.whatsapp.png")));
    }

    void androidIdYErrores()
    {
        QCOMPARE(WaydroidParse::androidId(QStringLiteral("android_id|3456789012345678901\n")), QStringLiteral("3456789012345678901"));
        QVERIFY(WaydroidParse::androidId(QStringLiteral("Error: no such table: main")).isEmpty());
        QCOMPARE(WaydroidParse::errorIn(QStringLiteral("[12:00:01] ERROR: Failed to load binder driver\n")),
                 QStringLiteral("Failed to load binder driver"));
        QCOMPARE(WaydroidParse::errorIn(QStringLiteral("[12:00] WayDroid session is stopped")), QStringLiteral("WayDroid session is stopped"));
        QVERIFY(WaydroidParse::errorIn(QStringLiteral("Session:\tRUNNING\n")).isEmpty());
        // Lo que responde el waydroid de verdad antes de "waydroid init"
        const QString notInit = QStringLiteral("Waydroid is not initialized, run \"waydroid init\"\n");
        QCOMPARE(WaydroidParse::errorIn(notInit), QStringLiteral("Waydroid is not initialized"));
        QVERIFY(!WaydroidParse::status(notInit).known);
        QVERIFY(WaydroidParse::appList(notInit).isEmpty());
    }

    void nombresDePaquete()
    {
        QVERIFY(WaydroidParse::validPackage(QStringLiteral("com.whatsapp")));
        QVERIFY(WaydroidParse::validPackage(QStringLiteral("org.lineageos.jelly")));
        QVERIFY(!WaydroidParse::validPackage(QStringLiteral("whatsapp")));
        QVERIFY(!WaydroidParse::validPackage(QStringLiteral("com.x; rm -rf ~")));
        QVERIFY(!WaydroidParse::validPackage(QStringLiteral("--help")));
        QVERIFY(!WaydroidParse::validPackage(QStringLiteral("")));
    }

    void comprobaciones()
    {
        QVERIFY(Checks::filesystemsHaveBinder(QStringLiteral("nodev\tsysfs\nnodev\tbinder\nnodev\tproc\n")));
        QVERIFY(!Checks::filesystemsHaveBinder(QStringLiteral("nodev\tsysfs\nnodev\tbinderfs_x\n")));
        QVERIFY(Checks::modulesHaveNvidia(QStringLiteral("amdgpu 1 0 - Live\nnvidia 5 0 - Live\n")));
        QVERIFY(!Checks::modulesHaveNvidia(QStringLiteral("nvidia_uvm_x 1\nnouveau 2\n")));
        const QString cfg = QStringLiteral(
            "[waydroid]\nimages_path = /var/lib/waydroid/images\n"
            "system_ota = https://ota.waydro.id/system/lineage/waydroid_x86_64/GAPPS.json\n\n"
            "[properties]\npersist.waydroid.multi_windows = true\npersist.waydroid.width = 1280\n");
        QCOMPARE(Checks::cfgSystemType(cfg), QStringLiteral("GAPPS"));
        QCOMPARE(Checks::cfgSystemType(QStringLiteral("system_ota = https://x/VANILLA.json")), QStringLiteral("VANILLA"));
        const auto props = Checks::cfgProperties(cfg);
        QCOMPARE(props.value(QStringLiteral("persist.waydroid.multi_windows")), QStringLiteral("true"));
        QCOMPARE(props.value(QStringLiteral("persist.waydroid.width")), QStringLiteral("1280"));
        QVERIFY(!props.contains(QStringLiteral("images_path")));
        QCOMPARE(Checks::installCommand(QStringLiteral("pacman")).last(), QStringLiteral("waydroid"));
        QVERIFY(Checks::installCommand(QStringLiteral("apt-get")).isEmpty());
    }

    void deteccionConSistemaFalso()
    {
        QTemporaryDir root;
        qputenv("MICHADROID_ROOT", root.path().toUtf8());
        qputenv("MICHADROID_WAYDROID", MICHADROID_FAKE);
        qputenv("XDG_SESSION_TYPE", "wayland");
        SystemInfo s = Checks::detect();
        QVERIFY(s.installed);
        QVERIFY(!s.binder && !s.initialized && !s.ready());
        // Módulo binder_linux de DKMS para este kernel
        QDir().mkpath(root.path() + QStringLiteral("/lib/modules/") + QSysInfo::kernelVersion() + QStringLiteral("/updates/dkms"));
        QFile m(root.path() + QStringLiteral("/lib/modules/") + QSysInfo::kernelVersion() + QStringLiteral("/updates/dkms/binder_linux.ko.zst"));
        QVERIFY(m.open(QIODevice::WriteOnly));
        m.close();
        s = Checks::detect();
        QVERIFY(s.binder);
        QCOMPARE(s.binderHow, QStringLiteral("binder_linux"));
        // binderfs en el kernel y Android descargado
        QDir().mkpath(root.path() + QStringLiteral("/proc"));
        QDir().mkpath(root.path() + QStringLiteral("/var/lib/waydroid"));
        QFile fs(root.path() + QStringLiteral("/proc/filesystems"));
        QVERIFY(fs.open(QIODevice::WriteOnly));
        fs.write("nodev\tbinder\n");
        fs.close();
        QFile cfg(root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg"));
        QVERIFY(cfg.open(QIODevice::WriteOnly));
        cfg.write("[waydroid]\nsystem_ota = https://x/VANILLA.json\n");
        cfg.close();
        s = Checks::detect();
        QCOMPARE(s.binderHow, QStringLiteral("binderfs"));
        QVERIFY(s.initialized && s.ready());
        QCOMPARE(s.systemType, QStringLiteral("VANILLA"));
        qunsetenv("MICHADROID_ROOT");
        qunsetenv("MICHADROID_WAYDROID");
    }

    void linuxYAndroid()
    {
        QCOMPARE(Checks::cpuVendor(QStringLiteral("processor\t: 0\nvendor_id\t: AuthenticAMD\ncpu family\t: 25\n")), QStringLiteral("AMD"));
        QCOMPARE(Checks::cpuVendor(QStringLiteral("vendor_id : GenuineIntel\n")), QStringLiteral("Intel"));
        QCOMPARE(Checks::cpuVendor(QStringLiteral("CPU implementer : 0x41\n")), QString());
        QCOMPARE(Checks::recommendedBridge(QStringLiteral("AMD")), QStringLiteral("libndk"));
        QCOMPARE(Checks::recommendedBridge(QStringLiteral("Intel")), QStringLiteral("libhoudini"));
        QCOMPARE(Checks::recommendedBridge(QString()), QStringLiteral("libndk"));
        QMap<QString, QString> p;
        QCOMPARE(Checks::armBridge(p), QString());
        p.insert(QStringLiteral("ro.dalvik.vm.native.bridge"), QStringLiteral("libndk_translation.so"));
        QCOMPARE(Checks::armBridge(p), QStringLiteral("libndk"));
        p.insert(QStringLiteral("ro.dalvik.vm.native.bridge"), QStringLiteral("libhoudini.so"));
        QCOMPARE(Checks::armBridge(p), QStringLiteral("libhoudini"));
        p.insert(QStringLiteral("ro.dalvik.vm.native.bridge"), QStringLiteral("0"));
        QCOMPARE(Checks::armBridge(p), QString());
        const QString conf = QStringLiteral("yo\t/home/yo/Descargas\tDownload\notra\t/home/otra/Música\tMusic\n"
                                            "yo\t/home/yo/Música\tMusic\nyo\trelativa\tPictures\nyo\t/home/yo/x\tSystem\n\n");
        const QList<SharedFolder> mine = Checks::sharedFolders(conf, QStringLiteral("yo"));
        QCOMPARE(mine.size(), 2);                                       // ni la relativa ni la de nombre raro
        QCOMPARE(mine.at(0), (SharedFolder{QStringLiteral("Download"), QStringLiteral("/home/yo/Descargas")}));
        QCOMPARE(mine.at(1).android, QStringLiteral("Music"));
        QCOMPARE(Checks::sharedFolders(conf, QStringLiteral("nadie")).size(), 0);
        QVERIFY(!Checks::userName().isEmpty());
        // Con un sistema falso: procesador, traducción ARM, portapapeles y carpetas
        QTemporaryDir root;
        qputenv("MICHADROID_ROOT", root.path().toUtf8());
        QDir().mkpath(root.path() + QStringLiteral("/proc"));
        QDir().mkpath(root.path() + QStringLiteral("/var/lib/waydroid"));
        QDir().mkpath(root.path() + QStringLiteral("/etc/michadroid"));
        writeAbs(root.path() + QStringLiteral("/proc/cpuinfo"), "vendor_id\t: GenuineIntel\n");
        writeAbs(root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg"),
              "[waydroid]\n[properties]\nro.dalvik.vm.native.bridge = libhoudini.so\n");
        writeAbs(root.path() + QStringLiteral("/etc/michadroid/carpetas.conf"),
              (Checks::userName() + QStringLiteral("\t/home/x/Descargas\tDownload\n")).toUtf8());
        qputenv("MICHADROID_PYTHON", "/bin/true");
        qputenv("MICHADROID_WLCOPY", "/bin/true");
        SystemInfo s = Checks::detect();
        QCOMPARE(s.cpuVendor, QStringLiteral("Intel"));
        QCOMPARE(s.armBridge, QStringLiteral("libhoudini"));
        QVERIFY(s.pyclip && s.wlClipboard);
        QCOMPARE(s.shared.size(), 1);
        qputenv("MICHADROID_PYTHON", "/bin/false");
        qputenv("MICHADROID_WLCOPY", "/no/existe");
        s = Checks::detect();
        QVERIFY(!s.pyclip && !s.wlClipboard);
        qunsetenv("MICHADROID_PYTHON");
        qunsetenv("MICHADROID_WLCOPY");
        qunsetenv("MICHADROID_ROOT");
    }

    void ayudanteDentroDelPrograma()
    {
        const QString path = Waydroid::rootHelper();
        QVERIFY(!path.isEmpty());
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll();
        QVERIFY(text.startsWith("#!/usr/bin/env bash"));
        QVERIFY(text.contains("ws_manifiesto"));
        QCOMPARE(QFileInfo(path).permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup
                                                  | QFileDevice::WriteOther), QFileDevice::Permissions());   // solo tu usuario
        const QStringList cmd = Waydroid::helperCommand({QStringLiteral("respaldar"), QStringLiteral("/home/yo/r.tar.gz")});
        QCOMPARE(cmd.value(3), QStringLiteral("/bin/bash"));
        QCOMPARE(cmd.value(4), path);
        QCOMPARE(cmd.mid(5), (QStringList{QStringLiteral("respaldar"), QStringLiteral("/home/yo/r.tar.gz")}));
        QVERIFY(cmd.value(1).startsWith(QLatin1String("MICHADROID_VERSION=")));
    }

    void comandosConElWaydroidFalso()
    {
        QTemporaryDir state, root;
        qputenv("MICHADROID_ROOT", root.path().toUtf8());
        qputenv("MICHADROID_WAYDROID", MICHADROID_FAKE);
        qputenv("MICHADROID_FAKE_STATE", state.path().toUtf8());
        qputenv("MICHADROID_NO_PKEXEC", "1");
        Waydroid wd;
        auto runSync = [&](const QStringList &args) -> QString {
            QString result;
            bool done = false;
            wd.run(args, [&](int, const QString &out) { result = out; done = true; });
            if (!QTest::qWaitFor([&] { return done; }, 10000))
                return QStringLiteral("TIMEOUT");
            return result;
        };
        QVERIFY(!WaydroidParse::status(runSync({QStringLiteral("status")})).running);
        QVERIFY(!WaydroidParse::errorIn(runSync({QStringLiteral("app"), QStringLiteral("list")})).isEmpty());
        qint64 pid = 0;
        QVERIFY(wd.startSession(state.path() + QStringLiteral("/session.log"), &pid));
        QVERIFY(pid > 0);
        QTRY_VERIFY_WITH_TIMEOUT(WaydroidParse::status(runSync({QStringLiteral("status")})).running, 10000);
        QVERIFY(Waydroid::processAlive(pid));                           // sigue vivo mientras Android está encendido
        QCOMPARE(WaydroidParse::appList(runSync({QStringLiteral("app"), QStringLiteral("list")})).size(), 2);
        // Como "administrador" (sin pkexec en las pruebas) y con avance
        QString progress;
        bool done = false;
        int code = -9;
        wd.runAsRoot(Waydroid::unbuffered({Waydroid::binary(), QStringLiteral("init"), QStringLiteral("-s"), QStringLiteral("GAPPS")}),
                     [&](int c, const QString &) { code = c; done = true; }, 20000,
                     [&](const QString &chunk) { progress += chunk; });
        QTRY_VERIFY_WITH_TIMEOUT(done, 10000);
        QCOMPARE(code, 0);
        QVERIFY(progress.contains(QLatin1String("801.75 MB/801.75 MB")));
        QVERIFY(QFile::exists(root.path() + QStringLiteral("/var/lib/waydroid/waydroid.cfg")));
        runSync({QStringLiteral("session"), QStringLiteral("stop")});
        // Termina al apagar (puede quedar "zombi" si nadie lo recoge, como en el contenedor de Arch del CI)
        QTRY_VERIFY_WITH_TIMEOUT(!Waydroid::processAlive(pid), 5000);
        QVERIFY(!Waydroid::processAlive(0));
        QVERIFY(!Waydroid::processAlive(999999999));
        QCOMPARE(Waydroid::rootCommand({QStringLiteral("x")}), QStringList{QStringLiteral("x")});
        qunsetenv("MICHADROID_NO_PKEXEC");
        QCOMPARE(Waydroid::rootCommand({QStringLiteral("/bin/true")}).value(1), QStringLiteral("/bin/true"));
        QVERIFY(Waydroid::rootCommand({QStringLiteral("/bin/true")}).value(0).endsWith(QLatin1String("pkexec")));
        qunsetenv("MICHADROID_WAYDROID");
        qunsetenv("MICHADROID_ROOT");
    }

    void traducciones()
    {
        const QStringList known = I18n::keys();
        static const QRegularExpression call(QStringLiteral("\\bT\\(\\s*\"((?:[^\"\\\\]|\\\\.)*)\"\\s*\\)"));
        static const QRegularExpression ph(QStringLiteral("%\\d"));
        int count = 0;
        const QStringList files = QDir(QStringLiteral(MICHADROID_SOURCE_DIR)).entryList({QStringLiteral("*.cpp")}, QDir::Files);
        for (const QString &name : files) {
            if (name == QLatin1String("i18n.cpp"))
                continue;
            QFile f(QStringLiteral(MICHADROID_SOURCE_DIR "/") + name);
            QVERIFY(f.open(QIODevice::ReadOnly));
            auto it = call.globalMatch(QString::fromUtf8(f.readAll()));
            while (it.hasNext()) {
                QString key = it.next().captured(1);
                key.replace(QLatin1String("\\n"), QLatin1String("\n")).replace(QLatin1String("\\\""), QLatin1String("\""));
                QVERIFY2(known.contains(key), qPrintable(name + QStringLiteral(": falta traducir «") + key + QStringLiteral("»")));
                ++count;
            }
        }
        QVERIFY(count > 150);
        I18n::setLanguage(QStringLiteral("en"));
        QCOMPARE(T("Android apagado"), QStringLiteral("Android off"));
        for (const QString &k : known) {
            QSet<QString> a, b;
            for (auto m = ph.globalMatch(k); m.hasNext();) a.insert(m.next().captured(0));
            const QString en = T(k.toUtf8().constData());
            for (auto m = ph.globalMatch(en); m.hasNext();) b.insert(m.next().captured(0));
            QVERIFY2(a == b, qPrintable(QStringLiteral("marcadores distintos: ") + k));
        }
        I18n::setLanguage(QStringLiteral("es"));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
