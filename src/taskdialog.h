// Ventana para una tarea larga (descargar Android, instalar Waydroid…): muestra el avance y el resultado.
#pragma once
#include "waydroid.h"
#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;

class TaskDialog : public QDialog {
    Q_OBJECT
public:
    TaskDialog(const QString &title, const QString &intro, QWidget *parent = nullptr);
    // Ejecuta el programa como administrador (pkexec). onDone recibe el resultado.
    void startAsRoot(Waydroid *wd, const QStringList &program, int timeoutMs, std::function<void(bool ok, const QString &output)> onDone);
    bool finished() const { return m_finished; }
    // Porcentaje en una línea de avance ("[Downloading] 45%", "45.3 %"); -1 si no hay
    static int percentIn(const QString &text);
Q_SIGNALS:
    void done(bool ok);
private:
    void append(const QString &chunk);
    QLabel *m_state;
    QProgressBar *m_bar;
    QPlainTextEdit *m_log;
    QPushButton *m_close;
    QString m_pendingLine;
    bool m_finished = false;
};
