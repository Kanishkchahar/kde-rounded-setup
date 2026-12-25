#include "KCM.h"
#include "kwineffects_interface.h"
#include "ui_KCM.h"
#include <QLineEdit>
#include <QScrollArea>
#include <QTabBar>
#include <QSplitter>
#include <QMessageBox>

#ifdef ROUNDED_SETUP_ROOT
#include "SetupPage.h"
#include "EasyControls.h"
#include "SurfacePage.h"
#endif

ShapeCorners::KCM::KCM(QObject *parent, const KPluginMetaData &args) : KCModule(parent, args), ui(new Ui::Form)
{
    // Set up the UI
    ui->setupUi(KCModule::widget());
#ifdef ROUNDED_SETUP_ROOT
    setup = new SetupPage(*ui);
    ui->tabWidget->insertTab(0, setup, i18n("Looks"));
    ui->tabWidget->setTabText(ui->tabWidget->indexOf(ui->roundnessTab), i18n("Window corners"));
    ui->tabWidget->setTabText(ui->tabWidget->indexOf(ui->inclusionsTab), i18n("App rules"));
    // Focus animation belongs with the other window controls, not above every page.
    ui->verticalLayout_4->removeItem(ui->formLayout);
    auto *windowLayout = qobject_cast<QBoxLayout *>(ui->roundnessTab->layout());
    if (windowLayout)
        windowLayout->insertLayout(windowLayout->count() - 1, ui->formLayout);
    ui->AnimationCheckbox->setText(i18n("Animate focus changes"));
    ui->AnimationCheckbox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->formLayout->setFormAlignment(Qt::AlignTop);
    auto *matchInactive = new QPushButton(i18n("Match unfocused corners to focused"), ui->roundnessTab);
    matchInactive->setObjectName(QStringLiteral("matchInactiveCorners"));
    matchInactive->setToolTip(i18n("Copy the focused window radius without changing shadows or outlines."));
    if (windowLayout) windowLayout->insertWidget(0, matchInactive);
    connect(matchInactive, &QPushButton::clicked, this, [this] {
        ui->kcfg_InactiveCornerRadius->setValue(ui->kcfg_Size->value());
    });
    auto *windowSearch = new QLineEdit(ui->inclusionsTab);
    windowSearch->setObjectName(QStringLiteral("windowSearch"));
    windowSearch->setPlaceholderText(i18n("Find an open app by name or window title…"));
    windowSearch->setClearButtonEnabled(true);
    windowSearch->setAccessibleName(i18n("Find an open app"));
    ui->windowListColumn->insertWidget(1, windowSearch);
    connect(windowSearch, &QLineEdit::textChanged, this, &KCM::filter_windows);
    ui->currentWindowList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->currentWindowList->setSelectionBehavior(QAbstractItemView::SelectRows);

    auto *shadowHint = new QLabel(i18n("Native shadows follow your window decoration and use less custom rendering. Choose custom shadows to adjust their size and color."), ui->shadowsTab);
    shadowHint->setWordWrap(true);
    ui->verticalLayout_7->insertWidget(0, shadowHint);
    ui->verticalLayout_7->setAlignment(Qt::AlignTop);
    ui->activeShadowGroupBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    ui->inactiveShadowGroupBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    ui->kcfg_MarkWindowsTranslucent->setText(i18n("Repaint behind rounded corners"));
    for (auto *group : {ui->primaryOutline, ui->secondaryOutline, ui->outerOutline}) {
        group->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        connect(group, &QGroupBox::toggled, this, [group](bool enabled) {
            for (auto *child : group->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                child->setVisible(enabled);
        });
    }
    easy = new EasyControls(*ui,this);
    // Stop proxy callbacks before the form's models emit reset signals during teardown.
    connect(widget(),&QObject::destroyed,this,[this] { delete easy; easy=nullptr; });
    // Each detailed page can scroll independently on smaller displays.
    for (int i = 1; i < ui->tabWidget->count(); ++i) {
        auto *page = ui->tabWidget->widget(i);
        if (page == ui->outlineTab) continue;
        const auto title = ui->tabWidget->tabText(i);
        ui->tabWidget->removeTab(i);
        auto *scroll = new QScrollArea(ui->tabWidget);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(page);
        ui->tabWidget->insertTab(i, scroll, title);
    }
    ui->tabWidget->tabBar()->hide();
    ui->tabWidget->setDocumentMode(true);
    ui->tabWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    auto *navigation = new QListWidget(widget());
    navigation->setObjectName(QStringLiteral("settingsNavigation"));
    navigation->setAccessibleName(i18n("Settings sections"));
    navigation->setFixedWidth(174);
    navigation->setFrameShape(QFrame::NoFrame);
    navigation->setSpacing(4);
    navigation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const QStringList icons{QStringLiteral("preferences-desktop-theme"), QStringLiteral("preferences-system-windows"),
                            QStringLiteral("view-preview"), QStringLiteral("draw-rectangle"),
                            QStringLiteral("view-list-details"), QStringLiteral("speedometer"),
                            QStringLiteral("document-save")};
    const QStringList hints{i18n("Presets, popups and transparency"), i18n("Focused and unfocused window shape"),
                            i18n("Native and custom shadows"), i18n("Border colors and layers"),
                            i18n("Per-application exceptions"), i18n("Motion and rendering cost"),
                            i18n("Save, load and restore looks")};
    for (int i = 0; i < ui->tabWidget->count(); ++i) {
        auto *item = new QListWidgetItem(QIcon::fromTheme(icons.value(i)), ui->tabWidget->tabText(i), navigation);
        item->setSizeHint(QSize(160, 44));
        item->setToolTip(hints.value(i));
    }
    ui->verticalLayout_4->removeWidget(ui->tabWidget);
    auto *body = new QHBoxLayout;
    body->setSpacing(12);
    body->addWidget(navigation);
    auto *right = new QWidget(widget());
    right->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Expanding);
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0,0,0,0);
    // Give the preview its own viewport so narrow layouts cannot overlap the editor.
    auto *previewArea = new QScrollArea(right);
    previewArea->setObjectName(QStringLiteral("sharedPreviewViewport"));
    previewArea->setFrameShape(QFrame::NoFrame);
    previewArea->setWidgetResizable(true);
    previewArea->setFixedHeight(290);
    connect(setup,&SetupPage::previewHeightChanged,previewArea,&QWidget::setFixedHeight);
    previewArea->setWidget(setup->previewWidget());
    auto *sections = new QSplitter(Qt::Vertical,right);
    sections->setObjectName(QStringLiteral("previewEditorSplit"));
    sections->setChildrenCollapsible(false);
    sections->setHandleWidth(4);
    sections->addWidget(previewArea);
    sections->addWidget(ui->tabWidget);
    sections->setStretchFactor(0,0);
    sections->setStretchFactor(1,1);
    sections->setSizes({290,480});
    rightLayout->addWidget(sections,1);
    body->addWidget(right, 1);
    details = new QWidget(widget());
    details->setObjectName(QStringLiteral("detailedSettings"));
    auto *detailsLayout=new QVBoxLayout(details);
    auto *back=new QPushButton(i18n("Back to simple settings"),details);
    back->setObjectName(QStringLiteral("backToSimple"));
    detailsLayout->addWidget(back,0,Qt::AlignLeft);
    detailsLayout->addLayout(body);
    ui->verticalLayout_4->addWidget(details);
    details->hide();
    surfaces=new SurfacePage(widget());
    ui->verticalLayout_4->addWidget(surfaces);
    setButtons(NoAdditionalButton);
    connect(surfaces,&SurfacePage::edited,this,[this]{unmanagedWidgetChangeState(surfaces->changed() || surfaces->busy());});
    connect(surfaces,&SurfacePage::advancedRequested,this,[this]{
        if(surfaces->changed()) {
            QMessageBox::information(widget(),i18n("Unapplied changes"),i18n("Apply or reset your changes in each tab before opening detailed settings."));
            return;
        }
        load();
        simpleMode=false;surfaces->hide();details->show();setButtons(Apply | Default);
    });
    connect(back,&QPushButton::clicked,this,[this]{
        if(needsSave()) {
            QMessageBox::information(widget(),i18n("Unapplied changes"),i18n("Apply or reset your detailed changes before returning."));
            return;
        }
        simpleMode=true;load();details->hide();surfaces->show();setButtons(NoAdditionalButton);
    });
    connect(navigation, &QListWidget::currentRowChanged, ui->tabWidget, &QTabWidget::setCurrentIndex);
    connect(ui->tabWidget, &QTabWidget::currentChanged, navigation, qOverload<int>(&QListWidget::setCurrentRow));
    navigation->setCurrentRow(0);
    widget()->setMinimumSize(760, 700);
    widget()->resize(900, 800);
    ui->tabWidget->setCurrentIndex(0);
    connect(setup, &SetupPage::edited, this, [this] {
        if (easy) easy->refresh();
        unmanagedWidgetChangeState(setup->changed() || rulesChanged);
        unmanagedWidgetDefaultState(setup->atDefaults());
    });
    connect(setup, &SetupPage::restored, this, [this] {
        load();
        OrgKdeKwinEffectsInterface interface(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                                             QDBusConnection::sessionBus());
        interface.reconfigureEffect(QStringLiteral("kwin4_effect_shapecorners"));
    });
#endif
    ui->currentWindowList->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    addConfig(&config, KCModule::widget());
#ifdef ROUNDED_SETUP_ROOT
    setup->watchControls();
#endif

    for (auto *radius : {ui->kcfg_Size, ui->kcfg_InactiveCornerRadius}) {
        radius->setDecimals(0);
        radius->setMaximum(100);
        radius->setSuffix(i18n(" px"));
    }
    for (auto *shadow : {ui->kcfg_ShadowSize, ui->kcfg_InactiveShadowSize}) {
        shadow->setDecimals(0);
        shadow->setMaximum(200);
    }

    // Initialize color previews and window list
    update_colors();
    update_windows();

    // Set icons for palette combo boxes based on current palette colors
    constexpr int size = 16;
    QPixmap       pix(size, size);
    for (int index = 0; index < ui->kcfg_ActiveOutlinePalette->count(); ++index) {
        auto color = palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(index));
        pix.fill(color);
        const QIcon icon(pix);
        ui->kcfg_ActiveOutlinePalette->setItemIcon(index, icon);
        ui->kcfg_ActiveSecondOutlinePalette->setItemIcon(index, icon);
        ui->kcfg_ActiveOuterOutlinePalette->setItemIcon(index, icon);
        ui->kcfg_ActiveShadowPalette->setItemIcon(index, icon);

        color = palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index));
        pix.fill(color);
        const QIcon icon2(pix);
        ui->kcfg_InactiveOutlinePalette->setItemIcon(index, icon2);
        ui->kcfg_InactiveSecondOutlinePalette->setItemIcon(index, icon2);
        ui->kcfg_InactiveOuterOutlinePalette->setItemIcon(index, icon2);
        ui->kcfg_InactiveShadowPalette->setItemIcon(index, icon2);
    }

    // Connect UI signals to slots for color and palette changes
    connect(ui->kcfg_ActiveOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_InactiveOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_OutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveOutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_ActiveOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);

    connect(ui->kcfg_ActiveSecondOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_InactiveSecondOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_SecondOutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveSecondOutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_ActiveSecondOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveSecondOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);

    connect(ui->kcfg_ActiveOuterOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_InactiveOuterOutlinePalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_OuterOutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveOuterOutlineColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_ActiveOuterOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveOuterOutlineUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);

    connect(ui->kcfg_ActiveShadowPalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_InactiveShadowPalette, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &KCM::update_colors);
    connect(ui->kcfg_ShadowColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveShadowColor, &KColorButton::changed, this, &KCM::update_colors);
    connect(ui->kcfg_ActiveShadowUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);
    connect(ui->kcfg_InactiveShadowUsePalette, &QRadioButton::toggled, this, &KCM::update_colors);

    // Enable/disable shadow controls based on native decoration shadow usage
    connect(ui->kcfg_UseNativeDecorationShadows, &QRadioButton::toggled, [this] {
        const auto &useCustomShadows = !ui->kcfg_UseNativeDecorationShadows->isChecked();
        ui->UseCustomShadows->setChecked(useCustomShadows);
        ui->activeShadowGroupBox->setEnabled(useCustomShadows);
        ui->inactiveShadowGroupBox->setEnabled(useCustomShadows);
        ui->activeShadowGroupBox->setVisible(useCustomShadows);
        ui->inactiveShadowGroupBox->setVisible(useCustomShadows);
    });

    // Enable/disable the squircleness control based on whether squircle corners are used
    connect(ui->kcfg_UseSquircleShape, &QCheckBox::toggled, [this](bool useSquircle) {
        ui->squirclenessLabel->setEnabled(useSquircle);
        ui->kcfg_Squircleness->setEnabled(useSquircle);
    });

    // Show each outline's gradient controls (second color + angle) only while its "Gradient" box is ticked.
    const auto wireGradientDisclosure = [this](QAbstractButton *toggle, const QList<QWidget *> &widgets) {
        const auto apply = [toggle, widgets] {
            for (auto *const widget: widgets) {
                widget->setVisible(toggle->isChecked());
            }
        };
        connect(toggle, &QAbstractButton::toggled, this, apply);
        apply();
    };
    wireGradientDisclosure(ui->kcfg_OutlineIsGradient, {ui->label_OutlineColor2, ui->kcfg_OutlineColor2,
                                                        ui->label_OutlineAngle, ui->kcfg_OutlineGradientAngle});
    wireGradientDisclosure(ui->kcfg_InactiveOutlineIsGradient,
                           {ui->label_InactiveOutlineColor2, ui->kcfg_InactiveOutlineColor2,
                            ui->label_InactiveOutlineAngle, ui->kcfg_InactiveOutlineGradientAngle});
    wireGradientDisclosure(ui->kcfg_SecondOutlineIsGradient,
                           {ui->label_SecondOutlineColor2, ui->kcfg_SecondOutlineColor2, ui->label_SecondOutlineAngle,
                            ui->kcfg_SecondOutlineGradientAngle});
    wireGradientDisclosure(ui->kcfg_InactiveSecondOutlineIsGradient,
                           {ui->label_InactiveSecondOutlineColor2, ui->kcfg_InactiveSecondOutlineColor2,
                            ui->label_InactiveSecondOutlineAngle, ui->kcfg_InactiveSecondOutlineGradientAngle});
    wireGradientDisclosure(ui->kcfg_OuterOutlineIsGradient,
                           {ui->label_OuterOutlineColor2, ui->kcfg_OuterOutlineColor2, ui->label_OuterOutlineAngle,
                            ui->kcfg_OuterOutlineGradientAngle});
    wireGradientDisclosure(ui->kcfg_InactiveOuterOutlineIsGradient,
                           {ui->label_InactiveOuterOutlineColor2, ui->kcfg_InactiveOuterOutlineColor2,
                            ui->label_InactiveOuterOutlineAngle, ui->kcfg_InactiveOuterOutlineGradientAngle});

    // It was expected that the Apply button would get enabled automatically as the gradient sliders move, but it
    // doesn't. Maybe it is a bug on the KCM side. Need to check and delete these lines later.
    connect(ui->kcfg_ActiveShadowAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_InactiveShadowAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_ActiveOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_InactiveOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_ActiveSecondOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_InactiveSecondOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_ActiveOuterOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);
    connect(ui->kcfg_InactiveOuterOutlineAlpha, &KGradientSelector::sliderMoved, this, &KCM::markAsChanged);

    // Connect outline group toggles
    connect(ui->primaryOutline, &QGroupBox::toggled, this, &KCM::outline_group_toggled);
    connect(ui->secondaryOutline, &QGroupBox::toggled, this, &KCM::outline_group_toggled);
    connect(ui->outerOutline, &QGroupBox::toggled, this, &KCM::outline_group_toggled);

    // Connect window list and inclusion/exclusion controls
    connect(ui->refreshButton, &QPushButton::pressed, this, &KCM::update_windows);
    connect(ui->includeButton, &QPushButton::pressed, [this] {
        // Add selected window to inclusion list if not already present
        if (const auto *const item = ui->currentWindowList->item(ui->currentWindowList->currentRow(), 0);
            item != nullptr && !item->text().isEmpty() &&
            ui->InclusionList->findItems(item->text(), Qt::MatchExactly).empty()) {
            ui->InclusionList->addItem(item->text());
            rulesChanged = true;
            unmanagedWidgetChangeState(true);
        }
    });
    connect(ui->excludeButton, &QPushButton::pressed, [this] {
        // Add selected window to exclusion list if not already present
        if (const auto *const item = ui->currentWindowList->item(ui->currentWindowList->currentRow(), 0);
            item != nullptr && !item->text().isEmpty() &&
            ui->ExclusionList->findItems(item->text(), Qt::MatchExactly).empty()) {
            ui->ExclusionList->addItem(item->text());
            rulesChanged = true;
            unmanagedWidgetChangeState(true);
        }
    });
    connect(ui->deleteIncludeButton, &QPushButton::pressed, [this] {
        // Remove selected item from inclusion list
        delete ui->InclusionList->takeItem(ui->InclusionList->currentRow());
        rulesChanged = true;
        unmanagedWidgetChangeState(true);
    });
    connect(ui->deleteExcludeButton, &QPushButton::pressed, [this] {
        // Remove selected item from exclusion list
        delete ui->ExclusionList->takeItem(ui->ExclusionList->currentRow());
        rulesChanged = true;
        unmanagedWidgetChangeState(true);
    });

    // Enable/disable animation
    connect(ui->AnimationCheckbox, &QRadioButton::toggled, [this](const bool checked) {
        ui->kcfg_AnimationDuration->setEnabled(checked);
        ui->kcfg_AnimationDuration->setValue(checked ? config.defaultAnimationDurationValue() : 0);
        markAsChanged();
    });
}

void ShapeCorners::KCM::save()
{
#ifdef ROUNDED_SETUP_ROOT
    if(simpleMode && surfaces) {surfaces->applyCurrent();return;}
#endif
#ifdef ROUNDED_SETUP_ROOT
    if (!setup->apply()) {
        markAsChanged();
        return;
    }
#endif
    // Gather inclusion list from UI and save to config
    QStringList inclusions;
    for (int i = 0; i < ui->InclusionList->count(); ++i) {
        inclusions.push_back(ui->InclusionList->item(i)->text());
    }
    config.setInclusions(inclusions);

    // Gather exclusion list from UI and save to config
    QStringList exclusions;
    for (int i = 0; i < ui->ExclusionList->count(); ++i) {
        exclusions.push_back(ui->ExclusionList->item(i)->text());
    }
    config.setExclusions(exclusions);

    // Set animation duration based on its checkbox
    if (!ui->kcfg_AnimationDuration->isEnabled()) {
        config.setAnimationDuration(0);
    }

    qDebug() << "ShapeCorners: Saving configurations";
    config.save();
    KCModule::save();

    // Notify KWin to reload the effect configuration via DBus
    const auto                 dbusName = QStringLiteral("kwin4_effect_shapecorners");
    OrgKdeKwinEffectsInterface interface(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                                         QDBusConnection::sessionBus());
    interface.reconfigureEffect(dbusName);

    // Reload UI to reflect saved settings
    load();
}

void ShapeCorners::KCM::update_colors()
{
    QColor color;
    bool   checked = false;
    int    index   = 0;

    // Update active outline color preview
    checked = ui->kcfg_ActiveOutlineUsePalette->isChecked();
    index   = ui->kcfg_ActiveOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_OutlineColor->color();
    ui->kcfg_ActiveOutlineAlpha->setSecondColor(color);

    // Update inactive outline color preview
    checked = ui->kcfg_InactiveOutlineUsePalette->isChecked();
    index   = ui->kcfg_InactiveOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_InactiveOutlineColor->color();
    ui->kcfg_InactiveOutlineAlpha->setSecondColor(color);

    // Update active second outline color preview
    checked = ui->kcfg_ActiveSecondOutlineUsePalette->isChecked();
    index   = ui->kcfg_ActiveSecondOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_SecondOutlineColor->color();
    ui->kcfg_ActiveSecondOutlineAlpha->setSecondColor(color);

    // Update inactive second outline color preview
    checked = ui->kcfg_InactiveSecondOutlineUsePalette->isChecked();
    index   = ui->kcfg_InactiveSecondOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_InactiveSecondOutlineColor->color();
    ui->kcfg_InactiveSecondOutlineAlpha->setSecondColor(color);

    // Update active outer outline color preview
    checked = ui->kcfg_ActiveOuterOutlineUsePalette->isChecked();
    index   = ui->kcfg_ActiveOuterOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_OuterOutlineColor->color();
    ui->kcfg_ActiveOuterOutlineAlpha->setSecondColor(color);

    // Update inactive outer outline color preview
    checked = ui->kcfg_InactiveOuterOutlineUsePalette->isChecked();
    index   = ui->kcfg_InactiveOuterOutlinePalette->currentIndex();
    color   = checked ? palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_InactiveOuterOutlineColor->color();
    ui->kcfg_InactiveOuterOutlineAlpha->setSecondColor(color);

    // Update active shadow color preview
    checked = ui->kcfg_ActiveShadowUsePalette->isChecked();
    index   = ui->kcfg_ActiveShadowPalette->currentIndex();
    color   = checked ? palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_ShadowColor->color();
    ui->kcfg_ActiveShadowAlpha->setSecondColor(color);

    // Update inactive shadow color preview
    checked = ui->kcfg_InactiveShadowUsePalette->isChecked();
    index   = ui->kcfg_InactiveShadowPalette->currentIndex();
    color   = checked ? palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index))
                      : ui->kcfg_InactiveShadowColor->color();
    ui->kcfg_InactiveShadowAlpha->setSecondColor(color);
}

void ShapeCorners::KCM::update_windows() const
{
    QJsonArray array;
    // Query the ShapeCorners effect for the list of open windows via DBus
    if (const auto connection = QDBusConnection::sessionBus(); connection.isConnected()) {
        if (QDBusInterface interface(QStringLiteral("org.kde.ShapeCorners"), QStringLiteral("/ShapeCornersEffect"));
            interface.isValid()) {
            if (const QDBusReply<QString> reply = interface.call(QStringLiteral("get_window_titles"));
                reply.isValid()) {
                const auto str = reply.value();
                const auto doc = QJsonDocument::fromJson(str.toUtf8());
                array          = doc.array();
            }
        }
    }

    // Clear and repopulate the window list table
    ui->currentWindowList->clear();
    ui->currentWindowList->setRowCount(static_cast<int>(array.size()));
    ui->currentWindowList->setColumnCount(3);
    ui->currentWindowList->setHorizontalHeaderLabels(
            {QStringLiteral("Class 1"), QStringLiteral("Class 2"), QStringLiteral("Caption")});

    // Fill the table with window class and caption data
    for (int i = 0; i < array.size(); ++i) {
        const auto obj         = array.at(i).toObject();
        const auto windowClass = obj.value(QStringLiteral("class")).toString();
        const auto caption     = obj.value(QStringLiteral("caption")).toString();

        const auto  windowClassSplit = windowClass.split(QChar(QChar::Space));
        const auto &class1           = windowClassSplit.at(0);
        const auto class2            = windowClassSplit.value(1);

        ui->currentWindowList->setItem(i, 0, new QTableWidgetItem(class1));
        ui->currentWindowList->setItem(i, 1, new QTableWidgetItem(class2));
        ui->currentWindowList->setItem(i, 2, new QTableWidgetItem(caption));
    }
    filter_windows();
}

void ShapeCorners::KCM::filter_windows() const
{
    const auto *search = ui->inclusionsTab->findChild<QLineEdit *>(QStringLiteral("windowSearch"));
    const auto query = search ? search->text().trimmed() : QString();
    for (int row = 0; row < ui->currentWindowList->rowCount(); ++row) {
        bool matches = query.isEmpty();
        for (int col = 0; col < ui->currentWindowList->columnCount(); ++col)
            if (const auto *item = ui->currentWindowList->item(row, col))
                matches |= item->text().contains(query, Qt::CaseInsensitive);
        ui->currentWindowList->setRowHidden(row, !matches);
    }
}

void ShapeCorners::KCM::outline_group_toggled(const bool value) const
{
    // Ticking a group should restore its default thickness, or the minimum where the default is no outline.
    const auto setThickness = [value](QDoubleSpinBox *box, const double defaultThickness) {
        constexpr double outlineThicknessMin = 0.75;
        box->setValue(value ? std::max(defaultThickness, outlineThicknessMin) : 0);
    };

    // Enable or disable outline thickness based on group toggle
    if (sender() == ui->primaryOutline) {
        setThickness(ui->kcfg_OutlineThickness, config.defaultOutlineThicknessValue());
        setThickness(ui->kcfg_InactiveOutlineThickness, config.defaultInactiveOutlineThicknessValue());
    } else if (sender() == ui->secondaryOutline) {
        setThickness(ui->kcfg_SecondOutlineThickness, config.defaultSecondOutlineThicknessValue());
        setThickness(ui->kcfg_InactiveSecondOutlineThickness, config.defaultInactiveSecondOutlineThicknessValue());
    } else if (sender() == ui->outerOutline) {
        setThickness(ui->kcfg_OuterOutlineThickness, config.defaultOuterOutlineThicknessValue());
        setThickness(ui->kcfg_InactiveOuterOutlineThickness, config.defaultInactiveOuterOutlineThicknessValue());
    }
}

void ShapeCorners::KCM::load()
{
    // Load settings from config and update UI
    config.config()->reparseConfiguration();
    config.load();
    KCModule::load();
    load_ui();
    rulesChanged = false;
#ifdef ROUNDED_SETUP_ROOT
    setup->reload();
    if (easy) easy->refresh();
    if (surfaces) surfaces->reload(setup->currentWindows());
    unmanagedWidgetDefaultState(setup->atDefaults());
#endif
    unmanagedWidgetChangeState(false);
}

void ShapeCorners::KCM::defaults()
{
#ifdef ROUNDED_SETUP_ROOT
    if(simpleMode && surfaces) {surfaces->defaults();return;}
#endif
    // Reset widgets to defaults, keeping the saved config as the baseline for Apply
    KCModule::defaults();
    load_ui();
    ui->InclusionList->clear();
    ui->ExclusionList->clear();
    rulesChanged = true;
#ifdef ROUNDED_SETUP_ROOT
    setup->resetDefaults();
    if (easy) easy->refresh();
#endif
    markAsChanged();
}

void ShapeCorners::KCM::load_ui() const
{
    // Clear and repopulate inclusion/exclusion lists from config
    ui->InclusionList->clear();
    ui->ExclusionList->clear();

    ui->InclusionList->addItems(config.inclusions());
    ui->ExclusionList->addItems(config.exclusions());

    // Loading must not replace custom thicknesses or durations with defaults.
    const QSignalBlocker primary(ui->primaryOutline), second(ui->secondaryOutline),
        outer(ui->outerOutline), animation(ui->AnimationCheckbox);
    ui->kcfg_AnimationDuration->setEnabled(ui->kcfg_AnimationDuration->value() > 0);
    ui->primaryOutline->setChecked(ui->kcfg_OutlineThickness->value() > 0 || ui->kcfg_InactiveOutlineThickness->value() > 0);
    ui->secondaryOutline->setChecked(ui->kcfg_SecondOutlineThickness->value() > 0 || ui->kcfg_InactiveSecondOutlineThickness->value() > 0);
    ui->outerOutline->setChecked(ui->kcfg_OuterOutlineThickness->value() > 0 || ui->kcfg_InactiveOuterOutlineThickness->value() > 0);

    ui->activeShadowGroupBox->setVisible(!ui->kcfg_UseNativeDecorationShadows->isChecked());
    ui->inactiveShadowGroupBox->setVisible(!ui->kcfg_UseNativeDecorationShadows->isChecked());
    for (auto *group : {ui->primaryOutline, ui->secondaryOutline, ui->outerOutline})
        for (auto *child : group->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            child->setVisible(group->isChecked());

    // Set animation checkboxes based on its duration
    ui->AnimationCheckbox->setChecked(ui->kcfg_AnimationDuration->value() > 0);
}

ShapeCorners::KCM::~KCM()
{
#ifdef ROUNDED_SETUP_ROOT
    delete easy;
    easy=nullptr;
#endif
}
