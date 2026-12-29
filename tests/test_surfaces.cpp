#include "SurfacePage.h"
#include "SettingsStyle.h"
#include <QProxyStyle>
#include <QApplication>
#include <QCheckBox>
#include <QSpinBox>
#include <QSlider>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QLabel>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QThread>
#include <QProcess>
#include <QDebug>
#include <QMessageBox>
#include <QTimer>
using namespace Qt::StringLiterals;
void write(const QString &path,const QByteArray &bytes) {QFile f(path);if(!f.open(QIODevice::WriteOnly))qFatal("Cannot write fixture");f.write(bytes);}
QByteArray read(const QString &path) {QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
int main(int argc,char **argv)
{
    QTemporaryDir home;
    for(const char *name:{"HOME","XDG_CONFIG_HOME","XDG_STATE_HOME","XDG_DATA_HOME","XDG_CACHE_HOME"})qputenv(name,home.path().toUtf8());
    qputenv("PATH",QByteArray(home.path().toUtf8()+":"+qgetenv("PATH")));qputenv("QT_QPA_PLATFORM","offscreen");qputenv("DBUS_SESSION_BUS_ADDRESS","unix:path=/nonexistent");
    QDir().mkpath(home.filePath(u"kde-rounded-setup"_s));
    if (!QFile::link(QString::fromUtf8(ROUNDED_SETUP_ROOT), home.filePath(u"kde-rounded-setup/runtime"_s)))
        return 99;
    QApplication app(argc, argv);
    // KDE assigns shortcuts dynamically. Hidden mnemonics must leave both
    // the switch layout and its painted label unchanged.
    {
        struct HideShortcuts : QProxyStyle {
            int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                          QStyleHintReturn *data) const override
            {
                return hint == SH_UnderlineShortcut ? 0 : QProxyStyle::styleHint(hint, option, widget, data);
            }
        } style;
        ShapeCorners::SettingSwitch toggle(u"Blur Plasma panels and popups"_s);
        toggle.setStyle(&style);
        const auto size = toggle.sizeHint();
        toggle.resize(size);
        const auto label = toggle.grab().toImage();
        toggle.setText(u"B&lur Plasma panels and popups"_s);
        if (toggle.shortcut().isEmpty() || toggle.sizeHint() != size || toggle.grab().toImage() != label)
            return 103;
    }
    if(qEnvironmentVariableIsSet("ROUNDED_TEST_DARK")) {
        QIcon::setThemeName(u"breeze-dark"_s);
        QPalette p;p.setColor(QPalette::Window,QColor("#23232b"));p.setColor(QPalette::WindowText,QColor("#eeeeef"));p.setColor(QPalette::Base,QColor("#292932"));p.setColor(QPalette::AlternateBase,QColor("#30303b"));p.setColor(QPalette::Text,QColor("#eeeeef"));p.setColor(QPalette::Button,QColor("#30303b"));p.setColor(QPalette::ButtonText,QColor("#eeeeef"));p.setColor(QPalette::Mid,QColor("#5c5968"));p.setColor(QPalette::Highlight,QColor("#b49cdd"));p.setColor(QPalette::HighlightedText,QColor("#21182e"));app.setPalette(p);
    }
    const QString state=home.path()+u"/kde-rounded-setup/"_s;QDir().mkpath(state);
    write(state+u"settings.json"_s,R"({"theme":"default","values":[]})");
    write(state+u"user-notifications.json"_s,QJsonDocument(QJsonObject{
        {u"separateStyle"_s,true},{u"target"_s,QString(state+u"settings.json"_s)}}).toJson());
    write(state+u"preset.json"_s,R"({"radius":"large","accent":"system","finish":"glass","transparency":16})");
    const QString theme=home.path()+u"/plasma/desktoptheme/Default-Rounded-Popups/"_s;
    QDir().mkpath(theme+u"dialogs"_s);
    QFile::copy(QString::fromUtf8(ROUNDED_SETUP_ROOT)+u"/assets/plasma/Default-Rounded-Popups/dialogs/background.svgz"_s,theme+u"dialogs/background.svgz"_s);
    const QString command=home.path()+u"/plasma-apply-desktoptheme"_s;
    write(command, R"SH(#!/bin/sh
if [ "$1" = --list-themes ]; then
    current=$(cat "$HOME/style" 2>/dev/null || echo Default-Rounded-Popups)
    echo " * $current (current theme for this Plasma session)"
else
    echo "$1" > "$HOME/style"
fi
)SH");
    QFile::setPermissions(command,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    const QString dbus=home.path()+u"/qdbus6"_s;
    write(dbus, R"(#!/bin/sh
if [ "$2" = /ShapeCornersEffect ] && [ -n "$OLD_EFFECT" ]; then
    echo 'get_window_titles()'
elif [ "$2" = /RoundedSetup ] && [ -z "$3" ]; then
    echo org.kde.roundedsetup.refreshRoundedStyles
elif [ "$3" = org.kde.kwin.Effects.isEffectLoaded ]; then
    kreadconfig6 --file "$HOME/kwinrc" --group Plugins --key kwin4_effect_shapecornersEnabled --default true
else
    echo true
fi
)");
    QFile::setPermissions(dbus,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner);
    QJsonObject windows{{u"activeRadius"_s,24},{u"inactiveRadius"_s,24},{u"squircle"_s,true},{u"squircleness"_s,0.55},{u"includePopups"_s,false},{u"outline"_s,0},{u"skipFullscreen"_s,true},{u"skipTiled"_s,false},{u"skipMaximized"_s,false}};
    ShapeCorners::SurfacePage page;page.reload(windows);page.resize(900,800);page.show();app.processEvents();
    auto button=[&](const QString &name){auto *b=page.findChild<QPushButton *>(name);if(!b)qFatal("Missing button");return b;};
    auto click=[&](const QString &name){button(name)->click();app.processEvents();};
    auto finish=[&]{QElapsedTimer timer;timer.start();while(page.busy() && timer.elapsed()<15000){app.processEvents();QThread::msleep(5);}app.processEvents();return !page.busy();};
    auto *sample = page.findChild<QWidget *>(u"surfacePreview"_s);
    const auto initialSample = sample->grab().toImage();
    auto alternate = windows;
    alternate[u"inactiveOutline"_s] = 7;
    alternate[u"inactivePrimaryColor"_s] = u"#ee3322"_s;
    page.reload(alternate);
    if (initialSample == sample->grab().toImage()) return 80;
    page.reload(windows);
    auto *live = page.findChild<QCheckBox *>(u"surfaceLive"_s);
    auto *slider = page.findChild<QSlider *>(u"surfaceSlider"_s);
    auto *amount = page.findChild<QSpinBox *>(u"surfaceAmount"_s);
    if (!live || !live->isChecked() || !slider || !amount || amount->value()!=24) return 30;
    // A loaded applet alone cannot apply styles after a global theme reset.
    const auto activeCommand = read(command);
    write(command, "#!/bin/sh\necho ' * default (current theme for this Plasma session)'\n");
    page.reload(windows);
    for (const auto &tab : {u"surfaceTab1"_s, u"surfaceTab2"_s}) {
        click(tab);
        const auto *warning = page.findChild<QLabel *>(u"surfaceChanges"_s);
        if (live->isEnabled() || !warning || !warning->isVisible() ||
            !warning->text().contains(u"Default Rounded Popups"_s)) return 62;
    }
    if (!button(u"surfaceRepair"_s)->isVisible()) return 64;
    write(command, activeCommand);
    click(u"surfaceRepair"_s);
    if (!finish() || !live->isEnabled() || !read(theme+u"plasmarc"_s).contains("enabled=false")) return 65;
    const auto applet = state + u"user-notifications.json"_s;
    if (!QFile::rename(applet, applet + u".bak"_s)) return 66;
    qputenv("OLD_EFFECT", "1");
    page.reload(windows);
    qunsetenv("OLD_EFFECT");
    auto *status = page.findChild<QLabel *>(u"surfaceStatus"_s);
    if (!status || !status->text().contains(u"Sign out"_s)) return 76;
    page.reload(windows);
    if (status->text().contains(u"Sign out"_s)) return 77;
    if (!button(u"surfaceTab1"_s)->text().contains(u"shared"_s) ||
        !button(u"surfaceTab1"_s)->toolTip().contains(u"optional"_s) ||
        button(u"surfaceTab1"_s)->shortcut() != QKeySequence(u"Alt+2"_s)) return 78;
    click(u"surfaceCorner2"_s);
    if (argc > 1) {
        if (auto *focused = page.focusWidget()) focused->clearFocus();
        page.grab().save(QString::fromLocal8Bit(argv[1]) + u"-shared.png"_s);
    }
    QElapsedTimer debounce;
    debounce.start();
    while (debounce.elapsed() < 450) { app.processEvents(); QThread::msleep(5); }
    if (live->isVisible() || page.busy() || !page.changed() || !button(u"surfaceApply"_s)->isEnabled()) return 67;
    click(u"surfaceApply"_s);
    if (!finish() || page.changed()) return 68;
    click(u"surfaceTab1"_s);
    if (!button(u"surfaceCorner2"_s)->isChecked() || live->isEnabled()) return 69;
    click(u"surfaceCorner0"_s);
    if (page.changed() || button(u"surfaceApply"_s)->isEnabled()) return 70;
    if (!QFile::rename(applet + u".bak"_s, applet)) return 71;
    click(u"surfaceTab0"_s);
    if (!live->isEnabled() || !live->isChecked()) return 63;
    write(command, activeCommand);
    page.reload(windows);
    live->click();
    if(page.changed() || button(u"surfaceApply"_s)->isEnabled())return 1;
    if (button(u"surfaceFinish0"_s)->isVisible()) return 28;
    auto *fullscreen = page.findChild<QCheckBox *>(u"surfaceFullscreen"_s);
    if (!fullscreen || !fullscreen->isVisible() || fullscreen->isChecked()) return 72;
    fullscreen->click();
    click(u"surfaceApply"_s);
    if (!finish() || page.changed() || !read(home.path()+u"/kwinrc"_s).contains("DisableRoundFullScreen=false")) return 73;
    page.defaults();
    if (fullscreen->isChecked() || !page.changed()) return 74;
    click(u"surfaceApply"_s);
    if (!finish() || page.changed() || !read(home.path()+u"/kwinrc"_s).contains("DisableRoundFullScreen=true")) return 75;
    click(u"surfaceCorner1"_s);if(!page.changed())return 2;
    click(u"surfaceUndo"_s); if (page.changed()) return 60;
    click(u"surfaceRedo"_s); if (!page.changed()) return 61;
    auto *preview=page.findChild<QWidget *>(u"surfacePreview"_s);page.grab();
    if(preview->property("effectiveRadius").toDouble()!=12)return 3;
    if (!preview->accessibleName().contains(u"unfocused"_s)) return 79;
    click(u"surfaceCompare0"_s);page.grab();if(preview->property("effectiveRadius").toDouble()!=24)return 4;
    click(u"surfaceTab1"_s);click(u"surfaceFinish0"_s);click(u"surfaceCorner0"_s);
    if (!button(u"surfaceFinish0"_s)->isVisible()) return 29;
    const auto popupBefore=read(theme+u"dialogs/background.svgz"_s);
    click(u"surfaceApply"_s);if(!finish())return 5;
    if(read(theme+u"dialogs/background.svgz"_s)!=popupBefore)return 6;
    if(!page.changed() || button(u"surfaceApply"_s)->isEnabled())return 7; // Window draft survives.
    const auto notification=read(theme+u"dialogs/rounded-notification.svgz"_s);if(notification.isEmpty())return 8;
    click(u"surfaceTab2"_s);click(u"surfaceCorner1"_s);click(u"surfaceApply"_s);if(!finish())return 9;
    if(read(theme+u"dialogs/rounded-notification.svgz"_s)!=notification)return 10;
    click(u"surfaceTab0"_s);click(u"surfaceApply"_s);if(!finish() || page.changed())return 11;
    if(read(theme+u"dialogs/rounded-notification.svgz"_s)!=notification)return 12;
    if(!read(home.path()+u"/kwinrc"_s).contains("Size=12"))return 13;
    click(u"surfaceCorner2"_s);click(u"surfaceReset"_s);if(page.changed())return 14;
    // Failed activation must retain the draft and restore the previous files and settings.
    click(u"surfaceTab1"_s);click(u"surfaceCorner2"_s);
    const auto record=read(state+u"surfaces.json"_s);
    write(command,"#!/bin/sh\nif [ \"$1\" = --list-themes ]; then echo ' * Default-Rounded-Popups (current theme for this Plasma session)'; else exit 1; fi\n");
    click(u"surfaceApply"_s);if(!finish() || !page.changed())return 15;
    if(read(state+u"surfaces.json"_s)!=record || read(theme+u"dialogs/rounded-notification.svgz"_s)!=notification)return 16;
    click(u"surfaceReset"_s);
    click(u"surfaceTab0"_s);
    click(u"surfaceCorner3"_s);
    if (!button(u"surfaceCorner3"_s)->isChecked() || !page.changed()) return 20;
    click(u"surfaceReset"_s);
    if (button(u"surfaceCorner3"_s)->isChecked()) return 21;
    click(u"surfaceCorner3"_s);
    click(u"surfaceTab2"_s);
    if (button(u"surfaceCorner3"_s)->text() != u"Round"_s) return 22;
    const auto popup = read(theme+u"dialogs/background.svgz"_s);
    click(u"surfaceTab0"_s);
    click(u"surfaceApply"_s);
    if (!finish() || page.changed()) return 23;
    const auto config = read(home.path()+u"/kwinrc"_s);
    for (const auto *entry : {"Size=24", "InactiveCornerRadius=24", "UseSquircleShape=false",
                              "OutlineThickness=3", "InactiveOutlineThickness=3",
                              "ActiveOutlineAlpha=255", "InactiveOutlineAlpha=204",
                              "DisableOutlineTile=false",
                              "ActiveOutlinePalette=12", "InactiveOutlinePalette=12",
                              "MarkWindowsTranslucent=true"})
        if (!config.contains(entry)) return 24;
    if (read(theme+u"dialogs/background.svgz"_s)!=popup ||
        read(theme+u"dialogs/rounded-notification.svgz"_s)!=notification) return 25;
    QProcess reader;
    reader.start(u"python3"_s, {QString::fromUtf8(ROUNDED_SETUP_ROOT)+u"/scripts/effect-controls.py"_s, u"read"_s});
    if (!reader.waitForFinished() || reader.exitCode() != 0) return 26;
    auto installed = QJsonDocument::fromJson(reader.readAllStandardOutput()).object();
    if (argc > 1) {
        // Match the normal first-install window modes in documentation captures.
        installed[u"skipMaximized"_s] = false;
        installed[u"skipTiled"_s] = false;
    }
    page.reload(installed);
    if (!button(u"surfaceCorner3"_s)->isChecked() || page.changed()) return 27;
    write(command,"#!/bin/sh\necho ' * Default-Rounded-Popups (current theme for this Plasma session)'\n");
    live->click();
    auto settle = [&] {
        QElapsedTimer timer;
        timer.start();
        while ((page.changed() || page.busy()) && timer.elapsed()<5000) {
            app.processEvents();
            QThread::msleep(5);
        }
        return !page.changed() && !page.busy();
    };
    slider->setValue(30);
    slider->setValue(37);
    if (amount->value()!=37 || page.busy()) return 31;
    click(u"surfaceTab1"_s);
    click(u"surfaceFinish1"_s);
    amount->setValue(33);
    if (!settle() || !read(home.path()+u"/kwinrc"_s).contains("Size=37")) return 32;
    if (QJsonDocument::fromJson(read(state+u"surfaces.json"_s)).object().value(u"notifications"_s)
            .toObject().value(u"transparency"_s).toInt()!=33) return 33;
    click(u"surfaceTab0"_s);
    click(u"surfaceCompare0"_s);
    page.grab();
    if (preview->property("effectiveRadius").toInt()!=24) return 34;
    click(u"surfaceReset"_s);
    if (!settle() || !read(home.path()+u"/kwinrc"_s).contains("Size=24")) return 35;
    // A second edit while the helper runs must supersede its result.
    slider->setValue(41);
    page.applyCurrent();
    if (!page.busy()) return 36;
    slider->setValue(17);
    if (!settle() || !read(home.path()+u"/kwinrc"_s).contains("Size=17")) return 37;
    click(u"surfaceReset"_s);
    if (!settle() || !read(home.path()+u"/kwinrc"_s).contains("Size=24")) return 38;
    auto *master = page.findChild<QCheckBox *>(u"surfaceMaster"_s);
    if (!master || !master->isChecked()) return 39;
    master->click();
    if (!finish() || master->isChecked() || slider->isEnabled() || live->isEnabled() ||
        !QFile::exists(state+u"paused.json"_s)) return 40;
    if (argc>1) page.grab().save(QString::fromLocal8Bit(argv[1])+u"-off.png"_s);
    master->click();
    if (!finish() || !master->isChecked() || !slider->isEnabled() || !live->isEnabled() ||
        QFile::exists(state+u"paused.json"_s) || amount->value()!=24) return 41;
    if(argc>1){
        const auto prefix = QString::fromLocal8Bit(argv[1]);
        if (auto *focused = page.focusWidget()) focused->clearFocus();
        page.resize(1040, 780);
        app.processEvents();
        live->setChecked(false);
        click(u"surfaceCorner0"_s);
        page.grab().save(prefix+u"-before.png"_s);
        for (int px = 0; px <= 36; ++px) {
            slider->setValue(px);
            app.processEvents();
            page.grab().save(prefix+u"-frame%1.png"_s.arg(px, 2, 10, u'0'));
        }
        click(u"surfaceCorner3"_s);
        click(u"surfaceReset"_s);
        live->setChecked(true);
        app.processEvents();
        page.grab().save(QString::fromLocal8Bit(argv[1])+u"-launcher.png"_s);
        page.resize(760, 700);
        page.grab().save(QString::fromLocal8Bit(argv[1])+u"-launcher-compact.png"_s);
        page.resize(900, 800);
        live->setChecked(false);
        for(int i=0;i<3;++i){click(u"surfaceTab"_s+QString::number(i));page.defaults();if(i==1){click(u"surfaceCorner1"_s);click(u"surfaceFinish0"_s);}app.processEvents();page.grab().save(QString::fromLocal8Bit(argv[1])+QString::number(i)+u".png"_s);}
        page.resize(760,700);page.grab().save(QString::fromLocal8Bit(argv[1])+u"-compact.png"_s);
    }
    live->setChecked(false);
    windows[u"activeRadius"_s]=29;page.reload(windows);click(u"surfaceTab0"_s);
    if(page.changed() || button(u"surfaceCorner2"_s)->isChecked())return 17;
    click(u"surfaceCorner1"_s);
    QTimer::singleShot(0,[&]{if(auto *dialog=qobject_cast<QMessageBox *>(app.activeModalWidget()))dialog->button(QMessageBox::Cancel)->click();});
    page.close();if(!page.isVisible() || !page.changed())return 18;
    QTimer::singleShot(0,[&]{if(auto *dialog=qobject_cast<QMessageBox *>(app.activeModalWidget()))dialog->button(QMessageBox::Discard)->click();});
    page.close();if(page.isVisible() || page.changed())return 19;
    qInfo()<<"Category previews, draft isolation, scoped Apply, rollback, reset and custom-value preservation passed";
}
