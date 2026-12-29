// Load the real effect KCM against a disposable home and desktop session.
#include <KCModuleLoader>
#include <KCMultiDialog>
#include <QScreen>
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
#include <QSpinBox>
#include <QScrollArea>
#include <QListWidget>
#include <QLineEdit>
#include <QTableWidget>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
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
    // Test realistic device pixels even at 2x, plus a manual narrow resize below.
    QFile screen(home.filePath(u"display.json"_s));
    if (!screen.open(QIODevice::WriteOnly)) return 82;
    screen.write(R"({"screens":[{"name":"Desktop","width":1920,"height":1080,"logicalDpi":96,"logicalBaseDpi":96,"dpr":1}]})");
    screen.close();
    qputenv("QT_QPA_PLATFORM", QByteArray("offscreen:configfile=").append(screen.fileName().toUtf8()));
    qputenv("PYTHONDONTWRITEBYTECODE", "1");
    QFile theme(home.filePath(u"plasma-apply-desktoptheme"_s));
    if (!theme.open(QIODevice::WriteOnly))
        return 2;
    theme.write(R"SH(#!/bin/sh
if [ "$1" = --list-themes ]; then
    echo " * $(cat "$HOME/style" 2>/dev/null || echo default) (current theme for this Plasma session)"
else
    echo "$1" > "$HOME/style"
fi
)SH");
    theme.close();
    theme.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
    QDir().mkpath(home.filePath(u"kde-rounded-setup"_s));
    if (!QFile::link(QString::fromUtf8(ROUNDED_SETUP_ROOT), home.filePath(u"kde-rounded-setup/runtime"_s)))
        return 99;
    QApplication app(argc, argv);
    if (qEnvironmentVariableIsSet("ROUNDED_TEST_DARK")) {
        QIcon::setThemeName(u"breeze-dark"_s);
        QPalette dark;
        dark.setColor(QPalette::PlaceholderText, QColor("#acabb5"));
        dark.setColor(QPalette::Window, QColor("#202126"));
        dark.setColor(QPalette::WindowText, QColor("#eeeeef"));
        dark.setColor(QPalette::Base, QColor("#18191e"));
        dark.setColor(QPalette::AlternateBase, QColor("#2c2d34"));
        dark.setColor(QPalette::Text, QColor("#eeeeef"));
        dark.setColor(QPalette::Button, QColor("#30313a"));
        dark.setColor(QPalette::ButtonText, QColor("#eeeeef"));
        dark.setColor(QPalette::Highlight, QColor("#8c72ba"));
        dark.setColor(QPalette::HighlightedText, Qt::white);
        app.setPalette(dark);
    }
    const auto meta = KPluginMetaData::findPluginById(u"kwin/effects/configs"_s, u"kwin_shapecorners_config"_s);
    qInfo() << meta.fileName();
    if (!meta.isValid())
        return 3;
    // Exercise KDE's outer scroll area as well as the module's own layouts.
    // A standalone form cannot detect a clipped launch in System Settings.
    {
        KCMultiDialog dialog;
        if (!dialog.addModule(meta)) return 70;
        dialog.resize(604, 766);
        dialog.show();
        const auto fits = [&](const QString &name) {
            QEventLoop settle;
            QTimer::singleShot(40, &settle, &QEventLoop::quit);
            settle.exec();
            if (argc > 1)
                dialog.grab().save(QString::fromLocal8Bit(argv[1]) + name + u".png"_s);
            for (auto *area : dialog.findChildren<QScrollArea *>()) {
                if (area->isVisible() && area->horizontalScrollBar()->maximum() > 0) {
                    qWarning() << name << "horizontal overflow" << area->objectName();
                    return false;
                }
            }
            return true;
        };
        if (!fits(u"-simple"_s)) return 71;
        const auto available = dialog.screen()->availableGeometry().size();
        if (dialog.width() < qMin(1000, available.width() - 32) ||
            dialog.height() < qMin(840, available.height() - 64)) return 72;
        auto *more = dialog.findChild<QPushButton *>(u"surfaceMore"_s);
        auto *picker = dialog.findChild<QComboBox *>(u"compactNavigation"_s);
        auto *sections = dialog.findChild<QListWidget *>(u"settingsNavigation"_s);
        auto *preview = dialog.findChild<QCheckBox *>(u"showAdvancedPreview"_s);
        auto *viewport = dialog.findChild<QScrollArea *>(u"sharedPreviewViewport"_s);
        if (!more || !picker || !sections || !preview || !viewport) return 73;
        more->click();
        auto *expand = dialog.findChild<QPushButton *>(u"expandPreview"_s);
        if (!expand || !dialog.findChild<QLineEdit *>(u"advancedSearch"_s)) return 78;
        bool opened = false;
        QTimer::singleShot(0, [&] {
            auto *modal = app.activeModalWidget();
            if (modal && modal != &dialog) {
                opened = modal->findChild<QWidget *>(u"previewScene"_s);
                modal->close();
            }
        });
        expand->click();
        if (!opened) return 79;
        for (int i = 0; i < sections->count(); ++i) {
            sections->setCurrentRow(i);
            if (!fits(u"-details"_s + QString::number(i)) || picker->currentIndex() != i) return 74;
            if (i == 2) {
                auto *moreBorders = dialog.findChild<QToolButton *>(u"advanced_outlineTab"_s);
                auto *layers = dialog.findChild<QToolButton *>(u"extraOutlineLayers"_s);
                if (!moreBorders || !layers) return 99;
                moreBorders->click();
                layers->click();
                auto *tabs = dialog.findChild<QTabWidget *>(u"tabWidget"_s);
                auto *area = qobject_cast<QScrollArea *>(tabs->currentWidget());
                if (!area || !fits(u"-borders"_s)) return 100;
                area->ensureWidgetVisible(layers, 0, area->viewport()->height() / 2);
                if (!fits(u"-outlines"_s) || layers->visibleRegion().isEmpty()) return 101;
                const auto wideSize = dialog.size();
                dialog.resize(610, 760);
                if (!fits(u"-compact-borders"_s)) return 102;
                layers->click();
                moreBorders->click();
                dialog.resize(wideSize);
            }
            if (i == 4) {
#ifdef ROUNDED_PLASMA_BLUR
                auto *covered = dialog.findChild<QCheckBox *>(u"kcfg_SkipCoveredWindows"_s);
                if (!covered || !covered->isVisible() || covered->isChecked()) return 103;
#endif
                for (auto key : {u"RoundNormalWindows"_s, u"RoundOverviewPreviews"_s, u"RoundPresentWindows"_s,
                                 u"RoundDesktopGrid"_s, u"RoundDuringAnimations"_s}) {
                    auto *toggle = dialog.findChild<QCheckBox *>(u"kcfg_"_s + key);
                    if (!toggle || !toggle->isVisible()) return 96;
                }
            }
        }
        dialog.resize(610, 760);
        for (int i = 0; i < picker->count(); ++i) {
            picker->setCurrentIndex(i);
            if (!fits(u"-narrow"_s+QString::number(i))) return 108;
            auto *tabs = dialog.findChild<QTabWidget *>(u"tabWidget"_s);
            for (auto *toggle : tabs->currentWidget()->findChildren<QToolButton *>()) {
                if (!toggle->property("disclosure").toBool()) continue;
                toggle->click();
                if (!fits(u"-expanded"_s+QString::number(i))) return 109;
                toggle->click();
            }
        }
        picker->setCurrentIndex(0);
        if (!fits(u"-narrow"_s) || sections->isVisible() || !picker->isVisible() ||
            sections->currentRow() != 0) return 75;
        auto *tour = dialog.findChild<QPushButton *>(u"matchDemo"_s);
        auto *view = dialog.findChild<QScrollArea *>(u"appearanceScroll"_s);
        if (!tour || !view) return 90;
        if (tour->mapTo(view->viewport(), QPoint(tour->width(), 0)).x() > view->viewport()->width()) {
            fprintf(stderr, "demo right %d, viewport %d, content %d, minhint %d, min %d, scrollbar %d\n",
                tour->mapTo(view->viewport(), QPoint(tour->width(), 0)).x(), view->viewport()->width(),
                view->widget()->width(), view->widget()->minimumSizeHint().width(),
                view->widget()->minimumWidth(), view->horizontalScrollBar()->maximum());
            return 91;
        }
        preview->click();
        if (viewport->isVisible()) return 76;
        dialog.findChild<QPushButton *>(u"backToSimple"_s)->click();
        if (!fits(u"-stacked"_s) || dialog.width() != 610) return 77;
        auto *card = dialog.findChild<QWidget *>(u"previewCard"_s);
        auto *controls = dialog.findChild<QWidget *>(u"controlCard"_s);
        if (!card || !controls || card->mapTo(&dialog, QPoint(0, card->height())).y() >
                controls->mapTo(&dialog, QPoint()).y()) return 97;
        dialog.resize(1024, 760);
        auto *links = dialog.findChild<QWidget *>(u"surfaceNavigation"_s);
        if (!fits(u"-wide-again"_s) || !card->isVisible() || !links ||
            card->mapTo(&dialog, QPoint()).x() < links->mapTo(&dialog, QPoint(links->width(),0)).x() ||
            card->mapTo(&dialog, QPoint(0,card->height())).y() > controls->mapTo(&dialog, QPoint()).y()) return 98;
        auto *blurLink = dialog.findChild<QPushButton *>(u"surfaceBlur"_s);
        if (!blurLink || !blurLink->isVisible()) return 106;
        blurLink->click();
        if (!fits(u"-blur"_s) || !dialog.findChild<QCheckBox *>(u"popupBlur"_s)->isVisible() ||
            !dialog.findChild<QCheckBox *>(u"windowBlur"_s)->isVisible()) return 107;
        sections->setCurrentRow(0);
    }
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
    if(!form->findChild<QWidget *>(u"detailedSettings"_s)->isHidden())return 57;
    auto *simpleMore=form->findChild<QPushButton *>(u"surfaceMore"_s);
    if(!simpleMore) return 56;
    simpleMore->click();
    form->setMinimumSize(820,640);
    form->setParent(&parent, Qt::Widget);
    auto *hostLayout = parent.layout();
    if (!hostLayout) hostLayout = new QVBoxLayout(&parent);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->addWidget(form);
    parent.resize(1000, 780);
    parent.show();
    form->show();
    app.processEvents();
    qInfo() << tabs->count() << tabs->tabText(0) << "radius" << radius->value();
    if (tabs->count() < 5 || tabs->currentIndex() != 0)
        return 5;
    auto *navigation = form->findChild<QListWidget *>(u"settingsNavigation"_s);
    auto *search = form->findChild<QLineEdit *>(u"windowSearch"_s);
    auto *windows = form->findChild<QTableWidget *>(u"currentWindowList"_s);
    auto *match = form->findChild<QPushButton *>(u"matchInactiveCorners"_s);
    auto *inactiveRadius = form->findChild<QDoubleSpinBox *>(u"kcfg_InactiveCornerRadius"_s);
    auto *previewState = form->findChild<QComboBox *>(u"previewWindowState"_s);
    if (!navigation || navigation->count() != 7 || !search || !windows || !match || !previewState)
        return 25;
    navigation->setCurrentRow(1);
    if (tabs->currentIndex() != 1) return 26;
    radius->setValue(32);
    inactiveRadius->setValue(15);
    match->click();
    if (inactiveRadius->value() != 32) return 27;
    windows->setRowCount(2);
    windows->setItem(0, 0, new QTableWidgetItem(u"org.kde.dolphin"_s));
    windows->setItem(1, 0, new QTableWidgetItem(u"kitty"_s));
    search->setText(u"DOLPHIN"_s);
    if (windows->isRowHidden(0) || !windows->isRowHidden(1)) return 28;
    search->clear();
    if (windows->isRowHidden(1)) return 29;
    windows->setItem(0, 2, new QTableWidgetItem(u"Documents folder"_s));
    windows->setCurrentCell(0, 2);
    form->findChild<QPushButton *>(u"includeButton"_s)->click();
    auto *included = form->findChild<QListWidget *>(u"InclusionList"_s);
    if (included->count() != 1 || included->item(0)->text() != u"org.kde.dolphin"_s) return 34;
    included->setCurrentRow(0);
    form->findChild<QPushButton *>(u"deleteIncludeButton"_s)->click();
    navigation->setCurrentRow(0);
    previewState->setCurrentIndex(1);
    if (!form->findChild<QLabel *>(u"appearanceSummary"_s)->text().contains(u"32"_s)) return 30;
    previewState->setCurrentIndex(0);
    auto *duration = form->findChild<QDoubleSpinBox *>(u"kcfg_AnimationDuration"_s);
    form->findChild<QPushButton *>(u"loadProfile"_s)->click();
    if (duration->value() != 190 || radius->value() != 15)
        return 13;
    auto activate=[&](const QString &name,int index) {
        auto *box=form->findChild<QComboBox *>(name);
        if(!box) return false;
        box->setCurrentIndex(index);
        QMetaObject::invokeMethod(box,"activated",Q_ARG(int,index));
        app.processEvents();
        return true;
    };
    auto *advancedCorners=form->findChild<QToolButton *>(u"advanced_roundnessTab"_s);
    auto *previewOptions=form->findChild<QToolButton *>(u"showPreviewOptions"_s);
    if(!advancedCorners || advancedCorners->isChecked() || !previewOptions || previewOptions->isChecked()) return 45;
    form->findChild<QCheckBox *>(u"easySameCorners"_s)->click();
    // Link both radii explicitly before using a simple preset.
    if(!form->findChild<QCheckBox *>(u"easySameCorners"_s)->isChecked()) form->findChild<QCheckBox *>(u"easySameCorners"_s)->click();
    if(!activate(u"easyCornerStyle"_s,2) || radius->value()!=18 || inactiveRadius->value()!=18) return 46;
    if(!activate(u"easyBorderStyle"_s,3) || form->findChild<QDoubleSpinBox *>(u"kcfg_OutlineThickness"_s)->value()!=4) return 48;
    if(!activate(u"easyBorderStyle"_s,0) || form->findChild<QDoubleSpinBox *>(u"kcfg_OutlineThickness"_s)->value()!=0) return 49;
    if(!activate(u"easyFocusAnimation"_s,2) || duration->value()!=300) return 50;
    if(!activate(u"easyFocusAnimation"_s,3) ||
       !form->findChild<QToolButton *>(u"advanced_performancePage"_s)->isChecked() ||
       !duration->isVisibleTo(tabs->widget(4))) return 110;
    form->findChild<QToolButton *>(u"advanced_performancePage"_s)->setChecked(false);
    if(!activate(u"easyCornerStyle"_s,4) || !advancedCorners->isChecked()) return 51;
    advancedCorners->setChecked(false);
    radius->setValue(29); app.processEvents();
    if(form->findChild<QComboBox *>(u"easyCornerStyle"_s)->currentIndex()!=4 || radius->value()!=29) return 52;
    auto *picker=form->findChild<QComboBox *>(u"easyAppPicker"_s);
    picker->setCurrentIndex(0);
    form->findChild<QPushButton *>(u"easyExcludeApp"_s)->click();
    auto *exceptions=form->findChild<QListWidget *>(u"easyExcludedApps"_s);
    if(exceptions->count()!=1 || exceptions->item(0)->text()!=u"org.kde.dolphin"_s) return 53;
    exceptions->setCurrentRow(0);
    form->findChild<QPushButton *>(u"easyRemoveException"_s)->click();
    if(exceptions->count()!=0) return 54;
    previewOptions->setChecked(true); app.processEvents();
    if(!previewState->isVisible()) return 55;
    previewOptions->setChecked(false);
    glass->click();
    if (duration->value() != 0)
        return 14;
    app.processEvents();
    if (!module->needsSave() || !check->isChecked() || radius->value() != 24)
        return 6;
    auto *transparency = form->findChild<QSlider *>(u"popupTransparency"_s);
    if (!transparency || transparency->value() != 16 || !transparency->isEnabled())
        return 16;
    auto *percent = form->findChild<QSpinBox *>(u"transparencyPercent"_s);
    auto *blur = form->findChild<QCheckBox *>(u"popupBlur"_s);
    auto *light = form->findChild<QPushButton *>(u"lightweightWindows"_s);
    if (!percent || !blur || !light || !form->findChild<QScrollArea *>(u"appearanceScroll"_s))
        return 19;
    radius->setValue(31);
    duration->setValue(200);
    light->click();
    if (radius->value() != 31 || duration->value() != 0 || !module->needsSave())
        return 20;
    glass->click();
    auto *primary = form->findChild<QGroupBox *>(u"primaryOutline"_s);
    auto *thickness = form->findChild<QDoubleSpinBox *>(u"kcfg_OutlineThickness"_s);
    if (!primary || !thickness || !thickness->isVisibleTo(primary) || thickness->value() != 3) return 31;
    primary->setChecked(false);
    if (thickness->isVisibleTo(primary)) return 32;
    primary->setChecked(true);
    if (!thickness->isVisibleTo(primary)) return 33;
    percent->setValue(63);
    if (transparency->value() != 63)
        return 21;
    transparency->setValue(62);
    if (percent->value() != 62)
        return 22;
    transparency->setValue(63);
    auto *windowBlur = form->findChild<QCheckBox *>(u"windowBlur"_s);
    if (!windowBlur) return 89;
    windowBlur->setChecked(true);
    blur->setChecked(true);
    popup->setChecked(true);
    app.processEvents();
    auto *scene = form->findChild<QWidget *>(u"previewScene"_s);
    auto *geometry = form->findChild<QComboBox *>(u"previewGeometry"_s);
    auto *compare = form->findChild<QCheckBox *>(u"compareSaved"_s);
    if (!scene || !geometry || !compare) return 36;
    geometry->setCurrentIndex(1);
    auto *squareTiles = form->findChild<QCheckBox *>(u"kcfg_DisableRoundTile"_s);
    if (!squareTiles || squareTiles->isChecked() || scene->property("effectiveRadius").toDouble() != 24) return 83;
    squareTiles->setChecked(true);
    app.processEvents();
    if (scene->property("effectiveRadius").toDouble() != 0) return 37;
    squareTiles->setChecked(false);
    geometry->setCurrentIndex(0);
    compare->setChecked(true);
    const auto savedRadius = scene->property("effectiveRadius").toDouble();
    compare->setChecked(false);
    if (scene->property("effectiveRadius").toDouble() == savedRadius) return 38;
    const int revision = scene->property("revision").toInt();
    auto *outline = form->findChild<QDoubleSpinBox *>(u"kcfg_OutlineThickness"_s);
    const double previousOutline = outline->value();
    outline->setValue(previousOutline == 2 ? 1 : 2);
    app.processEvents();
    if (scene->property("revision").toInt() == revision) return 39;
    outline->setValue(previousOutline);
    app.processEvents();
    bool reviewed = false;
    QTimer::singleShot(0,[&] {
        auto *dialog = app.activeModalWidget();
        auto *table = dialog ? dialog->findChild<QTableWidget *>(u"pendingChangesTable"_s) : nullptr;
        if (table) for (int row = 0; row < table->rowCount(); ++row)
            if (table->item(row,0)->text().contains(u"transparency"_s) && table->item(row,2)->text() == u"63"_s)
                reviewed = true;
        if (dialog) dialog->close();
    });
    form->findChild<QPushButton *>(u"reviewChanges"_s)->click();
    if (!reviewed) return 40;
    if (QFile::exists(home.filePath(u"kde-rounded-setup/preset.json"_s))) return 41;
    if (argc > 1) {
        const auto destination = QString::fromLocal8Bit(argv[1]);
        for (int section = 0; section < navigation->count(); ++section) {
            navigation->setCurrentRow(section);
            app.processEvents();
            if (!scene->isVisible()) return 42;
            form->grab().save(destination + QString::number(section) + u".png"_s);
        }
        navigation->setCurrentRow(0);
        parent.resize(820, 660);
        QEventLoop settle;
        QTimer::singleShot(50,&settle,&QEventLoop::quit);
        settle.exec();
        if (form->width() > 820 || form->height() > 660) {
            fprintf(stderr,"form=%dx%d min=%dx%d hint=%dx%d parent=%dx%d min=%dx%d\n",
                    form->width(),form->height(),form->minimumWidth(),form->minimumHeight(),
                    form->minimumSizeHint().width(),form->minimumSizeHint().height(),
                    parent.width(),parent.height(),parent.minimumWidth(),parent.minimumHeight());
            fprintf(stderr,"parentMatch=%d isWindow=%d layoutCount=%d layoutMatch=%d\n",form->parentWidget()==&parent,form->isWindow(),hostLayout->count(),parent.layout()==hostLayout);
            return 35;
        }
        if (scene->mapToGlobal(QPoint(0,scene->height())).y() > form->findChild<QCheckBox *>(u"compareSaved"_s)->mapToGlobal(QPoint(0,0)).y()) return 43;
        auto *previewViewport = form->findChild<QWidget *>(u"sharedPreviewViewport"_s);
        if (previewViewport->mapToGlobal(QPoint(0,previewViewport->height())).y() > tabs->mapToGlobal(QPoint(0,0)).y()) return 44;
        form->grab().save(destination + u"-compact.png"_s);
        parent.resize(1000, 780);
        app.processEvents();
        form->grab().save(destination);
    }
    auto *ruleId = form->findChild<QComboBox *>(u"ruleAppId"_s);
    auto *ruleRadius = form->findChild<QSpinBox *>(u"ruleRadius"_s);
    if (!ruleId || !ruleRadius) return 80;
    ruleId->setCurrentText(u"Org.KDE.Dolphin"_s);
    ruleRadius->setValue(11);
    form->findChild<QPushButton *>(u"setAppRule"_s)->click();
    form->findChild<QComboBox *>(u"tooltipRadius"_s)->setCurrentIndex(1);
    module->save();
    if (form->findChild<QComboBox *>(u"tooltipRadius"_s)->currentIndex()!=1 ||
        !form->findChild<QLineEdit *>(u"kcfg_AppRules"_s)->text().contains(u"org.kde.dolphin"_s))
        return 81;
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
    if (!saved.open(QIODevice::ReadOnly)) return 24;
    if (QJsonDocument::fromJson(saved.readAll()).object().value(u"transparency"_s).toInt() != 63)
        return 17;
    if (duration->value() != 0 || !blur->isChecked())
        return 15;
    glass->click();
    if (!form->findChild<QLineEdit *>(u"kcfg_AppRules"_s)->text().contains(u"org.kde.dolphin"_s))
        return 82;
    auto *demo = form->findChild<QPushButton *>(u"matchDemo"_s);
    if (!demo) return 89;
    demo->click();
    if (!windowBlur->isChecked() || blur->isChecked() || radius->value() != 20 ||
        inactiveRadius->value() != 20 || duration->value() != 180 ||
        !form->findChild<QLineEdit *>(u"kcfg_AppRules"_s)->text().contains(u"org.kde.dolphin"_s))
        return 84;
    auto *layers = form->findChild<QToolButton *>(u"extraOutlineLayers"_s);
    auto *secondary = form->findChild<QGroupBox *>(u"secondaryOutline"_s);
    if (!layers || !secondary || !secondary->isHidden()) return 85;
    layers->click();
    if (secondary->isHidden() || secondary->isChecked()) return 86;
    auto *gradient = form->findChild<QCheckBox *>(u"kcfg_OutlineIsGradient"_s);
    auto *details = form->findChild<QToolButton *>(u"kcfg_OutlineIsGradientDetails"_s);
    if (!gradient || !details) return 87;
    gradient->click();
    details->click();
    if (!gradient->isChecked() || !form->findChild<QSpinBox *>(u"kcfg_OutlineGradientAngle"_s)->isHidden())
        return 88;
    module->defaults();
    if (blur->isChecked()) return 23;
    if (!check->isChecked() || popup->isChecked() || transparency->value() != 16 || !transparency->isEnabled() || radius->value() != 24 || duration->value() != 0)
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
#ifdef ROUNDED_PLASMA_BLUR
    // The installer verifies support with the running effect before disabling KDE blur.
    QFile dbus(home.filePath(u"qdbus6"_s));
    if (!dbus.open(QIODevice::WriteOnly)) return 90;
    dbus.write(R"SH(#!/bin/sh
case "$3" in
    *.supportsPlasmaBlur) echo true ;;
    *.isEffectLoaded) echo false ;;
esac
)SH");
    dbus.close();
    dbus.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
    windowBlur->setChecked(false);
    blur->setChecked(true);
    if (windowBlur->isChecked() || !module->needsSave()) return 91;
    module->save();
    module->load();
    if (!blur->isChecked() || windowBlur->isChecked() || module->needsSave()) return 92;
#endif
    QList<QCheckBox *> rendering;
    for (const auto &key : {u"RoundNormalWindows"_s, u"RoundOverviewPreviews"_s, u"RoundPresentWindows"_s,
                            u"RoundDesktopGrid"_s, u"RoundDuringAnimations"_s}) {
        auto *box = form->findChild<QCheckBox *>(u"kcfg_"_s + key);
        if (!box || !box->isChecked()) return 93;
        rendering.append(box);
    }
#ifdef ROUNDED_PLASMA_BLUR
    auto *covered = form->findChild<QCheckBox *>(u"kcfg_SkipCoveredWindows"_s);
    if (!covered || covered->isChecked()) return 104;
    covered->click();
    if (!module->needsSave()) return 105;
    module->save();
    module->load();
    if (!covered->isChecked() || module->needsSave()) return 106;
    for (const auto *toggle : rendering)
        if (!toggle->isChecked()) return 107;
    covered->click();
#endif
    for (int i = 0; i < rendering.size(); i += 2) rendering[i]->setChecked(false);
    if (!module->needsSave()) return 94;
    module->save();
    module->load();
    for (int i = 0; i < rendering.size(); ++i)
        if (rendering[i]->isChecked() != bool(i % 2)) return 95;
#ifdef ROUNDED_PLASMA_BLUR
    if (covered->isChecked()) return 108;
#endif
    delete form; // Exercise the real host teardown order, including model reset signals.
    qInfo() << "Combined settings passed";
    return 0;
}
