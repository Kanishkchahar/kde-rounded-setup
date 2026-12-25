// Load the real effect KCM against a disposable home and desktop session.
#include <KCModuleLoader>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QTabWidget>
#include <QSlider>
#include <QTemporaryDir>
#include <QTimer>
using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QTemporaryDir home;
    if (!home.isValid())
        return 1;
    const auto path = home.path().toUtf8();
    qputenv("HOME", path);
    qputenv("PATH", QByteArray(path + ":" + qgetenv("PATH")));
    qputenv("XDG_CONFIG_HOME", path);
    qputenv("XDG_STATE_HOME", path);
    qputenv("XDG_CACHE_HOME", path);
    qputenv("XDG_DATA_HOME", path);
    qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nonexistent");
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("PYTHONDONTWRITEBYTECODE", "1");
    QFile theme(home.filePath(u"plasma-apply-desktoptheme"_s));
    if (!theme.open(QIODevice::WriteOnly))
        return 2;
    theme.write("#!/bin/sh\necho ' * default (current theme for this Plasma session)'\n");
    theme.close();
    theme.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
    QApplication app(argc, argv);
    const auto meta = KPluginMetaData::findPluginById(u"kwin/effects/configs"_s, u"kwin_shapecorners_config"_s);
    qInfo() << meta.fileName();
    if (!meta.isValid())
        return 3;
    QWidget parent;
    auto *module = KCModuleLoader::loadModule(meta, &parent);
    auto *form = module->widget();
    auto *tabs = form->findChild<QTabWidget *>(u"tabWidget"_s);
    auto *glass = form->findChild<QPushButton *>(u"Glass"_s);
    auto *radius = form->findChild<QDoubleSpinBox *>(u"kcfg_Size"_s);
    auto *check = form->findChild<QCheckBox *>(u"glassPopups"_s);
    auto *popup = form->findChild<QCheckBox *>(u"kcfg_IncludePopups"_s);
    if (!tabs || !glass || !check || !radius || !popup || !glass->isEnabled())
        return 4;
    QDir().mkpath(home.filePath(u"kde-rounded-setup"_s));
    QFile profiles(home.filePath(u"kde-rounded-setup/profiles.json"_s));
    if (!profiles.open(QIODevice::WriteOnly))
        return 12;
    profiles.write(
        R"({"Custom":{"radius":"small","accent":"#12ac42","advanced":{"duration":190,"activeRadius":15}}})");
    profiles.close();
    module->load();
    form->resize(715, 700);
    form->show();
    app.processEvents();
    qInfo() << tabs->count() << tabs->tabText(0) << "radius" << radius->value();
    if (tabs->count() < 5 || tabs->currentIndex() != 0)
        return 5;
    auto *duration = form->findChild<QDoubleSpinBox *>(u"kcfg_AnimationDuration"_s);
    form->findChild<QPushButton *>(u"loadProfile"_s)->click();
    if (duration->value() != 190 || radius->value() != 15)
        return 13;
    glass->click();
    if (duration->value() != 200)
        return 14;
    app.processEvents();
    if (!module->needsSave() || !check->isChecked() || radius->value() != 24)
        return 6;
    auto *transparency = form->findChild<QSlider *>(u"popupTransparency"_s);
    if (!transparency || transparency->value() != 16 || !transparency->isEnabled())
        return 16;
    transparency->setValue(63);
    popup->setChecked(true);
    if (argc > 1)
        form->grab().save(QString::fromLocal8Bit(argv[1]));
    module->save();
    app.processEvents();
    if (!QFile::exists(home.filePath(u"kde-rounded-setup/preset.json"_s)) || !popup->isChecked() ||
        !check->isChecked() || radius->value() != 24 || module->needsSave()) {
        for (auto *label : form->findChildren<QLabel *>())
            if (label->isVisible())
                qInfo() << label->text();
        qInfo() << popup->isChecked() << check->isChecked() << radius->value() << module->needsSave();
        return 7;
    }
    QFile saved(home.filePath(u"kde-rounded-setup/preset.json"_s));
    saved.open(QIODevice::ReadOnly);
    if (QJsonDocument::fromJson(saved.readAll()).object().value(u"transparency"_s).toInt() != 63)
        return 17;
    if (duration->value() != 200)
        return 15;
    module->defaults();
    if (check->isChecked() || popup->isChecked() || transparency->value() != 16 || transparency->isEnabled())
        return 8;
    module->load();
    if (!check->isChecked() || !popup->isChecked() || radius->value() != 24)
        return 9;
    if (transparency->value() != 63)
        return 18;
    check->click();
    if (!module->needsSave())
        return 10;
    module->load();
    if (!check->isChecked())
        return 11;
    qInfo() << "Combined settings passed";
    return 0;
}
