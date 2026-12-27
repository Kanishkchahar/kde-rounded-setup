// Pixel-level tests for the local illustration, independent of a running compositor.
#include "Preview.h"
#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QEventLoop>
#include <QTimer>
#include <cstdio>
using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM","offscreen");
    QApplication app(argc,argv);
    QFile file(QStringLiteral(ROUNDED_SETUP_ROOT "/assets/profiles/default.json"));
    if (!file.open(QIODevice::ReadOnly)) return 1;
    auto popup = QJsonDocument::fromJson(file.readAll()).object();
    auto windows = popup.value(u"advanced"_s).toObject();
    ShapeCorners::Preview scene;
    scene.resize(760,172); scene.show();
    const auto image = [&](QJsonObject w,QJsonObject p,bool inactive=false,int state=0,int type=0) {
        scene.setState(w,p,inactive,state,type,u"org.kde.dolphin"_s,1);
        app.processEvents();
        return scene.grab().toImage();
    };
    const auto base=image(windows,popup);
    auto changed=windows;
    changed[u"appRules"_s] = uR"({"org.kde.dolphin":{"radius":7,"width":4}})"_s;
    image(changed,popup);
    if (scene.property("effectiveRadius").toInt()!=7) return 19;
    changed[u"skipTiled"_s] = false;
    changed[u"tiledRadius"_s] = 3;
    image(changed,popup,false,1);
    if (scene.property("effectiveRadius").toInt()!=3) return 20;
    changed=windows;
    changed[u"activeRadius"_s]=2;
    if (base==image(changed,popup)) return 2;
    changed=windows; changed[u"squircle"_s]=false;
    if (base==image(changed,popup)) return 3;
    for (const auto &layer : {u"Primary"_s,u"Second"_s,u"Outer"_s}) {
        changed=windows;
        changed[layer==u"Primary"_s ? u"outline"_s : u"active"_s+layer+u"Width"_s]=5;
        changed[u"active"_s+layer+u"Palette"_s]=false;
        changed[u"active"_s+layer+u"Color"_s]=u"#ff0000"_s;
        changed[u"active"_s+layer+u"Alpha"_s]=255;
        const auto outlined=image(changed,popup);
        if (base==outlined) return 5;
        changed[u"active"_s+layer+u"Gradient"_s]=true;
        changed[u"active"_s+layer+u"Color2"_s]=u"#00ff00"_s;
        if (outlined==image(changed,popup)) return 6;
    }
    auto glass=popup; glass[u"transparency"_s]=70;
    const auto transparent=image(windows,glass);
    if (transparent==base) return 7;
    glass[u"blur"_s]=true;
    if (transparent==image(windows,glass)) return 8;
    changed=windows; changed[u"inactiveRadius"_s]=3;
    if (base==image(changed,popup,true)) return 9;
    for (int state=1;state<=3;++state) {
        image(windows,popup,false,state);
        const bool fullscreen = state == 3;
        if (scene.property("effectiveRadius").toDouble() != (fullscreen ? 0 : 24)) return 21;
        changed=windows;
        changed[QStringList{u""_s,u"skipTiled"_s,u"skipMaximized"_s,u"skipFullscreen"_s}[state]] = !fullscreen;
        image(changed,popup,false,state);
        if (scene.property("effectiveRadius").toDouble() != (fullscreen ? 24 : 0)) return 10;
    }
    changed=windows; changed[u"exclusions"_s]=u"DOLPHIN"_s;
    image(changed,popup);
    if (scene.property("effectEligible").toBool()) return 11;
    image(windows,popup,false,0,2);
    if (scene.property("effectEligible").toBool()) return 12;
    changed=windows; changed[u"includePopups"_s]=true;
    image(changed,popup,false,0,2);
    if (!scene.property("effectEligible").toBool()) return 13;
    changed=windows; changed[u"activeRadius"_s]=40; changed[u"inactiveRadius"_s]=3; changed[u"duration"_s]=100;
    const auto focused=image(changed,popup);
    scene.replayFocus();
    app.processEvents();
    if (scene.grab().toImage()==focused) return 14;
    QEventLoop loop;
    QTimer::singleShot(160,&loop,&QEventLoop::quit); loop.exec();
    if (scene.grab().toImage()!=focused) return 15;
    scene.replayMotion(); app.processEvents();
    if (scene.grab().toImage()==focused) return 16;
    QTimer::singleShot(850,&loop,&QEventLoop::quit); loop.exec();
    if (scene.grab().toImage()!=focused) return 17;
    changed=windows; changed[u"activeRadius"_s]=100;
    changed[u"outline"_s]=20; changed[u"activeSecondWidth"_s]=20; changed[u"activeOuterWidth"_s]=20;
    scene.setState(changed,popup,false,0,0,u"sample"_s,3);
    if (scene.grab().isNull()) return 18;
    std::puts("Preview pixels: corners, squircle, three outline layers, gradients, blur, transparency, focus, window states, rules and motion passed.");
}
