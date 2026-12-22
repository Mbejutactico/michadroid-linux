#include "mainwindow.h"
#include "i18n.h"
#include "icons.h"
#include "switch.h"
#include "taskdialog.h"
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFontDatabase>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

static const char *QSS = R"(
QFrame#card { background: palette(base); border: 1px solid palette(mid); border-radius: 10px; }
QLabel#name { font-weight: bold; font-size: 15px; }
QLabel#title { font-weight: bold; }
QLabel#dim { color: palette(placeholder-text); }
QLabel#ok { color: #1f9d5c; font-weight: bold; font-size: 16px; }
QLabel#bad { color: #d64545; font-weight: bold; font-size: 16px; }
QLabel#warn { color: #c98a00; font-weight: bold; font-size: 16px; }
)";

static const char *GUIDE_URL = "https://docs.waydro.id/usage/install-on-desktops";
static const char *ARCH_WIKI = "https://wiki.archlinux.org/title/Waydroid";
static const char *PLAY_URL = "https://www.google.com/android/uncertified";

static QLabel *label(const QString &text, const char *name = nullptr)
{
    auto *l = new QLabel(text);
    l->setWordWrap(true);
    if (name)
        l->setObjectName(QLatin1String(name));
    return l;
}

QString MainWindow::autostartFile()
{
    QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
    if (cfg.isEmpty())
        cfg = QDir::homePath() + QStringLiteral("/.config");
    return cfg + QStringLiteral("/autostart/michadroid.desktop");
}

static QString dataHome()
{
    QString d = qEnvironmentVariable("XDG_DATA_HOME");
    return d.isEmpty() ? QDir::homePath() + QStringLiteral("/.local/share") : d;
}

// Cuándo se escribió cada acceso del menú (waydroid.PAQUETE.desktop). Waydroid lo escribe al terminar de instalar
// o de actualizar una app: "waydroid app install" vuelve antes, y no avisa si Android la rechazó.
static QMap<QString, qint64> menuStamps()
{
    QMap<QString, qint64> stamps;
    const QFileInfoList files = QDir(dataHome() + QStringLiteral("/applications"))
                                    .entryInfoList({QStringLiteral("waydroid.*.desktop")}, QDir::Files);
    for (const QFileInfo &f : files)
        stamps.insert(f.fileName().mid(9).chopped(8), f.lastModified().toMSecsSinceEpoch());
    return stamps;
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), m_wd(new Waydroid(this))
{
    m_clock.start();
    setWindowTitle(QStringLiteral("MichaDroid"));
    setWindowIcon(Icons::app());
    setStyleSheet(QLatin1String(QSS));

    auto *root = new QWidget;
    auto *v = new QVBoxLayout(root);
    v->setContentsMargins(18, 16, 18, 12);
    v->setSpacing(10);

    // Encabezado: estado de Android, interruptor y "Mostrar Android"
    auto *head = new QHBoxLayout;
    m_logo = new QToolButton;
    m_logo->setIcon(Icons::app());
    m_logo->setIconSize(QSize(52, 52));
    m_logo->setAutoRaise(true);
    m_logo->setFocusPolicy(Qt::TabFocus);
    m_logo->setAccessibleName(QStringLiteral("MichaDroid"));
    m_logo->setStyleSheet(QStringLiteral("QToolButton { border: none; padding: 0; }"));
    connect(m_logo, &QToolButton::clicked, this, [this] {
        // 7 clics seguidos (sin pausas de más de 1,5 s) muestran a Micha
        if (!m_logoTimer.isValid() || m_logoTimer.elapsed() > 1500)
            m_logoClicks = 0;
        m_logoTimer.start();
        if (++m_logoClicks >= 7) {
            m_logoClicks = 0;
            showMicha();
        }
    });
    head->addWidget(m_logo);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    titles->addWidget(label(QStringLiteral("MichaDroid"), "name"));
    auto *stateRow = new QHBoxLayout;
    stateRow->setSpacing(6);
    m_dot = new QLabel;
    stateRow->addWidget(m_dot);
    m_state = new QLabel;
    stateRow->addWidget(m_state, 1);
    titles->addLayout(stateRow);
    head->addLayout(titles, 1);
    m_show = new QPushButton(T("Mostrar Android"));
    m_show->setAccessibleName(T("Mostrar Android en una ventana"));
    connect(m_show, &QPushButton::clicked, this, &MainWindow::showFullUi);
    head->addWidget(m_show);
    auto *swBox = new QVBoxLayout;
    swBox->setSpacing(2);
    m_android = new Switch(T("Encender o apagar Android"));
    connect(m_android, &Switch::changed, this, &MainWindow::setAndroid);
    swBox->addWidget(m_android, 0, Qt::AlignHCenter);
    swBox->addWidget(label(QStringLiteral("Android"), "dim"), 0, Qt::AlignHCenter);
    head->addLayout(swBox);
    v->addLayout(head);

    m_tabs = new QTabWidget;
    m_tabs->addTab(buildHome(), T("Inicio"));
    m_tabs->addTab(buildApps(), T("Apps"));
    m_tabs->addTab(buildSettings(), T("Ajustes"));
    m_playTab = buildPlay();
    m_tabs->addTab(m_playTab, QStringLiteral("Google Play"));
    m_linuxTab = buildLinux();
    m_tabs->addTab(m_linuxTab, T("Linux y Android"));
    m_tabs->addTab(buildMaintenance(), T("Mantenimiento"));
    v->addWidget(m_tabs, 1);

    m_message = label(QString(), "dim");
    m_message->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(m_message);

    setCentralWidget(root);
    resize(760, 640);
    setMinimumWidth(620);

    setupTray();
    refreshAll();

    // El menú de aplicaciones: ahí escribe Waydroid cuando cambian las apps de Android
    const QString menuDir = dataHome() + QStringLiteral("/applications");
    QDir().mkpath(menuDir);
    m_menuSeen = menuStamps();
    auto *menuTimer = new QTimer(this);                      // al encender, Waydroid los escribe todos seguidos
    menuTimer->setSingleShot(true);
    menuTimer->setInterval(1200);
    connect(menuTimer, &QTimer::timeout, this, &MainWindow::menuChanged);
    auto *menuWatcher = new QFileSystemWatcher({menuDir}, this);
    connect(menuWatcher, &QFileSystemWatcher::directoryChanged, menuTimer, qOverload<>(&QTimer::start));

    auto *timer = new QTimer(this);
    timer->setObjectName(QStringLiteral("reloj"));
    if (const int every = qEnvironmentVariableIntValue("MICHADROID_STATUS_EVERY"); every > 0)
        m_statusEvery = every;
    connect(timer, &QTimer::timeout, this, [this, timer] {
        pollStatusIfChanged();
        if (m_clock.elapsed() % 10000 < 3500)
            checkContainerService();
        timer->setInterval(isVisible() ? 3000 : 10000);
    });
    timer->start(3000);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        QTimer::singleShot(500, this, [this] {
            if (m_tray)
                m_tray->setIcon(Icons::tray(m_trayKind->currentData().toString()));
        });
    });
#endif
    if (m_settings.value(QStringLiteral("startAndroid"), false).toBool() && m_sys.ready())
        QTimer::singleShot(1500, this, [this] {
            if (!m_status.running)
                setAndroid(true);
        });
}

// ------------------------------------------------------------------ pestañas

QWidget *MainWindow::buildHome()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    m_readyHost = new QFrame;
    m_readyHost->setObjectName(QStringLiteral("card"));
    auto *r = new QVBoxLayout(m_readyHost);
    r->setContentsMargins(14, 10, 14, 10);
    r->addWidget(label(T("Android está listo"), "title"));
    m_info = label(QString());
    m_info->setTextInteractionFlags(Qt::TextSelectableByMouse);
    r->addWidget(m_info);
    auto *quick = new QHBoxLayout;
    auto *apk = new QPushButton(T("Instalar APK…"));
    connect(apk, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Elegir un APK"), QDir::homePath() + QStringLiteral("/Descargas"),
                                                       T("Aplicaciones de Android (*.apk)"));
        if (!f.isEmpty())
            installApk(f);
    });
    quick->addWidget(apk);
    auto *goApps = new QPushButton(T("Ver mis apps"));
    connect(goApps, &QPushButton::clicked, this, [this] { m_tabs->setCurrentIndex(1); });
    quick->addWidget(goApps);
    quick->addStretch(1);
    r->addLayout(quick);
    v->addWidget(m_readyHost);

    v->addWidget(label(T("Requisitos"), "title"));
    m_checklistHost = new QFrame;
    m_checklistHost->setObjectName(QStringLiteral("card"));
    m_checklist = new QGridLayout(m_checklistHost);
    m_checklist->setContentsMargins(14, 10, 14, 10);
    m_checklist->setHorizontalSpacing(12);
    m_checklist->setVerticalSpacing(10);
    m_checklist->setColumnStretch(1, 1);
    v->addWidget(m_checklistHost);
    auto *recheck = new QPushButton(T("Volver a revisar"));
    connect(recheck, &QPushButton::clicked, this, &MainWindow::refreshAll);
    v->addWidget(recheck, 0, Qt::AlignLeft);
    v->addStretch(1);
    auto *scroll = new QScrollArea;
    scroll->setWidget(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    return scroll;
}

QWidget *MainWindow::buildApps()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    auto *top = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText(T("Buscar…"));
    m_search->setAccessibleName(T("Buscar apps"));
    m_search->setClearButtonEnabled(true);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &t) {
        for (int i = 0; i < m_apps->count(); ++i)
            m_apps->item(i)->setHidden(!t.isEmpty() && !m_apps->item(i)->text().contains(t, Qt::CaseInsensitive));
    });
    top->addWidget(m_search, 1);
    auto *apk = new QPushButton(T("Instalar APK…"));
    connect(apk, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, T("Elegir un APK"), QDir::homePath(), T("Aplicaciones de Android (*.apk)"));
        if (!f.isEmpty())
            installApk(f);
    });
    top->addWidget(apk);
    auto *reload = new QPushButton(T("Actualizar"));
    connect(reload, &QPushButton::clicked, this, &MainWindow::reloadApps);
    top->addWidget(reload);
    v->addLayout(top);
    m_appsNote = label(QString(), "dim");
    v->addWidget(m_appsNote);
    m_apps = new QListWidget;
    m_apps->setIconSize(QSize(32, 32));
    m_apps->setAccessibleName(T("Apps de Android instaladas"));
    m_apps->setAlternatingRowColors(true);
    connect(m_apps, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) { launchApp(it->data(Qt::UserRole).toString()); });
    v->addWidget(m_apps, 1);
    auto *bottom = new QHBoxLayout;
    auto *open = new QPushButton(T("Abrir"));
    connect(open, &QPushButton::clicked, this, [this] {
        if (QListWidgetItem *it = m_apps->currentItem())
            launchApp(it->data(Qt::UserRole).toString());
    });
    auto *remove = new QPushButton(T("Desinstalar…"));
    connect(remove, &QPushButton::clicked, this, [this] {
        QListWidgetItem *it = m_apps->currentItem();
        if (!it)
            return;
        if (QMessageBox::question(this, QStringLiteral("MichaDroid"),
                                  T("¿Desinstalar «%1»? Se borran también sus datos.").arg(it->text().section(QLatin1Char('\n'), 0, 0)))
            == QMessageBox::Yes)
            uninstallApp(it->data(Qt::UserRole).toString());
    });
    bottom->addWidget(open);
    bottom->addWidget(remove);
    bottom->addStretch(1);
    bottom->addWidget(label(T("Doble clic para abrir"), "dim"));
    v->addLayout(bottom);
    return page;
}

QWidget *MainWindow::buildSettings()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    auto addSwitch = [&](QVBoxLayout *into, const QString &key, const QString &text, bool on) {
        auto *r = new QHBoxLayout;
        auto *l = label(text);
        auto *sw = new Switch(text);
        l->setBuddy(sw);
        sw->setOn(on);
        r->addWidget(l, 1);
        r->addWidget(sw);
        into->addLayout(r);
        m_settingSwitches.insert(key, sw);
        return sw;
    };

    // Android (propiedades de Waydroid)
    v->addWidget(label(T("Android"), "title"));
    auto *androidCard = new QFrame;
    androidCard->setObjectName(QStringLiteral("card"));
    auto *a = new QVBoxLayout(androidCard);
    a->setContentsMargins(14, 10, 14, 10);
    addSwitch(a, QStringLiteral("multi_windows"), T("Cada app en su propia ventana (en vez de todo Android en una)"), false);
    addSwitch(a, QStringLiteral("suspend"), T("Pausar Android cuando no hay ninguna app abierta (ahorra batería y CPU)"), false);
    auto *res = new QHBoxLayout;
    res->addWidget(label(T("Tamaño de la ventana de Android:")));
    m_width = new QSpinBox;
    m_width->setRange(0, 7680);
    m_width->setSpecialValueText(T("auto"));
    m_width->setAccessibleName(T("Ancho de Android en píxeles (0 = automático)"));
    m_height = new QSpinBox;
    m_height->setRange(0, 4320);
    m_height->setSpecialValueText(T("auto"));
    m_height->setAccessibleName(T("Alto de Android en píxeles (0 = automático)"));
    res->addWidget(m_width);
    res->addWidget(new QLabel(QStringLiteral("×")));
    res->addWidget(m_height);
    res->addStretch(1);
    a->addLayout(res);
    m_propsNote = label(T("Estos ajustes se guardan en Android: hace falta que esté encendido, y se aplican al reiniciarlo."), "dim");
    a->addWidget(m_propsNote);
    auto *apply = new QPushButton(T("Guardar y reiniciar Android"));
    connect(apply, &QPushButton::clicked, this, &MainWindow::applyProperties);
    a->addWidget(apply, 0, Qt::AlignLeft);
    v->addWidget(androidCard);

    // MichaDroid
    v->addWidget(label(QStringLiteral("MichaDroid"), "title"));
    auto *appCard = new QFrame;
    appCard->setObjectName(QStringLiteral("card"));
    auto *o = new QVBoxLayout(appCard);
    o->setContentsMargins(14, 10, 14, 10);
    Switch *startA = addSwitch(o, QStringLiteral("startAndroid"), T("Encender Android al abrir MichaDroid"),
                               m_settings.value(QStringLiteral("startAndroid"), false).toBool());
    connect(startA, &Switch::changed, this, [this](bool on) { m_settings.setValue(QStringLiteral("startAndroid"), on); });
    Switch *autostart = addSwitch(o, QStringLiteral("autostart"), T("Abrir MichaDroid junto al reloj al iniciar sesión"),
                                  QFile::exists(autostartFile()));
    connect(autostart, &Switch::changed, this, &MainWindow::setAutostart);
    Switch *tray = addSwitch(o, QStringLiteral("tray"), T("Al cerrar, seguir junto al reloj si Android está encendido"),
                             m_settings.value(QStringLiteral("tray"), true).toBool());
    connect(tray, &Switch::changed, this, [this](bool on) { m_settings.setValue(QStringLiteral("tray"), on); });
    auto *combos = new QGridLayout;
    auto *iconLbl = new QLabel(T("Ícono junto al reloj:"));
    m_trayKind = new QComboBox;
    m_trayKind->addItem(T("Monocromo (según el panel)"), QStringLiteral("mono"));
    m_trayKind->addItem(T("Monocromo claro (panel oscuro)"), QStringLiteral("mono-light"));
    m_trayKind->addItem(T("Monocromo oscuro (panel claro)"), QStringLiteral("mono-dark"));
    m_trayKind->addItem(T("A color"), QStringLiteral("color"));
    m_trayKind->setCurrentIndex(qMax(0, m_trayKind->findData(m_settings.value(QStringLiteral("trayIcon"), QStringLiteral("mono")))));
    iconLbl->setBuddy(m_trayKind);
    connect(m_trayKind, &QComboBox::currentIndexChanged, this, [this] {
        m_settings.setValue(QStringLiteral("trayIcon"), m_trayKind->currentData());
        if (m_tray)
            m_tray->setIcon(Icons::tray(m_trayKind->currentData().toString()));
    });
    combos->addWidget(iconLbl, 0, 0);
    combos->addWidget(m_trayKind, 0, 1);
    auto *langLbl = new QLabel(T("Idioma:"));
    m_language = new QComboBox;
    m_language->addItem(T("Según el sistema"), QStringLiteral("auto"));
    m_language->addItem(QStringLiteral("Español"), QStringLiteral("es"));
    m_language->addItem(QStringLiteral("English"), QStringLiteral("en"));
    m_language->setCurrentIndex(qMax(0, m_language->findData(I18n::setting())));
    langLbl->setBuddy(m_language);
    connect(m_language, &QComboBox::currentIndexChanged, this, [this] {
        m_settings.setValue(QStringLiteral("language"), m_language->currentData());
        if (QMessageBox::question(this, QStringLiteral("MichaDroid"),
                                  T("El idioma se aplica al volver a abrir MichaDroid. ¿Reiniciarlo ahora?")) == QMessageBox::Yes) {
            QProcess::startDetached(QStringLiteral("/bin/sh"),
                {QStringLiteral("-c"), QStringLiteral("sleep 1; exec \"$0\""), QApplication::applicationFilePath()});
            quitApp();
        }
    });
    combos->addWidget(langLbl, 1, 0);
    combos->addWidget(m_language, 1, 1);
    combos->setColumnStretch(1, 1);
    o->addLayout(combos);
    v->addWidget(appCard);
    v->addStretch(1);
    auto *scroll = new QScrollArea;
    scroll->setWidget(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    return scroll;
}

QWidget *MainWindow::buildPlay()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    v->addWidget(label(T("Para usar Google Play en Waydroid, Google pide registrar el dispositivo una vez:"), "title"));
    v->addWidget(label(T("1. Enciende Android.\n2. Toca «Obtener mi Android ID» (pide la contraseña).\n"
                         "3. Toca «Abrir la página de registro», inicia sesión con tu cuenta de Google, pega el número y confirma.\n"
                         "4. Espera unos minutos y reinicia Android. Si Play Store sigue diciendo que el dispositivo no está "
                         "certificado, borra los datos de «Google Play Services» y «Play Store» desde Ajustes de Android.")));
    auto *row = new QHBoxLayout;
    auto *get = new QPushButton(T("Obtener mi Android ID"));
    connect(get, &QPushButton::clicked, this, &MainWindow::fetchAndroidId);
    row->addWidget(get);
    m_androidId = new QLabel(QStringLiteral("—"));
    m_androidId->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_androidId->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_androidId->setAccessibleName(T("Android ID"));
    row->addWidget(m_androidId, 1);
    auto *copy = new QPushButton(T("Copiar"));
    connect(copy, &QPushButton::clicked, this, [this] {
        if (m_androidId->text() != QLatin1String("—"))
            QGuiApplication::clipboard()->setText(m_androidId->text());
    });
    row->addWidget(copy);
    v->addLayout(row);
    auto *open = new QPushButton(T("Abrir la página de registro"));
    connect(open, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(QLatin1String(PLAY_URL))); });
    v->addWidget(open, 0, Qt::AlignLeft);
    v->addStretch(1);
    return page;
}

QWidget *MainWindow::buildMaintenance()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    auto add = [&](const QString &title, const QString &desc, const QString &button, auto slot) {
        auto *card = new QFrame;
        card->setObjectName(QStringLiteral("card"));
        auto *h = new QHBoxLayout(card);
        h->setContentsMargins(14, 10, 14, 10);
        auto *texts = new QVBoxLayout;
        texts->addWidget(label(title, "title"));
        texts->addWidget(label(desc, "dim"));
        h->addLayout(texts, 1);
        auto *b = new QPushButton(button);
        b->setAccessibleName(title);
        connect(b, &QPushButton::clicked, this, slot);
        h->addWidget(b, 0, Qt::AlignVCenter);
        v->addWidget(card);
    };
    add(T("Actualizar Android"), T("Descarga la última versión de Android para Waydroid (waydroid upgrade)."), T("Actualizar…"),
        &MainWindow::upgradeAndroid);
    add(T("Reiniciar el contenedor"), T("Útil si Android no arranca o se quedó trabado."), T("Reiniciar"),
        &MainWindow::restartContainer);
    add(T("Ver el registro de Waydroid"), T("Lo que Waydroid fue anotando: sirve para encontrar errores."), T("Ver…"), [this] {
        QFile f(Checks::root() + QStringLiteral("/var/lib/waydroid/waydroid.log"));
        QString text = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : T("No se pudo leer %1.").arg(f.fileName());
        const QStringList lines = text.split(QLatin1Char('\n'));
        text = lines.mid(qMax(0, int(lines.size()) - 500)).join(QLatin1Char('\n'));
        QDialog dlg(this);
        dlg.setWindowTitle(T("Registro de Waydroid"));
        dlg.resize(900, 520);
        auto *l = new QVBoxLayout(&dlg);
        auto *edit = new QPlainTextEdit(text);
        edit->setReadOnly(true);
        edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        edit->setLineWrapMode(QPlainTextEdit::NoWrap);
        l->addWidget(edit);
        auto *box = new QDialogButtonBox(QDialogButtonBox::Close);
        box->button(QDialogButtonBox::Close)->setText(T("Cerrar"));
        auto *copy = box->addButton(T("Copiar"), QDialogButtonBox::ActionRole);
        connect(copy, &QPushButton::clicked, &dlg, [edit] { QGuiApplication::clipboard()->setText(edit->toPlainText()); });
        connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        l->addWidget(box);
        edit->moveCursor(QTextCursor::End);
        dlg.exec();
    });
    add(T("Hacer un respaldo de Android"),
        T("Guarda en un archivo tus apps, sus datos y tus cuentas. Android se apaga mientras se guarda."),
        T("Respaldar…"), &MainWindow::chooseBackup);
    add(T("Restaurar un respaldo"), T("Vuelve Android a como estaba en un respaldo. Lo que tienes ahora se guarda aparte por si acaso."),
        T("Restaurar…"), &MainWindow::chooseRestore);
    add(T("Borrar la copia de antes de restaurar"), T("Al restaurar, lo que tenías quedó guardado aparte. Si todo anda bien, puedes borrarlo."),
        T("Borrar copia…"), &MainWindow::deletePrevious);
    m_previousCard = v->itemAt(v->count() - 1)->widget();
    add(T("Borrar Android y empezar de cero"), T("Borra Android, sus apps y sus datos. Waydroid queda instalado y puedes volver a descargar Android."),
        T("Borrar…"), &MainWindow::resetEverything);
    v->addStretch(1);
    return page;
}

// ------------------------------------------------------------------ Linux y Android

static QString folderTitle(const QString &android)
{
    if (android == QLatin1String("Download")) return T("Descargas");
    if (android == QLatin1String("Pictures")) return T("Imágenes");
    if (android == QLatin1String("Music")) return T("Música");
    if (android == QLatin1String("Movies")) return T("Videos");
    return T("Documentos");
}

static QString defaultFolder(const QString &android)
{
    const QStandardPaths::StandardLocation loc =
        android == QLatin1String("Download") ? QStandardPaths::DownloadLocation
        : android == QLatin1String("Pictures") ? QStandardPaths::PicturesLocation
        : android == QLatin1String("Music") ? QStandardPaths::MusicLocation
        : android == QLatin1String("Movies") ? QStandardPaths::MoviesLocation : QStandardPaths::DocumentsLocation;
    return QStandardPaths::writableLocation(loc);
}

QWidget *MainWindow::buildLinux()
{
    auto *page = new QWidget;
    auto *v = new QVBoxLayout(page);
    auto card = [&](const QString &title) {
        auto *c = new QFrame;
        c->setObjectName(QStringLiteral("card"));
        auto *cv = new QVBoxLayout(c);
        cv->setContentsMargins(14, 10, 14, 10);
        cv->addWidget(label(title, "title"));
        v->addWidget(c);
        return cv;
    };

    // Carpetas compartidas
    QVBoxLayout *f = card(T("Carpetas compartidas"));
    f->addWidget(label(T("Lo que guardas en estas carpetas de Linux aparece en Android, y al revés. "
                         "Por ejemplo, lo que descargas en Android queda en tu carpeta Descargas."), "dim"));
    auto *grid = new QGridLayout;
    int row = 0;
    for (const QString &android : Checks::androidFolders()) {
        auto *chk = new QCheckBox(folderTitle(android));
        chk->setAccessibleName(T("Compartir %1 con Android").arg(folderTitle(android)));
        m_folderChecks.insert(android, chk);
        auto *path = label(QString(), "dim");
        path->setTextInteractionFlags(Qt::TextSelectableByMouse);
        m_folderPaths.insert(android, path);
        auto *change = new QPushButton(T("Cambiar…"));
        change->setAccessibleName(T("Elegir otra carpeta para %1").arg(folderTitle(android)));
        connect(change, &QPushButton::clicked, this, [this, android] {
            const QString d = QFileDialog::getExistingDirectory(this, T("Elegir la carpeta de Linux"),
                                                                m_folderPaths.value(android)->text());
            if (!d.isEmpty()) {
                setFolderPath(android, d);
                m_folderChecks.value(android)->setChecked(true);
            }
        });
        grid->addWidget(chk, row, 0);
        grid->addWidget(path, row, 1);
        grid->addWidget(change, row, 2);
        ++row;
    }
    grid->setColumnStretch(1, 1);
    f->addLayout(grid);
    auto *fr = new QHBoxLayout;
    m_foldersNote = label(QString(), "dim");
    fr->addWidget(m_foldersNote, 1);
    m_foldersApply = new QPushButton(T("Aplicar…"));
    m_foldersApply->setAccessibleName(T("Aplicar las carpetas compartidas"));
    connect(m_foldersApply, &QPushButton::clicked, this, [this] { applySharedFolders(); });
    fr->addWidget(m_foldersApply);
    f->addLayout(fr);

    // Copiar y pegar
    QVBoxLayout *c = card(T("Copiar y pegar"));
    auto *cr = new QHBoxLayout;
    m_clipState = label(QString());
    cr->addWidget(m_clipState, 1);
    m_clipInstall = new QPushButton(T("Instalar…"));
    m_clipInstall->setAccessibleName(T("Instalar lo necesario para copiar y pegar"));
    connect(m_clipInstall, &QPushButton::clicked, this, [this] { installClipboard(); });
    cr->addWidget(m_clipInstall);
    c->addLayout(cr);

    // Apps ARM
    QVBoxLayout *a = card(T("Apps y juegos para ARM"));
    a->addWidget(label(T("Muchos juegos de Android solo existen para procesadores ARM (los de los celulares). "
                         "Con la traducción ARM también funcionan en tu PC."), "dim"));
    m_armState = label(QString());
    a->addWidget(m_armState);
    auto *ar = new QHBoxLayout;
    m_armMain = new QPushButton;
    connect(m_armMain, &QPushButton::clicked, this, [this] {
        if (!m_sys.armBridge.isEmpty())
            armAction(QStringLiteral("quitar"), m_sys.armBridge);
        else
            armAction(QStringLiteral("instalar"), Checks::recommendedBridge(m_sys.cpuVendor));
    });
    m_armOther = new QPushButton;
    connect(m_armOther, &QPushButton::clicked, this, [this] {
        const QString rec = Checks::recommendedBridge(m_sys.cpuVendor);
        armAction(QStringLiteral("instalar"), rec == QLatin1String("libndk") ? QStringLiteral("libhoudini") : QStringLiteral("libndk"));
    });
    ar->addWidget(m_armMain);
    ar->addWidget(m_armOther);
    ar->addStretch(1);
    a->addLayout(ar);
    a->addWidget(label(T("Usa waydroid_script (una versión fija y verificada) y descarga unos 100 MB. Android se reinicia."), "dim"));
    v->addStretch(1);
    return page;
}

void MainWindow::setFolderPath(const QString &android, const QString &path)
{
    if (QLabel *l = m_folderPaths.value(android)) {
        l->setText(path);
        m_settings.setValue(QStringLiteral("carpetas/") + android, path);
    }
}

void MainWindow::refreshLinux()
{
    if (!m_linuxTab)
        return;
    const bool ready = m_sys.initialized;
    for (const QString &android : Checks::androidFolders()) {
        QString path = m_settings.value(QStringLiteral("carpetas/") + android, defaultFolder(android)).toString();
        bool shared = false;
        for (const SharedFolder &sf : std::as_const(m_sys.shared)) {
            if (sf.android == android) {
                path = sf.path;
                shared = true;
            }
        }
        m_folderPaths.value(android)->setText(path);
        m_folderChecks.value(android)->setChecked(shared);
        m_folderChecks.value(android)->setEnabled(ready);
    }
    m_foldersApply->setEnabled(ready);
    m_foldersNote->setText(!ready ? T("Primero descarga Android (pestaña «Inicio»).")
                           : m_sys.shared.isEmpty() ? T("Ninguna compartida todavía. Pide la contraseña una vez y queda así al reiniciar.")
                           : T("Compartidas: %1. Siguen así al reiniciar la PC.").arg([this] {
                                 QStringList n;
                                 for (const SharedFolder &sf : std::as_const(m_sys.shared))
                                     n << folderTitle(sf.android);
                                 return n.join(QStringLiteral(", "));
                             }()));

    const bool clipOk = m_sys.pyclip && m_sys.wlClipboard;
    m_clipState->setText(clipOk ? T("✔ Funciona: lo que copias en Linux se puede pegar en Android, y al revés.")
                                : T("Falta instalar python-pyclip y wl-clipboard para copiar y pegar entre Linux y Android."));
    m_clipInstall->setVisible(!clipOk);

    const QString rec = Checks::recommendedBridge(m_sys.cpuVendor);
    const QString other = rec == QLatin1String("libndk") ? QStringLiteral("libhoudini") : QStringLiteral("libndk");
    const QString cpu = m_sys.cpuVendor.isEmpty() ? QString() : T(" (recomendado para tu procesador %1)").arg(m_sys.cpuVendor);
    if (!ready) {
        m_armState->setText(T("Primero descarga Android (pestaña «Inicio»)."));
    } else if (!m_sys.armBridge.isEmpty()) {
        m_armState->setText(T("✔ Instalada: %1. Las apps y juegos para ARM ya funcionan.").arg(m_sys.armBridge));
    } else {
        m_armState->setText(T("No instalada: las apps y juegos que solo existen para ARM no abren o se cierran solos."));
    }
    if (!m_sys.armBridge.isEmpty()) {
        m_armMain->setText(T("Quitar %1…").arg(m_sys.armBridge));
        m_armMain->setAccessibleName(T("Quitar la traducción ARM %1").arg(m_sys.armBridge));
        m_armOther->hide();
    } else {
        m_armMain->setText(T("Instalar %1%2…").arg(rec, cpu));
        m_armMain->setAccessibleName(T("Instalar la traducción ARM %1").arg(rec));
        m_armOther->setText(T("Instalar %1…").arg(other));
        m_armOther->setAccessibleName(T("Instalar la traducción ARM %1").arg(other));
        m_armOther->show();
    }
    m_armMain->setEnabled(ready);
    m_armOther->setEnabled(ready);
    if (m_previousCard)
        m_previousCard->setVisible(m_sys.previousData);
}

QString MainWindow::linuxStateText() const
{
    return m_foldersNote->text() + QLatin1Char('\n') + m_clipState->text() + QLatin1Char('\n') + m_armState->text();
}

TaskDialog *MainWindow::runHelper(const QString &title, const QString &intro, const QStringList &args, int timeoutMs,
                                  std::function<void(bool)> after, bool stopSession)
{
    const QStringList cmd = Waydroid::helperCommand(args);
    if (cmd.value(4).isEmpty()) {
        message(T("No se pudo preparar el ayudante de administrador."), true);
        return nullptr;
    }
    auto *dlg = new TaskDialog(title, intro, this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    auto start = [this, dlg, cmd, timeoutMs, after] {
        dlg->startAsRoot(m_wd, cmd, timeoutMs, [this, after](bool ok, const QString &) {
            refreshAll();
            if (after)
                after(ok);
        });
    };
    if (stopSession && m_status.running) {
        // La sesión de Android es de tu usuario: se apaga como tú, antes de la parte de administrador
        m_pending.clear();
        m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, [start](int, const QString &) { start(); }, 60000);
    } else {
        start();
    }
    return dlg;
}

TaskDialog *MainWindow::applySharedFolders()
{
    QStringList args{QStringLiteral("carpetas")};
    for (const QString &android : Checks::androidFolders()) {
        if (m_folderChecks.value(android)->isChecked())
            args << android + QLatin1Char('=') + m_folderPaths.value(android)->text();
    }
    return runHelper(T("Carpetas compartidas"), T("Se conectan las carpetas elegidas con Android y quedan así al reiniciar la PC."),
                     args, 5 * 60 * 1000, [this](bool ok) {
        if (ok)
            message(m_sys.shared.isEmpty() ? T("Listo: ya no hay carpetas compartidas.")
                                           : T("Listo: las carpetas quedaron compartidas con Android."));
    });
}

TaskDialog *MainWindow::installClipboard()
{
    return runHelper(T("Copiar y pegar"), T("Se instalan python-pyclip y wl-clipboard, que Waydroid usa para compartir el portapapeles."),
                     {QStringLiteral("portapapeles")}, 20 * 60 * 1000, [this](bool ok) {
        if (ok)
            message(T("Listo. Apaga y vuelve a encender Android para copiar y pegar entre los dos."));
    });
}

TaskDialog *MainWindow::armAction(const QString &action, const QString &bridge)
{
    QString version = m_settings.value(QStringLiteral("androidRelease")).toString();
    if (version != QLatin1String("11") && version != QLatin1String("13")) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"),
                                 version.isEmpty() ? T("Enciende Android una vez para que MichaDroid sepa qué versión tiene, y prueba de nuevo.")
                                                   : T("La traducción ARM sirve para Android 11 y 13, y tu Android es %1.").arg(version));
        return nullptr;
    }
    const bool install = action == QLatin1String("instalar");
    if (install && !m_sys.armBridge.isEmpty() && m_sys.armBridge != bridge) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Primero quita %1: no se pueden tener las dos.").arg(m_sys.armBridge));
        return nullptr;
    }
    if (QMessageBox::question(this, QStringLiteral("MichaDroid"),
                              install ? T("¿Instalar %1? Se descarga de internet (unos 100 MB) y Android se reinicia.").arg(bridge)
                                      : T("¿Quitar %1? Las apps y juegos para ARM dejan de funcionar.").arg(bridge)) != QMessageBox::Yes)
        return nullptr;
    return runHelper(install ? T("Instalar la traducción ARM") : T("Quitar la traducción ARM"),
                     install ? T("Se descarga e instala %1 con waydroid_script. Puede tardar unos minutos.").arg(bridge)
                             : T("Se quita %1 de Android.").arg(bridge),
                     {QStringLiteral("arm"), action, bridge, version}, 60 * 60 * 1000, [this, install](bool ok) {
        if (ok)
            message(install ? T("Listo: enciende Android y prueba tus apps para ARM.") : T("Listo: se quitó la traducción ARM."));
    }, true);
}

TaskDialog *MainWindow::backupTo(const QString &file)
{
    return runHelper(T("Respaldo de Android"), T("Android se apaga y se guardan sus apps y datos en %1.").arg(file),
                     {QStringLiteral("respaldar"), file}, 6 * 60 * 60 * 1000, [this, file](bool ok) {
        if (ok)
            message(T("Respaldo listo: %1").arg(file));
    }, true);
}

TaskDialog *MainWindow::restoreFrom(const QString &file)
{
    return runHelper(T("Restaurar un respaldo"), T("Android se apaga y vuelve a como estaba en %1.").arg(file),
                     {QStringLiteral("restaurar"), file}, 6 * 60 * 60 * 1000, [this](bool ok) {
        if (ok)
            message(T("Listo: Android volvió a como estaba en el respaldo. Lo anterior quedó guardado aparte (Mantenimiento)."));
    }, true);
}

void MainWindow::chooseBackup()
{
    if (!m_sys.initialized) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Todavía no hay Android para respaldar."));
        return;
    }
    const bool zstd = !QStandardPaths::findExecutable(QStringLiteral("zstd")).isEmpty();
    const QString ext = zstd ? QStringLiteral(".tar.zst") : QStringLiteral(".tar.gz");
    const QString suggested = QDir::homePath() + QStringLiteral("/android-respaldo-") +
                              QDate::currentDate().toString(Qt::ISODate) + ext;
    QString f = QFileDialog::getSaveFileName(this, T("Guardar el respaldo"), suggested,
                                             T("Respaldo de MichaDroid (*.tar.zst *.tar.gz)"));
    if (f.isEmpty())
        return;
    if (!f.endsWith(QLatin1String(".tar.zst")) && !f.endsWith(QLatin1String(".tar.gz")))
        f += ext;
    if (!f.startsWith(QDir::homePath() + QLatin1Char('/'))) {
        QMessageBox::warning(this, QStringLiteral("MichaDroid"), T("Guarda el respaldo dentro de tu carpeta personal (o en un disco montado dentro de ella)."));
        return;
    }
    backupTo(f);
}

void MainWindow::chooseRestore()
{
    const QString f = QFileDialog::getOpenFileName(this, T("Elegir un respaldo"), QDir::homePath(),
                                                   T("Respaldo de MichaDroid (*.tar.zst *.tar.gz)"));
    if (f.isEmpty())
        return;
    if (QMessageBox::warning(this, QStringLiteral("MichaDroid"),
                             T("Las apps y datos que tiene Android ahora se reemplazan por los del respaldo.\n\n"
                               "Lo que tienes ahora no se pierde: queda guardado aparte y lo puedes borrar después desde Mantenimiento.\n\n¿Restaurar?"),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    restoreFrom(f);
}

void MainWindow::deletePrevious()
{
    if (QMessageBox::question(this, QStringLiteral("MichaDroid"),
                              T("¿Borrar la copia de Android de antes de restaurar? No se puede deshacer.")) != QMessageBox::Yes)
        return;
    runHelper(T("Borrar la copia anterior"), T("Se borra la copia de Android de antes de restaurar."),
              {QStringLiteral("borrar-anterior")}, 10 * 60 * 1000);
}

// ------------------------------------------------------------------ estado

QString MainWindow::stateText() const { return m_state->text(); }
QString MainWindow::messageText() const { return m_message->text(); }

void MainWindow::refreshAll()
{
    m_sys = Checks::detect();
    rebuildChecklist();
    checkContainerService();
    pollStatus();
    m_playTab->setEnabled(m_sys.systemType != QLatin1String("VANILLA") && m_sys.systemType != QLatin1String("FOSS"));
    m_tabs->setTabToolTip(m_tabs->indexOf(m_playTab), m_playTab->isEnabled() ? QString() : T("Tu Android no trae Google Play (se descargó sin Google)."));
    if (m_status.running) {
        loadAndroidProps();                              // encendido: valen los de Android
    } else {
        for (const char *key : {"persist.waydroid.multi_windows", "persist.waydroid.suspend", "persist.waydroid.width", "persist.waydroid.height"})
            showProperty(QLatin1String(key), m_sys.properties.value(QLatin1String(key)));
    }
    applyStatus(m_status);
    reloadApps();
    refreshLinux();
}

QDialog *MainWindow::showMicha()
{
    if (auto *open = findChild<QDialog *>(QStringLiteral("micha"))) {
        open->raise();
        open->activateWindow();
        return open;
    }
    auto *dlg = new QDialog(this);
    dlg->setObjectName(QStringLiteral("micha"));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowTitle(QStringLiteral("Micha"));
    auto *v = new QVBoxLayout(dlg);
    auto *photo = new QLabel;
    photo->setObjectName(QStringLiteral("michaPhoto"));
    const QPixmap pm(QStringLiteral(":/micha.jpg"));
    photo->setPixmap(pm.scaledToWidth(480, Qt::SmoothTransformation));
    photo->setAlignment(Qt::AlignCenter);
    photo->setAccessibleName(T("Foto de Micha, una gata blanca y negra de pelo largo, mirando a la cámara con cara de sorpresa"));
    v->addWidget(photo);
    auto *msg = new QLabel(T("¡Miau! Soy Micha, la jefa de este proyecto."));
    msg->setObjectName(QStringLiteral("michaText"));
    msg->setAlignment(Qt::AlignCenter);
    QFont f = msg->font();
    f.setPointSizeF(f.pointSizeF() * 1.3);
    msg->setFont(f);
    v->addWidget(msg);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Close);
    box->button(QDialogButtonBox::Close)->setText(T("Cerrar"));
    connect(box, &QDialogButtonBox::rejected, dlg, &QDialog::reject);
    v->addWidget(box);
    dlg->show();
    return dlg;
}

MainWindow::~MainWindow()
{
    // Que ninguna respuesta pendiente llegue a una ventana a medio destruir
    const auto procs = findChildren<QProcess *>(Qt::FindDirectChildrenOnly);
    for (QProcess *p : procs) {
        p->disconnect();
        p->kill();
        p->waitForFinished(1000);
    }
    delete m_wd;
    m_wd = nullptr;
}

void MainWindow::checkContainerService()
{
    if (!m_sys.installed)
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        const QStringList out = QString::fromLocal8Bit(p->readAllStandardOutput()).split(QLatin1Char('\n'));
        p->deleteLater();
        const bool active = out.value(0).trimmed() == QLatin1String("active");
        const bool enabled = out.value(1).trimmed().startsWith(QLatin1String("enabled"));
        const bool changed = !m_containerKnown || active != m_containerActive || enabled != m_containerEnabled;
        m_containerKnown = true;
        m_containerActive = active;
        m_containerEnabled = enabled;
        if (changed) {
            rebuildChecklist();
            applyStatus(m_status);
        }
    });
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    // MICHADROID_CONTAINER (pruebas): "active enabled", "inactive disabled"…
    const QString fake = qEnvironmentVariable("MICHADROID_CONTAINER");
    const QString script = fake.isEmpty()
        ? QStringLiteral("systemctl is-active waydroid-container.service; systemctl is-enabled waydroid-container.service")
        : QStringLiteral("printf '%s\\n%s\\n' %1 %2").arg(fake.section(QLatin1Char(' '), 0, 0), fake.section(QLatin1Char(' '), 1, 1));
    p->start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), script});
}

void MainWindow::rebuildChecklist()
{
    while (QLayoutItem *it = m_checklist->takeAt(0)) {
        if (it->widget())
            it->widget()->deleteLater();
        delete it;
    }
    int row = 0;
    auto add = [&](int state, const QString &title, const QString &detail, const QString &button = QString(),
                   std::function<void()> action = {}) -> QPushButton * {
        // state: 1 = bien, 0 = falta, 2 = aviso
        auto *mark = label(state == 1 ? QStringLiteral("✓") : state == 0 ? QStringLiteral("✗") : QStringLiteral("!"),
                           state == 1 ? "ok" : state == 0 ? "bad" : "warn");
        mark->setAccessibleName(state == 1 ? T("Listo") : state == 0 ? T("Falta") : T("Aviso"));
        m_checklist->addWidget(mark, row, 0, Qt::AlignTop);
        auto *texts = new QWidget;
        auto *tv = new QVBoxLayout(texts);
        tv->setContentsMargins(0, 0, 0, 0);
        tv->setSpacing(1);
        tv->addWidget(label(title, "title"));
        if (!detail.isEmpty())
            tv->addWidget(label(detail, "dim"));
        m_checklist->addWidget(texts, row, 1);
        if (!button.isEmpty()) {
            auto *b = new QPushButton(button);
            b->setAccessibleName(button + QStringLiteral(": ") + title);
            connect(b, &QPushButton::clicked, this, [action] { if (action) action(); });
            m_checklist->addWidget(b, row, 2, Qt::AlignTop);
            ++row;
            return b;
        }
        ++row;
        return nullptr;
    };
    const SystemInfo &s = m_sys;
    if (s.installed)
        add(1, T("Waydroid instalado"), s.waydroidPath);
    else if (!Checks::installCommand(s.packageManager).isEmpty())
        add(0, T("Waydroid no está instalado"), T("Se instala desde los repositorios oficiales de tu distro (%1).").arg(s.packageManager),
            T("Instalar"), [this] { installWaydroid(); });
    else
        add(0, T("Waydroid no está instalado"), T("En tu distro se instala desde el repositorio oficial de Waydroid. Sigue la guía."),
            T("Ver la guía"), [] { QDesktopServices::openUrl(QUrl(QLatin1String(GUIDE_URL))); });

    if (s.binder)
        add(1, T("El kernel es compatible"), s.binderHow == QLatin1String("binderfs")
            ? T("Tu kernel (%1) trae binder, que Android necesita.").arg(s.kernel)
            : T("Tu kernel (%1) tiene el módulo binder_linux; Waydroid lo carga al iniciar.").arg(s.kernel));
    else
        add(0, T("El kernel no tiene binder"),
            T("Android necesita «binder», y tu kernel (%1) no lo trae. En Arch/CachyOS: instala linux-zen (o binder_linux-dkms) y reinicia eligiendo ese kernel.").arg(s.kernel),
            T("Ver cómo"), [] { QDesktopServices::openUrl(QUrl(QLatin1String(ARCH_WIKI))); });

    if (s.wayland)
        add(1, T("Sesión Wayland"), T("Waydroid necesita Wayland, y la estás usando."));
    else
        add(0, T("No estás en una sesión Wayland"),
            T("Waydroid necesita Wayland. Cierra sesión y, en la pantalla de inicio, elige «Plasma (Wayland)» (o la sesión Wayland de tu escritorio)."));

    if (s.nvidia)
        add(2, T("Driver propietario de NVIDIA"),
            T("Waydroid no funciona bien con él. Si tienes otra GPU (integrada), úsala; si no, Android puede ir lento."));

    if (s.installed) {
        if (!m_containerKnown)
            add(2, T("Servicio de Waydroid"), T("Revisando…"));
        else if (m_containerActive && m_containerEnabled)
            add(1, T("Servicio de Waydroid activo"), T("Se inicia solo al encender la PC."));
        else if (m_containerActive)
            add(2, T("Servicio de Waydroid activo"), T("Pero no se iniciará solo al encender la PC."), T("Activar siempre"),
                [this] { enableContainer(); });
        else
            add(0, T("Servicio de Waydroid detenido"), T("Hace falta para encender Android."), T("Activar"),
                [this] { enableContainer(); });
    }

    if (s.initialized) {
        const QString kind = s.systemType == QLatin1String("GAPPS") ? T("con Google Play")
                           : s.systemType.isEmpty() ? QString() : T("sin Google");
        add(1, T("Android descargado"), kind.isEmpty() ? QString() : T("Versión %1.").arg(kind), T("Descargar de nuevo…"),
            [this] { initAndroid(); });
    } else {
        QPushButton *b = add(0, T("Falta descargar Android"), T("Se descarga una sola vez (unos 800 MB)."), T("Descargar…"),
                             [this] { initAndroid(); });
        if (!s.installed) {          // sin Waydroid no hay con qué descargarlo
            b->setEnabled(false);
            b->setToolTip(T("Primero instala Waydroid (pestaña «Inicio»)."));
        }
    }
}

static QColor colorFor(int kind, bool dark)
{
    switch (kind) {
    case 0: return dark ? QColor(0x2f, 0xd2, 0x7a) : QColor(0x1f, 0x9d, 0x5c);   // activo
    case 1: return QColor(0xf0, 0xb4, 0x29);                                       // cambiando
    case 2: return dark ? QColor(0xff, 0x6b, 0x6b) : QColor(0xd6, 0x45, 0x45);   // falta algo
    default: return QColor(0x8b, 0x93, 0xa0);                                       // apagado
    }
}

void MainWindow::applyStatus(const WaydroidStatus &st)
{
    m_status = st;
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    if (!m_pending.isEmpty()) {
        const bool reached = (m_pending == QLatin1String("start")) == st.running;
        // Si "session start" terminó sin que Android encienda, falló: se muestra su error ya
        if (!reached && m_pending == QLatin1String("start") && m_sessionPid > 0
            && !Waydroid::processAlive(m_sessionPid) && m_pendingSince.elapsed() > 1500) {
            QFile f(Waydroid::sessionLog());
            QString log;
            if (f.open(QIODevice::ReadOnly))
                log = QString::fromLocal8Bit(f.readAll());
            QString why = WaydroidParse::errorIn(log);
            if (why.isEmpty())
                why = log.trimmed().section(QLatin1Char('\n'), -1).trimmed();
            m_pending.clear();
            m_sessionPid = 0;
            message(why.isEmpty() ? T("Android no pudo encender. Mira el registro en Mantenimiento.")
                                  : T("Android no pudo encender: %1").arg(why), true);
        } else if (reached || m_pendingSince.elapsed() > 120000) {
            if (!reached)
                message(m_pending == QLatin1String("start") ? T("Android no terminó de encender. Mira el registro en Mantenimiento.")
                                                            : T("Android no terminó de apagarse."), true);
            else if (st.running) {
                reloadApps();
                loadAndroidProps();
            }
            m_pending.clear();
        }
    }
    QString text;
    int kind = 3;
    const bool ready = m_sys.ready() && (!m_containerKnown || m_containerActive);
    if (!m_sys.installed) {
        text = T("Waydroid no está instalado");
        kind = 2;
    } else if (!m_sys.ready()) {
        text = T("Falta preparar Waydroid (mira «Inicio»)");
        kind = 2;
    } else if (m_containerKnown && !m_containerActive) {
        text = T("El servicio de Waydroid está detenido");
        kind = 2;
    } else if (m_pending == QLatin1String("start")) {
        text = T("Encendiendo Android…");
        kind = 1;
    } else if (m_pending == QLatin1String("stop")) {
        text = T("Apagando Android…");
        kind = 1;
    } else if (st.running) {
        text = st.container == QLatin1String("FROZEN") ? T("Android en pausa (se reanuda al abrir una app)") : T("Android encendido");
        kind = st.container == QLatin1String("FROZEN") ? 3 : 0;
    } else {
        text = T("Android apagado");
    }
    m_dot->setPixmap(Icons::dot(colorFor(kind, dark), 12));
    m_state->setText(text);
    m_state->setAccessibleName(T("Estado: %1").arg(text));
    m_android->setEnabled(ready);
    m_android->setOn(m_pending.isEmpty() ? st.running : m_pending == QLatin1String("start"));
    m_android->setBusy(!m_pending.isEmpty());
    m_show->setEnabled(ready);
    m_readyHost->setVisible(m_sys.ready());
    QStringList info;
    if (!m_sys.systemType.isEmpty())
        info << (m_sys.systemType == QLatin1String("GAPPS") ? T("Android con Google Play") : T("Android sin Google"));
    info << (st.running ? T("encendido") : T("apagado"));
    if (!st.ip.isEmpty())
        info << T("IP %1").arg(st.ip);
    m_info->setText(info.join(QStringLiteral(" · ")));
    if (m_tray) {
        m_tray->setToolTip(QStringLiteral("MichaDroid — ") + text);
    }
}

bool MainWindow::pollStatusIfChanged()
{
    if (!m_sys.installed || m_polling)
        return false;
    const WaydroidProbe now = Waydroid::probe(Checks::root());
    // Solo se deja de preguntar con un estado firme: se sabe, nadie lo está cambiando desde aquí y lo que se
    // ve en los procesos coincide con lo que dijo Waydroid. Si no coincide (o no se puede leer), se pregunta
    // en cada vuelta, como antes.
    bool steady = m_status.known && m_pending.isEmpty() && now.ok;
    if (steady && m_status.running) {
        // Encendido: en pausa o no, igual que en los cgroups; y ya con IP (tarda unos segundos en aparecer)
        const bool frozen = m_status.container == QLatin1String("FROZEN");
        steady = now.frozen >= 0 && (now.frozen == 1) == frozen
            && (frozen || (m_status.container == QLatin1String("RUNNING") && !m_status.ip.isEmpty()));
    } else if (steady) {
        // Apagado: sin sesión ni contenedor vivos. "waydroid status" también contesta STOPPED cuando no logra
        // hablar con su servicio (ocupado encendiendo Android, por ejemplo): eso no es estar apagado.
        steady = !now.active;
    }
    if (steady && now == m_probe && m_lastStatus.isValid() && m_lastStatus.elapsed() < m_statusEvery)
        return false;
    pollStatus();
    return true;
}

void MainWindow::pollStatus()
{
    if (!m_sys.installed || m_polling)
        return;
    m_polling = true;
    // Antes de preguntar: si algo cambia mientras tanto, la próxima vuelta lo nota
    m_probe = Waydroid::probe(Checks::root());
    m_lastStatus.start();
    m_wd->run({QStringLiteral("status")}, [this](int, const QString &out) {
        m_polling = false;
        const WaydroidStatus st = WaydroidParse::status(out);
        const bool wasRunning = m_status.running;
        const bool wasKnown = m_status.known;
        const bool hadPending = !m_pending.isEmpty();
        applyStatus(st);
        if (wasRunning && !st.running && !hadPending)
            notify(T("Android se apagó"), QString());
        // Android cambió de estado por fuera (otra terminal, al abrir MichaDroid…): la lista de
        // apps se lee de otro lado según esté encendido o no
        if (st.known && (!wasKnown || wasRunning != st.running) && !hadPending)
            reloadApps();
        if (st.running && (!wasKnown || !wasRunning))
            loadAndroidProps();
    }, 20000);
}

// ------------------------------------------------------------------ acciones de Android

void MainWindow::setAndroid(bool on)
{
    m_pending = on ? QStringLiteral("start") : QStringLiteral("stop");
    m_pendingSince.start();
    message(QString());
    if (on) {
        m_sessionPid = 0;
        if (!m_wd->startSession(Waydroid::sessionLog(), &m_sessionPid))
            message(T("No se pudo ejecutar waydroid."), true);
    } else {
        m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, [this](int, const QString &) { pollStatus(); });
    }
    applyStatus(m_status);
}

void MainWindow::showFullUi()
{
    if (!m_status.running && m_pending.isEmpty())
        setAndroid(true);         // "show-full-ui" también enciende Android si hace falta
    m_wd->startDetached({QStringLiteral("show-full-ui")});
}

void MainWindow::reloadApps()
{
    // Apps que Waydroid exportó al menú (se ven aunque Android esté apagado), con sus íconos
    const QString appsDir = dataHome() + QStringLiteral("/applications");
    QList<AndroidApp> fromMenu = WaydroidParse::desktopApps(appsDir);
    auto fill = [this](const QList<AndroidApp> &apps) {
        const QString current = m_apps->currentItem() ? m_apps->currentItem()->data(Qt::UserRole).toString() : QString();
        m_apps->clear();
        m_appData = apps;
        for (const AndroidApp &a : apps) {
            auto *it = new QListWidgetItem(QStringLiteral("%1\n%2").arg(a.name, a.package));
            it->setData(Qt::UserRole, a.package);
            it->setIcon(a.icon.isEmpty() ? Icons::phone() : QIcon(a.icon));
            it->setToolTip(a.package);
            m_apps->addItem(it);
            if (a.package == current)
                m_apps->setCurrentItem(it);
        }
        if (!m_search->text().isEmpty())
            Q_EMIT m_search->textChanged(m_search->text());
        rebuildTrayMenu();
    };
    if (!m_sys.installed) {
        m_appsNote->setText(T("Primero instala Waydroid (pestaña «Inicio»)."));
        fill({});
        return;
    }
    if (!m_status.running) {
        m_appsNote->setText(fromMenu.isEmpty() ? T("Enciende Android para ver tus apps.")
                                               : T("Android está apagado: al abrir una app se enciende solo."));
        fill(fromMenu);
        return;
    }
    if (m_loadingApps) {
        m_reloadApps = true;                                 // algo cambió mientras se leían: se leen de nuevo
        return;
    }
    m_loadingApps = true;
    m_appsNote->setText(T("Leyendo las apps…"));
    m_wd->run({QStringLiteral("app"), QStringLiteral("list")}, [this, fromMenu, fill](int, const QString &out) {
        m_loadingApps = false;
        if (m_reloadApps) {
            m_reloadApps = false;
            reloadApps();
            return;
        }
        QList<AndroidApp> apps = WaydroidParse::appList(out);
        if (apps.isEmpty()) {
            m_appsNote->setText(WaydroidParse::errorIn(out).isEmpty() ? T("No hay apps instaladas.")
                                                                       : T("No se pudieron leer las apps: %1").arg(WaydroidParse::errorIn(out)));
            fill(fromMenu);
            return;
        }
        for (AndroidApp &a : apps)
            for (const AndroidApp &m : fromMenu)
                if (m.package == a.package)
                    a.icon = m.icon;
        m_appsNote->setText(T("%1 apps instaladas.").arg(apps.size()));
        fill(apps);
    });
}

void MainWindow::launchApp(const QString &package)
{
    if (!WaydroidParse::validPackage(package))
        return;
    if (!m_status.running) {
        // Waydroid enciende Android solo al lanzar una app, pero tarda: se avisa
        message(T("Encendiendo Android para abrir la app…"));
        m_pending = QStringLiteral("start");
        m_pendingSince.start();
        applyStatus(m_status);
    }
    if (!m_wd->startDetached({QStringLiteral("app"), QStringLiteral("launch"), package}))
        message(T("No se pudo ejecutar waydroid."), true);
}

void MainWindow::installApk(const QString &path)
{
    if (!QFileInfo(path).isFile()) {
        message(T("No encontré el archivo %1.").arg(path), true);
        return;
    }
    if (!m_status.running) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Para instalar un APK, primero enciende Android."));
        return;
    }
    m_apkQueue << QFileInfo(path).absoluteFilePath();        // de a uno: Waydroid los copia siempre al mismo archivo
    if (m_apkQueue.size() == 1)
        installNextApk();
}

// Apps instaladas, actualizadas o quitadas por fuera de MichaDroid (Google Play, F-Droid, una terminal, dentro de
// Android): Waydroid cambia sus accesos del menú, y con eso se vuelve a leer la lista
void MainWindow::menuChanged()
{
    const auto now = menuStamps();
    if (now == m_menuSeen)
        return;                                              // cambió el acceso de otro programa
    m_menuSeen = now;
    if (m_apkQueue.isEmpty())
        reloadApps();
}

void MainWindow::installNextApk()
{
    if (m_apkQueue.isEmpty())
        return;
    const QString path = m_apkQueue.first();
    message(T("Instalando %1…").arg(QFileInfo(path).fileName()));
    // Con Android en pausa la instalación queda a medias: primero se lo despierta
    m_wd->wake([this, path](int, const QString &) {
        const auto before = menuStamps();
        m_wd->run({QStringLiteral("app"), QStringLiteral("install"), path}, [this, path, before](int code, const QString &out) {
            const QString err = WaydroidParse::errorIn(out);
            if (code == 0 && err.isEmpty()) {
                QElapsedTimer since;
                since.start();
                waitForApk(before, since);
            } else {
                finishApk(T("No se pudo instalar %1: %2").arg(QFileInfo(path).fileName(), err.isEmpty() ? out.trimmed().right(300) : err), true);
            }
        }, 180000);
    });
}

void MainWindow::waitForApk(const QMap<QString, qint64> &before, const QElapsedTimer &since)
{
    const QString file = QFileInfo(m_apkQueue.first()).fileName();
    const auto now = menuStamps();
    for (auto it = now.cbegin(); it != now.cend(); ++it) {
        if (before.value(it.key(), -1) == it.value())
            continue;
        QString name = it.key();
        for (const AndroidApp &a : WaydroidParse::desktopApps(dataHome() + QStringLiteral("/applications")))
            if (a.package == it.key())
                name = a.name;
        finishApk(T("Instalado: %1.").arg(name), false);
        return;
    }
    if (!m_status.running) {
        finishApk(T("Android se apagó antes de terminar de instalar %1.").arg(file), true);
        return;
    }
    static const int limit = qEnvironmentVariableIntValue("MICHADROID_INSTALL_WAIT");      // ms, para las pruebas
    if (since.elapsed() > (limit > 0 ? limit : 90000)) {
        finishApk(T("Android no confirmó que %1 quedara instalado. Toca «Mostrar Android» y prueba otra vez. Si sigue igual, puede que Android lo haya rechazado (por ejemplo, un APK solo para ARM).").arg(file), true);
        return;
    }
    const auto again = [this, before, since] { QTimer::singleShot(1000, this, [this, before, since] { waitForApk(before, since); }); };
    if (Waydroid::probe(Checks::root()).frozen == 1)
        m_wd->wake([again](int, const QString &) { again(); });      // se volvió a pausar antes de terminar
    else
        again();
}

void MainWindow::finishApk(const QString &text, bool error)
{
    m_apkQueue.removeFirst();
    m_apkResults << text;
    m_apkFailed = m_apkFailed || error;
    if (!m_apkQueue.isEmpty()) {
        installNextApk();
        return;
    }
    const QString all = m_apkResults.join(QLatin1Char('\n'));
    message(all, m_apkFailed);
    notify(m_apkFailed ? T("Hubo un problema al instalar") : T("App lista en Android"), all);
    m_apkResults.clear();
    m_apkFailed = false;
    m_menuSeen = menuStamps();                               // este cambio ya se atiende aquí
    reloadApps();
}

void MainWindow::uninstallApp(const QString &package)
{
    if (!WaydroidParse::validPackage(package))
        return;
    if (!m_status.running) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Para desinstalar una app, primero enciende Android."));
        return;
    }
    m_wd->run({QStringLiteral("app"), QStringLiteral("remove"), package}, [this, package](int code, const QString &out) {
        const QString err = WaydroidParse::errorIn(out);
        if (code == 0 && err.isEmpty())
            message(T("Desinstalada: %1.").arg(package));
        else
            message(T("No se pudo desinstalar %1: %2").arg(package, err.isEmpty() ? out.trimmed().right(300) : err), true);
        QTimer::singleShot(1500, this, &MainWindow::reloadApps);
    });
}

// Los ajustes de Android se leen y se guardan de a uno: con Android en pausa, cada "waydroid prop" lo despierta y
// al terminar lo vuelve a pausar, y si hay otro a medio hacer, ese se queda esperando.
void MainWindow::loadAndroidProps()
{
    m_loadingProps = true;
    loadAndroidProp(0, ++m_propsRound);
}

void MainWindow::loadAndroidProp(int index, int round)
{
    // Los ajustes viven dentro de Android; waydroid.cfg solo trae los de la primera vez
    static const QStringList keys = {
        QStringLiteral("persist.waydroid.multi_windows"),
        QStringLiteral("persist.waydroid.suspend"),
        QStringLiteral("persist.waydroid.width"),
        QStringLiteral("persist.waydroid.height"),
        QStringLiteral("ro.build.version.release"),      // Android 11, 13…: la traducción ARM depende de ella
    };
    if (round != m_propsRound)
        return;                                          // se empezó a leer todo de nuevo
    if (index >= keys.size()) {
        m_loadingProps = false;
        return;
    }
    const QString key = keys.at(index);
    m_wd->run({QStringLiteral("prop"), QStringLiteral("get"), key}, [this, key, index, round](int code, const QString &out) {
        if (round != m_propsRound)
            return;
        if (code == 0 && WaydroidParse::errorIn(out).isEmpty()) {
            const QString v = out.trimmed().section(QLatin1Char('\n'), -1).trimmed();
            if (key.startsWith(QLatin1String("persist.")))
                showProperty(key, v);
            else if (!v.isEmpty() && v.size() < 8)
                m_settings.setValue(QStringLiteral("androidRelease"), v.section(QLatin1Char('.'), 0, 0));
        }
        loadAndroidProp(index + 1, round);
    }, 20000);
}

void MainWindow::showProperty(const QString &key, const QString &value)
{
    if (key == QLatin1String("persist.waydroid.width"))
        m_width->setValue(value.toInt());                // vacío = 0 = automático
    else if (key == QLatin1String("persist.waydroid.height"))
        m_height->setValue(value.toInt());
    else if (key == QLatin1String("persist.waydroid.suspend"))   // sin valor: Waydroid la tiene activada
        m_settingSwitches.value(QStringLiteral("suspend"))->setOn(value.isEmpty() || value == QLatin1String("true") || value == QLatin1String("1"));
    else if (key == QLatin1String("persist.waydroid.multi_windows"))
        m_settingSwitches.value(QStringLiteral("multi_windows"))->setOn(value == QLatin1String("true") || value == QLatin1String("1"));
}

void MainWindow::applyProperties()
{
    if (!m_status.running) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Para guardar estos ajustes, primero enciende Android."));
        return;
    }
    ++m_propsRound;                                      // si todavía se estaban leyendo, vale lo que se guarda
    m_loadingProps = false;
    const auto onOff = [this](const QString &key) {
        return m_settingSwitches.value(key)->isChecked() ? QStringLiteral("true") : QStringLiteral("false");
    };
    saveProperties({
        {QStringLiteral("persist.waydroid.multi_windows"), onOff(QStringLiteral("multi_windows"))},
        {QStringLiteral("persist.waydroid.suspend"), onOff(QStringLiteral("suspend"))},
        {QStringLiteral("persist.waydroid.width"), m_width->value() ? QString::number(m_width->value()) : QString()},
        {QStringLiteral("persist.waydroid.height"), m_height->value() ? QString::number(m_height->value()) : QString()},
    }, {});
}

void MainWindow::saveProperties(QList<QPair<QString, QString>> pending, const QStringList &errors)
{
    if (!pending.isEmpty()) {
        const auto p = pending.takeFirst();
        m_wd->run({QStringLiteral("prop"), QStringLiteral("set"), p.first, p.second}, [this, p, pending, errors](int code, const QString &out) {
            const QString err = WaydroidParse::errorIn(out);
            QStringList all = errors;
            if (code != 0 || !err.isEmpty())
                all << p.first + QStringLiteral(": ") + (err.isEmpty() ? QString::number(code) : err);
            saveProperties(pending, all);
        });
        return;
    }
    if (!errors.isEmpty()) {
        message(T("No se pudieron guardar: %1").arg(errors.join(QStringLiteral("; "))), true);
        return;
    }
    message(T("Guardado. Reiniciando Android…"));
    m_pending = QStringLiteral("stop");
    m_pendingSince.start();
    m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, [this](int, const QString &) {
        m_pending.clear();
        m_status.running = false;                        // se acaba de apagar: que no parezca encendido antes de tiempo
        setAndroid(true);
    });
}

// ------------------------------------------------------------------ preparar e instalar (administrador)

void MainWindow::installWaydroid()
{
    const QStringList cmd = Checks::installCommand(m_sys.packageManager);
    if (cmd.isEmpty())
        return;
    auto *dlg = new TaskDialog(T("Instalar Waydroid"), T("Se instala el paquete «waydroid» de tu distro. Te va a pedir la contraseña."), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->startAsRoot(m_wd, cmd, 30 * 60 * 1000, [this](bool ok, const QString &) {
        refreshAll();
        if (ok)
            message(T("Waydroid instalado. Sigue con los pasos que faltan en «Inicio»."));
    });
}

void MainWindow::enableContainer()
{
    auto *dlg = new TaskDialog(T("Activar el servicio de Waydroid"),
                               T("Se activa «waydroid-container», que Android necesita, y queda encendido al iniciar la PC."), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->startAsRoot(m_wd, {QStringLiteral("systemctl"), QStringLiteral("enable"), QStringLiteral("--now"),
                            QStringLiteral("waydroid-container.service")}, 120000, [this](bool, const QString &) {
        m_containerKnown = false;
        checkContainerService();
    });
}

void MainWindow::restartContainer()
{
    auto *dlg = new TaskDialog(T("Reiniciar el contenedor"), T("Se apaga Android y se reinicia el servicio de Waydroid."), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->startAsRoot(m_wd, {QStringLiteral("systemctl"), QStringLiteral("restart"), QStringLiteral("waydroid-container.service")}, 120000,
                     [this](bool, const QString &) { refreshAll(); });
}

void MainWindow::initAndroid()
{
    QDialog choose(this);
    choose.setWindowTitle(T("Descargar Android"));
    auto *v = new QVBoxLayout(&choose);
    v->addWidget(label(T("¿Qué versión de Android quieres? Se descarga una sola vez (unos 800 MB) desde los servidores de Waydroid.")));
    auto *gapps = new QRadioButton(T("Con Google Play (GAPPS): Play Store y servicios de Google. Hay que registrar el dispositivo una vez (pestaña Google Play)."));
    auto *vanilla = new QRadioButton(T("Sin Google (VANILLA): más liviano; las apps se instalan con APK o con tiendas como F-Droid o Aurora."));
    gapps->setChecked(true);
    v->addWidget(gapps);
    v->addWidget(vanilla);
    if (m_sys.initialized)
        v->addWidget(label(T("Ya tienes Android descargado: se vuelve a descargar y se reemplaza el sistema (tus apps y datos se mantienen)."), "dim"));
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setText(T("Descargar"));
    box->button(QDialogButtonBox::Cancel)->setText(T("Cancelar"));
    connect(box, &QDialogButtonBox::accepted, &choose, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &choose, &QDialog::reject);
    v->addWidget(box);
    if (choose.exec() != QDialog::Accepted)
        return;
    const QString type = gapps->isChecked() ? QStringLiteral("GAPPS") : QStringLiteral("VANILLA");
    QStringList cmd{Waydroid::binary(), QStringLiteral("init"), QStringLiteral("-s"), type};
    if (m_sys.initialized)
        cmd << QStringLiteral("-f");
    if (m_status.running)
        m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, {});
    auto *dlg = new TaskDialog(T("Descargar Android"), T("Descargando Android (%1). Puede tardar varios minutos según tu conexión.").arg(type), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->startAsRoot(m_wd, Waydroid::unbuffered(cmd), 2 * 60 * 60 * 1000, [this](bool ok, const QString &) {
        refreshAll();
        if (ok)
            message(T("Android descargado. Ya puedes encenderlo con el interruptor de arriba."));
    });
}

void MainWindow::upgradeAndroid()
{
    if (!m_sys.initialized)
        return;
    auto *dlg = new TaskDialog(T("Actualizar Android"), T("Se busca y descarga la última versión de Android para Waydroid."), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->startAsRoot(m_wd, Waydroid::unbuffered({Waydroid::binary(), QStringLiteral("upgrade")}), 2 * 60 * 60 * 1000, [this](bool, const QString &) { refreshAll(); });
}

void MainWindow::fetchAndroidId()
{
    if (!m_status.running) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Primero enciende Android."));
        return;
    }
    m_androidId->setText(T("leyendo…"));
    const QString query = QStringLiteral("sqlite3 /data/data/com.google.android.gsf/databases/gservices.db "
                                         "\"select * from main where name='android_id';\"");
    m_wd->runAsRoot({Waydroid::binary(), QStringLiteral("shell"), QStringLiteral("--"), QStringLiteral("sh"), QStringLiteral("-c"), query},
                    [this](int code, const QString &out) {
        const QString id = WaydroidParse::androidId(out);
        m_androidId->setText(id.isEmpty() ? QStringLiteral("—") : id);
        if (id.isEmpty())
            message(code == 126 || code == 127 ? T("Se canceló: no se ingresó la contraseña.")
                                               : T("No encontré el Android ID. ¿Android tiene Google Play y terminó de encender? Espera un minuto y prueba de nuevo."), true);
        else
            message(T("Android ID listo: cópialo y pégalo en la página de registro."));
    });
}

void MainWindow::resetEverything()
{
    bool ok = false;
    const QString word = QInputDialog::getText(this, T("Borrar Android"),
        T("Esto borra Android, todas sus apps y sus datos (fotos, cuentas, partidas…). No se puede deshacer.\n\n"
          "Escribe BORRAR para confirmar:"), QLineEdit::Normal, QString(), &ok);
    if (!ok || word.trimmed().toUpper() != T("BORRAR").toUpper())
        return;
    // Rutas como argumentos ($1, $2), nunca pegadas dentro del texto del script
    const QString system = Checks::root() + QStringLiteral("/var/lib/waydroid");
    const QString user = QDir::cleanPath(dataHome() + QStringLiteral("/waydroid"));
    if (!user.startsWith(QLatin1Char('/')) || !user.endsWith(QLatin1String("/waydroid")) || user.count(QLatin1Char('/')) < 3)
        return;                       // nunca debería pasar; por las dudas, no se borra nada raro
    const QString script = QStringLiteral("systemctl --no-ask-password stop waydroid-container.service 2>/dev/null; "
                                          "rm -rf -- \"$1\" \"$2\" && echo LISTO");
    auto start = [this, script, system, user] {
        auto *dlg = new TaskDialog(T("Borrar Android"), T("Se apaga Android y se borra todo lo de Waydroid. Waydroid queda instalado."), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
        // Los datos de las apps (~/.local/share/waydroid) son de usuarios de Android: solo root los puede borrar
        dlg->startAsRoot(m_wd, {QStringLiteral("/bin/sh"), QStringLiteral("-c"), script, QStringLiteral("sh"), system, user},
                         10 * 60 * 1000, [this](bool done, const QString &) {
            if (done) {
                // Los accesos del menú son tuyos
                const QString apps = dataHome() + QStringLiteral("/applications");
                const QStringList files = QDir(apps).entryList({QStringLiteral("waydroid.*.desktop")}, QDir::Files);
                for (const QString &f : files)
                    QFile::remove(QDir(apps).filePath(f));
                message(T("Listo: Android se borró. Para volver a usarlo, descárgalo desde «Inicio»."));
            }
            refreshAll();
        });
    };
    // La sesión de Android es de tu usuario: se apaga como tú, antes de la parte de administrador
    m_pending.clear();
    m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, [start](int, const QString &) { start(); }, 60000);
}

// ------------------------------------------------------------------ sesión, bandeja, avisos

void MainWindow::setAutostart(bool on)
{
    const QString file = autostartFile();
    if (!on) {
        QFile::remove(file);
        message(T("MichaDroid ya no se abrirá al iniciar sesión."));
        return;
    }
    QDir().mkpath(QFileInfo(file).path());
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_settingSwitches.value(QStringLiteral("autostart"))->setOn(false);
        message(T("No pude crear %1.").arg(file), true);
        return;
    }
    f.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=MichaDroid\nComment=%1\nExec=\"%2\" --tray\n"
                           "Icon=michadroid\nTerminal=false\nX-GNOME-Autostart-enabled=true\n")
                .arg(T("Android en tu Linux con Waydroid"), QApplication::applicationFilePath()).toUtf8());
    message(T("Listo: MichaDroid se abrirá junto al reloj al iniciar sesión."));
}

void MainWindow::setupTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    m_tray = new QSystemTrayIcon(Icons::tray(m_settings.value(QStringLiteral("trayIcon"), QStringLiteral("mono")).toString()), this);
    m_tray->setToolTip(QStringLiteral("MichaDroid"));
    m_trayMenu = new QMenu(this);
    connect(m_trayMenu, &QMenu::aboutToShow, this, &MainWindow::rebuildTrayMenu);
    m_tray->setContextMenu(m_trayMenu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger) {
            if (isVisible() && !isMinimized())
                hide();
            else
                showWindow();
        }
    });
    m_tray->show();
}

void MainWindow::rebuildTrayMenu()
{
    if (!m_trayMenu)
        return;
    m_trayMenu->clear();
    QAction *android = m_trayMenu->addAction(QStringLiteral("Android"));
    android->setCheckable(true);
    android->setChecked(m_status.running);
    android->setEnabled(m_android->isEnabled() && m_pending.isEmpty());
    connect(android, &QAction::triggered, this, &MainWindow::setAndroid);
    QAction *show = m_trayMenu->addAction(T("Mostrar Android"));
    show->setEnabled(m_show->isEnabled());
    connect(show, &QAction::triggered, this, &MainWindow::showFullUi);
    if (!m_appData.isEmpty()) {
        QMenu *apps = m_trayMenu->addMenu(T("Apps"));
        int n = 0;
        for (const AndroidApp &a : std::as_const(m_appData)) {
            if (++n > 25)
                break;
            const QString pkg = a.package;
            QAction *act = apps->addAction(a.icon.isEmpty() ? QIcon() : QIcon(a.icon), a.name);
            connect(act, &QAction::triggered, this, [this, pkg] { launchApp(pkg); });
        }
    }
    m_trayMenu->addSeparator();
    connect(m_trayMenu->addAction(T("Abrir MichaDroid")), &QAction::triggered, this, &MainWindow::showWindow);
    connect(m_trayMenu->addAction(T("Salir")), &QAction::triggered, this, &MainWindow::quitApp);
}

void MainWindow::notify(const QString &title, const QString &text)
{
    m_lastNotice = title + QLatin1Char('\n') + text;
    if (m_tray && m_tray->isVisible())
        m_tray->showMessage(title, text, Icons::app(), 5000);
}

void MainWindow::message(const QString &text, bool error)
{
    m_message->setStyleSheet(error ? QStringLiteral("color: #d64545;") : QString());
    m_message->setText(text);
}

void MainWindow::showWindow()
{
    show();
    setWindowState(windowState() & ~Qt::WindowMinimized);
    raise();
    activateWindow();
    pollStatus();
}

void MainWindow::closeEvent(QCloseEvent *ev)
{
    if (!m_quitting && m_tray && m_status.running && m_settings.value(QStringLiteral("tray"), true).toBool()) {
        ev->ignore();
        hide();
        if (!m_toldTray) {
            notify(T("MichaDroid sigue junto al reloj"), T("Android sigue encendido. Desde ahí lo apagas o abres tus apps."));
            m_toldTray = true;
        }
        return;
    }
    quitApp();
    ev->accept();
}

void MainWindow::quitApp()
{
    m_quitting = true;
    if (m_tray)
        m_tray->hide();
    QApplication::quit();
}
