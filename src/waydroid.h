// Manejo de Waydroid a través de su comando. Las acciones de administrador se ejecutan con pkexec.
#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

struct WaydroidStatus {
    bool known = false;          // se pudo consultar
    bool running = false;        // sesión de Android activa
    QString container;           // RUNNING, FROZEN, STOPPED…
    QString ip;
    QString vendor;
};

// Lo que se ve de Waydroid sin ejecutarlo, leyendo /proc y los cgroups. Sirve para saber si hace falta
// volver a preguntar "waydroid status", que es Python y cuesta unos 40 ms de CPU cada vez.
struct WaydroidProbe {
    bool ok = false;             // se pudo leer /proc
    QList<qint64> pids;          // procesos de Waydroid y de su contenedor (lxc-start), ordenados
    bool active = false;         // hay alguno además del servicio "waydroid container start" (sesión, contenedor…)
    int frozen = -1;             // contenedor en pausa: 1 sí, 0 no, -1 no se sabe (apagado, sin permiso…)
    bool operator==(const WaydroidProbe &o) const
    {
        return ok == o.ok && pids == o.pids && active == o.active && frozen == o.frozen;
    }
    bool operator!=(const WaydroidProbe &o) const { return !(*this == o); }
};

struct AndroidApp {
    QString name;
    QString package;
    QStringList categories;
    QString icon;                // ruta del PNG, si Waydroid lo exportó
};

namespace WaydroidParse {
WaydroidStatus status(const QString &output);
QList<AndroidApp> appList(const QString &output);
// Apps exportadas por Waydroid como accesos del menú (~/.local/share/applications/waydroid.*.desktop)
QList<AndroidApp> desktopApps(const QString &applicationsDir);
// Android ID para registrar el dispositivo en Google Play (solo dígitos)
QString androidId(const QString &output);
// ¿La salida de waydroid indica un error? (a veces sale con código 0 igual)
QString errorIn(const QString &output);
// Nombre de paquete de Android válido (evita pasar cualquier cosa a los comandos)
bool validPackage(const QString &pkg);
}

class Waydroid : public QObject {
    Q_OBJECT
public:
    using Done = std::function<void(int code, const QString &output)>;
    explicit Waydroid(QObject *parent = nullptr) : QObject(parent) {}
    ~Waydroid() override;          // corta las tareas pendientes sin llamar a sus respuestas
    static QString binary();      // MICHADROID_WAYDROID o el waydroid del sistema
    // Ejecuta "waydroid ARGS" sin bloquear; output = stdout + stderr
    void run(const QStringList &args, Done done, int timeoutMs = 60000);
    // Igual, como administrador (pkexec). MICHADROID_NO_PKEXEC=1 lo ejecuta directo (pruebas).
    void runAsRoot(const QStringList &program, Done done, int timeoutMs = 60000, std::function<void(const QString &)> progress = {});
    // Saca a Android de la pausa, pidiéndoselo a su servicio por D-Bus (como hace "waydroid app launch", sin
    // abrir nada). Si no está en pausa no cambia nada. MICHADROID_WAKE: otro comando (pruebas).
    void wake(Done done);
    // Lanza sin esperar (la sesión de Android, la pantalla completa, una app)
    bool startDetached(const QStringList &args);
    // "waydroid session start" queda vivo mientras Android está encendido: se lanza aparte
    // (sobrevive si MichaDroid se cierra) guardando su salida en logFile; pid para vigilarlo.
    bool startSession(const QString &logFile, qint64 *pid);
    static QString sessionLog();   // ~/.cache/michadroid/session.log
    // Vivo = existe y no es un "zombi" (terminado, pero sin recoger: pasa en contenedores
    // y sesiones cuyo proceso inicial no recoge a los hijos huérfanos)
    static bool processAlive(qint64 pid);
    // Mira los procesos de Waydroid (root: carpeta que hace de /, para las pruebas). No cuenta los que
    // ejecutó el proceso self (MichaDroid mismo, por defecto): esos no cambian el estado de Android.
    static WaydroidProbe probe(const QString &root = QString(), qint64 self = 0);
    static QStringList rootCommand(const QStringList &program);
    // El ayudante de administrador (data/michadroid-root.sh, dentro del programa) copiado a una carpeta
    // privada (solo tu usuario), para ejecutarlo con pkexec. Vacío si no se pudo.
    static QString rootHelper();
    // "bash michadroid-root ARGS" (con la versión de MichaDroid), listo para runAsRoot o TaskDialog
    static QStringList helperCommand(const QStringList &args);
    // waydroid es Python: sin esto, el avance de las descargas llega todo junto al final
    static QStringList unbuffered(const QStringList &program);
};
