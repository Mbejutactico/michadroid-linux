#include "checks.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>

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
