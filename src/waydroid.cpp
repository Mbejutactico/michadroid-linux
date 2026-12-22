#include "waydroid.h"
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

namespace WaydroidParse {

WaydroidStatus status(const QString &out)
{
    WaydroidStatus s;
    const QStringList lines = out.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const qsizetype colon = line.indexOf(QLatin1Char(':'));
        if (colon < 0)
            continue;
        const QString key = line.left(colon).trimmed();
        const QString value = line.mid(colon + 1).trimmed();
        if (key == QLatin1String("Session")) {
            s.known = true;
            s.running = value == QLatin1String("RUNNING");
        } else if (key == QLatin1String("Container")) {
            s.container = value;
        } else if (key == QLatin1String("IP address")) {
            s.ip = value == QLatin1String("UNKNOWN") ? QString() : value;
        } else if (key == QLatin1String("Vendor type")) {
            s.vendor = value;
        }
    }
    if (s.known && !s.running && s.container.isEmpty())
        s.container = QStringLiteral("STOPPED");
    return s;
}

QList<AndroidApp> appList(const QString &out)
{
    QList<AndroidApp> apps;
    AndroidApp cur;
    bool inCats = false;
    auto flush = [&] {
        if (!cur.package.isEmpty())
            apps << cur;
        cur = AndroidApp();
    };
    const QStringList lines = out.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.startsWith(QLatin1String("Name: "))) {
            flush();
            cur.name = line.mid(6).trimmed();
            inCats = false;
        } else if (line.startsWith(QLatin1String("packageName: "))) {
            cur.package = line.mid(13).trimmed();
        } else if (line.startsWith(QLatin1String("categories:"))) {
            inCats = true;
        } else if (inCats && line.startsWith(QLatin1Char('\t'))) {
            cur.categories << line.trimmed();
        }
    }
    flush();
    std::sort(apps.begin(), apps.end(), [](const AndroidApp &a, const AndroidApp &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return apps;
}

QList<AndroidApp> desktopApps(const QString &dir)
{
    QList<AndroidApp> apps;
    const QStringList files = QDir(dir).entryList({QStringLiteral("waydroid.*.desktop")}, QDir::Files, QDir::Name);
    for (const QString &f : files) {
        QSettings d(QDir(dir).filePath(f), QSettings::IniFormat);
        d.beginGroup(QStringLiteral("Desktop Entry"));
        AndroidApp a;
        a.name = d.value(QStringLiteral("Name")).toString();
        a.package = f.mid(9, f.size() - 9 - 8);         // waydroid.<paquete>.desktop
        a.icon = d.value(QStringLiteral("Icon")).toString();
        if (!a.icon.startsWith(QLatin1Char('/')) || !QFile::exists(a.icon))
            a.icon.clear();
        if (validPackage(a.package) && !a.name.isEmpty())
            apps << a;
    }
    std::sort(apps.begin(), apps.end(), [](const AndroidApp &a, const AndroidApp &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return apps;
}

QString androidId(const QString &out)
{
    static const QRegularExpression re(QStringLiteral("(?:android_id\\|)?(\\d{10,25})"));
    const auto m = re.match(out);
    return m.hasMatch() ? m.captured(1) : QString();
}

QString errorIn(const QString &out)
{
    static const QRegularExpression re(QStringLiteral("(?:^|\\n)\\s*(?:\\[[^\\]]*\\]\\s*)?ERROR:\\s*(.+)"));
    const auto m = re.match(out);
    if (m.hasMatch())
        return m.captured(1).trimmed();
    if (out.contains(QLatin1String("WayDroid session is stopped")))
        return QStringLiteral("WayDroid session is stopped");
    if (out.contains(QLatin1String("Waydroid is not initialized")))
        return QStringLiteral("Waydroid is not initialized");
    return {};
}

bool validPackage(const QString &pkg)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z][A-Za-z0-9_]*(\\.[A-Za-z0-9_]+)+$"));
    return pkg.size() < 256 && re.match(pkg).hasMatch();
}

} // namespace WaydroidParse

QString Waydroid::binary()
{
    const QString fake = qEnvironmentVariable("MICHADROID_WAYDROID");
    if (!fake.isEmpty())
        return fake;
    const QString found = QStandardPaths::findExecutable(QStringLiteral("waydroid"));
    return found.isEmpty() ? QStringLiteral("waydroid") : found;
}

QStringList Waydroid::rootCommand(const QStringList &program)
{
    if (qEnvironmentVariableIntValue("MICHADROID_NO_PKEXEC") == 1)
        return program;
    QStringList cmd{QStandardPaths::findExecutable(QStringLiteral("pkexec"))};
    if (cmd.first().isEmpty())
        cmd.first() = QStringLiteral("pkexec");
    // pkexec necesita la ruta completa del programa
    QString prog = program.value(0);
    if (!prog.startsWith(QLatin1Char('/'))) {
        const QString full = QStandardPaths::findExecutable(prog);
        if (!full.isEmpty())
            prog = full;
    }
    cmd << prog << program.mid(1);
    return cmd;
}

static void launch(QObject *owner, const QStringList &cmd, Waydroid::Done done, int timeoutMs,
                   std::function<void(const QString &)> progress)
{
    auto *p = new QProcess(owner);
    p->setProcessChannelMode(QProcess::MergedChannels);
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    auto output = std::make_shared<QString>();
    QObject::connect(p, &QProcess::readyRead, p, [p, output, progress] {
        const QString chunk = QString::fromLocal8Bit(p->readAll());
        output->append(chunk);
        if (progress)
            progress(chunk);
    });
    QObject::connect(timer, &QTimer::timeout, p, [p] { p->kill(); });
    QObject::connect(p, &QProcess::finished, p, [p, done, output](int code, QProcess::ExitStatus st) {
        output->append(QString::fromLocal8Bit(p->readAll()));
        p->deleteLater();
        if (done)
            done(st == QProcess::NormalExit ? code : -1, *output);
    });
    QObject::connect(p, &QProcess::errorOccurred, p, [p, done](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        if (done)
            done(-2, QStringLiteral("No se pudo ejecutar: %1").arg(p->program()));
    });
    if (timeoutMs > 0)
        timer->start(timeoutMs);
    p->start(cmd.value(0), cmd.mid(1));
}

QString Waydroid::rootHelper()
{
    QString dir = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (dir.isEmpty() || !QFileInfo(dir).isDir())
        dir = QDir::tempPath() + QStringLiteral("/michadroid-%1").arg(QString::number(getuid()));
    dir += QStringLiteral("/michadroid");
    if (!QDir().mkpath(dir))
        return {};
    QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    const QString path = dir + QStringLiteral("/michadroid-root");
    QFile::remove(path);
    if (!QFile::copy(QStringLiteral(":/michadroid-root.sh"), path))
        return {};
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    return path;
}

QStringList Waydroid::helperCommand(const QStringList &args)
{
    return QStringList{QStringLiteral("/usr/bin/env"), QStringLiteral("MICHADROID_VERSION=" MICHADROID_VERSION),
                       QStringLiteral("PYTHONUNBUFFERED=1"), QStringLiteral("/bin/bash"), rootHelper()} + args;
}

QStringList Waydroid::unbuffered(const QStringList &program)
{
    return QStringList{QStringLiteral("/usr/bin/env"), QStringLiteral("PYTHONUNBUFFERED=1")} + program;
}

Waydroid::~Waydroid()
{
    const auto procs = findChildren<QProcess *>(Qt::FindDirectChildrenOnly);
    for (QProcess *p : procs) {
        p->disconnect();
        p->kill();
        p->waitForFinished(1000);
    }
}

void Waydroid::run(const QStringList &args, Done done, int timeoutMs)
{
    launch(this, QStringList{binary()} + args, std::move(done), timeoutMs, {});
}

void Waydroid::runAsRoot(const QStringList &program, Done done, int timeoutMs, std::function<void(const QString &)> progress)
{
    launch(this, rootCommand(program), std::move(done), timeoutMs, std::move(progress));
}

void Waydroid::wake(Done done)
{
    QString script = qEnvironmentVariable("MICHADROID_WAKE");
    if (script.isEmpty())
        script = QStringLiteral("busctl --system --timeout=10 call id.waydro.Container /ContainerManager id.waydro.ContainerManager Unfreeze"
                                " || dbus-send --system --print-reply --reply-timeout=10000 --dest=id.waydro.Container"
                                " /ContainerManager id.waydro.ContainerManager.Unfreeze");
    launch(this, {QStringLiteral("/bin/sh"), QStringLiteral("-c"), script}, std::move(done), 25000, {});
}

bool Waydroid::startSession(const QString &logFile, qint64 *pid)
{
    QDir().mkpath(QFileInfo(logFile).path());
    QFile::remove(logFile);
    QProcess p;
    p.setProgram(binary());
    p.setArguments({QStringLiteral("session"), QStringLiteral("start")});
    p.setStandardOutputFile(logFile, QIODevice::Append);
    p.setStandardErrorFile(logFile, QIODevice::Append);
    p.setStandardInputFile(QProcess::nullDevice());
    return p.startDetached(pid);
}

bool Waydroid::processAlive(qint64 pid)
{
    if (pid <= 0)
        return false;
    QFile f(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray stat = f.readAll();
    const qsizetype close = stat.lastIndexOf(')');      // el nombre puede tener espacios y paréntesis
    return close < 0 || stat.mid(close + 2, 1) != "Z";
}

// Archivos chicos de /proc y /sys, sin pasar por QFile (esto corre cada pocos segundos)
static QByteArray readSmall(const QByteArray &path)
{
    QByteArray out;
    const int fd = ::open(path.constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return out;
    char buf[4096];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof buf);
        if (n <= 0)
            break;
        out.append(buf, n);
        if (out.size() > 65536)
            break;
    }
    ::close(fd);
    return out;
}

static QByteArray baseName(const QByteArray &arg)
{
    const qsizetype slash = arg.lastIndexOf('/');
    return slash < 0 ? arg : arg.mid(slash + 1);
}

static qint64 parentOf(const QByteArray &proc, const QByteArray &pid)
{
    const QByteArray stat = readSmall(proc + '/' + pid + "/stat");
    const qsizetype close = stat.lastIndexOf(')');      // el nombre puede tener espacios y paréntesis
    if (close < 0)
        return -1;
    const QList<QByteArray> fields = stat.mid(close + 2).split(' ');
    return fields.size() > 1 ? fields.at(1).toLongLong() : -1;
}

// ¿El contenedor está en pausa? Se mira el cgroup de su primer proceso (hijo de lxc-start):
// cgroup v2 → cgroup.events ("frozen 1"); v1 → freezer.state. -1 si no se puede saber.
static int frozenState(const QByteArray &root, qint64 lxc)
{
    const QByteArray proc = root + "/proc/";
    const QByteArray lp = QByteArray::number(lxc);
    const QList<QByteArray> kids = readSmall(proc + lp + "/task/" + lp + "/children").simplified().split(' ');
    for (const QByteArray &kid : kids) {
        if (kid.isEmpty())
            continue;
        for (const QByteArray &line : readSmall(proc + kid + "/cgroup").split('\n')) {
            const QList<QByteArray> f = line.split(':');
            if (f.size() < 3)
                continue;
            const QByteArray path = f.mid(2).join(':');
            if (f.at(1).split(',').contains("freezer")) {
                const QByteArray st = readSmall(root + "/sys/fs/cgroup/freezer" + path + "/freezer.state").trimmed();
                if (st == "FROZEN")
                    return 1;
                if (st == "THAWED")
                    return 0;
                return -1;                                  // FREEZING o no se pudo leer
            }
            if (f.at(0) == "0" && f.at(1).isEmpty()) {
                for (const QByteArray &l : readSmall(root + "/sys/fs/cgroup" + path + "/cgroup.events").split('\n'))
                    if (l.startsWith("frozen "))
                        return l.mid(7).trimmed() == "1" ? 1 : 0;
            }
        }
        return -1;
    }
    return -1;
}

WaydroidProbe Waydroid::probe(const QString &root, qint64 self)
{
    WaydroidProbe p;
    const QByteArray r = QFile::encodeName(root);
    const QByteArray proc = r + "/proc";
    if (self <= 0)
        self = getpid();
    DIR *dir = opendir(proc.constData());
    if (!dir)
        return p;
    p.ok = true;
    qint64 lxc = 0;
    while (const dirent *e = readdir(dir)) {
        const QByteArray pid(e->d_name);
        if (pid.isEmpty() || pid.at(0) == '0'
            || !std::all_of(pid.cbegin(), pid.cend(), [](char c) { return c >= '0' && c <= '9'; }))
            continue;
        const QByteArray cmd = readSmall(proc + '/' + pid + "/cmdline");
        if (!cmd.contains("waydroid"))
            continue;                                       // casi todos (o un hilo del kernel, o ya terminó)
        const QList<QByteArray> args = cmd.split('\0');
        // El contenedor ("lxc-start … -n waydroid"), o "waydroid …", "python3 /usr/bin/waydroid …",
        // "/usr/bin/python3 -u /usr/bin/waydroid …"
        const bool isLxc = baseName(args.at(0)) == "lxc-start" && args.contains("waydroid");
        bool waydroid = isLxc;
        for (int i = 0; i < qMin<qsizetype>(4, args.size()) && !waydroid; ++i)
            waydroid = baseName(args.at(i)).contains("waydroid");
        if (!waydroid || parentOf(proc, pid) == self)
            continue;
        p.pids << pid.toLongLong();
        // El servicio está siempre, también con Android apagado: "waydroid [-w] container start"
        if (!(args.contains("container") && args.contains("start")))
            p.active = true;
        if (isLxc)
            lxc = pid.toLongLong();
    }
    closedir(dir);
    std::sort(p.pids.begin(), p.pids.end());
    if (lxc > 0)
        p.frozen = frozenState(r, lxc);
    return p;
}

QString Waydroid::sessionLog()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/michadroid/session.log");
}

bool Waydroid::startDetached(const QStringList &args)
{
    return QProcess::startDetached(binary(), args);
}
