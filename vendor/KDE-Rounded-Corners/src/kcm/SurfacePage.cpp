#include "SettingsStyle.h"
#include "SurfacePage.h"
#include "SetupRoot.h"
#include "Preview.h"
#include <KLocalizedString>
#include <QButtonGroup>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QShortcut>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QJsonDocument>
#include <QSignalBlocker>
#include <QScrollArea>
#include <QScrollBar>
#include <QDir>
#include <QFile>
#include <QShowEvent>
#include <QCloseEvent>
#include <QMessageBox>
#include <cmath>
using namespace ShapeCorners;
using namespace Qt::StringLiterals;
namespace {
const QStringList titles{ i18n("App windows"),i18n("Notifications"),i18n("Menus & popups") };
const QStringList popupCorners{i18n("Square"), i18n("Small"), i18n("Medium"), i18n("Round")};
const QStringList windowCorners{i18n("Square"), i18n("Small curve"), i18n("Soft square"), i18n("Circular")};
const int launcherStyle = 3;
const QJsonObject launcherCorners{
    {u"activeRadius"_s, 24},
    {u"inactiveRadius"_s, 24},
    {u"squircle"_s, false},
    {u"outline"_s, 3},
    {u"inactiveOutline"_s, 3},
    {u"activeSecondWidth"_s, 0},
    {u"inactiveSecondWidth"_s, 0},
    {u"activeOuterWidth"_s, 0},
    {u"inactiveOuterWidth"_s, 0},
    {u"activePrimaryAlpha"_s, 255},
    {u"inactivePrimaryAlpha"_s, 204},
    {u"skipTileOutline"_s, false},
    {u"activePrimaryPalette"_s, true},
    {u"inactivePrimaryPalette"_s, true},
    {u"activePrimaryRole"_s, QPalette::Highlight},
    {u"inactivePrimaryRole"_s, QPalette::Highlight},
    {u"activePrimaryGradient"_s, false},
    {u"inactivePrimaryGradient"_s, false},
    {u"markTranslucent"_s, true},
};

QColor mix(const QColor &base, const QColor &tint, double amount)
{
    return QColor::fromRgbF(std::lerp(base.redF(), tint.redF(), amount),
                            std::lerp(base.greenF(), tint.greenF(), amount),
                            std::lerp(base.blueF(), tint.blueF(), amount));
}

class BrandMark final : public QWidget {
public:
    using QWidget::QWidget;
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto accent = accentInk(palette());
        auto tint = accent;
        tint.setAlpha(42);
        p.setPen(Qt::NoPen);
        p.setBrush(tint);
        p.drawRoundedRect(rect(), 13, 13);
        p.setPen(QPen(accent,2));
        p.drawRoundedRect(QRectF(10,10,19,19),6,6);
        p.setBrush(accent);
        p.drawRoundedRect(QRectF(16,16,18,18),6,6);
        p.setPen(QPen(palette().window().color(),1.8,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(20,20,10,10),90*16,90*16);
    }
};

class CornerChoice final : public QPushButton {
public:
    CornerChoice(int index, const QString &text, QWidget *owner)
        : QPushButton(text, owner), index(index)
    {
        setMinimumHeight(74);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }
    QSize sizeHint() const override
    {
        return QSize(fontMetrics().size(Qt::TextHideMnemonic, text()).width() + 24, 56 + fontMetrics().height());
    }
    void paintEvent(QPaintEvent *) override
    {
        QStylePainter p(this);
        QStyleOptionButton option;
        initStyleOption(&option);
        option.text.clear();
        p.drawControl(QStyle::CE_PushButton, option);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor color = isChecked() ? accentInk(palette()) : mix(palette().window().color(), palette().windowText().color(), .81);
        const double x = width() / 2.;
        const double y = (height() - fontMetrics().height()) / 2. - 1;
        const QRectF sample(x - 23, y - 15, 46, 30);
        const bool window = property("windowShape").toBool();
        const double radius = window ? std::array{0, 6, 14, 16}[index] : std::array{0, 6, 10, 16}[index];
        auto tint = color;
        tint.setAlpha(isChecked() ? 48 : 14);
        p.setBrush(tint);
        p.setPen(QPen(color, 1.6));
        p.drawPath(previewCornerPath(sample, radius, window && index < 3 ? 0.55 : 0.0));
        if (isChecked()) {
            p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF{{x-6,y}, {x-2,y+4}, {x+6,y-5}});
        }
        p.setPen(isChecked() ? color : palette().windowText().color());
        p.drawText(rect().adjusted(2,0,-2,-9), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextHideMnemonic, text());
    }
private:
    const int index;
};

QButtonGroup *segments(QLayout *layout,const QStringList &labels,const QString &name,QWidget *owner)
{
    auto *group=new QButtonGroup(owner);
    group->setObjectName(name);
    for(int index=0;index<labels.size();++index) {
        QPushButton *button = qobject_cast<QGridLayout *>(layout)
            ? new CornerChoice(index, labels[index], owner)
            : new QPushButton(QString(labels[index]).replace(u"&"_s,u"&&"_s), owner);
        button->setObjectName(name+QString::number(index));
        button->setCheckable(true); button->setMinimumHeight(qMax(36, button->minimumHeight()));
        button->setCursor(Qt::PointingHandCursor);
        group->addButton(button,index);
        if (auto *grid = qobject_cast<QGridLayout *>(layout))
            grid->addWidget(button, index / 2, index % 2);
        else
            static_cast<QBoxLayout *>(layout)->addWidget(button, 1);
    }
    return group;
}

void select(QButtonGroup *group,int id)
{
    group->setExclusive(false);
    for(auto *button:group->buttons()) { QSignalBlocker guard(button); button->setChecked(group->id(button)==id); }
    group->setExclusive(true);
}
int cornerIndex(const QJsonObject &v,bool window)
{
    if(window) {
        const auto radius=v.value(u"activeRadius"_s).toDouble();
        if(radius!=v.value(u"inactiveRadius"_s).toDouble()) return -1;
        if(radius==0) return 0;
        if (!v.value(u"squircle"_s).toBool()) {
            for (auto it = launcherCorners.constBegin(); it != launcherCorners.constEnd(); ++it) {
                if (v.value(it.key()) != it.value())
                    return -1;
            }
            return launcherStyle;
        }
        if(std::abs(v.value(u"squircleness"_s).toDouble()-0.55)>0.001) return -1;
        return radius==12?1:radius==24?2:-1;
    }
    return QStringList{u"square"_s,u"small"_s,u"medium"_s,u"large"_s}.indexOf(v.value(u"radius"_s).toString());
}
}

// A category-specific illustration. It never reads or writes desktop state.
class ShapeCorners::SurfacePreview : public QWidget {
public:
    QPixmap backdrop;
    bool darkBackdrop = false;
    int category=0;
    QJsonObject value;
    explicit SurfacePreview(QWidget *parent):QWidget(parent) {setObjectName(u"surfacePreview"_s);setMinimumHeight(95);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const bool dark = palette().window().color().lightness() < 128;
        const QColor ink = palette().text().color();
        const QColor accent = palette().highlight().color();
        const QRectF bounds = rect().adjusted(1, 1, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(bounds, 10, 10);
        p.setClipPath(clip);
        const auto dpr = devicePixelRatioF();
        if (backdrop.size() != size()*dpr || backdrop.devicePixelRatio() != dpr || dark != darkBackdrop) {
            darkBackdrop = dark;
            backdrop = QPixmap(size()*dpr);
            backdrop.setDevicePixelRatio(dpr);
            backdrop.fill(Qt::transparent);
            QPainter layer(&backdrop);
            layer.setRenderHint(QPainter::Antialiasing);
            paintWallpaper(layer, rect(), dark);
        }
        p.drawPixmap(0,0,backdrop);

        // Keep the sample at the same proportions at different panel sizes.
        constexpr double canvasWidth = 530;
        constexpr double canvasHeight = 300;
        const double scale = qMin(bounds.width() / canvasWidth, bounds.height() / canvasHeight);
        p.translate(bounds.center());
        p.scale(scale, scale);
        p.translate(-canvasWidth / 2, -canvasHeight / 2);
        auto card=[&](QRectF box,double radius,bool glass,bool drawRim=true,double blend=0) {
            QColor fill=palette().base().color();if(glass) fill.setAlphaF(1.0-value.value(u"transparency"_s).toInt(16)/100.0);
            const auto shape = previewCornerPath(box,radius,blend);
            p.setPen(Qt::NoPen);
            if (!glass || fill.alpha() > 0) {
                p.save();
                QPainterPath outside;
                outside.addRect(box.adjusted(-24,-24,24,32));
                outside.addPath(shape);
                p.setClipPath(outside, Qt::IntersectClip);
                p.setBrush(QColor(10,12,38,7));
                for (int i=1; i<=16; ++i)
                    p.drawPath(previewCornerPath(box.adjusted(-i,6-i,i,6+i),radius+i,blend));
                p.restore();
            }
            p.setBrush(fill);
            if (drawRim)
                p.setPen(QPen(QColor(dark?"#62616c":"#c2c1cb"),1));
            else
                p.setPen(Qt::NoPen);
            p.drawPath(shape);
        };
        auto text = [&](QRectF box,const QString &label, int size, bool bold=false) {
            QFont f=font();
            f.setPixelSize(qRound(size*1.32));
            f.setBold(bold);
            p.setFont(f);
            p.setPen(ink);
            p.drawText(box,Qt::AlignVCenter|Qt::AlignLeft,p.fontMetrics().elidedText(label,Qt::ElideRight,int(box.width())));
        };
        const double r=category==0?value.value(u"activeRadius"_s).toDouble():value.value(u"radius"_s)==u"square"_s?0:value.value(u"radius"_s)==u"small"_s?12:value.value(u"radius"_s)==u"medium"_s?18:24;
        setProperty("effectiveRadius",r);
        setProperty("category",category);
        const bool glass=value.value(u"glass"_s).toBool();
        if(category==0) {
            const double blend = value.value(u"squircle"_s).toBool()
                ? value.value(u"squircleness"_s).toDouble() : 0;
            const auto separator = mix(palette().base().color(), ink, .16);
            auto window = [&](QRectF box, bool inactive) {
                const double radius = inactive ? value.value(u"inactiveRadius"_s).toDouble(r) : r;
                card(box, radius, false, false, blend);
                p.save();
                p.setClipPath(previewCornerPath(box, radius, blend), Qt::IntersectClip);
                p.translate(box.topLeft());
                const auto titleColor = mix(palette().base().color(), ink, inactive ? .035 : .062);
                p.fillRect(QRectF(0,0,box.width(),44),titleColor);
                p.fillRect(QRectF(0,44,116,box.height()),mix(palette().base().color(),ink,.027));
                const auto title = inactive ? i18n("Unfocused") : i18n("Focused");
                symbol(inactive ? Symbol::Photo : Symbol::Folder).paint(&p,QRect(18,14,16,16));
                text(QRectF(42,7,190,30),title,10,true);
                const int x = int(box.width()) - 24;
                p.setPen(QPen(ink,1.25,Qt::SolidLine,Qt::RoundCap));
                p.drawLine(x-61,26,x-53,26);
                p.drawRoundedRect(QRectF(x-32,18,8,8),1,1);
                p.drawLine(x-4,18,x+4,26);
                p.drawLine(x-4,26,x+4,18);
                p.setPen(QPen(separator,1));
                p.drawLine(0,44,int(box.width()),44);
                p.drawLine(116,44,116,int(box.height()));
                p.setPen(Qt::NoPen);
                p.setBrush(mix(palette().base().color(),accent,.24));
                p.drawRoundedRect(QRectF(9,58,98,28),6,6);
                const std::array icons{Symbol::Home,Symbol::Recent,Symbol::Trash};
                const QStringList links{i18n("Home"),i18n("Recent"),i18n("Trash")};
                const QStringList names{i18n("Documents"),i18n("Pictures"),i18n("Music")};
                const std::array colors{accent,QColor("#5199e5"),QColor("#e59476")};
                if (inactive) {
                    p.save();
                    const QRectF picture(128,55,240,113);
                    p.setClipPath(previewCornerPath(picture,8,0),Qt::IntersectClip);
                    p.drawPixmap(picture,backdrop,backdrop.rect());
                    p.restore();
                }
                for (int i = 0; i < 3; ++i) {
                    symbol(icons[i]).paint(&p,QRect(18,65+i*33,14,14));
                    text(QRectF(39,58+i*33,66,28),links[i],9,i==0);
                    if (inactive) continue;
                    const double center = 161+i*86;
                    const auto folderColor = colors[i];
                    p.setPen(Qt::NoPen);
                    p.setBrush(folderColor.darker(128));
                    p.drawRoundedRect(QRectF(center-23,82,22,14),4,4);
                    p.drawRoundedRect(QRectF(center-23,87,46,31),5,5);
                    p.setBrush(QColor("#f4f6fc"));
                    p.drawRoundedRect(QRectF(center-20,90,40,15),2,2);
                    QLinearGradient folder(0,94,0,123);
                    folder.setColorAt(0,folderColor.lighter(125));
                    folder.setColorAt(1,folderColor);
                    p.setBrush(folder);
                    p.drawRoundedRect(QRectF(center-23,94,46,28),5,5);
                    auto caption = p.font();
                    caption.setBold(false);
                    p.setFont(caption);
                    p.setPen(ink);
                    p.drawText(QRectF(center-42,129,84,22),Qt::AlignCenter,
                               p.fontMetrics().elidedText(names[i],Qt::ElideRight,82));
                }
                p.restore();
                paintPreviewOutlines(p, box, radius, blend, value, palette(), inactive ? 1 : 0);
            };
            window(QRectF(109, 25, 380, 184), true);
            window(QRectF(39, 88, 380, 184), false);
        } else if(category==1) {
            QRectF box(canvasWidth*0.13,canvasHeight/2.0-65,canvasWidth*0.74,130);card(box,r,glass);
            p.setBrush(accent);p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(box.x()+18,box.y()+24,44,44),12,12);
            symbol(Symbol::Download).paint(&p,QRect(int(box.x())+28,int(box.y())+34,24,24));
            text(QRectF(box.x()+78,box.y()+18,box.width()-110,32),i18n("Download complete"),12,true);
            text(QRectF(box.x()+78,box.y()+52,box.width()-100,26),i18n("Your file is ready."),10);
            text(QRectF(box.right()-29,box.y()+10,20,25),u"×"_s,14);
            p.setPen(Qt::NoPen);p.setBrush(palette().mid());p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,box.width()-103,5),2,2);
            p.setBrush(accent);p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,(box.width()-103),5),2,2);
        } else {
            QRectF cal(canvasWidth*0.54,22,canvasWidth*0.40,canvasHeight-44);card(cal,r,glass);
            text(QRectF(cal.x()+18,cal.y()+12,cal.width()-30,26),i18n("Calendar"),11,true);
            QFont dayFont = font();
            dayFont.setPointSize(9);
            p.setFont(dayFont);
            for(int row=0;row<5;++row) for(int col=0;col<7;++col) {
                int day=row*7+col+1;QRectF cell(cal.x()+12+col*(cal.width()-24)/7,cal.y()+55+row*30,(cal.width()-24)/7,25);
                if(day==16){p.setBrush(accent);p.setPen(Qt::NoPen);p.drawRoundedRect(cell,6,6);}
                if (day > 31) break;
                p.setPen(day == 16 ? palette().highlightedText().color() : ink);
                p.drawText(cell, Qt::AlignCenter, QString::number(day));
            }
            QRectF volume(canvasWidth*0.06,canvasHeight*0.36,canvasWidth*0.44,85);card(volume,r,glass);
            text(QRectF(volume.x()+18,volume.y()+9,volume.width()-30,24),i18n("Volume"),10,true);
            p.setPen(QPen(palette().mid().color(),6,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(volume.x()+22,volume.y()+56),QPointF(volume.right()-22,volume.y()+56));
            p.setPen(QPen(accent,6,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(volume.x()+22,volume.y()+56),QPointF(volume.x()+volume.width()*0.65,volume.y()+56));
            p.setPen(Qt::NoPen);p.setBrush(palette().text());p.drawEllipse(QPointF(volume.x()+volume.width()*0.65,volume.y()+56),8,8);
        }
    }
};

SurfacePage::SurfacePage(QWidget *parent):QWidget(parent)
{
    setObjectName(u"surfaceSettings"_s);
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(settingsStyle(palette()));
    qApp->installEventFilter(this);
    workspace = new QHBoxLayout(this);
    workspace->setContentsMargins(14,14,14,14);
    workspace->setSpacing(18);
    auto *navigation = new QFrame(this);
    navigation->setObjectName(u"surfaceNavigation"_s);
    workspace->addWidget(navigation);
    rail = new QVBoxLayout(navigation);
    rail->setSpacing(10);
    brand = new QWidget(navigation);
    auto *identity = new QHBoxLayout(brand);
    identity->setContentsMargins(0,0,0,0);
    auto *mark = new BrandMark(brand);
    mark->setFixedSize(44,44);
    mark->setObjectName(u"brandMark"_s);
    identity->addWidget(mark);
    auto titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF()+5);
    titleFont.setBold(true);
    auto *title = new QLabel(i18n("Rounded"),brand);
    title->setFont(titleFont);
    identity->addWidget(title,1);
    rail->addWidget(brand);
    auto *power = new QHBoxLayout;
    power->setContentsMargins(6,0,6,0);
    rail->addLayout(power);

    auto *outer = new QVBoxLayout;
    workspace->addLayout(outer,1);
    outer->setSpacing(12);
    auto *tools = new QHBoxLayout;
    auto *intro = new QVBoxLayout;
    intro->setSpacing(3);
    pageTitle = new QLabel(this);
    pageTitle->setFont(titleFont);
    intro->addWidget(pageTitle);
    previewSummary = new QLabel(this);
    previewSummary->setWordWrap(true);
    previewSummary->setProperty("secondary",true);
    intro->addWidget(previewSummary);
    tools->addLayout(intro,1);
    outer->addLayout(tools);
    masterInfo = new QLabel(this);
    masterInfo->setObjectName(u"surfaceStatus"_s);
    masterInfo->setTextFormat(Qt::PlainText);
    masterInfo->setWordWrap(true);
    outer->addWidget(masterInfo);
    undo = new QPushButton(symbol(Symbol::Undo), QString(), this);
    redo = new QPushButton(symbol(Symbol::Redo), QString(), this);
    for (auto *button : {undo, redo}) {
        const bool backwards = button == undo;
        button->setToolTip(backwards ? i18n("Undo") : i18n("Redo"));
        button->setAccessibleName(button->toolTip());
        button->setProperty("iconOnly", true);
        button->setFixedSize(34,34);
        button->setIconSize(QSize(19,19));
        button->setObjectName(backwards ? u"surfaceUndo"_s : u"surfaceRedo"_s);
        button->setShortcut(backwards ? QKeySequence::Undo : QKeySequence::Redo);
        connect(button, &QPushButton::clicked, this, [this, backwards] {
            draft[selected] = history[selected].step(backwards ? -1 : 1);
            edit();
        });
        tools->addWidget(button);
    }
    tools->addSpacing(6);
    powerState = new QLabel(this);
    powerState->setProperty("secondary",true);
    power->addWidget(powerState,1);
    master = new SettingSwitch({}, this);
    master->setFixedSize(master->sizeHint());
    master->setObjectName(u"surfaceMaster"_s);
    master->setAccessibleName(i18n("Enable Rounded Setup"));
    master->setToolTip(i18n("Turn off to restore your previous desktop appearance. Your settings are saved."));
    power->addWidget(master);
    surfaceLinks = new QWidget(navigation);
    rail->addWidget(surfaceLinks,0,Qt::AlignTop);
    surfaceLinks->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);
    auto *links = new QVBoxLayout(surfaceLinks);
    links->setContentsMargins(0,14,0,0);
    links->setSpacing(5);
    auto *caption = new QLabel(i18n("Appearance"), surfaceLinks);
    caption->setProperty("eyebrow",true);
    caption->setMargin(6);
    links->addWidget(caption);
    auto *nav = new QVBoxLayout;
    links->addLayout(nav);
    tabs = segments(nav, titles, u"surfaceTab"_s, surfaceLinks);
    surfacePicker = new QComboBox(navigation);
    surfacePicker->setObjectName(u"compactSurface"_s);
    surfacePicker->setAccessibleName(i18n("Appearance"));
    rail->addWidget(surfacePicker);
    connect(surfacePicker,&QComboBox::activated,this,[this](int id){ tabs->button(id)->click(); });
    const std::array icons{Symbol::Windows, Symbol::Notification, Symbol::Menu};
    for (auto *button : tabs->buttons()) {
        button->setProperty("section", true);
        button->setIcon(symbol(icons[tabs->id(button)]));
        button->setIconSize(QSize(19,19));
        button->setFixedHeight(44);
        surfacePicker->addItem(button->icon(),titles[tabs->id(button)]);
        auto *shortcut = new QShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(tabs->id(button)+1)),this);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        compactShortcuts[tabs->id(button)] = shortcut;
        connect(shortcut,&QShortcut::activated,button,&QAbstractButton::click);
    }
    rail->addStretch();
    blurLink = new QPushButton(symbol(Symbol::Blur),i18n("Blur settings"),navigation);
    blurLink->setObjectName(u"surfaceBlur"_s);
    blurLink->setToolTip(i18n("Blur and transparency for Plasma and applications"));
    connect(blurLink,&QPushButton::clicked,this,[this]{Q_EMIT advancedRequested(true);});
    rail->addWidget(blurLink);
    more = new QPushButton(symbol(Symbol::Adjust),i18n("Advanced settings"),navigation);
    more->setObjectName(u"surfaceMore"_s);
    more->setToolTip(i18n("Presets, borders, app rules, performance and saved looks"));
    connect(more,&QPushButton::clicked,this,[this]{Q_EMIT advancedRequested(false);});
    rail->addWidget(more);
    for (int i = 0; i < tabs->buttons().size(); ++i) {
        auto *button = tabs->button(i);
        button->setToolTip(i18n("%1 (%2)", titles[i], QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)).toString(QKeySequence::NativeText)));
    }

    scroll = new QScrollArea(this);
    scroll->setObjectName(u"surfaceScroll"_s);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *body = new QWidget;
    body->setObjectName(u"surfaceBody"_s);
    body->setAttribute(Qt::WA_StyledBackground);
    auto *column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);
    scroll->setWidget(body);
    scroll->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    scroll->setMinimumWidth(295);

    outer->addWidget(scroll,1);
    auto *card = new QFrame(body);
    card->setObjectName(u"previewCard"_s);
    auto *previewLayout = new QVBoxLayout(card);
    previewLayout->setContentsMargins(0,0,0,0);
    preview = new SurfacePreview(card);
    previewLayout->addWidget(preview);
    column->addWidget(card,1);

    auto *pair = new SettingsPair(body);
    controls = pair;
    pair->setObjectName(u"controlCard"_s);
    QHBoxLayout *cornerHeader;
    auto *styles = pair->addGroup(Symbol::Corners,i18n("Corner style"), &cornerHeader);
    auto *defaultsButton = new QPushButton(i18n("Defaults"), controls);
    defaultsButton->setObjectName(u"surfaceDefaults"_s);
    defaultsButton->setToolTip(i18n("Use the recommended settings for this tab"));
    connect(defaultsButton, &QPushButton::clicked, this, &SurfacePage::defaults);
    cornerHeader->addWidget(defaultsButton);
    styles->setAlignment({});
    auto *cornerGrid = new QGridLayout;
    cornerGrid->setColumnStretch(0, 1);
    cornerGrid->setColumnStretch(1, 1);
    corners = segments(cornerGrid, windowCorners, u"surfaceCorner"_s, controls);
    for (auto *button : corners->buttons()) {
        button->setProperty("cornerChoice", true);
    }
    cornerGrid->setSpacing(9);
    styles->addLayout(cornerGrid,1);
    auto *rows = pair->addGroup(Symbol::Adjust,i18n("Details"));
    QFont bold = font();
    bold.setBold(true);
    auto *finishLabel = new QLabel(i18n("Background"), controls);
    finishLabel->setObjectName(u"surfaceFinishLabel"_s);
    finishLabel->setFont(bold);
    rows->addWidget(finishLabel);
    auto *finishRow = new QHBoxLayout;
    finish = segments(finishRow, {i18n("Solid"), i18n("Glass")}, u"surfaceFinish"_s, controls);
    rows->addLayout(finishRow);
    amountLabel = new QLabel(controls);
    amountLabel->setFont(bold);
    rows->addWidget(amountLabel);
    auto *adjust = new QHBoxLayout;
    slider = new QSlider(Qt::Horizontal, controls);
    slider->setObjectName(u"surfaceSlider"_s);
    slider->setRange(0, 100);
    amount = new QSpinBox(controls);
    amount->setObjectName(u"surfaceAmount"_s);
    amount->setRange(0, 100);
    amount->setMinimumWidth(88);
    amount->setKeyboardTracking(false);
    adjust->addWidget(slider, 1);
    adjust->addWidget(amount);
    rows->addLayout(adjust);
    maximized = new SettingSwitch(i18n("Maximized windows"), controls);
    tiled = new SettingSwitch(i18n("Tiled windows"), controls);
    maximized->setObjectName(u"surfaceMaximized"_s);
    tiled->setObjectName(u"surfaceTiled"_s);
    stateDivider = new QFrame(controls);
    stateDivider->setObjectName(u"surfaceLine"_s);
    stateDivider->setFixedHeight(1);
    rows->addWidget(stateDivider);
    rows->addWidget(maximized);
    rows->addWidget(tiled);
    fullscreen = new SettingSwitch(i18n("Fullscreen windows"), controls);
    fullscreen->setObjectName(u"surfaceFullscreen"_s);
    fullscreen->setToolTip(i18n("Leave this off for edge-to-edge video and games."));
    rows->addWidget(fullscreen);
    auto *hint = new QLabel(controls);
    hint->setObjectName(u"materialHint"_s);
    hint->setWordWrap(true);
    hint->setProperty("secondary",true);
    rows->addWidget(hint);
    custom = new QLabel(controls);
    custom->setWordWrap(true);
    custom->setProperty("secondary", true);
    cornerHeader->insertWidget(2,custom);
    column->addWidget(pair);
    changes = new QLabel(controls);
    changes->setObjectName(u"surfaceChanges"_s);
    changes->setWordWrap(true);
    changes->setTextFormat(Qt::PlainText);
    changes->setProperty("secondary", true);
    column->addWidget(changes);
    repair = new QPushButton(controls);
    repair->setObjectName(u"surfaceRepair"_s);
    repair->setIcon(QIcon::fromTheme(u"view-refresh"_s));
    repair->setToolTip(i18n("Activate Default Rounded Popups and turn off its blur. KWin blur stays unchanged."));
    column->addWidget(repair);
    auto *compare = new QFrame(this);
    compare->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    compare->setObjectName(u"comparison"_s);
    auto *choiceRow = new QHBoxLayout(compare);
    choiceRow->setContentsMargins(3,3,3,3);
    choiceRow->setSpacing(2);
    tools->addWidget(compare);
    comparison = segments(choiceRow, {i18n("Before"), i18n("After")}, u"surfaceCompare"_s, compare);
    for (auto *button : comparison->buttons())
        button->setMinimumSize(76,28);

    auto *actionBar = new QFrame(this);
    actionBar->setObjectName(u"surfaceFooter"_s);
    auto *footer = new QHBoxLayout(actionBar);
    footer->setContentsMargins(0, 10, 0, 0);
    footer->setSpacing(12);
    live = new SettingSwitch(i18n("Apply live"), actionBar);
    live->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    live->setObjectName(u"surfaceLive"_s);
    live->setToolTip(i18n("Save edits automatically after a short pause."));
    live->setChecked(QSettings(u"kde-rounded-setup"_s, u"panel"_s).value(u"live"_s, true).toBool());
    footer->addWidget(live);
    scope = new QLabel(actionBar);
    scope->setProperty("secondary", true);
    scope->setWordWrap(true);
    footer->addWidget(scope, 1);
    reset = new QPushButton(i18n("Reset"), actionBar);
    reset->setObjectName(u"surfaceReset"_s);
    reset->setToolTip(i18n("Undo unapplied changes in this tab"));
    footer->addWidget(reset);
    apply = new QPushButton(i18n("Apply changes"), actionBar);
    apply->setObjectName(u"surfaceApply"_s);
    apply->setMinimumHeight(38);
    reset->setMinimumHeight(38);
    footer->addWidget(apply);
    outer->addWidget(actionBar);
    selected = qBound(0, QSettings(u"kde-rounded-setup"_s, u"panel"_s).value(u"tab"_s,0).toInt(), 2);
    select(comparison,1);select(tabs,selected);
    delay = new QTimer(this);
    delay->setSingleShot(true);
    delay->setInterval(320);
    connect(delay, &QTimer::timeout, this, &SurfacePage::drain);
    connect(live, &QCheckBox::toggled, this, [this](bool enabled) {
        QSettings(u"kde-rounded-setup"_s, u"panel"_s).setValue(u"live"_s, enabled);
        delay->stop();
        pending.fill(false);
        if (enabled && canApply(selected)) edit();
        else refresh();
    });
    connect(tabs, &QButtonGroup::idClicked, this, [this](int id) {
        if (id != selected)
            scroll->verticalScrollBar()->setValue(0);
        selected = id;
        // A keyboard shortcut can change tabs without moving focus.
        if (auto *current = qobject_cast<QAbstractButton *>(focusWidget()); current && tabs->id(current) >= 0)
            tabs->button(id)->setFocus(Qt::ShortcutFocusReason);
        QSettings(u"kde-rounded-setup"_s, u"panel"_s).setValue(u"tab"_s, id);
        select(comparison, 1);
        refresh();
    });
    connect(corners,&QButtonGroup::idClicked,this,&SurfacePage::setCorner);
    connect(finish,&QButtonGroup::idClicked,this,&SurfacePage::setFinish);
    connect(comparison,&QButtonGroup::idClicked,this,[this]{refresh();});
    connect(slider, &QSlider::valueChanged, amount, &QSpinBox::setValue);
    connect(amount, &QSpinBox::valueChanged, this, [this](int value) {
        if (selected == 0) {
            draft[0][u"activeRadius"_s] = value;
            draft[0][u"inactiveRadius"_s] = value;
        } else {
            draft[selected][u"transparency"_s] = value;
        }
        edit();
    });
    connect(maximized, &QCheckBox::clicked, this, [this](bool checked) {
        draft[0][u"skipMaximized"_s] = !checked;
        edit();
    });
    connect(tiled, &QCheckBox::clicked, this, [this](bool checked) {
        draft[0][u"skipTiled"_s] = !checked;
        edit();
    });
    connect(fullscreen, &QCheckBox::clicked, this, [this](bool checked) {
        draft[0][u"skipFullscreen"_s] = !checked;
        edit();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        draft[selected] = automatic(selected) ? original[selected] : saved[selected];
        edit();
    });
    connect(apply,&QPushButton::clicked,this,&SurfacePage::applyCurrent);
    process = new QProcess(this);
    connect(repair, &QPushButton::clicked, this, [this] {
        if (busy() || !enabled || !canRepair) return;
        repairing = true;
        messages[2].clear();
        refresh();
        Q_EMIT edited();
        process->start(u"python3"_s, {setupRoot() + u"/scripts/surface-style.py"_s, u"repair"_s});
    });
    connect(master, &QCheckBox::clicked, this, [this](bool checked) {
        if (busy()) return;
        delay->stop();
        pending.fill(false);
        switching = true;
        switchError.clear();
        refresh();
        Q_EMIT edited();
        process->start(u"python3"_s, {setupRoot() + u"/scripts/master.py"_s, checked ? u"on"_s : u"off"_s});
    });
    connect(process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        completed(code == 0 && status == QProcess::NormalExit,
                  QString::fromUtf8(process->readAllStandardError()).trimmed());
    });
    connect(process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) completed(false, process->errorString());
    });
}

void SurfacePage::edit()
{
    history[selected].record(draft[selected]);
    messages[selected].clear();
    select(comparison, 1);
    // Keep the newest edit even if a previous slider position is still being saved.
    pending[selected] = automatic(selected) && (canApply(selected) || applying == selected);
    if (pending[selected]) delay->start();
    refresh();
    Q_EMIT edited();
}

bool SurfacePage::automatic(int tab) const
{
    // Shared artwork needs a theme reload. Never run it on slider movement.
    return live->isChecked() && !(tab == 2 && shared);
}

bool SurfacePage::previewOnly(int tab) const
{
    if (!enabled) return true;
    if (tab == 0) return draft[0].value(u"includePopups"_s).toBool();
    return !available && !(tab == 2 && shared && themeActive);
}

bool SurfacePage::canApply(int tab) const
{
    return !previewOnly(tab) && draft[tab] != saved[tab];
}

void SurfacePage::drain()
{
    if (busy() || delay->isActive()) return;
    for (int tab = 0; tab < 3; ++tab) {
        if (!pending[tab]) continue;
        pending[tab] = false;
        if (canApply(tab)) {
            submit(tab);
            return;
        }
    }
    refresh();
}

void SurfacePage::completed(bool success, const QString &message)
{
    if (repairing) {
        repairing = false;
        readSurfaceState();
        messages[2] = success ? i18n("Rounded style active. Popup blur is off.") :
                                i18n("Could not repair popups. %1", message);
        drain();
        refresh();
        Q_EMIT edited();
        return;
    }
    if (switching) {
        switching = false;
        if (success) {
            enabled = master->isChecked();
            if (enabled) readSurfaceState();
            else windowsLive = false;
            messages.fill(QString());
        } else {
            switchError = message.isEmpty() ? i18n("Could not switch Rounded Setup.") : message;
        }
        refresh();
        Q_EMIT edited();
        return;
    }
    const int tab = applying;
    if (tab < 0) return;
    applying = -1;
    if (success) {
        saved[tab] = submitted;
        if (tab == 2 && shared) {
            saved[1] = draft[1] = original[1] = submitted;
            history[1].reset(submitted);
        }
        if (tab == 0) windowsLive = message.isEmpty();
        messages[tab] = message;
    } else {
        pending[tab] = false;
        messages[tab] = i18n("Could not apply changes. %1", message);
    }
    drain();
    refresh();
    Q_EMIT edited();
}

void SurfacePage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const bool compact = width() < 895 || height() < 490;
    workspace->setDirection(compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    workspace->setContentsMargins(12,12,12,12);
    workspace->setSpacing(compact ? 10 : 18);
    rail->setDirection(compact ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    rail->setContentsMargins(10,compact ? 6 : 14,10,compact ? 6 : 14);
    brand->setVisible(!compact);
    surfaceLinks->setVisible(!compact);
    surfacePicker->setVisible(compact);
    for (auto *shortcut : compactShortcuts) shortcut->setEnabled(compact);
    blurLink->setText(compact ? i18n("Blur") : i18n("Blur settings"));
    more->setText(compact ? i18n("Advanced") : i18n("Advanced settings"));
    preview->setMinimumHeight(height() < 630 ? 158 : 208);
}

void SurfacePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    host = window();
}
bool SurfacePage::eventFilter(QObject *watched,QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange)
        QTimer::singleShot(0, this, [this] { setStyleSheet(settingsStyle(qApp->palette())); });
    if(watched==host && event->type()==QEvent::Close && (busy() || changed())) {
        auto *close=static_cast<QCloseEvent *>(event);
        if(busy()){close->ignore();return true;}
        // The modal prompt runs its own event loop. Never save while asking
        // whether to discard the pending edits.
        const bool resume = delay->isActive();
        delay->stop();
        QStringList titlesPending;
        for (int i = 0; i < 3; ++i)
            if (draft[i] != saved[i]) titlesPending << titles[i];
        const auto answer=QMessageBox::warning(this,i18n("Unapplied changes"),
            i18n("Changes in %1 have not been applied. Discard them and close?",titlesPending.join(u", "_s)),
            QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
        if (answer != QMessageBox::Discard) {
            if (resume) delay->start();
            close->ignore();
            return true;
        }
        pending.fill(false);
        draft = saved;
        Q_EMIT edited();
    }
    return QWidget::eventFilter(watched,event);
}
SurfacePage::~SurfacePage()
{
    delay->stop();
    pending.fill(false);
    // Let an in-flight atomic file update finish if the host is being torn down.
    if(process->state()!=QProcess::NotRunning) process->waitForFinished(30000);
}
bool SurfacePage::changed() const
{
    // Notification previews on a shared install cannot be saved independently.
    return draft[0] != saved[0] || (!shared && draft[1] != saved[1]) || draft[2] != saved[2];
}
bool SurfacePage::busy() const {return applying>=0 || switching || repairing;}
QJsonObject SurfacePage::readSurfaceState()
{
    QProcess reader;
    reader.start(u"python3"_s, {setupRoot()+u"/scripts/surface-style.py"_s, u"read"_s});
    reader.waitForFinished(10000);
    const auto values = QJsonDocument::fromJson(reader.readAllStandardOutput()).object();
    themeActive = values.value(u"roundedTheme"_s).toBool();
    available = themeActive && values.value(u"available"_s).toBool();
    shared = values.value(u"shared"_s).toBool();
    auto *notifications = tabs->button(1);
    notifications->setToolTip(shared ?
        i18n("Preview only. Change shared settings in Menus & popups or install the optional notification applet. (Alt+2)") :
        i18n("Notifications (Alt+2)"));
    notifications->setAccessibleDescription(notifications->toolTip());
    canRepair = values.value(u"canRepair"_s).toBool();
    needsRelogin = values.value(u"needsRelogin"_s).toBool();
    windowsLive = values.value(u"windowsLive"_s).toBool();
    return values;
}
void SurfacePage::reload(const QJsonObject &windows)
{
    if(busy()) return;
    delay->stop();
    pending.fill(false);
    messages.fill(QString());
    saved[0]=windows;
    const auto values = readSurfaceState();
    saved[2] = values.value(u"popups"_s).toObject();
    saved[1] = shared ? saved[2] : values.value(u"notifications"_s).toObject();
    enabled = values.value(u"enabled"_s).toBool(true);
    switchError.clear();
    if (values.isEmpty())
        messages.fill(i18n("Could not read Rounded Setup settings. Check the installation."));
    original = saved;
    for (int i = 0; i < 3; ++i) history[i].reset(saved[i]);
    draft=saved;select(comparison,1);refresh();
}
QString SurfacePage::cornerName(const QJsonObject &v) const {const int index=cornerIndex(v,selected==0);return index<0?i18n("Custom"):(selected==0?windowCorners:popupCorners).value(index);}
QString SurfacePage::finishName(const QJsonObject &v) const
{
    return v.value(u"glass"_s).toBool() ? i18n("Glass") : i18n("Solid");
}
void SurfacePage::setCorner(int index)
{
    auto &v=draft[selected];
    if (selected == 0 && index == launcherStyle) {
        for (auto it = launcherCorners.constBegin(); it != launcherCorners.constEnd(); ++it)
            v.insert(it.key(), it.value());
    } else if(selected==0){v[u"activeRadius"_s]=QList<int>{0,12,24}[index];v[u"inactiveRadius"_s]=v[u"activeRadius"_s];v[u"squircle"_s]=true;v[u"squircleness"_s]=0.55;}
    else v[u"radius"_s]=QStringList{u"square"_s,u"small"_s,u"medium"_s,u"large"_s}[index];
    edit();
}
void SurfacePage::setFinish(int index)
{
    if (selected == 0)
        return;
    auto &v = draft[selected];
    v[u"glass"_s] = index == 1;
    edit();
}
void SurfacePage::defaults()
{
    if (selected == 0) {
        draft[0][u"skipMaximized"_s] = false;
        draft[0][u"skipTiled"_s] = false;
        draft[0][u"skipFullscreen"_s] = true;
        setCorner(2);
    } else {
        draft[selected] = {{u"radius"_s,u"large"_s},{u"glass"_s,true},{u"transparency"_s,16}};
        edit();
    }
}
void SurfacePage::refresh()
{
    if (!switching) master->setChecked(enabled);
    master->setEnabled(!busy());
    powerState->setText(master->isChecked() ? i18n("Enabled") : i18n("Disabled"));
    masterInfo->setText(switching ? i18n("Switching appearance…") :
        !switchError.isEmpty() ? switchError :
        enabled && needsRelogin ? i18n("Sign out and back in to update window previews in Overview and Present Windows.") :
        enabled ? QString() :
                  i18n("Your previous appearance is active. Your settings are saved."));
    masterInfo->setVisible(!masterInfo->text().isEmpty());
    pageTitle->setText(titles[selected]);
    surfacePicker->setCurrentIndex(selected);
    controls->setEnabled(enabled && !switching);
    undo->setEnabled(enabled && !busy() && history[selected].canUndo());
    redo->setEnabled(enabled && !busy() && history[selected].canRedo());
    const auto &v=draft[selected];const bool dirty=v!=saved[selected];
    const auto &styles = selected == 0 ? windowCorners : popupCorners;
    for (int index = 0; index < styles.size(); ++index) {
        corners->button(index)->setProperty("windowShape", selected == 0);
        corners->button(index)->setText(styles[index]);
    }
    select(corners,cornerIndex(v,selected==0));
    const QStringList windowDescriptions{i18n("Straight edges and square corners."), i18n("A compact 12 px curve."),
        i18n("24 px squircle corners with flatter sides."), i18n("24 px circular corners with a 3 px outline.")};
    const QStringList popupDescriptions{i18n("Straight edges and square corners."), i18n("12 px circular corners."), i18n("18 px circular corners."), i18n("24 px circular corners.")};
    for (int i = 0; i < 4; ++i) corners->button(i)->setToolTip((selected == 0 ? windowDescriptions : popupDescriptions)[i]);
    const bool backgrounds = selected != 0;
    findChild<QLabel *>(u"surfaceFinishLabel"_s)->setVisible(backgrounds);
    for (auto *button : finish->buttons())
        button->setVisible(backgrounds);
    select(finish, v.value(u"glass"_s).toBool() ? 1 : 0);
    const bool adjust = !backgrounds || v.value(u"glass"_s).toBool();
    auto *hint = findChild<QLabel *>(u"materialHint"_s);
    hint->setVisible(backgrounds);
    if (backgrounds)
        hint->setText(adjust ? i18n("Use Blur settings to soften the desktop behind glass.")
                             : i18n("Solid backgrounds are opaque. Choose Glass to adjust transparency."));
    amountLabel->setText(backgrounds ? i18n("Transparency") : i18n("Corner radius"));
    amountLabel->setVisible(adjust);
    slider->setVisible(adjust);
    amount->setVisible(adjust);
    slider->setAccessibleName(amountLabel->text());
    amount->setAccessibleName(amountLabel->text());
    const QSignalBlocker blockSlider(slider), blockAmount(amount);
    amount->setSuffix(backgrounds ? u" %"_s : i18n(" px"));
    const int value = backgrounds ? v.value(u"transparency"_s).toInt(16) : v.value(u"activeRadius"_s).toInt();
    slider->setValue(value);
    amount->setValue(value);
    stateDivider->setVisible(!backgrounds);
    maximized->setVisible(!backgrounds);
    tiled->setVisible(!backgrounds);
    fullscreen->setVisible(!backgrounds);
    fullscreen->setChecked(!v.value(u"skipFullscreen"_s).toBool(true));
    maximized->setChecked(!v.value(u"skipMaximized"_s).toBool(true));
    tiled->setChecked(!v.value(u"skipTiled"_s).toBool(true));
    custom->setVisible(corners->checkedId() < 0);
    custom->setText(i18n("Custom"));
    QStringList lines;
    if(cornerName(v)!=cornerName(saved[selected]))lines<<i18n("Corners: %1 → %2",cornerName(saved[selected]),cornerName(v));
    if (backgrounds && finishName(v) != finishName(saved[selected]))
        lines << i18n("Background: %1 → %2", finishName(saved[selected]), finishName(v));
    if (!backgrounds && v.value(u"activeRadius"_s) != saved[0].value(u"activeRadius"_s))
        lines << i18n("Radius %1 → %2 px", saved[0].value(u"activeRadius"_s).toInt(), value);
    if (backgrounds && adjust && v.value(u"transparency"_s) != saved[selected].value(u"transparency"_s))
        lines << i18n("Transparency %1% → %2%", saved[selected].value(u"transparency"_s).toInt(), value);
    QString message = messages[selected];
    const bool coupled = !backgrounds && v.value(u"includePopups"_s).toBool();
    if (message.isEmpty() && coupled)
        message = i18n("Turn off popup rounding in Advanced settings → Performance to edit windows separately.");
    if (message.isEmpty() && backgrounds && !themeActive)
        message = canRepair ? i18n("Activate Default Rounded Popups from Menus & popups to edit this style.") :
                              i18n("Select Default Rounded Popups in System Settings → Plasma Style, then reopen Rounded Setup.");
    if (message.isEmpty() && backgrounds && !available)
        message = !shared ? i18n("The notification applet is unavailable. Sign out and back in after installing it.") :
            selected == 1 ? i18n("Notifications follow Menus & popups. Separate styles need the optional notification applet.") :
                            i18n("Also applies to notifications. Saving briefly reloads the Plasma style.");
    if (message.isEmpty() && !backgrounds && !windowsLive)
        message = i18n("KWin has no active corner effect. Enable Rounded Setup in Desktop Effects.");
    const bool saveLive = automatic(selected);
    if (message.isEmpty() && dirty && !saveLive) message = lines.join(u"\n"_s);
    changes->setText(message);
    changes->setVisible(enabled && !message.isEmpty());
    repair->setVisible(selected == 2 && canRepair);
    repair->setEnabled(!busy());
    repair->setText(repairing ? i18n("Reloading style…") :
        themeActive ? i18n("Repair popup corners") : i18n("Activate rounded style"));
    const bool waiting = pending[selected] || applying == selected;
    const bool sharedPopup = selected == 2 && shared;
    const bool readOnly = previewOnly(selected);
    apply->setText(sharedPopup ? i18n("Apply shared style") : i18n("Apply changes"));
    live->setVisible(!sharedPopup);
    scope->setText(readOnly ? i18n("Preview only") : waiting ? i18n("Applying changes…") : dirty ? i18n("Unapplied changes") :
        saveLive ? i18n("Changes save automatically") : i18n("All changes saved in this tab"));
    apply->setVisible(!readOnly && (!saveLive || (dirty && !waiting)));
    apply->setEnabled(canApply(selected) && !busy());
    reset->setText(saveLive ? i18n("Restore original") : i18n("Reset"));
    reset->setToolTip(saveLive ? i18n("Restore this tab to how it was when opened") :
                                 i18n("Undo unapplied changes in this tab"));
    reset->setEnabled(enabled && (saveLive ? v != original[selected] : dirty) && !busy());
    live->setEnabled(!readOnly && !busy());
    more->setEnabled(enabled && !busy());
    blurLink->setEnabled(more->isEnabled());
    for (int i = 0; i < 3; ++i) {
        const bool unsaved = draft[i] != saved[i] && !(shared && i == 1);
        const QString title = shared && i == 1 ? i18n("Notifications (shared)") : titles[i];
        surfacePicker->setItemText(i,title + (unsaved ? u" •"_s : QString()));
        tabs->button(i)->setText(QString(title).replace(u"&"_s, u"&&"_s) + (unsaved ? u" •"_s : QString()));
        tabs->button(i)->setShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)));
    }
    preview->setAccessibleName(selected == 0 ? i18n("Focused and unfocused windows") : titles[selected]);
    preview->category = selected;
    preview->value = comparison->checkedId() == 0 ? (saveLive ? original[selected] : saved[selected]) : v;
    const auto &shown = preview->value;
    const auto px = shown.value(u"activeRadius"_s).toInt();
    const auto inactive = shown.value(u"inactiveRadius"_s).toInt(px);
    const auto shape = shown.value(u"squircle"_s).toBool() ? i18n("Soft square") : i18n("Circular");
    if (backgrounds) {
        auto caption = i18n("%1  ·  %2",cornerName(shown),finishName(shown));
        if (shown.value(u"glass"_s).toBool())
            caption += i18n("  ·  %1% transparent", shown.value(u"transparency"_s).toInt(16));
        previewSummary->setText(caption);
    } else {
        previewSummary->setText(i18n("%1  ·  Focused %2 px  ·  Unfocused %3 px",
                                     px == 0 ? i18n("Square") : shape, px, inactive));
    }
    preview->update();
    setProperty("selectedCategory",selected);setProperty("pendingChanges",changed());
}
void SurfacePage::applyCurrent()
{
    if (!busy() && canApply(selected)) submit(selected);
}

void SurfacePage::submit(int tab)
{
    pending[tab] = false;
    applying = tab;
    submitted = draft[tab];
    messages[tab].clear();
    QStringList args;
    if (tab == 0) {
        QJsonObject patch;
        for (auto it = submitted.begin(); it != submitted.end(); ++it)
            if (it.value() != saved[0].value(it.key())) patch.insert(it.key(), it.value());
        args = {setupRoot()+u"/scripts/effect-controls.py"_s, u"apply"_s,
                QString::fromUtf8(QJsonDocument(patch).toJson(QJsonDocument::Compact))};
    } else {
        args = {setupRoot()+u"/scripts/surface-style.py"_s, shared ? u"apply-shared"_s : u"apply"_s,
                tab == 1 ? u"notifications"_s : u"popups"_s,
                QString::fromUtf8(QJsonDocument(submitted).toJson(QJsonDocument::Compact))};
    }
    refresh();
    Q_EMIT edited();
    process->start(u"python3"_s, args);
}
