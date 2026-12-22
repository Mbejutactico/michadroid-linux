#pragma once
#include <QColor>
#include <QIcon>
#include <QPixmap>

class QPainter;

namespace Icons {
bool panelIsDark();
QIcon tray(const QString &kind);   // "mono", "mono-light", "mono-dark", "color"
QIcon app();                       // el logo: Micha asomada sobre el teléfono
QIcon phone();                     // teléfono solo (apps de Android sin ícono propio)
void paintLogo(QPainter &p, double size);
QPixmap dot(const QColor &c, int size = 10);
}
