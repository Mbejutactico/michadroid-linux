#include "icons.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QSettings>
#include <QStandardPaths>

namespace Icons {

static QString iniValue(const QString &path, const QString &group, const QString &key)
{
    if (!QFile::exists(path))
        return {};
    QSettings ini(path, QSettings::IniFormat);
    return ini.value(group + QLatin1Char('/') + key).toString();
}

bool panelIsDark()
{
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (desktop.contains(QLatin1String("gnome")) || desktop.contains(QLatin1String("unity")))
        return true;                                   // la barra superior de GNOME es siempre oscura
    if (desktop.contains(QLatin1String("kde"))) {
        QString cfg = qEnvironmentVariable("XDG_CONFIG_HOME");
        if (cfg.isEmpty())
            cfg = QDir::homePath() + QStringLiteral("/.config");
        const QString theme = iniValue(cfg + QStringLiteral("/plasmarc"), QStringLiteral("Theme"), QStringLiteral("name")).toLower();
        if (theme.contains(QLatin1String("dark")))
            return true;
        if (theme.contains(QLatin1String("light")))
            return false;
        // QSettings lee "32,35,38" como lista
        QSettings kg(cfg + QStringLiteral("/kdeglobals"), QSettings::IniFormat);
        const QStringList rgb = kg.value(QStringLiteral("Colors:Window/BackgroundNormal")).toStringList();
        if (rgb.size() >= 3)
            return 0.299 * rgb[0].toInt() + 0.587 * rgb[1].toInt() + 0.114 * rgb[2].toInt() < 128;
    }
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

// Un teléfono con una cuadrícula de apps (2x2) y una barra inferior
static QPainterPath phoneShape(double k, QPainterPath *screen)
{
    QPainterPath body, holes;
    body.addRoundedRect(QRectF(5.5 * k, 1.5 * k, 13 * k, 21 * k), 3 * k, 3 * k);
    for (int r = 0; r < 2; ++r)
        for (int c = 0; c < 2; ++c)
            holes.addRoundedRect(QRectF((8 + c * 4.5) * k, (5 + r * 4.5) * k, 3.4 * k, 3.4 * k), 0.9 * k, 0.9 * k);
    holes.addRoundedRect(QRectF(10 * k, 18 * k, 4 * k, 1.4 * k), 0.7 * k, 0.7 * k);
    if (screen)
        *screen = holes;
    return body.subtracted(holes);
}

// ---- Micha (mismo dibujo que data/michadroid.svg, en un cuadro de 256x256) ----

static QPainterPath michaEars()
{
    QPainterPath p;
    p.moveTo(-60, -16); p.lineTo(-50, -86); p.lineTo(-12, -50); p.closeSubpath();
    p.moveTo(60, -16); p.lineTo(50, -86); p.lineTo(12, -50); p.closeSubpath();
    return p;
}

static QPainterPath michaHead()
{
    // Cabeza con el pelo largo de los cachetes
    QPainterPath p;
    p.moveTo(-64, 0);
    p.cubicTo(-64, -36, -34, -56, 0, -56);
    p.cubicTo(34, -56, 64, -36, 64, 0);
    p.lineTo(76, 10); p.lineTo(64, 16); p.lineTo(72, 28); p.lineTo(58, 30);
    p.cubicTo(48, 50, 26, 58, 0, 58);
    p.cubicTo(-26, 58, -48, 50, -58, 30);
    p.lineTo(-72, 28); p.lineTo(-64, 16); p.lineTo(-76, 10);
    p.closeSubpath();
    return p;
}

void paintLogo(QPainter &p, double size)
{
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 256.0, size / 256.0);
    p.setPen(Qt::NoPen);
    const QColor black(0x1d, 0x1d, 0x1f), white(0xf4, 0xf4, 0xf4);

    // Teléfono
    QLinearGradient g(0, 96, 0, 250);
    g.setColorAt(0, QColor(0x3d, 0xdc, 0x84));
    g.setColorAt(1, QColor(0x14, 0x9c, 0x5a));
    p.setBrush(g);
    p.drawRoundedRect(QRectF(62, 96, 132, 154), 26, 26);
    p.setBrush(QColor(0xe8, 0xfb, 0xf0));
    for (double x : {94.0, 134.0})
        for (double y : {160.0, 198.0})
            p.drawRoundedRect(QRectF(x, y, 28, 28), 7, 7);
    p.drawRoundedRect(QRectF(113, 235, 30, 7), 3.5, 3.5);

    // Micha
    p.save();
    p.translate(128, 94);
    p.fillPath(michaEars(), black);
    QPainterPath tufts;
    tufts.moveTo(-49, -76); tufts.lineTo(-43, -40); tufts.lineTo(-28, -49); tufts.closeSubpath();
    tufts.moveTo(49, -76); tufts.lineTo(43, -40); tufts.lineTo(28, -49); tufts.closeSubpath();
    p.fillPath(tufts, white);
    p.fillPath(michaHead(), black);
    QPainterPath blaze;
    blaze.moveTo(0, -40); blaze.lineTo(-13, 2);
    blaze.cubicTo(-40, 30, -26, 56, 0, 56);
    blaze.cubicTo(26, 56, 40, 30, 13, 2);
    blaze.closeSubpath();
    p.fillPath(blaze, white);
    p.setBrush(white);
    p.drawEllipse(QPointF(0, 34), 30, 20);
    p.setPen(QPen(QColor(0x8f, 0x9a, 0x2e), 2));
    p.setBrush(QColor(0xcf, 0xd8, 0x4e));
    p.drawEllipse(QPointF(-25, -6), 15.5, 15.5);
    p.drawEllipse(QPointF(25, -6), 15.5, 15.5);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x11, 0x11, 0x11));
    p.drawEllipse(QPointF(-25, -5), 6.5, 10);
    p.drawEllipse(QPointF(25, -5), 6.5, 10);
    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(-20, -11), 3.5, 3.5);
    p.drawEllipse(QPointF(30, -11), 3.5, 3.5);
    QPainterPath nose;
    nose.moveTo(-7, 14); nose.lineTo(7, 14); nose.lineTo(0, 22); nose.closeSubpath();
    p.fillPath(nose, QColor(0xf2, 0xa3, 0xb3));
    p.setBrush(QColor(0xc9, 0x66, 0x7c));
    p.drawEllipse(QPointF(0, 32), 6, 4.5);
    p.setPen(QPen(QColor(0xdc, 0xdc, 0xdc), 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(-22, 26), QPointF(-66, 18));
    p.drawLine(QPointF(-22, 31), QPointF(-64, 34));
    p.drawLine(QPointF(22, 26), QPointF(66, 18));
    p.drawLine(QPointF(22, 31), QPointF(64, 34));
    p.restore();

    // Patitas sobre el teléfono
    p.setPen(Qt::NoPen);
    p.setBrush(white);
    p.drawEllipse(QPointF(96, 148), 17, 11);
    p.drawEllipse(QPointF(160, 148), 17, 11);
    p.setPen(QPen(QColor(0xb9, 0xb9, 0xb9), 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(90, 151), QPointF(90, 156));
    p.drawLine(QPointF(98, 151), QPointF(98, 157));
    p.drawLine(QPointF(158, 151), QPointF(158, 157));
    p.drawLine(QPointF(166, 151), QPointF(166, 156));
    p.restore();
}

// Silueta de un solo color para junto al reloj: cabeza y orejas, con los ojos y la nariz calados
static QPainterPath michaSilhouette(double size)
{
    QPainterPath head = michaHead().united(michaEars());
    QPainterPath holes;
    holes.addEllipse(QPointF(-25, -5), 13, 14);
    holes.addEllipse(QPointF(25, -5), 13, 14);
    QPainterPath nose;
    nose.moveTo(-9, 14); nose.lineTo(9, 14); nose.lineTo(0, 24); nose.closeSubpath();
    holes.addPath(nose);
    QPainterPath shape = head.subtracted(holes);
    const double k = size / 156.0;            // la silueta mide 152 x 144
    QTransform t;
    t.translate(size / 2.0, size / 2.0 + 14 * k);
    t.scale(k, k);
    return t.map(shape);
}

QIcon tray(const QString &kind)
{
    if (kind == QLatin1String("color"))
        return app();
    const bool light = kind == QLatin1String("mono-light") || (kind != QLatin1String("mono-dark") && panelIsDark());
    const QColor c = light ? QColor(0xf2, 0xf2, 0xf2) : QColor(0x23, 0x26, 0x29);
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillPath(michaSilhouette(size), c);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QIcon app()
{
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paintLogo(p, size);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QIcon phone()
{
    QIcon icon;
    for (int size : {16, 22, 24, 32, 48, 64}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const double k = size / 24.0;
        QLinearGradient g(0, 0, 0, size);
        g.setColorAt(0, QColor(0x3d, 0xdc, 0x84));
        g.setColorAt(1, QColor(0x14, 0x9c, 0x5a));
        QPainterPath apps;
        p.fillPath(phoneShape(k, &apps), g);
        p.fillPath(apps, QColor(0xe8, 0xfb, 0xf0));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QPixmap dot(const QColor &c, int size)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawEllipse(QRectF(0.5, 0.5, size - 1, size - 1));
    return pm;
}

} // namespace Icons
