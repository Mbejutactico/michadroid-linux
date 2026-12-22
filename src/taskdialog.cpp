#include "taskdialog.h"
#include "i18n.h"
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QLabel>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QVBoxLayout>

TaskDialog::TaskDialog(const QString &title, const QString &intro, QWidget *parent) : QDialog(parent)
{
    setWindowTitle(title);
    resize(720, 440);
    auto *v = new QVBoxLayout(this);
    auto *introLbl = new QLabel(intro);
    introLbl->setWordWrap(true);
    v->addWidget(introLbl);
    m_state = new QLabel(T("Trabajando… (puede pedirte la contraseña)"));
    m_state->setWordWrap(true);
    v->addWidget(m_state);
    m_bar = new QProgressBar;
    m_bar->setRange(0, 0);                 // indeterminado hasta que haya un porcentaje
    m_bar->setAccessibleName(T("Avance"));
    v->addWidget(m_bar);
    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_log->setAccessibleName(T("Detalle de la tarea"));
    v->addWidget(m_log, 1);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Close);
    m_close = box->button(QDialogButtonBox::Close);
    m_close->setText(T("Cerrar"));
    m_close->setEnabled(false);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::accept);
    v->addWidget(box);
}

int TaskDialog::percentIn(const QString &text)
{
    // "45%" o, como waydroid init, "[Downloading] 360.50 MB/801.75 MB": vale el último que aparezca
    static const QRegularExpression re(QStringLiteral(
        "(\\d{1,3})(?:[.,]\\d+)?\\s?%|(\\d+(?:\\.\\d+)?)\\s*([KMG]i?B)\\s*/\\s*(\\d+(?:\\.\\d+)?)\\s*([KMG]i?B)"));
    int last = -1;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        int p = -1;
        if (!m.captured(1).isEmpty()) {
            p = m.captured(1).toInt();
        } else if (m.captured(3) == m.captured(5)) {
            const double done = m.captured(2).toDouble(), total = m.captured(4).toDouble();
            if (total > 0 && done <= total)
                p = int(done * 100.0 / total);
        }
        if (p >= 0 && p <= 100)
            last = p;
    }
    return last;
}

void TaskDialog::append(const QString &chunk)
{
    // Las barras de avance de la terminal reescriben la línea con \r: se muestra solo la última versión
    QString text = m_pendingLine + chunk;
    const int pct = percentIn(chunk);
    if (pct >= 0) {
        m_bar->setRange(0, 100);
        m_bar->setValue(pct);
    }
    QStringList lines = text.split(QLatin1Char('\n'));
    m_pendingLine = lines.takeLast();
    if (m_pendingLine.contains(QLatin1Char('\r')))
        m_pendingLine = m_pendingLine.section(QLatin1Char('\r'), -1);
    for (QString line : std::as_const(lines)) {
        if (line.contains(QLatin1Char('\r')))
            line = line.section(QLatin1Char('\r'), -1, -1, QString::SectionSkipEmpty);
        m_log->appendPlainText(line);
    }
    if (!m_pendingLine.trimmed().isEmpty())
        m_state->setText(m_pendingLine.trimmed());
    m_log->verticalScrollBar()->setValue(m_log->verticalScrollBar()->maximum());
}

void TaskDialog::startAsRoot(Waydroid *wd, const QStringList &program, int timeoutMs,
                             std::function<void(bool, const QString &)> onDone)
{
    m_log->appendPlainText(QStringLiteral("$ ") + program.join(QLatin1Char(' ')));
    wd->runAsRoot(program, [this, onDone](int code, const QString &output) {
        m_finished = true;
        if (!m_pendingLine.isEmpty())
            m_log->appendPlainText(m_pendingLine);
        m_pendingLine.clear();
        const QString err = WaydroidParse::errorIn(output);
        bool ok = code == 0 && err.isEmpty();
        m_bar->setRange(0, 100);
        m_bar->setValue(ok ? 100 : m_bar->value());
        if (ok)
            m_state->setText(T("Listo."));
        else if (code == 126 || code == 127)
            m_state->setText(T("Se canceló: no se ingresó la contraseña."));
        else
            m_state->setText(T("Falló (código %1). Mira el detalle de abajo.").arg(code) + (err.isEmpty() ? QString() : QStringLiteral("\n") + err));
        m_close->setEnabled(true);
        m_close->setFocus();
        if (onDone)
            onDone(ok, output);
        Q_EMIT done(ok);
    }, timeoutMs, [this](const QString &chunk) { append(chunk); });
}
