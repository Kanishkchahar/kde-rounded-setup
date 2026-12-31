// SPDX-License-Identifier: GPL-2.0-or-later
// Synthetic clients for test-preview-stability.sh. Never connect to the host display.
#include <KWayland/Client/connection_thread.h>
#include <KWayland/Client/fakeinput.h>
#include <KWayland/Client/registry.h>
#include <KPipeWire/DmaBufHandler>
#include <LayerShellQt/Window>
#include <QApplication>
#include <QLabel>
#include <QPainter>
#include <QScreen>
#include <QTimer>
#include <cstdio>

// Read the same stream as Spectacle through a second, independent consumer.
static int watchStream(QApplication &app, quint64 serial)
{
    if (!serial || qgetenv("PIPEWIRE_RUNTIME_DIR") != qgetenv("XDG_RUNTIME_DIR")) return 6;
    DmaBufHandler buffers;
    PipeWireSourceStream stream;
    int frames = 0;
    QObject::connect(&stream, &PipeWireSourceStream::frameReceived, &app, [&](const PipeWireFrame &frame) {
        QImage data;
        if (frame.dataFrame) {
            data = frame.dataFrame->toImage();
        } else if (frame.dmabuf) {
            data = QImage(frame.dmabuf->width, frame.dmabuf->height, QImage::Format_RGBA8888);
            if (!buffers.downloadFrame(data, frame)) return app.exit(7);
        } else {
            return;
        }
        const auto sample = data.scaled(120, 80).convertToFormat(QImage::Format_RGB888);
        if (sample.isNull() || std::fwrite(sample.constBits(), sample.sizeInBytes(), 1, stdout) != 1)
            return app.exit(8);
        if (++frames == 100) app.quit();
    });
    QObject::connect(&stream, &PipeWireSourceStream::streamReady, &app, [&] {
        stream.setActive(true);
    }, Qt::SingleShotConnection);
    if (!stream.createStream(serial, -1)) return 9;
    QTimer::singleShot(12000, &app, [] { QCoreApplication::exit(10); });
    return app.exec();
}

class Sample : public QWidget
{
public:
    QColor color;
    int step = 0;
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), color);
        painter.fillRect(step * width() / 20, 0, 28, height(), Qt::yellow);
    }
};

int main(int argc, char **argv)
{
    if (argc != 2 || qgetenv("WAYLAND_DISPLAY") != "rounded-stability"
        || qgetenv("XDG_RUNTIME_DIR") != qgetenv("HOME") + "/run"
        || qgetenv("QT_QPA_PLATFORM") != "wayland" || qEnvironmentVariableIsSet("WAYLAND_SOCKET"))
        return 1;
    QApplication app(argc, argv);
    if (app.screens().size() != 2) return 2;
    for (auto *screen : app.screens()) {
        if (!screen->name().startsWith("Virtual-")) return 3;
    }
    const auto mode = app.arguments().at(1);
    if (mode.startsWith("view-")) return watchStream(app, mode.mid(5).toULongLong());
    if (mode == "select-left" || mode == "select-right") {
        // Complete Spectacle's screen/window selection on the private test seat.
        using namespace KWayland::Client;
        Registry registry;
        auto *connection = ConnectionThread::fromApplication(&app);
        registry.create(connection);
        registry.setup();
        connection->roundtrip();
        const auto info = registry.interface(Registry::Interface::FakeInput);
        if (!info.name) return 4;
        auto *pointer = registry.createFakeInput(info.name, info.version, &registry);
        pointer->authenticate("Rounded Setup virtual test", "Select the synthetic recording target");
        connection->roundtrip();
        QTimer::singleShot(100, [=] {
            pointer->requestPointerMoveAbsolute(QPointF(mode == "select-left" ? 400 : 1360, 350));
        });
        QTimer::singleShot(250, [=] { pointer->requestPointerButtonClick(Qt::LeftButton); });
        QTimer::singleShot(500, &app, &QCoreApplication::quit);
        return app.exec();
    }
    if (mode == "background") {
        for (auto *screen : app.screens()) {
            auto *bg = new QLabel;
            bg->setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
            bg->resize(screen->size());
            bg->setStyleSheet("background: #261947;");
            bg->createWinId();
            using Layer = LayerShellQt::Window;
            auto *layer = Layer::get(bg->windowHandle());
            layer->setScreen(screen);
            layer->setScope("desktop");
            layer->setLayer(Layer::LayerBackground);
            layer->setAnchors(Layer::Anchors(Layer::AnchorLeft) | Layer::AnchorRight | Layer::AnchorTop | Layer::AnchorBottom);
            layer->setExclusiveZone(-1);
            layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
            bg->show();
        }
        return app.exec();
    }
    if (mode != "left" && mode != "right") return 5;
    app.setDesktopFileName("sample-" + mode);
    Sample sample;
    sample.setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    sample.color = QColor(mode == "left" ? "#34bde1" : "#ef8329");
    sample.resize(740, 450);
    sample.show();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &sample, [&] {
        sample.step = (sample.step + 1) % 20;
        sample.update();
    });
    timer.start(50);
    return app.exec();
}
