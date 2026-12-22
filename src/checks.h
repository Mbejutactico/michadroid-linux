// Comprobaciones del sistema para Waydroid: ¿está instalado?, ¿el kernel tiene binder?, ¿sesión Wayland?…
// Todas las rutas se pueden anteponer con MICHADROID_ROOT para probarlas con un sistema falso.
#pragma once
#include <QMap>
#include <QString>
#include <QStringList>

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
// ¿Hay un módulo binder_linux para este kernel? (paquete del kernel o DKMS)
bool binderModuleAvailable(const QString &kernelRelease);
SystemInfo detect();
// Comando para instalar Waydroid con el gestor de paquetes (vacío si hay que seguir la guía oficial)
QStringList installCommand(const QString &packageManager);
}
