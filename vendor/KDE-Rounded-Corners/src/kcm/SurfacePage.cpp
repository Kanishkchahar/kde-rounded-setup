#include "SurfacePage.h"
#include "SetupRoot.h"
#include "Preview.h"
#include <KLocalizedString>
#include <QButtonGroup>
#include <QApplication>
#include <QCheckBox>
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

// Keep keyboard navigation and accessibility from the native checkbox.
class PowerSwitch final : public QCheckBox {
public:
    using QCheckBox::QCheckBox;
    QSize sizeHint() const override { return QSize(54, 34); }
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto color = isChecked() ? palette().highlight() : palette().mid();
        const QRectF track(4, (height() - 26) / 2., 46, 26);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawRoundedRect(track, 13, 13);
        p.setBrush(isChecked() ? palette().highlightedText() : palette().window());
        p.drawEllipse(track.center() + QPointF(isChecked() ? 10 : -10, 0), 10, 10);
        if (hasFocus() || underMouse()) {
            p.setPen(QPen(color, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(track.adjusted(-3,-3,3,3),16,16);
        }
    }
};

class CornerChoice final : public QPushButton {
public:
    CornerChoice(int index, const QString &text, QWidget *owner)
        : QPushButton(text, owner), index(index)
    {
        setMinimumHeight(84);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }
    QSize sizeHint() const override
    {
        return QSize(fontMetrics().size(Qt::TextHideMnemonic, text()).width() + 24, 66 + fontMetrics().height());
    }
    void paintEvent(QPaintEvent *) override
    {
        QStylePainter p(this);
        QStyleOptionButton option;
        initStyleOption(&option);
        option.text.clear();
        p.drawControl(QStyle::CE_PushButton, option);
        p.setRenderHint(QPainter::Antialiasing);
        const QColor color = isChecked() ? palette().highlight().color() : palette().buttonText().color();
        const double x = width() / 2.;
        const double y = (height() - fontMetrics().height()) / 2. - 1;
        const QRectF sample(x - 24, y - 17, 48, 34);
        const bool window = property("windowShape").toBool();
        const double radius = window ? std::array{0, 6, 14, 16}[index] : std::array{0, 6, 10, 16}[index];
        auto tint = color;
        tint.setAlpha(isChecked() ? 45 : 16);
        p.setBrush(tint);
        p.setPen(QPen(color, 1.6));
        p.drawPath(previewCornerPath(sample, radius, window && index < 3 ? 0.55 : 0.0));
        if (isChecked()) {
            p.setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(QPolygonF{{x-6,y}, {x-2,y+4}, {x+6,y-5}});
        }
        p.setPen(palette().buttonText().color());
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
            static_cast<QHBoxLayout *>(layout)->addWidget(button, 1);
    }
    return group;
}

QString surfaceStyle(const QPalette &palette)
{
    const auto window = palette.window().color();
    const auto text = palette.windowText().color();
    const bool dark = window.lightness() < 128;
    const auto background = mix(window, Qt::black, dark ? .17 : .015).name();
    const auto panel = mix(window, Qt::white, dark ? .028 : .90).name();
    const auto border = mix(window, text, .16).name();
    const auto ink = text.name();
    const auto muted = mix(window, text, .84).name();
    const auto highlight = palette.highlight().color();
    const auto accent = mix(highlight, text, dark ? .30 : .40).name();
    const auto selected = mix(QColor(panel), highlight, dark ? .17 : .11).name();
    const auto onAccent = dark ? QStringLiteral("#12151c") : QStringLiteral("#ffffff");
    return QString::fromLatin1(R"(
        #surfaceSettings { background: %1; }
        #surfaceBody { background: %1; }
        #surfaceSettings QLabel, #surfaceSettings QCheckBox { color: %4; }
        #surfaceSettings QCheckBox { spacing: 8px; }
        #surfaceSettings QCheckBox::indicator:unchecked {
            background: %2; border: 1px solid %5; border-radius: 3px;
        }
        #surfaceSettings QCheckBox::indicator:unchecked:hover,
        #surfaceSettings QCheckBox::indicator:unchecked:focus { border-color: %6; background: %7; }
        #surfaceSettings QCheckBox#surfaceLive, #surfaceSettings QCheckBox#surfaceMaster { font-weight: bold; }
        #surfaceSettings QSlider::groove:horizontal { background: %3; height: 5px; border-radius: 2px; }
        #surfaceSettings QSlider::sub-page:horizontal { background: %6; border-radius: 2px; }
        #surfaceSettings QSlider::handle:horizontal { background: %6; width: 15px; margin: -5px 0; border-radius: 7px; }
        #surfaceSettings QLabel[secondary="true"] { color: %5; }
        #surfaceSettings QSlider::handle:horizontal:focus { border: 2px solid %4; }
        #surfaceSettings #surfaceNavigation {
            background: %2; border: 1px solid %3; border-radius: 10px;
        }
        #surfaceSettings QFrame#previewCard, #surfaceSettings QFrame#controlCard {
            background: %2; border: 1px solid %3; border-radius: 12px;
        }
        #surfaceSettings QPushButton {
            color: %4; background: %2; border: 1px solid %3; border-radius: 7px;
            padding: 7px 10px;
        }
        #surfaceSettings QPushButton:hover, #surfaceSettings QPushButton:focus { border-color: %6; }
        #surfaceSettings QPushButton:checked { color: %6; background: %7; border-color: %6; font-weight: bold; }
        #surfaceSettings QPushButton[section="true"] { border-color: transparent; }
        #surfaceSettings QPushButton[section="true"]:checked, #surfaceSettings QPushButton[section="true"]:focus {
            border-color: %6;
        }
        #surfaceSettings QPushButton#surfaceDefaults { border: none; color: %6; padding: 3px 5px; }
        #surfaceSettings QPushButton#surfaceDefaults:hover, #surfaceSettings QPushButton#surfaceDefaults:focus { background: %7; }
        #surfaceSettings QPushButton[cornerChoice="true"] { border-radius: 10px; }
        #surfaceSettings QPushButton[cornerChoice="true"]:checked { border-width: 2px; }
        #surfaceSettings QFrame#surfaceLine { background: %3; border: none; }
        #surfaceSettings QPushButton#surfaceApply { background: %6; color: %8; border-color: %6; font-weight: bold; }
        #surfaceSettings QPushButton:disabled, #surfaceSettings QPushButton#surfaceApply:disabled {
            background: %1; color: %5; border-color: %3;
        }
    )").arg(background, panel, border, ink, muted, accent, selected, onAccent);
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

QString ShapeCorners::advancedStyle(const QPalette &palette)
{
    const auto window = palette.window().color();
    const auto text = palette.windowText().color();
    const auto accent = palette.highlight().color();
    const bool dark = window.lightness() < 128;
    return QString::fromLatin1(R"(
        #detailedSettings { background: %1; }
        #settingsNavigation, #advancedEditor, #previewPanel {
            background: %2; border: 1px solid %3; border-radius: 12px;
        }
        #settingsNavigation { padding: 4px; outline: none; }
        #settingsNavigation::item { border: 1px solid transparent; border-radius: 7px; padding-left: 6px; }
        #settingsNavigation::item:hover { background: %4; }
        #settingsNavigation::item:selected { background: %4; color: %5; border-color: %6; }
        #settingsNavigation::item:focus { border-color: %6; }
        #advancedEditor QScrollArea, #advancedEditor QScrollArea > QWidget > QWidget,
        #sharedPreviewViewport, #advancedEditor QTabWidget::pane { background: transparent; border: none; }
        #detailedSettings QPushButton, #detailedSettings QToolButton {
            background: %2; border: 1px solid %3; border-radius: 7px; padding: 6px 10px;
        }
        #detailedSettings QPushButton:hover, #detailedSettings QToolButton:hover,
        #detailedSettings QPushButton:focus, #detailedSettings QToolButton:focus { border-color: %6; }
        #detailedSettings QPushButton:pressed, #detailedSettings QToolButton:checked { background: %4; }
        #detailedSettings QPushButton:disabled { color: %7; }
        #detailedSettings QLabel[secondary="true"] { color: %8; }
    )").arg(mix(window, Qt::black, dark ? .17 : .015).name(),
            mix(window, Qt::white, dark ? .028 : .90).name(), mix(window, text, .16).name(),
            mix(window, accent, dark ? .22 : .14).name(), text.name(),
            mix(accent, text, dark ? .30 : .40).name(), mix(window, text, .48).name(),
            mix(window, text, .84).name());
}

// A category-specific illustration. It never reads or writes desktop state.
class ShapeCorners::SurfacePreview : public QWidget {
public:
    int category=0;
    QJsonObject value;
    explicit SurfacePreview(QWidget *parent):QWidget(parent) {setObjectName(u"surfacePreview"_s);setMinimumHeight(245);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const bool dark = palette().window().color().lightness() < 128;
        const QColor ink = palette().text().color();
        const QColor accent = palette().highlight().color();
        const QRectF bounds = rect().adjusted(1, 1, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(bounds, 10, 10);
        p.setClipPath(clip);
        paintLandscape(p, bounds, dark);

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
        auto text=[&](QRectF box,const QString &label,int size,bool bold=false) {QFont f=font();f.setPointSize(size);f.setBold(bold);p.setFont(f);p.setPen(ink);p.drawText(box,Qt::AlignVCenter|Qt::AlignLeft,label);};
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
                const QString title = inactive ? i18n("Unfocused") : i18n("Focused");
                text(QRectF(24, 10, 240, 30), title, 12, true);
                p.setPen(QPen(ink, 1.5));
                const int x = int(box.width()) - 34;
                p.drawLine(x-65, 29, x-55, 29);
                p.drawRect(QRectF(x-36, 20, 10, 10));
                p.drawLine(x-4, 20, x+5, 29);
                p.drawLine(x-4, 29, x+5, 20);
                p.setPen(QPen(separator, 1));
                p.drawLine(0, 50, int(box.width()), 50);
                p.drawLine(113, 50, 113, 220);
                p.setPen(Qt::NoPen);
                p.setBrush(mix(palette().base().color(), accent, .22));
                p.drawRoundedRect(QRectF(12, 64, 89, 29), 6, 6);
                text(QRectF(21, 64, 85, 29), i18n("Home"), 10, true);
                text(QRectF(21, 101, 90, 29), i18n("Recent"), 10);
                text(QRectF(21, 138, 90, 29), i18n("Trash"), 10);
                const QStringList names{i18n("Documents"), i18n("Pictures"), i18n("Music")};
                for (int i = 0; i < names.size(); ++i) {
                    const double center = 165 + i * 93;
                    p.setPen(Qt::NoPen);
                    p.setBrush(accent.darker(130));
                    p.drawRoundedRect(QRectF(center-24, 89, 23, 14), 4, 4);
                    p.drawRoundedRect(QRectF(center-24, 94, 48, 33), 5, 5);
                    p.setBrush(QColor("#f4f6fc"));
                    p.drawRoundedRect(QRectF(center-20, 97, 40, 16), 2, 2);
                    QLinearGradient folder(0, 99, 0, 131);
                    folder.setColorAt(0, accent.lighter(121));
                    folder.setColorAt(1, accent);
                    p.setBrush(folder);
                    p.drawRoundedRect(QRectF(center-24, 101, 48, 30), 5, 5);
                    p.setPen(ink);
                    p.drawText(QRectF(center-46, 139, 92, 25), Qt::AlignCenter,
                               p.fontMetrics().elidedText(names[i], Qt::ElideRight, 90));
                }
                p.restore();
                paintPreviewOutlines(p, box, radius, blend, value, palette(), inactive ? 1 : 0);
            };
            window(QRectF(105, 20, 404, 201), true);
            window(QRectF(22, 80, 404, 201), false);
        } else if(category==1) {
            QRectF box(canvasWidth*0.13,canvasHeight/2.0-65,canvasWidth*0.74,130);card(box,r,glass);
            p.setBrush(accent);p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(box.x()+18,box.y()+24,44,44),12,12);
            text(QRectF(box.x()+31,box.y()+27,25,38),u"↓"_s,22,true);
            text(QRectF(box.x()+78,box.y()+18,box.width()-110,32),i18n("Download complete"),12,true);
            text(QRectF(box.x()+78,box.y()+52,box.width()-100,26),i18n("Your file is ready."),10);
            text(QRectF(box.right()-29,box.y()+10,20,25),u"×"_s,14);
            p.setPen(Qt::NoPen);p.setBrush(palette().mid());p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,box.width()-103,5),2,2);
            p.setBrush(accent);p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,(box.width()-103)*0.6,5),2,2);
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
    setStyleSheet(surfaceStyle(palette()));
    qApp->installEventFilter(this);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 18, 20, 16);
    outer->setSpacing(16);

    auto *power = new QHBoxLayout;
    auto *intro = new QVBoxLayout;
    intro->setSpacing(3);
    auto *title = new QLabel(i18n("Rounded Setup"), this);
    auto titleFont = font();
    titleFont.setPointSizeF(titleFont.pointSizeF() + 6);
    titleFont.setBold(true);
    title->setFont(titleFont);
    intro->addWidget(title);
    masterInfo = new QLabel(this);
    masterInfo->setObjectName(u"surfaceStatus"_s);
    masterInfo->setProperty("secondary", true);
    masterInfo->setTextFormat(Qt::PlainText);
    masterInfo->setWordWrap(true);
    intro->addWidget(masterInfo);
    power->addLayout(intro, 1);
    undo = new QPushButton(QIcon::fromTheme(u"edit-undo"_s), QString(), this);
    redo = new QPushButton(QIcon::fromTheme(u"edit-redo"_s), QString(), this);
    for (auto *button : {undo, redo}) {
        const bool backwards = button == undo;
        button->setToolTip(backwards ? i18n("Undo") : i18n("Redo"));
        button->setAccessibleName(button->toolTip());
        button->setText(button->toolTip());
        button->setObjectName(backwards ? u"surfaceUndo"_s : u"surfaceRedo"_s);
        button->setShortcut(backwards ? QKeySequence::Undo : QKeySequence::Redo);
        connect(button, &QPushButton::clicked, this, [this, backwards] {
            draft[selected] = history[selected].step(backwards ? -1 : 1);
            edit();
        });
        power->addWidget(button);
    }
    power->addSpacing(10);
    powerState = new QLabel(this);
    power->addWidget(powerState);
    master = new PowerSwitch(this);
    master->setFixedSize(master->sizeHint());
    master->setObjectName(u"surfaceMaster"_s);
    master->setAccessibleName(i18n("Enable Rounded Setup"));
    master->setToolTip(i18n("Turn off to restore your previous desktop appearance. Your settings are saved."));
    power->addWidget(master);
    outer->addLayout(power);

    auto *navigation = new QFrame(this);
    navigation->setObjectName(u"surfaceNavigation"_s);
    auto *nav = new QHBoxLayout(navigation);
    nav->setContentsMargins(5, 5, 5, 5);
    tabs = segments(nav, titles, u"surfaceTab"_s, navigation);
    const QStringList icons{u"window"_s, u"preferences-desktop-notification"_s, u"application-menu"_s};
    for (auto *button : tabs->buttons()) {
        button->setProperty("section", true);
        button->setIcon(QIcon::fromTheme(icons[tabs->id(button)]));
    }
    outer->addWidget(navigation);
    for (int i = 0; i < tabs->buttons().size(); ++i) {
        auto *button = tabs->button(i);
        button->setToolTip(i18n("%1 (%2)", titles[i], QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)).toString(QKeySequence::NativeText)));
    }

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(u"surfaceScroll"_s);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *body = new QWidget;
    body->setObjectName(u"surfaceBody"_s);
    body->setAttribute(Qt::WA_StyledBackground);
    auto *layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(10);
    scroll->setWidget(body);
    outer->addWidget(scroll, 1);

    workspace = new QHBoxLayout;
    workspace->setSpacing(14);
    layout->addLayout(workspace, 1);

    controls = new QFrame(body);
    controls->setObjectName(u"controlCard"_s);
    controls->setMinimumWidth(285);
    controls->setMaximumWidth(360);
    auto *rows = new QVBoxLayout(controls);
    rows->setContentsMargins(16, 16, 16, 16);
    rows->setSpacing(10);
    QFont bold = font();
    bold.setBold(true);
    auto *cornerLabel = new QLabel(i18n("Corner style"), controls);
    cornerLabel->setFont(bold);
    auto *cornerHeader = new QHBoxLayout;
    cornerHeader->addWidget(cornerLabel, 1);
    auto *defaultsButton = new QPushButton(i18n("Defaults"), controls);
    defaultsButton->setObjectName(u"surfaceDefaults"_s);
    defaultsButton->setToolTip(i18n("Use the recommended settings for this tab"));
    connect(defaultsButton, &QPushButton::clicked, this, &SurfacePage::defaults);
    cornerHeader->addWidget(defaultsButton);
    rows->addLayout(cornerHeader);
    auto *cornerGrid = new QGridLayout;
    cornerGrid->setColumnStretch(0, 1);
    cornerGrid->setColumnStretch(1, 1);
    corners = segments(cornerGrid, windowCorners, u"surfaceCorner"_s, controls);
    for (auto *button : corners->buttons()) {
        button->setProperty("cornerChoice", true);
    }
    cornerGrid->setSpacing(9);
    rows->addLayout(cornerGrid);
    detail = new QLabel(controls);
    detail->setProperty("secondary", true);
    detail->setWordWrap(true);
    rows->addWidget(detail);
    auto *line = new QFrame(controls);
    line->setObjectName(u"surfaceLine"_s);
    line->setFixedHeight(1);
    rows->addWidget(line);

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
    amount->setKeyboardTracking(false);
    adjust->addWidget(slider, 1);
    adjust->addWidget(amount);
    rows->addLayout(adjust);
    maximized = new QCheckBox(i18n("Round maximized windows"), controls);
    tiled = new QCheckBox(i18n("Round tiled windows"), controls);
    maximized->setObjectName(u"surfaceMaximized"_s);
    tiled->setObjectName(u"surfaceTiled"_s);
    rows->addWidget(maximized);
    rows->addWidget(tiled);
    fullscreen = new QCheckBox(i18n("Round fullscreen windows"), controls);
    fullscreen->setObjectName(u"surfaceFullscreen"_s);
    fullscreen->setToolTip(i18n("Leave this off for edge-to-edge video and games."));
    rows->addWidget(fullscreen);
    custom = new QLabel(controls);
    custom->setWordWrap(true);
    custom->setProperty("secondary", true);
    rows->addWidget(custom);
    changes = new QLabel(controls);
    changes->setObjectName(u"surfaceChanges"_s);
    changes->setWordWrap(true);
    changes->setTextFormat(Qt::PlainText);
    changes->setProperty("secondary", true);
    rows->addWidget(changes);
    repair = new QPushButton(controls);
    repair->setObjectName(u"surfaceRepair"_s);
    repair->setIcon(QIcon::fromTheme(u"view-refresh"_s));
    repair->setToolTip(i18n("Activate Default Rounded Popups and turn off its blur. KWin blur stays unchanged."));
    rows->addWidget(repair);
    rows->addStretch();
    more = new QPushButton(i18n("Advanced settings…"), controls);
    more->setObjectName(u"surfaceMore"_s);
    more->setMinimumHeight(38);
    more->setIcon(QIcon::fromTheme(u"configure"_s));
    more->setToolTip(i18n("Outlines, app rules, saved looks and desktop settings"));
    connect(more, &QPushButton::clicked, this, &SurfacePage::advancedRequested);
    rows->addWidget(more);
    workspace->addWidget(controls, 4);

    auto *card = new QFrame(body);
    card->setObjectName(u"previewCard"_s);
    auto *previewLayout = new QVBoxLayout(card);
    previewLayout->setContentsMargins(14, 14, 14, 14);
    auto *previewHeader = new QHBoxLayout;
    auto *previewTitle = new QLabel(i18n("Preview"), card);
    previewTitle->setFont(bold);
    previewHeader->addWidget(previewTitle, 1);
    comparison = segments(previewHeader, {i18n("Before"), i18n("After")}, u"surfaceCompare"_s, card);
    for (auto *button : comparison->buttons())
        button->setMaximumWidth(86);
    previewLayout->addLayout(previewHeader);
    preview = new SurfacePreview(card);
    previewLayout->addWidget(preview, 1);
    workspace->addWidget(card, 6);

    auto *actionBar = new QFrame(this);
    actionBar->setObjectName(u"surfaceFooter"_s);
    auto *footer = new QHBoxLayout(actionBar);
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(12);
    live = new QCheckBox(i18n("Apply live"), actionBar);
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
        selected = id;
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
    const bool stacked = width() < 710;
    layout()->setContentsMargins(stacked ? 12 : 20, stacked ? 10 : 18, stacked ? 12 : 20, stacked ? 10 : 16);
    layout()->setSpacing(stacked ? 10 : 16);
    workspace->setDirection(stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    controls->setMaximumWidth(stacked ? QWIDGETSIZE_MAX : 360);
}

void SurfacePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    host = window();
}
bool SurfacePage::eventFilter(QObject *watched,QEvent *event)
{
    if (watched == qApp && event->type() == QEvent::ApplicationPaletteChange)
        QTimer::singleShot(0, this, [this] { setStyleSheet(surfaceStyle(qApp->palette())); });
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
    powerState->setText(master->isChecked() ? i18n("On") : i18n("Off"));
    masterInfo->setText(switching ? i18n("Switching appearance…") :
        !switchError.isEmpty() ? switchError :
        enabled && needsRelogin ? i18n("Sign out and back in to update window previews in Overview and Present Windows.") :
        enabled ? i18n("Customize your windows and Plasma popups.") :
                  i18n("Your previous appearance is active. Your settings are saved."));
    controls->setEnabled(enabled && !switching);
    undo->setEnabled(enabled && !busy() && history[selected].canUndo());
    redo->setEnabled(enabled && !busy() && history[selected].canRedo());
    const auto &v=draft[selected];const bool dirty=v!=saved[selected];
    corners->button(launcherStyle)->setToolTip(selected == 0 ?
        i18n("24 px circular corners with a 3 px outline.") : i18n("24 px circular corners."));
    const auto &styles = selected == 0 ? windowCorners : popupCorners;
    for (int index = 0; index < styles.size(); ++index) {
        corners->button(index)->setProperty("windowShape", selected == 0);
        corners->button(index)->setText(styles[index]);
    }
    select(corners,cornerIndex(v,selected==0));
    const QStringList windowDescriptions{i18n("Straight edges and square corners."), i18n("A compact 12 px curve."),
        i18n("24 px squircle corners with flatter sides."), i18n("24 px circular corners with a thin rim.")};
    const QStringList popupDescriptions{i18n("Straight edges and square corners."), i18n("12 px circular corners."), i18n("18 px circular corners."), i18n("24 px circular corners.")};
    detail->setText((selected == 0 ? windowDescriptions : popupDescriptions).value(corners->checkedId()));
    detail->setVisible(corners->checkedId() >= 0);
    const bool backgrounds = selected != 0;
    findChild<QLabel *>(u"surfaceFinishLabel"_s)->setVisible(backgrounds);
    for (auto *button : finish->buttons())
        button->setVisible(backgrounds);
    select(finish, v.value(u"glass"_s).toBool() ? 1 : 0);
    const bool adjust = !backgrounds || v.value(u"glass"_s).toBool();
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
    maximized->setVisible(!backgrounds);
    tiled->setVisible(!backgrounds);
    fullscreen->setVisible(!backgrounds);
    fullscreen->setChecked(!v.value(u"skipFullscreen"_s).toBool(true));
    maximized->setChecked(!v.value(u"skipMaximized"_s).toBool(true));
    tiled->setChecked(!v.value(u"skipTiled"_s).toBool(true));
    custom->setVisible(corners->checkedId() < 0);
    custom->setText(i18n("Custom shape. Choose a preset or adjust the radius above."));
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
    for (int i = 0; i < 3; ++i) {
        const bool unsaved = draft[i] != saved[i] && !(shared && i == 1);
        const QString title = shared && i == 1 ? i18n("Notifications (shared)") : titles[i];
        tabs->button(i)->setText(QString(title).replace(u"&"_s, u"&&"_s) + (unsaved ? u" •"_s : QString()));
        tabs->button(i)->setShortcut(QKeySequence(QStringLiteral("Alt+%1").arg(i + 1)));
    }
    preview->setAccessibleName(selected == 0 ? i18n("Focused and unfocused windows") : titles[selected]);
    preview->category = selected;
    preview->value = comparison->checkedId() == 0 ? (saveLive ? original[selected] : saved[selected]) : v;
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
