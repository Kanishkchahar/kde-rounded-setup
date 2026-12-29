#include "SettingsStyle.h"
#include "EasyControls.h"
#include "ui_KCM.h"
#include <KLocalizedString>
#include <QSignalBlocker>
#include <QToolButton>
#include <QSlider>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSpinBox>
#include <QTimer>
#include <cmath>
using namespace ShapeCorners;
using namespace Qt::StringLiterals;

namespace {
QLabel *description(const QString &text, QVBoxLayout *layout)
{
    auto *label = new QLabel(text);
    label->setWordWrap(true);
    label->setProperty("secondary", true);
    layout->addWidget(label);
    return label;
}
struct Page { QWidget *widget; QVBoxLayout *body; };
Page page(Ui::Form &ui, QWidget *original, const QString &title, const QString &help)
{
    const int index = ui.tabWidget->indexOf(original);
    auto *result = new QWidget(ui.tabWidget);
    result->setObjectName(u"easy_"_s+original->objectName());
    auto *layout = new QVBoxLayout(result);
    layout->setContentsMargins(20,16,20,16);
    layout->setSpacing(11);
    auto *heading = description(title,layout);
    heading->setProperty("secondary", false);
    auto font = heading->font(); font.setPointSize(font.pointSize()+3); font.setBold(true); heading->setFont(font);
    description(help,layout);
    auto *body = new QVBoxLayout; body->setSpacing(12); layout->addLayout(body);
    auto *advanced = new QToolButton(result);
    advanced->setObjectName(u"advanced_"_s+original->objectName());
    advanced->setText(i18n("More controls"));
    advanced->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    advanced->setArrowType(Qt::RightArrow); advanced->setCheckable(true);
    layout->addWidget(advanced,0,Qt::AlignLeft);
    ui.tabWidget->removeTab(index);
    original->setParent(result); original->hide();
    layout->addWidget(original);
    QObject::connect(advanced,&QToolButton::toggled,original,[original,advanced](bool open) {
        original->setVisible(open); advanced->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    });
    layout->addStretch();
    ui.tabWidget->insertTab(index,result,title);
    return {result,body};
}
QComboBox *choice(QVBoxLayout *layout, const QString &label, const QStringList &options, const QString &name)
{
    auto *row = new QFormLayout;
    row->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    row->setRowWrapPolicy(QFormLayout::WrapLongRows);
    auto *box = new QComboBox; box->setObjectName(name); box->setAccessibleName(label);
    box->addItems(options); box->setMinimumHeight(34);
    box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    box->setMinimumContentsLength(16);
    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *title = new QLabel(label);
    title->setMinimumWidth(154);
    title->setBuddy(box);
    row->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    row->addRow(title,box); layout->addLayout(row);
    return box;
}
void blocked(QComboBox *box, int index) { QSignalBlocker guard(box); box->setCurrentIndex(index); }
void blocked(QAbstractButton *box, bool checked) { QSignalBlocker guard(box); box->setChecked(checked); }
}

EasyControls::EasyControls(Ui::Form &ui, QObject *parent) : QObject(parent)
{
    auto corners = page(ui,ui.roundnessTab,i18n("Corners"),i18n("Choose how round your app windows should look."));
    auto *size = choice(corners.body,i18n("Corner style"),
        {i18n("Square"),i18n("A little round"),i18n("Rounded"),i18n("Very rounded"),i18n("Custom size")},u"easyCornerStyle"_s);
    auto *same = new SettingSwitch(i18n("Match the radius on unfocused windows"));
    same->setObjectName(u"easySameCorners"_s); corners.body->addWidget(same);
    auto *states = new QFormLayout;
    states->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    states->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for (const bool tiled : {true, false}) {
        auto *radius = new QSpinBox;
        radius->setObjectName(tiled ? u"kcfg_TiledRadius"_s : u"kcfg_MaximizedRadius"_s);
        radius->setRange(-1, 100);
        radius->setSpecialValueText(i18n("Use window radius"));
        radius->setSuffix(i18n(" px"));
        auto *stateLabel = new QLabel(tiled ? i18n("Tiled radius") : i18n("Maximized radius"));
        stateLabel->setMinimumWidth(154);
        stateLabel->setBuddy(radius);
        states->addRow(stateLabel, radius);
        auto *squareOnly = tiled ? ui.kcfg_DisableRoundTile : ui.kcfg_DisableRoundMaximize;
        readers.push_back([squareOnly, radius] { radius->setEnabled(!squareOnly->isChecked()); });
    }
    corners.body->addLayout(states);
    auto *shape = choice(corners.body,i18n("Corner shape"),
        {i18n("Round"),i18n("Soft square"),i18n("Custom shape")},u"easyCornerShape"_s);
    auto *square = new SettingSwitch(i18n("Keep maximized, fullscreen and tiled windows square"));
    square->setObjectName(u"easySquareLarge"_s); corners.body->addWidget(square);
    connect(size,&QComboBox::activated,this,[&ui,same](int index) {
        if (index>3) return;
        const bool linked=same->isChecked();
        const int radius=QList<int>{0,12,18,24}[index];
        ui.kcfg_Size->setValue(radius); if (linked) ui.kcfg_InactiveCornerRadius->setValue(radius);
    });
    connect(same,&QCheckBox::clicked,this,[&ui](bool on) { if(on) ui.kcfg_InactiveCornerRadius->setValue(ui.kcfg_Size->value()); });
    connect(shape,&QComboBox::activated,this,[&ui](int index) {
        if(index>1) return;
        ui.kcfg_UseSquircleShape->setChecked(index==1);
        if(index==1) ui.kcfg_Squircleness->setValue(0.55);
    });
    connect(square,&QCheckBox::clicked,this,[&ui](bool on) {
        ui.kcfg_DisableRoundTile->setChecked(on); ui.kcfg_DisableRoundMaximize->setChecked(on); ui.kcfg_DisableRoundFullScreen->setChecked(on);
    });
    readers.push_back([&ui,size,same,shape,square] {
        const int index=QList<double>{0,12,18,24}.indexOf(ui.kcfg_Size->value());
        blocked(size,index<0?4:index);
        blocked(same,ui.kcfg_Size->value()==ui.kcfg_InactiveCornerRadius->value());
        blocked(shape,!ui.kcfg_UseSquircleShape->isChecked()?0:std::abs(ui.kcfg_Squircleness->value()-0.55)<0.001?1:2);
        blocked(square,ui.kcfg_DisableRoundTile->isChecked() && ui.kcfg_DisableRoundMaximize->isChecked() && ui.kcfg_DisableRoundFullScreen->isChecked());
    });

    auto borders=page(ui,ui.outlineTab,i18n("Borders"),i18n("Add a line around your windows to make their edges easier to see."));
    auto *border=choice(borders.body,i18n("Border style"),
        {i18n("No border"),i18n("Thin"),i18n("Medium"),i18n("Thick"),i18n("Custom border")},u"easyBorderStyle"_s);
    auto *accent=new SettingSwitch(i18n("Use my desktop accent color")); accent->setObjectName(u"easyBorderAccent"_s);
    borders.body->addWidget(accent);
    auto *colorRow=new QFormLayout;
    auto *color=new KColorButton; color->setObjectName(u"easyBorderColor"_s); color->setAccessibleName(i18n("Border color"));
    auto *colorLabel = new QLabel(i18n("Border color"));
    colorLabel->setMinimumWidth(154);
    colorLabel->setBuddy(color);
    color->setMaximumWidth(68);
    auto *swatch = new QHBoxLayout;
    auto *hex = new QLabel;
    hex->setTextInteractionFlags(Qt::TextSelectableByMouse);
    hex->setProperty("secondary",true);
    swatch->addWidget(color);
    swatch->addWidget(hex);
    swatch->addStretch();
    colorRow->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    colorRow->addRow(colorLabel,swatch);
    borders.body->addLayout(colorRow);
    description(i18n("Open More controls to adjust individual layers and unfocused window colors."),borders.body);
    connect(border,&QComboBox::activated,this,[&ui](int index) {
        if(index==4) return;
        const int width=QList<int>{0,1,2,4}[index];
        ui.primaryOutline->setChecked(width>0);
        ui.secondaryOutline->setChecked(false); ui.outerOutline->setChecked(false);
        ui.kcfg_OutlineThickness->setValue(width); ui.kcfg_InactiveOutlineThickness->setValue(width);
        ui.kcfg_SecondOutlineThickness->setValue(0); ui.kcfg_InactiveSecondOutlineThickness->setValue(0);
        ui.kcfg_OuterOutlineThickness->setValue(0); ui.kcfg_InactiveOuterOutlineThickness->setValue(0);
        if(width>0) {
            ui.kcfg_ActiveOutlineAlpha->setValue(200); ui.kcfg_InactiveOutlineAlpha->setValue(140);
            ui.kcfg_OutlineIsGradient->setChecked(false); ui.kcfg_InactiveOutlineIsGradient->setChecked(false);
        }
    });
    connect(accent,&QCheckBox::clicked,this,[&ui](bool use) {
        ui.kcfg_ActiveOutlineUsePalette->setChecked(use); ui.kcfg_InactiveOutlineUsePalette->setChecked(use);
        ui.kcfg_ActiveOutlineUseCustom->setChecked(!use); ui.kcfg_InactiveOutlineUseCustom->setChecked(!use);
        if(use) { ui.kcfg_ActiveOutlinePalette->setCurrentIndex(12); ui.kcfg_InactiveOutlinePalette->setCurrentIndex(12); }
    });
    connect(color,&KColorButton::changed,this,[&ui](const QColor &value) {
        ui.kcfg_ActiveOutlineUseCustom->setChecked(true); ui.kcfg_InactiveOutlineUseCustom->setChecked(true);
        ui.kcfg_OutlineColor->setColor(value); ui.kcfg_InactiveOutlineColor->setColor(value);
    });
    readers.push_back([&ui,border,accent,color,hex] {
        const double a=ui.kcfg_OutlineThickness->value(),b=ui.kcfg_InactiveOutlineThickness->value();
        const bool extra=ui.kcfg_SecondOutlineThickness->value()>0 || ui.kcfg_InactiveSecondOutlineThickness->value()>0 || ui.kcfg_OuterOutlineThickness->value()>0 || ui.kcfg_InactiveOuterOutlineThickness->value()>0;
        int index=QList<double>{0,1,2,4}.indexOf(a); if(a!=b || extra || index<0) index=4;
        blocked(border,index);
        const bool use=ui.kcfg_ActiveOutlineUsePalette->isChecked() && ui.kcfg_InactiveOutlineUsePalette->isChecked() && ui.kcfg_ActiveOutlinePalette->currentIndex()==12 && ui.kcfg_InactiveOutlinePalette->currentIndex()==12;
        blocked(accent,use);
        QSignalBlocker guard(color);
        color->setColor(use ? color->palette().highlight().color() : ui.kcfg_OutlineColor->color());
        hex->setText(use ? i18n("Desktop accent") : color->color().name().toUpper());
        color->setEnabled(!use && index!=0); accent->setEnabled(index!=0);
    });

    auto apps=page(ui,ui.inclusionsTab,i18n("App rules"),i18n("Set a custom radius or border for an app, or keep it square."));
    auto *picker=choice(apps.body,i18n("Choose an open app"),{},u"easyAppPicker"_s);
    auto *rules = new QLineEdit(apps.widget);
    rules->setObjectName(u"kcfg_AppRules"_s);
    rules->hide();
    auto *ruleBox = new QGroupBox(i18n("App appearance"));
    auto *form = new QFormLayout(ruleBox);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    auto *appId = new QComboBox;
    appId->setEditable(true);
    appId->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    appId->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    appId->setInsertPolicy(QComboBox::NoInsert);
    appId->setObjectName(u"ruleAppId"_s);
    appId->lineEdit()->setPlaceholderText(i18n("Select an app above or enter its ID"));
    form->addRow(i18n("App ID"), appId);
    auto *radius = new QSpinBox;
    radius->setObjectName(u"ruleRadius"_s);
    auto *width = new QSpinBox;
    width->setObjectName(u"ruleBorder"_s);
    for (auto *spin : {radius, width}) {
        spin->setRange(-1, spin == radius ? 100 : 20);
        spin->setSpecialValueText(i18n("Inherit"));
        spin->setSuffix(i18n(" px"));
        spin->setValue(-1);
    }
    form->addRow(i18n("Radius"),radius);
    form->addRow(i18n("Primary border"),width);
    auto *buttons = new QHBoxLayout;
    auto *store = new QPushButton(i18n("Set rule"));
    store->setObjectName(u"setAppRule"_s);
    auto *erase = new QPushButton(i18n("Remove rule"));
    buttons->addWidget(store);
    buttons->addWidget(erase);
    form->addRow(buttons);
    apps.body->addWidget(ruleBox);
    auto readRules = [rules] { return QJsonDocument::fromJson(rules->text().toUtf8()).object(); };
    auto showRule = [=] {
        const auto key = appId->currentText().trimmed().toLower();
        const auto entry = readRules().value(key).toObject();
        radius->setValue(entry.value(u"radius"_s).toInt(-1));
        width->setValue(entry.value(u"width"_s).toInt(-1));
        store->setEnabled(!key.isEmpty() && key.size() <= 256 && !key.contains(QChar::Space));
        erase->setEnabled(!entry.isEmpty());
    };
    connect(appId, &QComboBox::currentTextChanged, this, showRule);
    connect(picker, &QComboBox::activated, this, [&ui,appId,picker] {
        if (auto *cell = ui.currentWindowList->item(picker->currentData().toInt(),0))
            appId->setCurrentText(cell->text().toLower());
    });
    connect(rules, &QLineEdit::textChanged, this, [=] {
        const QSignalBlocker blocker(appId);
        const auto key = appId->currentText();
        appId->clear();
        appId->addItems(readRules().keys());
        appId->setCurrentText(key);
        showRule();
    });
    for (auto *button : {store, erase}) {
        connect(button, &QPushButton::clicked, this, [=] {
            auto entries = readRules();
            const auto key = appId->currentText().trimmed().toLower();
            if (button == erase || (radius->value() < 0 && width->value() < 0))
                entries.remove(key);
            else
                entries.insert(key, QJsonObject{{u"radius"_s,radius->value()},{u"width"_s,width->value()}});
            rules->setText(entries.isEmpty() ? QString() :
                QString::fromUtf8(QJsonDocument(entries).toJson(QJsonDocument::Compact)));
        });
    }
    showRule();
    description(i18n("Square exceptions override app rules. State-specific radii override the app radius."), apps.body);
    auto *exclude=new QPushButton(i18n("Keep this app square")); exclude->setObjectName(u"easyExcludeApp"_s); apps.body->addWidget(exclude);
    description(i18n("Apps that stay square"),apps.body);
    auto *excluded=new QListWidget; excluded->setObjectName(u"easyExcludedApps"_s); excluded->setMaximumHeight(120); apps.body->addWidget(excluded);
    auto *actions = new QHBoxLayout;
    auto *remove = new QPushButton(i18n("Remove exception"));
    remove->setObjectName(u"easyRemoveException"_s);
    auto *refreshApps = new QPushButton(i18n("Refresh app list"));
    actions->addWidget(remove);
    actions->addWidget(refreshApps);
    actions->addStretch();
    apps.body->addLayout(actions);
    connect(refreshApps,&QPushButton::clicked,ui.refreshButton,&QPushButton::click);
    connect(exclude,&QPushButton::clicked,this,[&ui,picker] {
        const int row=picker->currentData().toInt();
        if(picker->currentIndex()<0) return;
        ui.currentWindowList->setCurrentCell(row,0); ui.excludeButton->click();
    });
    connect(remove,&QPushButton::clicked,this,[&ui,excluded] {
        if(excluded->currentRow()<0) return;
        ui.ExclusionList->setCurrentRow(excluded->currentRow()); ui.deleteExcludeButton->click();
    });
    connect(picker,&QComboBox::currentIndexChanged,exclude,[exclude](int index){exclude->setEnabled(index>=0);});
    connect(excluded,&QListWidget::currentRowChanged,remove,[remove](int row){remove->setEnabled(row>=0);});
    const auto refreshLists=[&ui,picker,excluded,exclude,remove] {
        const int oldRow=picker->currentData().toInt(); const bool selected=picker->currentIndex()>=0;
        QSignalBlocker guard(picker); picker->clear();
        for(int row=0;row<ui.currentWindowList->rowCount();++row) {
            const auto *klass=ui.currentWindowList->item(row,0); if(!klass || klass->text().isEmpty()) continue;
            const auto *caption=ui.currentWindowList->item(row,2);
            picker->addItem(caption && !caption->text().isEmpty()?caption->text():klass->text().section(u'.',-1),row);
        }
        picker->setCurrentIndex(selected?picker->findData(oldRow):-1);
        picker->setPlaceholderText(i18n("Select an app…")); exclude->setEnabled(picker->currentIndex()>=0);
        const int old=excluded->currentRow(); excluded->clear();
        for(int i=0;i<ui.ExclusionList->count();++i) excluded->addItem(ui.ExclusionList->item(i)->text());
        excluded->setCurrentRow(old<excluded->count()?old:-1); remove->setEnabled(excluded->currentRow()>=0);
    };
    readers.push_back(refreshLists);
    for(auto *model : {ui.currentWindowList->model(),ui.ExclusionList->model()}) {
        connect(model,&QAbstractItemModel::rowsInserted,this,refreshLists);
        connect(model,&QAbstractItemModel::rowsRemoved,this,refreshLists);
        connect(model,&QAbstractItemModel::dataChanged,this,refreshLists);
        connect(model,&QAbstractItemModel::modelReset,this,refreshLists);
    }

    auto *performance=ui.tabWidget->findChild<QWidget *>(u"performancePage"_s);
    if(performance) {
        auto speed=page(ui,performance,i18n("Performance"),i18n("Control where rounding is drawn and how windows change focus."));
        auto *targets = performance->findChild<QGroupBox *>(u"roundingTargets"_s);
        speed.body->addWidget(targets);
        auto *lightweight=new QPushButton(symbol(Symbol::Speed), i18n("Use lightweight rendering"));
        lightweight->setObjectName(u"easyLightweight"_s); speed.body->addWidget(lightweight,0,Qt::AlignLeft);
        auto *oldLight=ui.tabWidget->findChild<QPushButton *>(u"lightweightWindows"_s);
        connect(lightweight,&QPushButton::clicked,oldLight,&QPushButton::click);
        lightweight->setToolTip(i18n("Keep corners and turn off extra borders and focus animations."));
        auto *animation=choice(speed.body,i18n("Focus transition"),
            {i18n("Instant"),i18n("Quick fade"),i18n("Gentle fade"),i18n("Custom timing")},u"easyFocusAnimation"_s);
        connect(animation,&QComboBox::activated,this,[&ui](int index) {
            if(index>2) return;
            ui.AnimationCheckbox->setChecked(index!=0);
            ui.kcfg_AnimationDuration->setValue(QList<int>{0,150,300}[index]);
        });
        auto *speedAdvanced=speed.widget->findChild<QToolButton *>();
        connect(animation,&QComboBox::activated,speedAdvanced,[speedAdvanced](int index) {
            if(index==3) speedAdvanced->setChecked(true);
        });
        readers.push_back([&ui,animation] {
            const int index=QList<double>{0,150,300}.indexOf(ui.kcfg_AnimationDuration->value()); blocked(animation,index<0?3:index);
        });
        auto *fast=new SettingSwitch(i18n("Make desktop animations quicker")); speed.body->addWidget(fast);
        auto *oldFast=ui.tabWidget->findChild<QCheckBox *>(u"desktopMotion"_s);
        connect(fast,&QCheckBox::clicked,oldFast,&QCheckBox::setChecked);
        readers.push_back([oldFast,fast]{blocked(fast,oldFast->isChecked());});
    }
    // Native controls remain the only persisted values. Simple controls never write during refresh.
    auto *timer=new QTimer(this); timer->setSingleShot(true);
    connect(timer,&QTimer::timeout,this,&EasyControls::refresh);
    auto schedule=[timer]{timer->start(0);};
    for(auto *field:ui.tabWidget->findChildren<QWidget *>()) {
        if(!field->objectName().startsWith(u"kcfg_"_s) && field->objectName()!=u"desktopMotion"_s) continue;
        if(auto *v=qobject_cast<QDoubleSpinBox *>(field)) connect(v,&QDoubleSpinBox::valueChanged,this,schedule);
        else if(auto *v=qobject_cast<KColorButton *>(field)) connect(v,&KColorButton::changed,this,schedule);
        else if(auto *v=qobject_cast<QAbstractButton *>(field)) connect(v,&QAbstractButton::toggled,this,schedule);
        else if(auto *v=qobject_cast<QComboBox *>(field)) connect(v,&QComboBox::currentIndexChanged,this,schedule);
    }
    // Selecting a custom value takes users directly to its detailed controls.
    for (auto *box : {size,shape,border}) {
        auto *container=box->parentWidget();
        while(container && !container->objectName().startsWith(u"easy_"_s)) container=container->parentWidget();
        auto *advanced=container ? container->findChild<QToolButton *>() : nullptr;
        if(advanced) connect(box,&QComboBox::activated,advanced,[box,advanced](int index) {
            if(index==box->count()-1) advanced->setChecked(true);
        });
    }
    refresh();
}
void EasyControls::refresh() { for(const auto &read:readers) read(); }
