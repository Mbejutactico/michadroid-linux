// MichaDroid — Android en Linux con Waydroid, sin terminal.
// https://github.com/Mbejutactico/michadroid-linux
#include "i18n.h"
#include "icons.h"
#include "mainwindow.h"
#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>
#include <cstdio>
#include <unistd.h>

int main(int argc, char *argv[])
{
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    if (args.contains(QLatin1String("--version"))) {
        std::printf("MichaDroid %s\n", MICHADROID_VERSION);
        return 0;
    }
    for (const QString &a : std::as_const(args)) {
        if (a == QLatin1String("--help") || a == QLatin1String("-h")) {
            std::printf("MichaDroid %s\n\n  michadroid          %s\n  michadroid --tray   %s\n  michadroid --version\n", MICHADROID_VERSION,
                        qPrintable(T("abre la ventana")), qPrintable(T("arranca directo junto al reloj")));
            return 0;
        }
        if (a != QLatin1String("--tray")) {
            std::fprintf(stderr, "%s\n", qPrintable(T("Opción desconocida: %1").arg(a)));
            return 2;
        }
    }

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("MichaDroid"));
    app.setApplicationVersion(QStringLiteral(MICHADROID_VERSION));
    app.setDesktopFileName(QStringLiteral("michadroid"));
    app.setWindowIcon(Icons::app());
    app.setQuitOnLastWindowClosed(false);

    // Una sola instancia: si ya está abierta, se muestra esa ventana
    const QString serverName = QStringLiteral("michadroid-%1").arg(getuid());
    {
        QLocalSocket probe;
        probe.connectToServer(serverName);
        if (probe.waitForConnected(300)) {
            probe.write("show");
            probe.waitForBytesWritten(300);
            return 0;
        }
    }
    QLocalServer::removeServer(serverName);
    QLocalServer server;
    server.listen(serverName);

    MainWindow win;
    QObject::connect(&server, &QLocalServer::newConnection, &win, [&] {
        if (QLocalSocket *c = server.nextPendingConnection())
            c->deleteLater();
        win.showWindow();
    });
    if (!args.contains(QLatin1String("--tray")) || !QSystemTrayIcon::isSystemTrayAvailable())
        win.show();

    // Para pruebas y capturas: guarda la ventana como imagen y sale
    const QString snapshot = qEnvironmentVariable("MICHADROID_SNAPSHOT");
    if (!snapshot.isEmpty())
        QTimer::singleShot(2500, &win, [&] {
            const int tab = qEnvironmentVariableIntValue("MICHADROID_SNAPSHOT_TAB");
            win.tabs()->setCurrentIndex(tab);
            QTimer::singleShot(300, &win, [&] { QApplication::exit(win.grab().save(snapshot) ? 0 : 1); });
        });
    return app.exec();
}
