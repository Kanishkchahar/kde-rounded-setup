#include "SettingsStyle.h"
#include <QPainterPath>
#include "SetupPage.h"
#include "SetupRoot.h"
#include "Preview.h"
#include "ui_KCM.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QColorDialog>
#include <QDir>
#include <QFileInfo>
#include <QFileDialog>
#include <QTimeEdit>
#include <QPlainTextEdit>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <array>
#include <QProcess>
#include <QSaveFile>
#include <QSlider>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <QSpinBox>
#include <QScrollArea>
#include <QGroupBox>
#include <QLineEdit>
#include <QApplication>
#include <QTimer>
#include <QDialogButtonBox>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QToolButton>

using namespace ShapeCorners;
using namespace Qt::StringLiterals;

namespace
{
const QString root = setupRoot();
const QString state =
    qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + u"/.local/state"_s) + u"/kde-rounded-setup/"_s;
const QString profilesFile = state + u"profiles.json"_s;
const QStringList sizes{u"small"_s, u"medium"_s, u"large"_s, u"square"_s};
const QStringList accents{u"system"_s, u"lavender"_s, u"blue"_s, u"neutral"_s};
const QJsonObject defaults{{u"radius"_s, sizes[2]}, {u"tooltipRadius"_s, u"follow"_s},
                           {u"accent"_s, accents[0]},
                           {u"glass"_s, true},
                           {u"transparency"_s, 16},
                           {u"motion"_s, true},
                           {u"sync"_s, false},
                           {u"windowBlur"_s, false}, {u"blur"_s, false}};

// Paint a miniature window over a distinct swatch for each built-in look.
class LookButton final : public QPushButton
{
public:
    LookButton(const QString &name, const QString &description, int index, QWidget *parent)
        : QPushButton(name, parent), description(description), index(index)
    {
        setAccessibleDescription(description);
        setMinimumHeight(108);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);
    }
    QSize sizeHint() const override { return QSize(154,fontMetrics().height()*2+84); }
    void paintEvent(QPaintEvent *) override
    {
        QStylePainter painter(this);
        QStyleOptionButton option;
        initStyleOption(&option);
        option.text.clear();
        painter.drawControl(QStyle::CE_PushButton,option);
        painter.setRenderHint(QPainter::Antialiasing);
        const int caption = 2*fontMetrics().height()+14;
        const QRectF swatch(5,5,width()-10,height()-caption-5);
        const QColor hue(std::array{"#526981","#047ca2","#8559c7","#ce514f"}[index]);
        QLinearGradient tint(swatch.topLeft(),swatch.bottomRight());
        tint.setColorAt(0,hue.lighter(176));
        tint.setColorAt(1,hue.darker(136));
        QPainterPath clip;
        clip.addRoundedRect(swatch,7,7);
        painter.save();
        painter.setClipPath(clip);
        painter.fillPath(clip,tint);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255,255,255,48));
        painter.drawEllipse(swatch.topRight()-QPointF(18,6),52,52);
        painter.drawEllipse(swatch.bottomLeft()+QPointF(14,9),44,44);
        const double radius = std::array{5,16,11,18}[index];
        const double x = swatch.center().x();
        const QRectF sample(x-45,swatch.top()+14,90,66);
        painter.setBrush(QColor(255,255,255,88));
        painter.drawRoundedRect(sample.translated(21,-7),radius,radius);
        painter.setBrush(QColor(255,255,255,index==1 ? 112 : 245));
        painter.setPen(QPen(QColor(255,255,255,210),1));
        painter.drawRoundedRect(sample,radius,radius);
        painter.setPen(QPen(hue.darker(130),2.5,Qt::SolidLine,Qt::RoundCap));
        painter.drawLine(QPointF(x-32,32),QPointF(x-6,32));
        painter.drawPoint(QPointF(x+22,32));
        painter.drawPoint(QPointF(x+30,32));
        painter.setPen(Qt::NoPen);
        painter.setBrush(hue.lighter(136));
        painter.drawRoundedRect(QRectF(x-33,43,66,23),4,4);
        painter.restore();
        const auto area = rect().adjusted(12,height()-caption,-12,-4);
        auto label = font();
        label.setBold(true);
        painter.setFont(label);
        painter.setPen(palette().windowText().color());
        painter.drawText(area.adjusted(0,0,0,-area.height()/2-1),Qt::AlignLeading|Qt::AlignBottom,
                         painter.fontMetrics().elidedText(text(),Qt::ElideRight,area.width()));
        painter.setFont(font());
        auto muted = palette().windowText().color();
        muted.setAlpha(185);
        painter.setPen(muted);
        painter.drawText(area.adjusted(0,area.height()/2+2,0,0),Qt::AlignLeading|Qt::AlignTop,
                         fontMetrics().elidedText(description,Qt::ElideRight,area.width()));
    }
private:
    const QString description;
    const int index;
};

QString listText(QListWidget *list)
{
    QStringList result;
    for (int i = 0; i < list->count(); ++i)
        result << list->item(i)->text();
    return result.join(u',');
}

// Use the original effect widgets as the single source of window settings.
const char *propertyFor(QWidget *control)
{
    if (qobject_cast<QLineEdit *>(control)) return "text";
    if (qobject_cast<QComboBox *>(control))
        return "currentIndex";
    if (qobject_cast<KColorButton *>(control))
        return "color";
    if (qobject_cast<QAbstractButton *>(control))
        return "checked";
    return "value";
}
} // namespace

SetupPage::SetupPage(Ui::Form &form) : QWidget(form.tabWidget), ui(form)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(u"appearanceScroll"_s);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *content = new QWidget(scroll);
    scroll->setWidget(content);
    outer->addWidget(scroll);
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    auto *heading = new QLabel(i18n("Style presets"), content);
    auto headingFont = heading->font();
    headingFont.setPointSizeF(headingFont.pointSizeF() + 3);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    auto *presetHeading = new QHBoxLayout;
    presetHeading->addWidget(heading, 1);
    auto *demo = new QPushButton(symbol(Symbol::Play), i18n("Match the demo"), content);
    demo->setObjectName(u"matchDemo"_s);
    demo->setToolTip(i18n("Preview circular 20 px corners, a 180 ms focus fade and window blur. Apply to save."));
    presetHeading->addWidget(demo);
    layout->addLayout(presetHeading);
    looks = new QBoxLayout(QBoxLayout::TopToBottom);
    auto *first = new QHBoxLayout;
    auto *second = new QHBoxLayout;
    looks->addLayout(first, 1);
    looks->addLayout(second, 1);

    previewPanel = new QFrame(this);
    previewPanel->setObjectName(u"previewPanel"_s);
    previewPanel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto *previewLayout = new QVBoxLayout(previewPanel);
    previewLayout->setContentsMargins(12, 10, 12, 10);
    previewLayout->setSpacing(8);
    preview = new Preview(previewPanel);
    preview->setFixedHeight(134);
    previewLayout->addWidget(preview);
    before = new SettingSwitch(i18n("Before"), previewPanel);
    before->setObjectName(u"compareSaved"_s);
    summary = new QLabel(previewPanel);
    summary->setObjectName(u"appearanceSummary"_s);
    summary->setWordWrap(true);
    auto *morePreview = new QWidget(previewPanel);
    morePreview->setObjectName(u"advancedPreview"_s);
    auto *moreLayout = new QVBoxLayout(morePreview);
    moreLayout->setContentsMargins(0,0,0,0);
    auto *previewOptions = new QGridLayout;
    previewState = new QComboBox(previewPanel);
    previewState->setObjectName(u"previewWindowState"_s);
    previewState->addItems({i18n("Focused"), i18n("Unfocused")});
    previewState->setAccessibleName(i18n("Preview focus state"));
    windowState = new QComboBox(previewPanel);
    windowState->setObjectName(u"previewGeometry"_s);
    windowState->addItems({i18n("Floating"),i18n("Tiled"),i18n("Maximized"),i18n("Fullscreen")});
    windowState->setAccessibleName(i18n("Preview window geometry"));
    sampleType = new QComboBox(previewPanel);
    sampleType->setObjectName(u"previewType"_s);
    sampleType->addItems({i18n("Normal window"),i18n("Dialog"),i18n("Menu"),i18n("Tooltip"),i18n("Notification")});
    sampleType->setAccessibleName(i18n("Preview surface type"));
    previewZoom = new QComboBox(previewPanel);
    previewZoom->setObjectName(u"previewZoom"_s);
    previewZoom->addItems({i18n("1× detail"),i18n("2× detail"),i18n("3× detail")});
    previewZoom->setAccessibleName(i18n("Preview detail scale"));
    previewOptions->addWidget(previewState, 0, 0);
    previewOptions->addWidget(windowState, 0, 1);
    previewOptions->addWidget(sampleType, 1, 0);
    previewOptions->addWidget(previewZoom, 1, 1);
    auto *play = new QPushButton(i18n("Play focus"), previewPanel);
    play->setObjectName(u"replayFocus"_s);
    play->setToolTip(i18n("Replay the selected active/inactive transition duration. Zero duration is instant."));
    previewOptions->addWidget(play, 0, 2);
    connect(play,&QPushButton::clicked,preview,&Preview::replayFocus);
    moreLayout->addLayout(previewOptions);
    auto *simulation = new QHBoxLayout;
    before->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    simulation->addWidget(before);
    simulation->addSpacing(6);
    remember = new QTimer(this);
    remember->setSingleShot(true);
    connect(remember, &QTimer::timeout, this, &SetupPage::rememberEdit);
    undo = new QPushButton(symbol(Symbol::Undo), QString(), previewPanel);
    redo = new QPushButton(symbol(Symbol::Redo), QString(), previewPanel);
    auto *expand = new QPushButton(symbol(Symbol::Expand),i18n("Expand"), previewPanel);
    expand->setObjectName(u"expandPreview"_s);
    expand->setToolTip(i18n("Open full-size preview"));
    expand->setAccessibleName(expand->toolTip());
    connect(expand, &QPushButton::clicked, this, &SetupPage::expandedPreview);
    for (auto *button : {undo, redo}) {
        const bool backwards = button == undo;
        button->setToolTip(backwards ? i18n("Undo") : i18n("Redo"));
        button->setAccessibleName(button->toolTip());
        button->setProperty("iconOnly",true);
        button->setFixedSize(32,32);
        button->setIconSize(QSize(18,18));
        button->setObjectName(backwards ? u"advancedUndo"_s : u"advancedRedo"_s);
        button->setShortcut(backwards ? QKeySequence::Undo : QKeySequence::Redo);
        connect(button, &QPushButton::clicked, this, [this, backwards] {
            rememberEdit();
            selectLook(history.step(backwards ? -1 : 1));
            rememberEdit();
        });
        simulation->addWidget(button);
    }
    simulation->addWidget(expand);
    sampleApp = new QLineEdit(u"org.kde.dolphin"_s,previewPanel);
    sampleApp->setObjectName(u"previewApp"_s);
    sampleApp->setPlaceholderText(i18n("Sample app class or title"));
    sampleApp->setAccessibleName(i18n("Sample app class or title for rules"));
    sampleApp->setToolTip(i18n("Try an app class or title against your inclusion and exclusion rules."));
    auto *sampleRow=new QFormLayout;
    sampleRow->addRow(i18n("App to try"),sampleApp);
    moreLayout->addLayout(sampleRow);
    auto *motionDemo = new QPushButton(i18n("Try animation"),previewPanel);
    motionDemo->setObjectName(u"replayMotion"_s);
    motionDemo->setToolTip(i18n("Illustrates the desktop animation speed factor; individual KDE animations differ."));
    connect(motionDemo,&QPushButton::clicked,preview,&Preview::replayMotion);
    previewOptions->addWidget(motionDemo, 1, 2);
    simulation->addStretch();
    review = new QPushButton(i18n("Review changes"),previewPanel);
    review->setObjectName(u"reviewChanges"_s);
    connect(review,&QPushButton::clicked,this,&SetupPage::reviewChanges);
    simulation->addWidget(review);
    auto *previewMore = new QToolButton(previewPanel);
    previewMore->setObjectName(u"showPreviewOptions"_s);
    previewMore->setText(i18n("Options"));
    previewMore->setCheckable(true);
    previewMore->setArrowType(Qt::RightArrow);
    previewMore->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    simulation->addWidget(previewMore);
    previewLayout->addLayout(simulation);
    moreLayout->addWidget(summary);
    auto *limits = new QLabel(i18n("Blur, shadows and motion may look slightly different on your desktop."),previewPanel);
    limits->setWordWrap(true);
    moreLayout->addWidget(limits);
    previewLayout->addWidget(morePreview);
    morePreview->hide();
    connect(previewMore,&QToolButton::toggled,this,[this,morePreview,previewMore](bool open) {
        morePreview->setVisible(open);
        previewMore->setArrowType(open?Qt::DownArrow:Qt::RightArrow);
        Q_EMIT previewOptionsChanged(open);
    });
    refreshTimer = new QTimer(this);
    refreshTimer->setSingleShot(true);
    connect(refreshTimer,&QTimer::timeout,this,&SetupPage::updatePreview);
    layout->addLayout(looks);

    auto *popupPanel = new QFrame(content);
    popupPanel->setObjectName(u"settingsGroup"_s);
    auto *popupLayout = new QVBoxLayout(popupPanel);
    popupLayout->setContentsMargins(18,16,18,16);
    auto *popupTitle = new QLabel(i18n("Menus and popups"), content);
    popupTitle->setFont(headingFont);
    layout->addSpacing(4);
    layout->addWidget(popupPanel);
    popupLayout->addWidget(popupTitle);
    auto *popupGroup = new QWidget(content);
    auto *fields = new QFormLayout(popupGroup);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->setHorizontalSpacing(16);
    fields->setVerticalSpacing(9);
    fields->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    fields->setLabelAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    fields->setRowWrapPolicy(QFormLayout::WrapLongRows);
    popupLayout->addWidget(popupGroup);
    radius = new QComboBox(this);
    radius->setObjectName(u"popupRadius"_s);
    radius->addItems({i18n("Small (12 px)"), i18n("Medium (18 px)"), i18n("Large (24 px)"), i18n("Square")});
    auto *sizeRow = new QHBoxLayout;
    sizeRow->setSpacing(10);
    sizeRow->addWidget(radius, 1);
    auto *match = new QPushButton(i18n("Copy to windows"), this);
    match->setToolTip(i18n("Use the popup radius for focused and unfocused windows."));
    sizeRow->addWidget(match);
    fields->addRow(i18n("Corner radius"), sizeRow);
    tooltipRadius = new QComboBox;
    tooltipRadius->setObjectName(u"tooltipRadius"_s);
    tooltipRadius->addItem(i18n("Follow popup style"), u"follow"_s);
    const QStringList labels{i18n("Small (8 px)"),i18n("Medium (12 px)"),i18n("Large (16 px)"),i18n("Square")};
    for (int i=0; i<sizes.size(); ++i) tooltipRadius->addItem(labels[i], sizes[i]);
    tooltipRadius->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    fields->addRow(i18n("Tooltip radius"), tooltipRadius);
    auto *colors = new QHBoxLayout;
    colors->setSpacing(10);
    accent = new QComboBox(this);
    const QStringList accentLabels{i18n("My desktop color"),i18n("Purple"),i18n("Blue"),i18n("Gray")};
    for(int i=0;i<accents.size();++i) accent->addItem(accentLabels[i],accents[i]);
    colors->addWidget(accent, 1);
    auto *pick = new QPushButton(i18n("Choose color…"), this);
    pick->setMinimumWidth(match->sizeHint().width());
    colors->addWidget(pick);
    fields->addRow(i18n("Highlight color"), colors);
    glass = new SettingSwitch(i18n("Enable transparency"), this);
    glass->setObjectName(u"glassPopups"_s);
    transparency = new QSlider(Qt::Horizontal, this);
    transparency->setObjectName(u"popupTransparency"_s);
    transparency->setRange(0, 100);
    transparency->setValue(16);
    transparency->setEnabled(false);
    transparency->setToolTip(i18n("0% = solid background; 100% = transparent background. Text stays visible."));
    auto *blurPage = new QWidget(ui.tabWidget);
    blurPage->setObjectName(u"blurPage"_s);
    auto *blurLayout = new QVBoxLayout(blurPage);
    blurLayout->setContentsMargins(0,0,0,0);
    auto *materials = new SettingsPair;
    blurLayout->addWidget(materials);
    blurLayout->addStretch();
    auto *sources = materials->addGroup(Symbol::Blur,i18n("Background blur"));
    auto *opacity = materials->addGroup(Symbol::Looks,i18n("Popup transparency"));
    opacity->addWidget(glass);
    auto *amount = new QSpinBox(this);
    amount->setObjectName(u"transparencyPercent"_s);
    amount->setRange(0, 100);
    amount->setSuffix(u"%"_s);
    amount->setValue(16);
    amount->setEnabled(false);
    amount->setAccessibleName(i18n("Popup transparency percent"));
    transparency->setAccessibleName(i18n("Popup transparency"));
    connect(amount, &QSpinBox::valueChanged, transparency, &QSlider::setValue);
    connect(glass, &QCheckBox::toggled, amount, &QSpinBox::setEnabled);
    auto *transparencyRow = new QHBoxLayout;
    transparencyRow->setSpacing(10);
    transparencyRow->addWidget(transparency, 1);
    transparencyRow->addWidget(amount);
    opacity->addLayout(transparencyRow);
    auto explain = [](QVBoxLayout *group, const QString &text) {
        auto *note = new QLabel(text);
        note->setProperty("secondary",true);
        note->setWordWrap(true);
        group->addWidget(note);
    };
    explain(opacity,i18n("At 0% the background is solid. Increase transparency to see more of the desktop through Plasma popups."));
    connect(transparency, &QSlider::valueChanged, amount, &QSpinBox::setValue);
    connect(glass, &QCheckBox::toggled, transparency, &QSlider::setEnabled);
    blur = new SettingSwitch(i18n("Blur Plasma panels and popups"), this);
    blur->setObjectName(u"popupBlur"_s);
#ifdef ROUNDED_PLASMA_BLUR
    blur->setToolTip(i18n("Includes the launcher, system tray and notifications. Leave application blur off to use Rounded Setup’s built-in Plasma blur."));
#else
    blur->setToolTip(i18n("On this KWin version, popup blur also enables KDE’s global blur effect."));
#endif

    windowBlur = new SettingSwitch(i18n("Enable KWin blur for windows"), this);
    windowBlur->setObjectName(u"windowBlur"_s);
    sources->addWidget(blur);
    explain(sources,blur->toolTip());
    sources->addWidget(windowBlur);
#ifdef ROUNDED_PLASMA_BLUR
    windowBlur->setText(i18n("Allow blur in applications"));
    windowBlur->setToolTip(i18n("Enable KDE’s global Blur effect for apps that request it, including terminals."));
#else
    connect(blur, &QCheckBox::toggled, windowBlur, [this](bool on) {
        if (on) windowBlur->setChecked(true);
    });
    connect(windowBlur, &QCheckBox::toggled, blur, [this](bool on) {
        if (!on) blur->setChecked(false);
    });
#endif
    explain(sources,windowBlur->toolTip());
    auto *performancePage = new QWidget(ui.tabWidget);
    performancePage->setObjectName(u"performancePage"_s);
    auto *performanceLayout = new QVBoxLayout(performancePage);
    performanceLayout->setContentsMargins(8,6,8,6);
    auto *behavior = new QVBoxLayout;
    behavior->setSpacing(12);
    performanceLayout->addLayout(behavior);
    // Custom timing belongs under the same disclosure opened by Focus transition.
    ui.verticalLayout_4->removeItem(ui.formLayout);
    behavior->addLayout(ui.formLayout);
    behavior->addWidget(ui.kcfg_MarkWindowsTranslucent);
    auto *rounding = new QGroupBox(i18n("Where to apply rounding"), performancePage);
    rounding->setObjectName(u"roundingTargets"_s);
    auto *roundingLayout = new QVBoxLayout(rounding);
    roundingLayout->setSpacing(5);
    const auto addSwitch = [roundingLayout](const QString &name, const QString &label, bool preview = false) {
        auto *box = new SettingSwitch(label);
        box->setObjectName(u"kcfg_"_s + name);
#ifndef ROUNDED_OVERVIEW
        if (preview) {
            box->setEnabled(false);
            box->setToolTip(i18n("Preview rounding requires KWin 6.8 or later on Wayland."));
        }
#else
        Q_UNUSED(preview)
#endif
        roundingLayout->addWidget(box);
    };
    addSwitch(u"RoundNormalWindows"_s, i18n("Windows on the desktop"));
    addSwitch(u"RoundOverviewPreviews"_s, i18n("Overview previews"), true);
    addSwitch(u"RoundPresentWindows"_s, i18n("Present Windows previews"), true);
    addSwitch(u"RoundDesktopGrid"_s, i18n("Desktop Grid previews"), true);
    addSwitch(u"RoundDuringAnimations"_s, i18n("During window and preview animations"));
    performanceLayout->addWidget(rounding);
    ui.tabWidget->addTab(performancePage, i18n("Performance"));
    motion = new SettingSwitch(i18n("Make desktop animations quicker"), this);
    motion->setObjectName(u"desktopMotion"_s);
    sync = new SettingSwitch(i18n("Sync KDE colors and check compatibility after updates"), this);
    sync->setToolTip(i18n("Restore rounded popups if a Global Theme resets the Plasma style to Breeze. Manual style choices are preserved."));
    QCheckBox *popups = new SettingSwitch(i18n("Round menus, tooltips and notifications (bundled effect)"), this);
    popups->setObjectName(u"kcfg_IncludePopups"_s);
    for (auto *box : {motion, sync, popups})
        behavior->addWidget(box);
#ifdef ROUNDED_PLASMA_BLUR
    auto *skipCovered = new SettingSwitch(i18n("Skip windows hidden behind previews (experimental)"));
    skipCovered->setObjectName(u"kcfg_SkipCoveredWindows"_s);
    skipCovered->setToolTip(i18n("Avoid drawing app windows when Overview, Desktop Grid or Present Windows fully covers the screen. Turn this off if you see flickering."));
    behavior->addWidget(skipCovered);
#endif
    auto *lightweight = new QPushButton(symbol(Symbol::Speed),i18n("Use lightweight rendering"), this);
    lightweight->setObjectName(u"lightweightWindows"_s);
    lightweight->setToolTip(i18n("Keep corners and popup appearance while turning off extra outlines and focus animations."));
    behavior->addWidget(lightweight);
    connect(lightweight, &QPushButton::clicked, this, [this] {
        auto values = popupValues();
        auto windows = windowValues();
        const auto light = readJson(u"looks.py"_s).value(u"Glass"_s).toObject().value(u"advanced"_s).toObject();
        for (const auto &key : {u"markTranslucent"_s, u"outline"_s, u"inactiveOutline"_s,
                               u"activeSecondWidth"_s, u"inactiveSecondWidth"_s,
                               u"activeOuterWidth"_s, u"inactiveOuterWidth"_s, u"duration"_s})
            windows[key] = light.value(key);
        values[u"advanced"_s] = windows;
        selectLook(values);
        status->setText(i18n("Lightweight window settings selected. Click Apply to save."));
    });
    auto *profilesPage = new QWidget(ui.tabWidget);
    profilesPage->setObjectName(u"profilesPage"_s);
    auto *profilesLayout = new QVBoxLayout(profilesPage);
    profilesLayout->setContentsMargins(0,0,0,0);
    profilesLayout->setSpacing(14);
    auto *library = new SettingsPair;
    profilesLayout->addWidget(library);
    auto *profileLayout = library->addGroup(Symbol::Saved,i18n("Saved looks"));
    explain(profileLayout,i18n("Preview a saved look, then choose Apply to keep it."));
    auto *tools = library->addGroup(Symbol::Recent,i18n("Transfer and scheduling"));
    ui.tabWidget->addTab(profilesPage, i18n("Saved looks"));
    ui.tabWidget->addTab(blurPage, i18n("Blur"));
    auto *row = new QHBoxLayout;
    profiles = new QComboBox(this);
    profiles->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    profiles->setPlaceholderText(i18n("Choose a saved look"));
    profileLayout->addWidget(profiles);
    auto *load = new QPushButton(i18n("Use this look"), this);
    auto *save = new QPushButton(i18n("Save this look…"), this);
    auto *remove = new QPushButton(i18n("Delete"), this);
    for (auto *button : {load, save})
        row->addWidget(button);
    profileLayout->addLayout(row);
    explain(tools,i18n("Move looks between desktops or switch them by time of day."));
    auto *transfer = new QHBoxLayout;
    tools->addLayout(transfer);
    auto *importLook = new QPushButton(symbol(Symbol::Download),i18n("Import…"));
    auto *exportLook = new QPushButton(symbol(Symbol::Upload),i18n("Export current…"));
    auto *schedule = new QPushButton(symbol(Symbol::Recent),i18n("Day and night…"));
    transfer->addWidget(importLook);
    transfer->addWidget(exportLook);
    tools->addWidget(schedule);
    connect(schedule, &QPushButton::clicked, this, &SetupPage::scheduleLooks);
    connect(exportLook, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getSaveFileName(this, i18n("Export current appearance"),
            u"rounded-look.json"_s, i18n("JSON profiles (*.json)"));
        if (path.isEmpty()) return;
        auto current = popupValues();
        current.insert(u"advanced"_s, windowValues());
        const auto data = QJsonDocument(current).toJson();
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit())
            QMessageBox::warning(this, i18n("Export failed"), file.errorString());
    });
    connect(importLook, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, i18n("Preview a look"), {}, i18n("JSON profiles (*.json)"));
        if (path.isEmpty()) return;
        const auto value = readJson(u"profiles.py"_s, {u"import"_s, path});
        if (value.isEmpty()) return;
        selectLook(value);
        ui.tabWidget->setCurrentWidget(this);
        status->setText(i18n("Imported for review. Choose Apply to use it or save a copy under Saved looks."));
    });
    auto *moreSaved = new QToolButton(profilesPage);
    moreSaved->setText(i18n("Manage looks and diagnose problems"));
    moreSaved->setProperty("disclosure",true);
    moreSaved->setCheckable(true);
    moreSaved->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    moreSaved->setArrowType(Qt::RightArrow);
    profilesLayout->addWidget(moreSaved);
    auto *savedTools = new QFrame(profilesPage);
    savedTools->setObjectName(u"settingsGroup"_s);
    auto *actions = new QVBoxLayout(savedTools);
    savedTools->hide();
    connect(moreSaved,&QToolButton::toggled,savedTools,[savedTools,moreSaved](bool open) {
        savedTools->setVisible(open);
        moreSaved->setArrowType(open?Qt::DownArrow:Qt::RightArrow);
    });
    actions->addWidget(remove);
    auto *check = new QPushButton(i18n("Check compatibility"), this);
    auto *restore = new QPushButton(i18n("Restore previous setup…"), this);
    actions->addWidget(check);
    auto *diagnostics = new QPushButton(i18n("Diagnostic report…"));
    actions->addWidget(diagnostics);
    connect(diagnostics, &QPushButton::clicked, this, [this] {
        QByteArray report;
        if (!run(u"python3"_s, {root + u"/scripts/diagnostics.py"_s}, &report)) return;
        QDialog dialog(this);
        dialog.setWindowTitle(i18n("Diagnostic report"));
        auto *layout = new QVBoxLayout(&dialog);
        auto *text = new QPlainTextEdit(QString::fromUtf8(report));
        text->setReadOnly(true);
        layout->addWidget(text);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        dialog.resize(520, 380);
        dialog.exec();
    });
    actions->addWidget(restore);
    profilesLayout->addWidget(savedTools);
    profilesLayout->addStretch();
    performanceLayout->addStretch();
    status = new QLabel(this);
    status->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    outer->addWidget(status);
    outer->setSpacing(0);

    profiles->setObjectName(u"setupProfiles"_s);
    load->setObjectName(u"loadProfile"_s);
    auto available = [this, load, remove] {
        load->setEnabled(profiles->currentIndex() >= 0);
        remove->setEnabled(profiles->currentIndex() >= 0);
    };
    connect(profiles, &QComboBox::currentIndexChanged, this, available);
    available();
    layout->addStretch();

    schema = readJson(u"effect-controls.py"_s, {u"schema"_s});
    const auto presets = readJson(u"looks.py"_s);
    const auto tour = presets.value(u"Match the demo"_s).toObject();
    demo->setEnabled(!tour.isEmpty());
    connect(demo, &QPushButton::clicked, this, [this, tour] { selectLook(tour); });
    int presetIndex = 0;
    const QStringList descriptions{i18n("12 px · Gray"), i18n("24 px · Glass"),
                                   i18n("18 px · Lilac"), i18n("24 px · Solid")};
    for (const auto &name : {u"Minimal"_s, u"Glass"_s, u"Soft"_s, u"Extra Rounded"_s}) {
        auto *button = new LookButton(name, descriptions[presetIndex], presetIndex, this);
        button->setObjectName(name);
        button->setEnabled(presets.contains(name));
        const auto preset = presets.value(name).toObject();
        button->setToolTip(i18n("Load %1 into the preview. Click Apply to save it.", name));
        (presetIndex < 2 ? first : second)->addWidget(button, 1);
        ++presetIndex;
        // Built-in styles change the look without erasing app exceptions.
        // Saved profiles and an explicit Defaults action still restore rules.
        auto style = preset;
        auto advanced = style.value(u"advanced"_s).toObject();
        for (const auto &key : {u"appRules"_s, u"inclusions"_s, u"exclusions"_s})
            advanced.remove(key);
        style.insert(u"advanced"_s, advanced);
        connect(button, &QPushButton::clicked, this, [this, style] { selectLook(style); });
    }
    connect(match, &QPushButton::clicked, this, [this] {
        const int px = sizes.value(radius->currentIndex())==u"square"_s ? 0 : (radius->currentIndex() + 2) * 6;
        ui.kcfg_Size->setValue(px);
        ui.kcfg_InactiveCornerRadius->setValue(px);
    });
    connect(pick, &QPushButton::clicked, this, [this] {
        const auto color = QColorDialog::getColor(palette().highlight().color(), this);
        if (!color.isValid())
            return;
        if (accent->findData(color.name()) < 0)
            accent->addItem(color.name(),color.name());
        accent->setCurrentIndex(accent->findData(color.name()));
    });
    connect(check, &QPushButton::clicked, this, [this] {
        QByteArray output;
        if (run(root + u"/install.sh"_s, {u"--check"_s, u"--no-build-effect"_s}, &output))
            QMessageBox::information(this, i18n("Compatibility"), QString::fromUtf8(output));
    });
    connect(restore, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, i18n("Restore previous setup"),
                                  i18n("Restore the original desktop appearance and discard pending edits?")) !=
            QMessageBox::Yes)
            return;
        if (run(root + u"/install.sh"_s, {u"--restore"_s})) {
            Q_EMIT restored();
            status->setText(i18n("Previous setup restored."));
        }
    });
    connect(save, &QPushButton::clicked, this, [this] { saveProfile(false); });
    connect(remove, &QPushButton::clicked, this, [this] { saveProfile(true); });
    connect(load, &QPushButton::clicked, this, [this] {
        if (profiles->currentIndex() >= 0) {
            selectLook(savedProfiles.value(profiles->currentText()).toObject());
            ui.tabWidget->setCurrentWidget(this);
        }
    });
    connect(before, &QCheckBox::toggled, this, &SetupPage::updatePreview);
    for (auto *box : {previewState,windowState,sampleType,previewZoom})
        connect(box,&QComboBox::currentIndexChanged,this,&SetupPage::updatePreview);
    connect(sampleApp,&QLineEdit::textChanged,this,&SetupPage::updatePreview);
    connect(ui.kcfg_Size, &QDoubleSpinBox::valueChanged, this, &SetupPage::updatePreview);
    connect(ui.kcfg_InactiveCornerRadius, &QDoubleSpinBox::valueChanged, this, &SetupPage::updatePreview);
    auto change = [this] {
        if (updating)
            return;
        before->setChecked(false);
        updatePreview();
        Q_EMIT edited();
    };
    connect(transparency, &QSlider::valueChanged, this, change);
    for (auto *box : {glass, motion, sync, blur, windowBlur})
        connect(box, &QCheckBox::toggled, this, change);
    for (auto *box : {radius, tooltipRadius, accent})
        connect(box, &QComboBox::currentIndexChanged, this, change);
}

bool SetupPage::run(const QString &program, const QStringList &args, QByteArray *output)
{
    QProcess process;
    process.start(program, args);
    if (!process.waitForStarted(3000) || !process.waitForFinished(30000) ||
        process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const auto error = QString::fromUtf8(process.readAllStandardError()).trimmed();
        status->setText(error.isEmpty() ? process.errorString() : error);
        ui.tabWidget->setCurrentWidget(this);
        return false;
    }
    if (output)
        *output = process.readAllStandardOutput();
    return true;
}

QJsonObject SetupPage::readJson(const QString &script, const QStringList &args)
{
    QByteArray data;
    if (!run(u"python3"_s, QStringList{root + u"/scripts/"_s + script} + args, &data))
        return {};
    return QJsonDocument::fromJson(data).object();
}

QJsonObject SetupPage::popupValues() const
{
    return {{u"radius"_s, sizes.value(radius->currentIndex())},
            {u"tooltipRadius"_s, tooltipRadius->currentData().toString()},
            {u"accent"_s, accent->currentData().toString()},
            {u"glass"_s, glass->isChecked()},
            {u"transparency"_s, transparency->value()},
            {u"motion"_s, motion->isChecked()},
            {u"sync"_s, sync->isChecked()},
            {u"windowBlur"_s, windowBlur->isChecked()},
            {u"blur"_s, blur->isChecked()}};
}

QJsonObject SetupPage::windowValues() const
{
    QJsonObject result;
    for (auto it = schema.begin(); it != schema.end(); ++it) {
        auto *field = ui.tabWidget->findChild<QWidget *>(u"kcfg_"_s + it.value().toString());
        if (!field)
            continue;
        QVariant value = field->property(propertyFor(field));
        if (value.metaType().id() == QMetaType::QColor)
            value = value.value<QColor>().name();
        result.insert(it.key(), QJsonValue::fromVariant(value));
    }
    result.insert(u"inclusions"_s, listText(ui.InclusionList));
    result.insert(u"exclusions"_s, listText(ui.ExclusionList));
    return result;
}

void SetupPage::setPopup(const QJsonObject &v)
{
    QScopedValueRollback guard(updating, true);
    before->setChecked(false);
    tooltipRadius->setCurrentIndex(qMax(0, tooltipRadius->findData(v.value(u"tooltipRadius"_s).toString())));
    radius->setCurrentIndex(sizes.indexOf(v.value(u"radius"_s).toString()));
    const auto color = v.value(u"accent"_s).toString();
    if (accent->findData(color) < 0)
        accent->addItem(color,color);
    accent->setCurrentIndex(accent->findData(color));
    glass->setChecked(v.value(u"glass"_s).toBool());
    transparency->setValue(v.value(u"transparency"_s).toInt(16));
    if (v.contains(u"windowBlur"_s) || v.contains(u"blur"_s))
        windowBlur->setChecked(v.value(u"windowBlur"_s).toBool(v.value(u"blur"_s).toBool()));
    if (v.contains(u"blur"_s))
        blur->setChecked(v.value(u"blur"_s).toBool());
    if (v.contains(u"motion"_s))
        motion->setChecked(v.value(u"motion"_s).toBool());
    if (v.contains(u"sync"_s))
        sync->setChecked(v.value(u"sync"_s).toBool());
    updatePreview();
}

void SetupPage::reload()
{
    updateProfiles(profiles->currentText());
    baseline = defaults;
    const auto saved = readJson(u"looks.py"_s, {state + u"preset.json"_s});
    if (!saved.isEmpty()) {
        baseline[u"tooltipRadius"_s] = saved.value(u"tooltipRadius"_s).toString(u"follow"_s);
        baseline[u"radius"_s] = saved.value(u"radius"_s);
        baseline[u"accent"_s] = saved.value(u"accent"_s);
        baseline[u"glass"_s] = saved.value(u"finish"_s) == u"glass"_s;
        baseline[u"transparency"_s] = saved.value(u"transparency"_s).toInt(16);
    }
    const auto surfaces = readJson(u"surface-style.py"_s,{u"read"_s});
    const auto popups = surfaces.value(u"popups"_s).toObject();
    for (auto it=popups.begin();it!=popups.end();++it) baseline.insert(it.key(),it.value());
    const auto global = KSharedConfig::openConfig(u"kdeglobals"_s);
    global->reparseConfiguration();
    baseline[u"motion"_s] = global->group(u"KDE"_s).readEntry("AnimationDurationFactor", 1.0) == 0.75;
    baseline[u"sync"_s] =
        QFileInfo::exists(qEnvironmentVariable("XDG_CONFIG_HOME", QDir::homePath() + u"/.config"_s) +
                          u"/systemd/user/default.target.wants/kde-rounded-colors.path"_s);
    const auto kwin = KSharedConfig::openConfig(u"kwinrc"_s);
    kwin->reparseConfiguration();
    const auto themePath = qEnvironmentVariable("XDG_DATA_HOME", QDir::homePath() + u"/.local/share"_s)
                           + u"/plasma/desktoptheme/Default-Rounded-Popups/plasmarc"_s;
    const KConfig theme(themePath, KConfig::SimpleConfig);
    baseline[u"windowBlur"_s] = kwin->group(u"Plugins"_s).readEntry("blurEnabled", true);
    bool blurAvailable = baseline.value(u"windowBlur"_s).toBool();
#ifdef ROUNDED_PLASMA_BLUR
    blurAvailable |= kwin->group(u"Round-Corners"_s).readEntry("PlasmaOnlyBlur", false);
#endif
    baseline[u"blur"_s] = blurAvailable
                          && QFileInfo::exists(themePath) && theme.group(u"BlurBehindEffect"_s).readEntry("enabled", true);
    baselineWindows = windowValues();
    setPopup(baseline);
    auto initial = popupValues();
    initial.insert(u"advanced"_s, baselineWindows);
    history.reset(initial);
    rememberEdit();
}

bool SetupPage::changed() const
{
    return popupValues() != baseline ||
           listText(ui.InclusionList) != baselineWindows.value(u"inclusions"_s).toString() ||
           listText(ui.ExclusionList) != baselineWindows.value(u"exclusions"_s).toString();
}
bool SetupPage::atDefaults() const { return popupValues() == defaults; }

void SetupPage::resetDefaults()
{
    selectLook(readJson(u"looks.py"_s).value(u"Glass"_s).toObject());
    setPopup(defaults);
    Q_EMIT edited();
}

bool SetupPage::apply()
{
    const auto current = popupValues();
    // Window-only edits should still work without installing a Plasma theme.
    if (current == baseline && !QFileInfo::exists(state + u"settings.json"_s))
        return true;
    if (current != baseline) {
        QStringList args{u"--keep-motion"_s, u"--theme-only"_s, u"--solid"_s, u"--radius"_s, sizes.value(radius->currentIndex()), u"--accent"_s, accent->currentData().toString()};
        args << u"--tooltip-radius"_s << tooltipRadius->currentData().toString();
        if (blur->isChecked() == baseline.value(u"blur"_s).toBool() &&
            windowBlur->isChecked() == baseline.value(u"windowBlur"_s).toBool())
            args << u"--keep-blur"_s;
        else if (blur->isChecked() && !windowBlur->isChecked())
            args << u"--plasma-blur"_s;
        else
            args << (blur->isChecked() ? u"--blur"_s : windowBlur->isChecked() ? u"--window-blur"_s : u"--no-blur"_s);
        if (glass->isChecked())
            args << u"--transparency"_s << QString::number(transparency->value());
        if (motion->isChecked() != baseline.value(u"motion"_s).toBool())
            args << (motion->isChecked() ? u"--minimal-motion"_s : u"--normal-motion"_s);
        if (!run(root + u"/install.sh"_s, args))
            return false;
    }
    if (sync->isChecked() != baseline.value(u"sync"_s).toBool() &&
        !run(u"python3"_s, {root + u"/scripts/sync-service.py"_s, sync->isChecked() ? u"enable"_s : u"disable"_s}))
        return false;
    const auto now = windowValues();
    QJsonArray keys;
    for (auto it = now.begin(); it != now.end(); ++it)
        if (it.value() != baselineWindows.value(it.key()))
            keys.append(schema.value(it.key()));
    if (!keys.isEmpty() &&
        !run(u"python3"_s, {root + u"/scripts/state.py"_s, u"save"_s, u"native"_s,
                            QString::fromUtf8(QJsonDocument(keys).toJson(QJsonDocument::Compact))}))
        return false;
    status->clear();
    return true;
}

void SetupPage::selectLook(const QJsonObject &values)
{
#ifndef ROUNDED_PLASMA_BLUR
    if (values.value(u"blur"_s).toBool() && !values.value(u"windowBlur"_s).toBool(true)) {
        status->setText(i18n("This look requires Plasma-only blur on KWin 6.8 Wayland."));
        return;
    }
#endif
    const auto advanced = values.value(u"advanced"_s).toObject();
    if (!advanced.isEmpty() &&
        !run(u"python3"_s, {root + u"/scripts/effect-controls.py"_s, u"validate"_s,
                            QString::fromUtf8(QJsonDocument(advanced).toJson(QJsonDocument::Compact))}))
        return;
    setPopup(values);
    const QSignalBlocker animation(ui.AnimationCheckbox), primary(ui.primaryOutline), second(ui.secondaryOutline),
        outer(ui.outerOutline);
    for (auto it = advanced.begin(); it != advanced.end(); ++it) {
        auto *field =
            ui.tabWidget->findChild<QWidget *>(u"kcfg_"_s + schema.value(it.key()).toString());
        if (!field)
            continue;
        QVariant value = it.value().toVariant();
        if (qobject_cast<KColorButton *>(field))
            value = QColor(value.toString());
        field->setProperty(propertyFor(field), value);
    }
    for (const auto &key : {u"inclusions"_s, u"exclusions"_s}) {
        if (!advanced.contains(key))
            continue;
        auto *list = key == u"inclusions"_s ? ui.InclusionList : ui.ExclusionList;
        list->clear();
        list->addItems(advanced.value(key).toString().split(u',', Qt::SkipEmptyParts));
    }
    ui.AnimationCheckbox->setChecked(ui.kcfg_AnimationDuration->value() > 0);
    ui.kcfg_AnimationDuration->setEnabled(ui.AnimationCheckbox->isChecked());
    ui.primaryOutline->setChecked(ui.kcfg_OutlineThickness->value() > 0 ||
                                  ui.kcfg_InactiveOutlineThickness->value() > 0);
    ui.secondaryOutline->setChecked(ui.kcfg_SecondOutlineThickness->value() > 0 ||
                                    ui.kcfg_InactiveSecondOutlineThickness->value() > 0);
    ui.outerOutline->setChecked(ui.kcfg_OuterOutlineThickness->value() > 0 ||
                                ui.kcfg_InactiveOuterOutlineThickness->value() > 0);
    for (auto *group : {ui.primaryOutline, ui.secondaryOutline, ui.outerOutline})
        for (auto *child : group->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            child->setVisible(group->isChecked());
    updatePreview();
    status->clear();
    Q_EMIT edited();
}

void SetupPage::updateProfiles(const QString &selected)
{
    savedProfiles = readJson(u"looks.py"_s, {profilesFile});
    profiles->clear();
    profiles->addItems(savedProfiles.keys());
    profiles->setCurrentIndex(qMax(0, profiles->findText(selected)));
}

void SetupPage::scheduleLooks()
{
    QDialog dialog(this);
    dialog.setWindowTitle(i18n("Day and night"));
    auto *form = new QFormLayout(&dialog);
    QFile file(state + u"schedule.json"_s);
    QJsonObject saved;
    if (file.open(QIODevice::ReadOnly)) saved = QJsonDocument::fromJson(file.readAll()).object();
    auto *active = new QCheckBox(i18n("Automatically switch saved looks"));
    active->setChecked(!saved.isEmpty());
    form->addRow(active);
    auto period = [&](const QString &name, const QString &key, QTime fallback) {
        auto *box = new QComboBox;
        box->addItems(savedProfiles.keys());
        box->setCurrentText(saved.value(key + u"Name"_s).toString());
        auto *clock = new QTimeEdit;
        clock->setDisplayFormat(u"HH:mm"_s);
        const auto time = QTime::fromString(saved.value(key + u"Start"_s).toString(), u"HH:mm"_s);
        clock->setTime(time.isValid() ? time : fallback);
        auto *row = new QHBoxLayout;
        row->addWidget(box,1);
        row->addWidget(clock);
        form->addRow(name, row);
        return std::pair(box,clock);
    };
    const auto day = period(i18n("Day"), u"day"_s, QTime(7,0));
    const auto night = period(i18n("Night"), u"night"_s, QTime(19,0));
    auto *hint = new QLabel(i18n("Save two looks first. The timer uses copies of the selected looks at local times and after login. Saving this schedule takes effect independently of Apply."));
    hint->setWordWrap(true);
    form->addRow(hint);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    form->addRow(buttons);
    dialog.resize(460, dialog.sizeHint().height());
    if (!dialog.exec()) return;
    QStringList args{root + u"/scripts/profiles.py"_s};
    if (active->isChecked()) {
        if (day.first->currentText() == night.first->currentText()) {
            QMessageBox::warning(this,i18n("Day and night"),i18n("Choose two different saved looks."));
            return;
        }
        args << u"schedule"_s << day.second->text() << night.second->text()
             << day.first->currentText() << night.first->currentText();
    } else args << u"disable"_s;
    if (run(u"python3"_s, args))
        QMessageBox::information(this, i18n("Day and night"), active->isChecked() ?
            i18n("Schedule enabled.") : i18n("Schedule disabled."));
}

void SetupPage::saveProfile(bool remove)
{
    auto name = profiles->currentText();
    if (!remove)
        name = QInputDialog::getText(this, i18n("Save profile"), i18n("Name")).trimmed();
    if (name.isEmpty())
        return;
    updateProfiles(name);
    if (savedProfiles.contains(name) &&
        QMessageBox::question(this, i18n("Profiles"),
                              remove ? i18n("Delete %1?", name) : i18n("Replace %1?", name)) != QMessageBox::Yes)
        return;
    auto next = savedProfiles;
    if (remove)
        next.remove(name);
    else {
        auto values = popupValues();
        values.insert(u"advanced"_s, windowValues());
        values.insert(u"effect"_s, true);
        next.insert(name, values);
    }
    QDir().mkpath(state);
    QSaveFile file(profilesFile);
    const auto data = QJsonDocument(next).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        status->setText(file.errorString());
        return;
    }
    updateProfiles(name);
    status->setText(remove ? i18n("Profile deleted.") : i18n("Profile saved."));
    ui.tabWidget->setCurrentWidget(this);
}

void SetupPage::watchControls()
{
    // Coalesce multi-field preset/loading changes and update for every native control.
    auto schedule = [this] { refreshTimer->start(0); };
    auto *rootWidget = ui.tabWidget;
    for (auto *field : rootWidget->findChildren<QWidget *>()) {
        if (!field->objectName().startsWith(u"kcfg_"_s)) continue;
        auto changedField = [this,field] {
            // Follow the setting currently being edited, without moving the preview during loads.
            if (field->hasFocus() || field->isAncestorOf(QApplication::focusWidget())) {
                before->setChecked(false);
                const auto name = field->objectName();
                if (name.contains(u"Inactive"_s)) previewState->setCurrentIndex(1);
                else if (name.contains(u"Active"_s) || name.contains(u"Outline"_s) || name == u"kcfg_Size"_s)
                    previewState->setCurrentIndex(0);
                if (name.contains(u"FullScreen"_s)) windowState->setCurrentIndex(3);
                else if (name.contains(u"Maximize"_s)) windowState->setCurrentIndex(2);
                else if (name.contains(u"Tile"_s)) windowState->setCurrentIndex(1);
                if (name == u"kcfg_IncludeNormalWindows"_s) sampleType->setCurrentIndex(0);
                if (name == u"kcfg_IncludeDialogs"_s) sampleType->setCurrentIndex(1);
                if (name == u"kcfg_IncludePopups"_s) sampleType->setCurrentIndex(2);
            }
            refreshTimer->start(0);
        };
        if (auto *v = qobject_cast<QLineEdit *>(field)) connect(v,&QLineEdit::textChanged,this,changedField);
        else if (auto *v = qobject_cast<QDoubleSpinBox *>(field)) connect(v,&QDoubleSpinBox::valueChanged,this,changedField);
        else if (auto *v = qobject_cast<QSpinBox *>(field)) connect(v,&QSpinBox::valueChanged,this,changedField);
        else if (auto *v = qobject_cast<QComboBox *>(field)) connect(v,&QComboBox::currentIndexChanged,this,changedField);
        else if (auto *v = qobject_cast<KColorButton *>(field)) connect(v,&KColorButton::changed,this,changedField);
        else if (auto *v = qobject_cast<QAbstractButton *>(field)) connect(v,&QAbstractButton::toggled,this,changedField);
        else if (auto *v = qobject_cast<QAbstractSlider *>(field)) connect(v,&QAbstractSlider::valueChanged,this,changedField);
    }
    for (auto *list : {ui.InclusionList,ui.ExclusionList}) {
        connect(list->model(),&QAbstractItemModel::rowsInserted,this,schedule);
        connect(list->model(),&QAbstractItemModel::rowsRemoved,this,schedule);
        connect(list->model(),&QAbstractItemModel::dataChanged,this,schedule);
        connect(list->model(),&QAbstractItemModel::modelReset,this,schedule);
    }
}

void SetupPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    looks->setDirection(width() < 710 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    // Recalculate the full page after the preset rows wrap. The scroll area
    // can otherwise keep the old row widths when switching from a wide page.
    auto *page = looks->parentWidget()->layout();
    page->invalidate();
    page->activate();
}

void SetupPage::rememberEdit()
{
    auto current = popupValues();
    current.insert(u"advanced"_s, windowValues());
    history.record(current);
    undo->setEnabled(history.canUndo());
    redo->setEnabled(history.canRedo());
}

QWidget *SetupPage::previewScene() const
{
    return preview;
}

void SetupPage::expandedPreview()
{
    QDialog dialog(this);
    dialog.setWindowTitle(i18n("Rounded Setup preview"));
    dialog.setStyleSheet(settingsStyle(palette()));
    auto *layout = new QVBoxLayout(&dialog);
    auto *scene = new Preview(&dialog);
    scene->setMinimumHeight(250);
    scene->setMaximumHeight(QWIDGETSIZE_MAX);
    scene->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    layout->addWidget(scene, 1);
    auto *bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto *saved = new SettingSwitch(i18n("Before"));
    saved->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    saved->setChecked(before->isChecked());
    bar->addWidget(saved);
    auto copy = [bar](QComboBox *source) {
        auto *box = new QComboBox;
        for (int i=0; i<source->count(); ++i) box->addItem(source->itemText(i));
        box->setCurrentIndex(source->currentIndex());
        box->setAccessibleName(source->accessibleName());
        bar->addWidget(box);
        return box;
    };
    auto *focus = copy(previewState);
    auto *geometry = copy(windowState);
    auto *type = copy(sampleType);
    auto *zoom = copy(previewZoom);
    const auto render = [=, this] {
        scene->setState(saved->isChecked() ? baselineWindows : windowValues(),
                        saved->isChecked() ? baseline : popupValues(), focus->currentIndex(),
                        geometry->currentIndex(), type->currentIndex(), sampleApp->text(), zoom->currentIndex()+1);
    };
    for (auto *box : {focus, geometry, type, zoom})
        connect(box, &QComboBox::currentIndexChanged, &dialog, render);
    connect(saved, &QCheckBox::toggled, &dialog, render);
    auto *play = new QPushButton(i18n("Play focus"));
    bar->addWidget(play);
    connect(play, &QPushButton::clicked, scene, &Preview::replayFocus);
    render();
    dialog.resize(window()->size());
    dialog.exec();
}

void SetupPage::updatePreview()
{
    if (!updating) remember->start(0);
    const bool saved = before->isChecked();
    const auto popups = saved ? baseline : popupValues();
    const auto windows = saved ? baselineWindows : windowValues();
    preview->setState(windows,popups,previewState->currentIndex()==1,windowState->currentIndex(),
                      sampleType->currentIndex(),sampleApp->text(),previewZoom->currentIndex()+1);
    const auto now = windowValues();
    const auto popupNow = popupValues();
    int changes = 0;
    for (auto it = now.begin(); it != now.end(); ++it) changes += it.value()!=baselineWindows.value(it.key());
    for (auto it = popupNow.begin(); it != popupNow.end(); ++it) changes += it.value()!=baseline.value(it.key());
    review->setText(i18n("Review (%1)",changes));
    review->setEnabled(changes>0);
    summary->setText((saved ? i18n("Saved") : i18n("Pending")) + u" · "_s +
        i18n("Window %1 px",preview->property("effectiveRadius").toDouble()) + u" · "_s + preview->explanation());
}

void SetupPage::reviewChanges()
{
    QDialog dialog(this);
    dialog.setWindowTitle(i18n("Review pending changes"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *table = new QTableWidget(0,3,&dialog);
    table->setObjectName(u"pendingChangesTable"_s);
    table->setHorizontalHeaderLabels({i18n("Setting"),i18n("Saved"),i18n("Pending")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    const auto label = [](const QJsonValue &v) {
        if (v.isBool()) return v.toBool() ? i18n("On") : i18n("Off");
        if (v.isString()) return v.toString().isEmpty() ? i18n("None") : v.toString();
        return QString::number(v.toDouble());
    };
    const auto rows = [&](const QJsonObject &now,const QJsonObject &old,const QString &section) {
        for (auto it=now.begin();it!=now.end();++it) {
            if (it.value()==old.value(it.key())) continue;
            auto name=it.key(); name.replace(QRegularExpression(u"([a-z])([A-Z])"_s),u"\\1 \\2"_s);
            const int row=table->rowCount(); table->insertRow(row);
            table->setItem(row,0,new QTableWidgetItem(section+u" · "_s+name));
            table->setItem(row,1,new QTableWidgetItem(label(old.value(it.key()))));
            table->setItem(row,2,new QTableWidgetItem(label(it.value())));
        }
    };
    rows(popupValues(),baseline,i18n("Desktop"));
    rows(windowValues(),baselineWindows,i18n("Window"));
    layout->addWidget(table);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    layout->addWidget(buttons);
    dialog.resize(720,440);
    dialog.exec();
}
