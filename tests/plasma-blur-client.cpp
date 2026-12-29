// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise the same surface roles and Wayland blur protocol as Plasma.
#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/plasmashell.h>
#include <KWayland/Client/registry.h>
#include <KWayland/Client/surface.h>
#include <KWindowEffects>
#include <QGuiApplication>
#include <QPainter>
#include <QRasterWindow>
#include <QTimer>

using namespace KWayland::Client;

class Sample : public QRasterWindow
{
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(QRect(QPoint(), size()), QColor(0, 0, 0, 100));
    }
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setDesktopFileName(QStringLiteral("org.kde.plasmashell"));
    Registry registry;
    auto *connection = ConnectionThread::fromApplication(&app);
    registry.create(connection);
    registry.setup();
    connection->roundtrip();
    const auto info = registry.interface(Registry::Interface::PlasmaShell);
    if (!info.name) return 1;
    auto *shell = registry.createPlasmaShell(info.name, info.version, &registry);
    using Role = PlasmaShellSurface::Role;
    Sample samples[3];
    const Role roles[] = {Role::Panel, Role::AppletPopup, Role::Notification};
    for (int i = 0; i < 3; ++i) {
        auto &w = samples[i];
        auto format = w.format();
        format.setAlphaBufferSize(8);
        w.setFormat(format);
        w.setFlags(Qt::FramelessWindowHint);
        w.resize(300, 120);
        w.create();
        auto *surface = shell->createSurface(Surface::fromWindow(&w), &w);
        surface->setRole(roles[i]);
        surface->setPosition(QPoint(50 + i * 400, 50));
        w.show();
        // Leave both ends transparent and sharp to catch mask leaks.
        KWindowEffects::enableBlurBehind(&w, true, QRegion(50, 0, 200, 120));
    }
    QTimer::singleShot(12000, &app, &QCoreApplication::quit);
    return app.exec();
}
