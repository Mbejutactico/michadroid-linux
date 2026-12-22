#include "mainwindow.h"
#include "i18n.h"
#include "icons.h"
#include "switch.h"
#include "taskdialog.h"
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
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

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this, timer] {
        pollStatus();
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
    add(T("Borrar Android y empezar de cero"), T("Borra Android, sus apps y sus datos. Waydroid queda instalado y puedes volver a descargar Android."),
        T("Borrar…"), &MainWindow::resetEverything);
    v->addStretch(1);
    return page;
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
    m_tabs->setTabToolTip(3, m_playTab->isEnabled() ? QString() : T("Tu Android no trae Google Play (se descargó sin Google)."));
    const auto props = m_sys.properties;
    m_settingSwitches.value(QStringLiteral("multi_windows"))->setOn(props.value(QStringLiteral("persist.waydroid.multi_windows")) == QLatin1String("true"));
    m_settingSwitches.value(QStringLiteral("suspend"))->setOn(props.value(QStringLiteral("persist.waydroid.suspend")) == QLatin1String("true"));
    m_width->setValue(props.value(QStringLiteral("persist.waydroid.width")).toInt());
    m_height->setValue(props.value(QStringLiteral("persist.waydroid.height")).toInt());
    applyStatus(m_status);
    reloadApps();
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

// Vivo = existe y no es un proceso "zombi" (terminado y sin recoger)
static bool processAlive(qint64 pid)
{
    QFile f(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QByteArray stat = f.readAll();
    const qsizetype close = stat.lastIndexOf(')');
    return close < 0 || stat.mid(close + 2, 1) != "Z";
}

void MainWindow::applyStatus(const WaydroidStatus &st)
{
    m_status = st;
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    if (!m_pending.isEmpty()) {
        const bool reached = (m_pending == QLatin1String("start")) == st.running;
        // Si "session start" terminó sin que Android encienda, falló: se muestra su error ya
        if (!reached && m_pending == QLatin1String("start") && m_sessionPid > 0
            && !processAlive(m_sessionPid) && m_pendingSince.elapsed() > 1500) {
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

void MainWindow::pollStatus()
{
    if (!m_sys.installed || m_polling)
        return;
    m_polling = true;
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
    if (m_loadingApps)
        return;
    m_loadingApps = true;
    m_appsNote->setText(T("Leyendo las apps…"));
    m_wd->run({QStringLiteral("app"), QStringLiteral("list")}, [this, fromMenu, fill](int, const QString &out) {
        m_loadingApps = false;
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
    message(T("Instalando %1…").arg(QFileInfo(path).fileName()));
    m_wd->run({QStringLiteral("app"), QStringLiteral("install"), QFileInfo(path).absoluteFilePath()}, [this, path](int code, const QString &out) {
        const QString err = WaydroidParse::errorIn(out);
        if (code == 0 && err.isEmpty()) {
            message(T("Instalado: %1. Puede tardar unos segundos en aparecer.").arg(QFileInfo(path).fileName()));
            QTimer::singleShot(2500, this, &MainWindow::reloadApps);
        } else {
            message(T("No se pudo instalar %1: %2").arg(QFileInfo(path).fileName(), err.isEmpty() ? out.trimmed().right(300) : err), true);
        }
    }, 180000);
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

void MainWindow::loadAndroidProps()
{
    // Los ajustes viven dentro de Android; waydroid.cfg solo trae los de la primera vez
    static const QList<QPair<QString, QString>> keys = {
        {QStringLiteral("multi_windows"), QStringLiteral("persist.waydroid.multi_windows")},
        {QStringLiteral("suspend"), QStringLiteral("persist.waydroid.suspend")},
        {QStringLiteral("width"), QStringLiteral("persist.waydroid.width")},
        {QStringLiteral("height"), QStringLiteral("persist.waydroid.height")},
    };
    for (const auto &k : keys) {
        m_wd->run({QStringLiteral("prop"), QStringLiteral("get"), k.second}, [this, k](int code, const QString &out) {
            if (code != 0 || !WaydroidParse::errorIn(out).isEmpty())
                return;
            const QString v = out.trimmed().section(QLatin1Char('\n'), -1).trimmed();
            if (k.first == QLatin1String("width") || k.first == QLatin1String("height")) {
                bool ok = false;
                const int n = v.toInt(&ok);
                (k.first == QLatin1String("width") ? m_width : m_height)->setValue(ok ? n : 0);
            } else if (Switch *sw = m_settingSwitches.value(k.first)) {
                sw->setOn(v == QLatin1String("true") || v == QLatin1String("1"));
            }
        }, 20000);
    }
}

void MainWindow::applyProperties()
{
    if (!m_status.running) {
        QMessageBox::information(this, QStringLiteral("MichaDroid"), T("Para guardar estos ajustes, primero enciende Android."));
        return;
    }
    const QList<QPair<QString, QString>> props = {
        {QStringLiteral("persist.waydroid.multi_windows"), m_settingSwitches.value(QStringLiteral("multi_windows"))->isChecked() ? QStringLiteral("true") : QStringLiteral("false")},
        {QStringLiteral("persist.waydroid.suspend"), m_settingSwitches.value(QStringLiteral("suspend"))->isChecked() ? QStringLiteral("true") : QStringLiteral("false")},
        {QStringLiteral("persist.waydroid.width"), m_width->value() ? QString::number(m_width->value()) : QString()},
        {QStringLiteral("persist.waydroid.height"), m_height->value() ? QString::number(m_height->value()) : QString()},
    };
    auto remaining = std::make_shared<int>(int(props.size()));
    auto errors = std::make_shared<QStringList>();
    for (const auto &p : props) {
        m_wd->run({QStringLiteral("prop"), QStringLiteral("set"), p.first, p.second}, [this, remaining, errors, p](int code, const QString &out) {
            const QString err = WaydroidParse::errorIn(out);
            if (code != 0 || !err.isEmpty())
                *errors << p.first + QStringLiteral(": ") + (err.isEmpty() ? QString::number(code) : err);
            if (--*remaining > 0)
                return;
            if (!errors->isEmpty()) {
                message(T("No se pudieron guardar: %1").arg(errors->join(QStringLiteral("; "))), true);
                return;
            }
            message(T("Guardado. Reiniciando Android…"));
            m_pending = QStringLiteral("stop");
            m_pendingSince.start();
            m_wd->run({QStringLiteral("session"), QStringLiteral("stop")}, [this](int, const QString &) {
                m_pending.clear();
                setAndroid(true);
            });
        });
    }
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
