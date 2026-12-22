#include "checks.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QProcess>
#include <QStandardPaths>
#include <QSysInfo>
#include <pwd.h>
#include <unistd.h>

namespace Checks {

QString root()
{
    return qEnvironmentVariable("MICHADROID_ROOT");
}

static QString readFile(const QString &path)
{
    QFile f(root() + path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

bool filesystemsHaveBinder(const QString &text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QStringList w = line.simplified().split(QLatin1Char(' '));
        if (w.size() >= 2 && w.at(1) == QLatin1String("binder"))
            return true;
        if (w.size() == 1 && w.at(0) == QLatin1String("binder"))
            return true;
    }
    return false;
}

bool modulesHaveNvidia(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^nvidia\\s"), QRegularExpression::MultilineOption);
    return re.match(text).hasMatch();
}

QString cfgSystemType(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^system_ota\\s*=\\s*\\S*/(VANILLA|GAPPS|FOSS)\\.json"),
                                       QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(text);
    return m.hasMatch() ? m.captured(1).toUpper() : QString();
}

QMap<QString, QString> cfgProperties(const QString &text)
{
    QMap<QString, QString> props;
    bool inProps = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inProps = line == QLatin1String("[properties]");
            continue;
        }
        const qsizetype eq = line.indexOf(QLatin1Char('='));
        if (inProps && eq > 0 && !line.startsWith(QLatin1Char('#')))
            props.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
    return props;
}

QString cpuVendor(const QString &cpuinfo)
{
    static const QRegularExpression re(QStringLiteral("^vendor_id\\s*:\\s*(\\S+)"), QRegularExpression::MultilineOption);
    const QString v = re.match(cpuinfo).captured(1);
    if (v == QLatin1String("AuthenticAMD") || v == QLatin1String("HygonGenuine"))
        return QStringLiteral("AMD");
    if (v == QLatin1String("GenuineIntel"))
        return QStringLiteral("Intel");
    return {};
}

QString armBridge(const QMap<QString, QString> &props)
{
    const QString b = props.value(QStringLiteral("ro.dalvik.vm.native.bridge"));
    if (b.startsWith(QLatin1String("libndk")))
        return QStringLiteral("libndk");
    if (b.startsWith(QLatin1String("libhoudini")))
        return QStringLiteral("libhoudini");
    return {};
}

QString recommendedBridge(const QString &vendor)
{
    return vendor == QLatin1String("Intel") ? QStringLiteral("libhoudini") : QStringLiteral("libndk");
}

QStringList androidFolders()
{
    return {QStringLiteral("Download"), QStringLiteral("Pictures"), QStringLiteral("Music"), QStringLiteral("Movies"),
            QStringLiteral("Documents")};
}

QList<SharedFolder> sharedFolders(const QString &text, const QString &user)
{
    QList<SharedFolder> out;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QStringList f = line.split(QLatin1Char('\t'));
        if (f.size() == 3 && f.at(0) == user && androidFolders().contains(f.at(2)) && f.at(1).startsWith(QLatin1Char('/')))
            out << SharedFolder{f.at(2), f.at(1)};
    }
    return out;
}

QString userName()
{
    if (const passwd *pw = getpwuid(getuid()))
        return QString::fromLocal8Bit(pw->pw_name);
    return qEnvironmentVariable("USER");
}

// ¿Python puede importar pyclip? (Waydroid lo usa para copiar y pegar). MICHADROID_PYTHON: para las pruebas.
static bool pythonHasPyclip()
{
    QString py = qEnvironmentVariable("MICHADROID_PYTHON");
    if (py.isEmpty())
        py = QStandardPaths::findExecutable(QStringLiteral("python3"));
    if (py.isEmpty())
        return false;
    QProcess p;
    p.start(py, {QStringLiteral("-c"), QStringLiteral("import pyclip")});
    return p.waitForFinished(5000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool binderModuleAvailable(const QString &release)
{
    const QString base = root() + QStringLiteral("/lib/modules/") + release;
    if (readFile(QStringLiteral("/lib/modules/%1/modules.builtin").arg(release)).contains(QLatin1String("/binder")))
        return true;
    QDirIterator it(base, {QStringLiteral("binder_linux.ko*")}, QDir::Files, QDirIterator::Subdirectories);
    return it.hasNext();
}

SystemInfo detect()
{
    SystemInfo s;
    const QString fake = qEnvironmentVariable("MICHADROID_WAYDROID");
    s.waydroidPath = !fake.isEmpty() ? fake : QStandardPaths::findExecutable(QStringLiteral("waydroid"));
    s.installed = !s.waydroidPath.isEmpty() && QFile::exists(s.waydroidPath);
    s.kernel = QSysInfo::kernelVersion();
    if (filesystemsHaveBinder(readFile(QStringLiteral("/proc/filesystems")))) {
        s.binder = true;
        s.binderHow = QStringLiteral("binderfs");
    } else if (binderModuleAvailable(s.kernel)) {
        s.binder = true;                  // Waydroid carga el módulo solo al iniciar
        s.binderHow = QStringLiteral("binder_linux");
    }
    s.sessionType = qEnvironmentVariable("XDG_SESSION_TYPE");
    s.wayland = s.sessionType == QLatin1String("wayland") || !qEnvironmentVariable("WAYLAND_DISPLAY").isEmpty();
    const QString cfg = readFile(QStringLiteral("/var/lib/waydroid/waydroid.cfg"));
    s.initialized = !cfg.isEmpty();       // waydroid init escribe este archivo al terminar
    s.systemType = cfgSystemType(cfg);
    s.properties = cfgProperties(cfg);
    s.nvidia = modulesHaveNvidia(readFile(QStringLiteral("/proc/modules")));
    s.cpuVendor = cpuVendor(readFile(QStringLiteral("/proc/cpuinfo")));
    s.armBridge = armBridge(s.properties);
    s.pyclip = pythonHasPyclip();
    s.wlClipboard = !qEnvironmentVariable("MICHADROID_WLCOPY").isEmpty()
        ? QFile::exists(qEnvironmentVariable("MICHADROID_WLCOPY"))
        : !QStandardPaths::findExecutable(QStringLiteral("wl-copy")).isEmpty();
    s.shared = sharedFolders(readFile(QStringLiteral("/etc/michadroid/carpetas.conf")), userName());
    QString data = qEnvironmentVariable("XDG_DATA_HOME");
    if (data.isEmpty())
        data = QDir::homePath() + QStringLiteral("/.local/share");
    s.previousData = QFileInfo::exists(data + QStringLiteral("/waydroid/data.anterior"));
    for (const char *pm : {"pacman", "dnf", "zypper", "apt-get"}) {
        if (!QStandardPaths::findExecutable(QLatin1String(pm)).isEmpty()) {
            s.packageManager = QLatin1String(pm);
            break;
        }
    }
    return s;
}

QStringList installCommand(const QString &pm)
{
    if (pm == QLatin1String("pacman"))
        return {QStringLiteral("pacman"), QStringLiteral("-S"), QStringLiteral("--needed"), QStringLiteral("--noconfirm"),
                QStringLiteral("waydroid")};
    if (pm == QLatin1String("dnf"))
        return {QStringLiteral("dnf"), QStringLiteral("install"), QStringLiteral("-y"), QStringLiteral("waydroid")};
    return {};   // Debian/Ubuntu y otros: repositorio oficial de Waydroid (ver la guía)
}

} // namespace Checks
