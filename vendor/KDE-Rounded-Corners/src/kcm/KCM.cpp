#include "KCM.h"
#include "kwineffects_interface.h"
#include "ui_KCM.h"
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabBar>
#include <QFrame>
#include <QLabel>
#include <QScreen>
#include <QTimer>
#include <QSettings>
#include <QApplication>
#include <QCompleter>
#include <QToolButton>
#include <KCMultiDialog>
#include <QMessageBox>

#ifdef ROUNDED_SETUP_ROOT
#include "SetupPage.h"
#include "EasyControls.h"
#include "SurfacePage.h"
#include "SettingsStyle.h"

namespace {
class AdvancedPage final : public QWidget
{
public:
    explicit AdvancedPage(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("detailedSettings"));
        setAttribute(Qt::WA_StyledBackground);
        navigation = new QListWidget(this);
        chooser = new QComboBox(this);
        chooser->setAccessibleName(i18n("Settings section"));
        chooser->setObjectName(QStringLiteral("compactNavigation"));
        connect(chooser, &QComboBox::currentIndexChanged, navigation, qOverload<int>(&QListWidget::setCurrentRow));
        connect(navigation, &QListWidget::currentRowChanged, chooser, &QComboBox::setCurrentIndex);
    }

    QScrollArea *previewArea = nullptr;
    QWidget *scene = nullptr;
    QList<QBoxLayout *> wideRows;
    QLineEdit *search = nullptr;
    bool optionsOpen = false;

    void sizePreview()
    {
        if (!previewArea) return;
        const int sceneHeight = qBound(86, height()/4, 134);
        scene->setFixedHeight(sceneHeight);
        const int panelHeight = sceneHeight + 70;
        previewArea->setFixedHeight(optionsOpen ? qBound(panelHeight, height()-180, 430) : panelHeight);
    }

    QListWidget *navigation;
    QComboBox *chooser;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        const int margin = height() < 530 ? 8 : 16;
        layout()->setSpacing(height() < 530 ? 6 : 12);
        layout()->setContentsMargins(margin,margin,margin,margin);
        const int contentWidth = width() - 2 * margin;
        const int itemWidth = (contentWidth-10)/qMax(1,navigation->count()) - 6;
        bool compact = height() < 560;
        for (int i=0; i<navigation->count(); ++i) {
            auto *item = navigation->item(i);
            item->setSizeHint(QSize(itemWidth,40));
            compact |= navigation->fontMetrics().horizontalAdvance(item->text()) + 42 > itemWidth;
        }
        sizePreview();
        for (auto *pair : wideRows)
            pair->setDirection(contentWidth < 810 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        navigation->setVisible(!compact);
        if (search) search->setVisible(!compact || width() >= 790);
        chooser->setVisible(compact);
    }
};
}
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
    auto *windowLayout = qobject_cast<QBoxLayout *>(ui->roundnessTab->layout());
    ui->AnimationCheckbox->setText(i18n("Animate focus changes"));
    ui->AnimationCheckbox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->formLayout->setFormAlignment(Qt::AlignTop);
    auto *matchInactive = new QPushButton(i18n("Match unfocused corners to focused"), ui->roundnessTab);
    matchInactive->setObjectName(QStringLiteral("matchInactiveCorners"));
    matchInactive->setToolTip(i18n("Copy the focused window radius without changing outlines."));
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
    ui->label->setText(i18n("Open windows"));
    ui->label_10->setText(i18n("Included windows"));
    ui->label_11->setText(i18n("Excluded windows"));
    ui->includeButton->setText(i18n("Include"));
    ui->excludeButton->setText(i18n("Exclude"));
    ui->deleteIncludeButton->setText(i18n("Remove"));
    ui->deleteExcludeButton->setText(i18n("Remove"));
    ui->currentWindowList->setMinimumHeight(160);
    ui->currentWindowList->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->currentWindowList->setSelectionBehavior(QAbstractItemView::SelectRows);

    ui->kcfg_MarkWindowsTranslucent->setText(i18n("Repaint behind rounded corners"));
    for (auto *group : {ui->primaryOutline, ui->secondaryOutline, ui->outerOutline}) {
        group->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        connect(group, &QGroupBox::toggled, this, [group](bool enabled) {
            for (auto *child : group->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                child->setVisible(enabled);
        });
    }
    // Collapsing these controls must never switch off a configured layer.
    auto *layers = new QToolButton(ui->outlinesScrollContents);
    layers->setObjectName(QStringLiteral("extraOutlineLayers"));
    layers->setText(i18n("Secondary and outer outlines"));
    layers->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    layers->setCheckable(true);
    layers->setArrowType(Qt::RightArrow);
    ui->verticalLayout_6->insertWidget(ui->verticalLayout_6->indexOf(ui->secondaryOutline), layers, 0, Qt::AlignLeft);
    for (auto *group : {ui->secondaryOutline, ui->outerOutline}) {
        group->hide();
        connect(layers, &QToolButton::toggled, group, &QWidget::setVisible);
    }
    connect(layers, &QToolButton::toggled, layers, [layers](bool open) {
        layers->setArrowType(open ? Qt::DownArrow : Qt::RightArrow);
    });
    // The combined editor scrolls the entire Borders page, including its
    // basic controls. Keep the inner scroll area only for the standalone UI.
    ui->outlinesScrollArea->takeWidget();
    ui->outlinesScrollArea->hide();
    ui->outlineTabLayout->addWidget(ui->outlinesScrollContents);
    ui->outlinesScrollContents->show();
    easy = new EasyControls(*ui,this);
    // Stop proxy callbacks before the form's models emit reset signals during teardown.
    connect(widget(),&QObject::destroyed,this,[this] { delete easy; easy=nullptr; });
    // Each detailed page can scroll independently on smaller displays.
    for (int i = 1; i < ui->tabWidget->count(); ++i) {
        auto *page = ui->tabWidget->widget(i);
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
    auto *advanced = new AdvancedPage(widget());
    advanced->wideRows = {ui->inclusionsMainLayout, ui->horizontalLayout_11, ui->horizontalLayout_10, ui->horizontalLayout_14};
    details = advanced;
    auto *navigation = advanced->navigation;
    navigation->setObjectName(QStringLiteral("settingsNavigation"));
    navigation->setAccessibleName(i18n("Settings sections"));
    navigation->setFlow(QListView::LeftToRight);
    navigation->setWrapping(false);
    navigation->setResizeMode(QListView::Adjust);
    navigation->setFixedHeight(54);
    navigation->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navigation->setIconSize(QSize(18, 18));
    navigation->setFrameShape(QFrame::NoFrame);
    navigation->setSpacing(3);
    navigation->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    using ShapeCorners::Symbol;
    const std::array icons{Symbol::Looks,Symbol::Corners,Symbol::Borders,
                           Symbol::Rules,Symbol::Speed,Symbol::Saved,Symbol::Blur};
    const QStringList hints{i18n("Presets, popup corners and highlights"), i18n("Focused and unfocused window shape"),
                            i18n("Border colors and layers"),
                            i18n("Per-application exceptions"), i18n("Motion and rendering cost"),
                            i18n("Save, load and restore looks"), i18n("Plasma blur, application blur and transparency")};
    for (int i = 0; i < ui->tabWidget->count(); ++i) {
        auto *item = new QListWidgetItem(symbol(icons.at(i)), ui->tabWidget->tabText(i), navigation);
        item->setSizeHint(QSize(162, 46));
        advanced->chooser->addItem(item->icon(), item->text());
        item->setToolTip(hints.value(i));
    }
    ui->verticalLayout_4->removeWidget(ui->tabWidget);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(18, 18, 18, 18);
    detailsLayout->setSpacing(18);
    auto *header = new QHBoxLayout;
    header->setSpacing(14);
    auto *back = new QPushButton(symbol(Symbol::Back), QString(), details);
    back->setToolTip(i18n("Return to simple settings"));
    back->setObjectName(QStringLiteral("backToSimple"));
    back->setAccessibleName(back->toolTip());
    back->setFixedSize(36,36);
    back->setIconSize(QSize(18,18));
    header->addWidget(back);
    auto *title = new QLabel(i18n("Advanced settings"), details);
    auto titleFont = title->font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 4);
    titleFont.setBold(true);
    title->setFont(titleFont);
    header->addWidget(title);
    header->addStretch();
    auto *search = new QLineEdit(details);
    search->setObjectName(QStringLiteral("advancedSearch"));
    search->setPlaceholderText(i18n("Find a setting…"));
    search->setClearButtonEnabled(true);
    search->addAction(symbol(Symbol::Search), QLineEdit::LeadingPosition);
    search->setMaximumWidth(360);
    search->setMinimumHeight(34);
    search->setAccessibleName(i18n("Find a setting"));
    advanced->search = search;
    QStringList terms;
    QVector<QPair<int, QPointer<QWidget>>> destinations;
    for (int i = 0; i < ui->tabWidget->count(); ++i) {
        auto *page = ui->tabWidget->widget(i);
        terms << ui->tabWidget->tabText(i);
        destinations.append({i, page});
        for (auto *control : page->findChildren<QWidget *>()) {
            QString text;
            if (auto *button = qobject_cast<QAbstractButton *>(control)) text = button->text();
            else if (auto *label = qobject_cast<QLabel *>(control)) text = label->text();
            else if (auto *group = qobject_cast<QGroupBox *>(control)) text = group->title();
            else text = control->accessibleName();
            text = text.remove(u'&').simplified();
            if (text.isEmpty() || text.size() > 76 || terms.contains(text)) continue;
            terms << text;
            destinations.append({i, control});
        }
    }
    auto *matches = new QCompleter(terms, search);
    matches->setFilterMode(Qt::MatchContains);
    matches->setCaseSensitivity(Qt::CaseInsensitive);
    search->setCompleter(matches);
    connect(matches, qOverload<const QString &>(&QCompleter::activated), details,
            [this, terms, destinations, search](const QString &term) {
        const int match = terms.indexOf(term);
        if (match < 0) return;
        const auto [index, guarded] = destinations.at(match);
        auto *target = guarded.data();
        if (!target) return;
        auto *page = ui->tabWidget->widget(index);
        ui->tabWidget->setCurrentIndex(index);
        if (!target->isVisibleTo(page)) {
            for (auto *toggle : page->findChildren<QToolButton *>())
                if (toggle->isCheckable() && toggle->isVisibleTo(page)) toggle->setChecked(true);
        }
        if (ui->secondaryOutline->isAncestorOf(target) || ui->outerOutline->isAncestorOf(target)
            || target == ui->secondaryOutline || target == ui->outerOutline)
            ui->outlineTab->findChild<QToolButton *>(QStringLiteral("extraOutlineLayers"))->setChecked(true);
        QTimer::singleShot(0, target, [search, target] {
            search->clear();
            target->setFocus();
            for (auto *p = target->parentWidget(); p; p = p->parentWidget()) {
                if (auto *area = qobject_cast<QScrollArea *>(p)) {
                    area->ensureWidgetVisible(target);
                    break;
                }
            }
        });
    });
    header->addWidget(search, 1);
    header->addWidget(advanced->chooser);
    auto *showPreview = new SettingSwitch(i18n("Preview"), details);
    showPreview->setObjectName(QStringLiteral("showAdvancedPreview"));
    showPreview->setChecked(true);
    showPreview->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    header->addWidget(showPreview);
    detailsLayout->addLayout(header);

    detailsLayout->addWidget(navigation);
    auto *right = new QVBoxLayout;
    right->setSpacing(12);
    auto *previewArea = new QScrollArea(details);
    previewArea->setObjectName(QStringLiteral("sharedPreviewViewport"));
    previewArea->setFrameShape(QFrame::NoFrame);
    previewArea->setWidgetResizable(true);
    previewArea->setWidget(setup->previewWidget());
    connect(showPreview, &QCheckBox::toggled, previewArea, &QWidget::setVisible);
    advanced->scene = setup->previewScene();
    advanced->previewArea = previewArea;
    connect(setup, &SetupPage::previewOptionsChanged, advanced, [advanced](bool expanded) {
        advanced->optionsOpen = expanded;
        advanced->sizePreview();
        advanced->previewArea->verticalScrollBar()->setValue(0);
    });
    right->addWidget(previewArea);
    auto *editor = new QFrame(details);
    editor->setObjectName(QStringLiteral("advancedEditor"));
    auto *editorLayout = new QVBoxLayout(editor);
    editorLayout->setContentsMargins(0,0,0,0);
    editorLayout->addWidget(ui->tabWidget);
    right->addWidget(editor, 1);
    detailsLayout->addLayout(right, 1);
    details->setStyleSheet(settingsStyle(details->palette()));
    connect(widget(), &QObject::destroyed, this, [this] { qApp->removeEventFilter(this); });
    qApp->installEventFilter(this);
    ui->verticalLayout_4->addWidget(details);
    details->hide();
    surfaces = new SurfacePage(widget());
    // The editor already scrolls. Keep the header and footer outside that viewport.
    surfaces->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Ignored);
    ui->verticalLayout_4->addWidget(surfaces);
    setButtons(NoAdditionalButton);
    connect(surfaces,&SurfacePage::edited,this,[this]{unmanagedWidgetChangeState(surfaces->changed() || surfaces->busy());});
    connect(surfaces,&SurfacePage::advancedRequested,this,[this](bool showBlur){
        if(surfaces->changed()) {
            QMessageBox::information(widget(),i18n("Unapplied changes"),i18n("Apply or reset your changes in each tab before opening detailed settings."));
            return;
        }
        load();
        if (showBlur)
            ui->tabWidget->setCurrentIndex(ui->tabWidget->count()-1);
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
    QSettings prefs(QStringLiteral("kde-rounded-setup"), QStringLiteral("panel"));
    const int section = qBound(0, prefs.value(QStringLiteral("section"), 0).toInt(), navigation->count()-1);
    navigation->setCurrentRow(section);
    connect(navigation, &QListWidget::currentRowChanged, details, [](int index) {
        QSettings(QStringLiteral("kde-rounded-setup"), QStringLiteral("panel")).setValue(QStringLiteral("section"), index);
    });
    ui->tabWidget->setCurrentIndex(section);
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

        color = palette().color(QPalette::Inactive, static_cast<QPalette::ColorRole>(index));
        pix.fill(color);
        const QIcon icon2(pix);
        ui->kcfg_InactiveOutlinePalette->setItemIcon(index, icon2);
        ui->kcfg_InactiveSecondOutlinePalette->setItemIcon(index, icon2);
        ui->kcfg_InactiveOuterOutlinePalette->setItemIcon(index, icon2);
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

    // Enable/disable the squircleness control based on whether squircle corners are used
    connect(ui->kcfg_UseSquircleShape, &QCheckBox::toggled, [this](bool useSquircle) {
        ui->squirclenessLabel->setEnabled(useSquircle);
        ui->kcfg_Squircleness->setEnabled(useSquircle);
    });

    // A gradient can stay enabled while its color and angle fields are folded.
    const auto wireGradientDisclosure = [this](QAbstractButton *toggle, const QList<QWidget *> &widgets) {
        auto *details = new QToolButton(toggle->parentWidget());
        details->setObjectName(toggle->objectName() + QStringLiteral("Details"));
        details->setText(i18n("Color and angle"));
        details->setCheckable(true);
        details->setChecked(true);
        details->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        auto *form = toggle->parentWidget()->findChild<QFormLayout *>();
        int row;
        QFormLayout::ItemRole role;
        form->getWidgetPosition(toggle, &row, &role);
        form->setWidget(row, QFormLayout::FieldRole, details);
        const auto apply = [toggle, details, widgets] {
            details->setVisible(toggle->isChecked());
            details->setArrowType(details->isChecked() ? Qt::DownArrow : Qt::RightArrow);
            for (auto *widget : widgets)
                widget->setVisible(toggle->isChecked() && details->isChecked());
        };
        connect(details, &QToolButton::toggled, this, apply);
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

#ifdef ROUNDED_SETUP_ROOT
bool ShapeCorners::KCM::eventFilter(QObject *object, QEvent *event)
{
    if (object == qApp && event->type() == QEvent::ApplicationPaletteChange) {
        QTimer::singleShot(0, details, [page = details] { page->setStyleSheet(settingsStyle(qApp->palette())); });
    }
    if (event->type() == QEvent::Show && object == widget()) {

        if (auto *dialog = qobject_cast<KCMultiDialog *>(widget()->window())) {
            if (dialog->property("roundedSized").toBool()) return false;
            dialog->setProperty("roundedSized", true);
            // Let the host finish restoring its size first. Only enlarge once,
            // leaving maximized windows and subsequent manual resizes alone.
            QTimer::singleShot(0, dialog, [dialog] {
                if (!dialog->isVisible() || dialog->isMaximized() || dialog->isFullScreen()) return;
                const auto available = dialog->screen()->availableGeometry().size() - QSize(32, 64);
                QSettings prefs(QStringLiteral("kde-rounded-setup"), QStringLiteral("panel"));
                const auto target = prefs.value(QStringLiteral("dialogSize"), QSize(1060, 880)).toSize();
                dialog->resize(target.expandedTo(QSize(600, 520)).boundedTo(available));
            });
        }
    }
    if (event->type() == QEvent::Hide) {
        if (auto *dialog = qobject_cast<KCMultiDialog *>(object); dialog && dialog == widget()->window()) {
            if (!dialog->isMaximized() && !dialog->isFullScreen())
                QSettings(QStringLiteral("kde-rounded-setup"), QStringLiteral("panel"))
                    .setValue(QStringLiteral("dialogSize"), dialog->size());
        }
    }
    return KCModule::eventFilter(object, event);
}
#endif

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
