// Comprobaciones del sistema para Waydroid: ¿está instalado?, ¿el kernel tiene binder?, ¿sesión Wayland?…
// Todas las rutas se pueden anteponer con MICHADROID_ROOT para probarlas con un sistema falso.
#pragma once
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// Carpeta de Linux compartida con Android (por ejemplo ~/Descargas → Download de Android)
struct SharedFolder {
    QString android;             // Download, Pictures, Music, Movies, Documents
    QString path;                // carpeta de Linux
    bool operator==(const SharedFolder &o) const { return android == o.android && path == o.path; }
};

struct SystemInfo {
    bool installed = false;      // existe el comando waydroid
    QString waydroidPath;
    bool binder = false;         // el kernel puede usar binder (binderfs o módulo)
    QString binderHow;           // "binderfs", "módulo binder_linux" o vacío
    bool wayland = false;
    QString sessionType;         // wayland, x11, tty…
    bool initialized = false;    // ya se descargó Android (waydroid init)
    QString systemType;          // VANILLA, GAPPS, FOSS (si ya está preparado)
    bool nvidia = false;         // driver propietario de NVIDIA cargado (Waydroid no funciona con él)
    QString packageManager;      // pacman, dnf, apt, zypper…
    QString kernel;              // uname -r
    QMap<QString, QString> properties;   // [properties] de waydroid.cfg
    QString cpuVendor;           // AMD, Intel o vacío
    QString armBridge;           // libndk, libhoudini o vacío (apps ARM)
    bool pyclip = false;         // python-pyclip (copiar y pegar con Android)
    bool wlClipboard = false;    // wl-copy / wl-paste
    QList<SharedFolder> shared;  // carpetas compartidas de este usuario (/etc/michadroid/carpetas.conf)
    bool previousData = false;   // quedó una copia de antes de restaurar (data.anterior)

    bool ready() const { return installed && binder && wayland && initialized; }
};

namespace Checks {
QString root();
// ¿/proc/filesystems trae "binder"? (binderfs ya disponible en el kernel)
bool filesystemsHaveBinder(const QString &procFilesystems);
// ¿/proc/modules trae el driver propietario de NVIDIA?
bool modulesHaveNvidia(const QString &procModules);
// Tipo de sistema (VANILLA/GAPPS/FOSS) a partir de waydroid.cfg (línea system_ota)
QString cfgSystemType(const QString &cfgText);
// Propiedades guardadas en la sección [properties] de waydroid.cfg
QMap<QString, QString> cfgProperties(const QString &cfgText);
// Fabricante del procesador según /proc/cpuinfo: "AMD", "Intel" o vacío
QString cpuVendor(const QString &cpuinfo);
// Traducción ARM instalada (propiedad ro.dalvik.vm.native.bridge): "libndk", "libhoudini" o vacío
QString armBridge(const QMap<QString, QString> &properties);
// La recomendada para este procesador: libndk en AMD (y por defecto), libhoudini en Intel
QString recommendedBridge(const QString &cpuVendor);
// Las carpetas compartidas de un usuario en carpetas.conf (USUARIO<TAB>CARPETA<TAB>NOMBRE)
QList<SharedFolder> sharedFolders(const QString &confText, const QString &user);
// Nombres de carpetas de Android que se pueden compartir, en orden
QStringList androidFolders();
// Usuario actual (para carpetas.conf)
QString userName();
// ¿Hay un módulo binder_linux para este kernel? (paquete del kernel o DKMS)
bool binderModuleAvailable(const QString &kernelRelease);
SystemInfo detect();
// Comando para instalar Waydroid con el gestor de paquetes (vacío si hay que seguir la guía oficial)
QStringList installCommand(const QString &packageManager);
}
