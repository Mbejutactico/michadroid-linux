#pragma once
#include "checks.h"
#include "waydroid.h"
#include <QElapsedTimer>
#include <QHash>
#include <QMainWindow>
#include <QSettings>
#include <QSystemTrayIcon>

class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QSpinBox;
class QTabWidget;
class QVBoxLayout;
class Switch;
class QDialog;
class QToolButton;
class QCheckBox;
class TaskDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void showWindow();
    // Para pruebas
    Switch *androidSwitch() const { return m_android; }
    Switch *settingSwitch(const QString &key) const { return m_settingSwitches.value(key); }
    QListWidget *appList() const { return m_apps; }
    QTabWidget *tabs() const { return m_tabs; }
    QString messageText() const;
    QString stateText() const;
    QString lastNotice() const { return m_lastNotice; }
    // Esperando la respuesta de algún "waydroid …": el estado, los ajustes o la lista de apps
    bool busy() const { return m_polling || m_loadingApps || m_loadingProps; }
    void refreshAll();                  // vuelve a revisar el sistema, el estado y las apps
    void pollStatus();                  // pregunta "waydroid status" ya
    // Lo que hace el reloj cada 3 s (10 s con la ventana oculta): pregunta solo si algo cambió en los procesos
    // de Waydroid o en la pausa del contenedor, si Android está cambiando de estado, o cada 30 s por las dudas.
    // Devuelve si preguntó.
    bool pollStatusIfChanged();
    void loadAndroidProps();          // lee los ajustes de Android (waydroid prop get) si está encendido
    void reloadApps();
    void installApk(const QString &path);
    void uninstallApp(const QString &package);
    void launchApp(const QString &package);
    static QString autostartFile();
    void resetEverything();             // Mantenimiento → Borrar… (pide escribir BORRAR)
    QToolButton *logoButton() const { return m_logo; }
    QDialog *showMicha();               // la sorpresa: 7 clics seguidos en el logo
    // Linux y Android (también para pruebas)
    QCheckBox *folderCheck(const QString &android) const { return m_folderChecks.value(android); }
    void setFolderPath(const QString &android, const QString &path);
    TaskDialog *applySharedFolders();   // pide la contraseña y comparte las carpetas marcadas
    TaskDialog *installClipboard();
    TaskDialog *armAction(const QString &action, const QString &bridge);   // instalar|quitar, libndk|libhoudini
    TaskDialog *backupTo(const QString &file);
    TaskDialog *restoreFrom(const QString &file);
    QString linuxStateText() const;     // resumen de la pestaña Linux y Android

protected:
    void closeEvent(QCloseEvent *ev) override;

private:
    QWidget *buildHome();
    QWidget *buildApps();
    QWidget *buildSettings();
    QWidget *buildPlay();
    QWidget *buildMaintenance();
    QWidget *buildLinux();
    void refreshLinux();
    void chooseBackup();
    void chooseRestore();
    void deletePrevious();
    // Apaga la sesión de Android (como tu usuario) y después ejecuta el ayudante como administrador
    TaskDialog *runHelper(const QString &title, const QString &intro, const QStringList &args, int timeoutMs,
                          std::function<void(bool)> after = {}, bool stopSession = false);
    void rebuildChecklist();
    void applyStatus(const WaydroidStatus &st);
    void setAndroid(bool on);
    void showFullUi();
    void installWaydroid();
    void initAndroid();
    void enableContainer();
    void restartContainer();
    void upgradeAndroid();
    void fetchAndroidId();
    void applyProperties();
    void loadAndroidProp(int index, int round);
    void installNextApk();
    void waitForApk(const QMap<QString, qint64> &before, const QElapsedTimer &since);
    void finishApk(const QString &text, bool error);
    void menuChanged();
    void showProperty(const QString &key, const QString &value);
    void saveProperties(QList<QPair<QString, QString>> pending, const QStringList &errors);
    void setAutostart(bool on);
    void setupTray();
    void rebuildTrayMenu();
    void notify(const QString &title, const QString &text);
    void message(const QString &text, bool error = false);
    void quitApp();
    void checkContainerService();

    Waydroid *m_wd;
    QSettings m_settings{QStringLiteral("michadroid"), QStringLiteral("michadroid")};
    SystemInfo m_sys;
    WaydroidStatus m_status;
    QList<AndroidApp> m_appData;
    bool m_containerActive = false, m_containerEnabled = false, m_containerKnown = false;
    bool m_polling = false, m_loadingApps = false;
    QString m_pending;                  // "start" / "stop" mientras Android cambia de estado
    QElapsedTimer m_pendingSince;
    QToolButton *m_logo = nullptr;
    int m_logoClicks = 0;
    QElapsedTimer m_logoTimer;
    qint64 m_sessionPid = 0;            // "waydroid session start" lanzado por MichaDroid
    QElapsedTimer m_clock;
    QStringList m_apkQueue, m_apkResults;   // APK por instalar (el primero, en curso) y cómo salieron los anteriores
    bool m_apkFailed = false;
    QMap<QString, qint64> m_menuSeen;       // accesos de Waydroid en el menú la última vez que se miró
    bool m_reloadApps = false;              // volver a leer las apps apenas termine la lectura en curso
    QString m_lastNotice;                   // último aviso del escritorio (para las pruebas)
    bool m_loadingProps = false;
    int m_propsRound = 0;               // cada lectura de ajustes: una nueva reemplaza a la que estaba en curso
    WaydroidProbe m_probe;              // cómo estaban los procesos al preguntar "waydroid status" la última vez
    QElapsedTimer m_lastStatus;
    int m_statusEvery = 30000;          // MICHADROID_STATUS_EVERY (ms), para las pruebas

    QLabel *m_dot = nullptr, *m_state = nullptr, *m_message = nullptr, *m_info = nullptr, *m_appsNote = nullptr;
    QLabel *m_androidId = nullptr, *m_propsNote = nullptr;
    Switch *m_android = nullptr;
    QPushButton *m_show = nullptr;
    QTabWidget *m_tabs = nullptr;
    QWidget *m_checklistHost = nullptr, *m_readyHost = nullptr, *m_playTab = nullptr;
    QGridLayout *m_checklist = nullptr;
    QListWidget *m_apps = nullptr;
    QLineEdit *m_search = nullptr;
    QSpinBox *m_width = nullptr, *m_height = nullptr;
    QComboBox *m_trayKind = nullptr, *m_language = nullptr;
    QHash<QString, Switch *> m_settingSwitches;
    QHash<QString, QCheckBox *> m_folderChecks;
    QHash<QString, QLabel *> m_folderPaths;
    QLabel *m_foldersNote = nullptr, *m_clipState = nullptr, *m_armState = nullptr;
    QPushButton *m_foldersApply = nullptr, *m_clipInstall = nullptr, *m_armMain = nullptr, *m_armOther = nullptr;
    QWidget *m_previousCard = nullptr, *m_linuxTab = nullptr;
    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_trayMenu = nullptr;
    bool m_quitting = false, m_toldTray = false;
};
