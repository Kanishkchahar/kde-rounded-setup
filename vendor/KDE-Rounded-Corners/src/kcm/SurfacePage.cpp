#include "SurfacePage.h"
#include "Preview.h"
#include <KLocalizedString>
#include <QButtonGroup>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QMenu>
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
const QStringList popupCorners{i18n("Square"), i18n("Soft"), i18n("Round")};
const QStringList windowCorners{i18n("Square"), i18n("Small curve"), i18n("Soft square"), i18n("Launcher-style")};
const int launcherStyle = 3;
const QJsonObject launcherCorners{
    {u"activeRadius"_s, 24},
    {u"inactiveRadius"_s, 24},
    {u"squircle"_s, false},
    {u"outline"_s, 1},
    {u"inactiveOutline"_s, 1},
    {u"activeSecondWidth"_s, 0},
    {u"inactiveSecondWidth"_s, 0},
    {u"activeOuterWidth"_s, 0},
    {u"inactiveOuterWidth"_s, 0},
    {u"activePrimaryAlpha"_s, 36},
    {u"inactivePrimaryAlpha"_s, 36},
    {u"activePrimaryPalette"_s, true},
    {u"inactivePrimaryPalette"_s, true},
    {u"activePrimaryRole"_s, QPalette::WindowText},
    {u"inactivePrimaryRole"_s, QPalette::WindowText},
    {u"activePrimaryGradient"_s, false},
    {u"inactivePrimaryGradient"_s, false},
    {u"markTranslucent"_s, true},
};
QString root() { return QString::fromUtf8(ROUNDED_SETUP_ROOT); }
QButtonGroup *segments(QLayout *layout,const QStringList &labels,const QString &name,QWidget *owner)
{
    auto *group=new QButtonGroup(owner);
    group->setObjectName(name);
    for(int index=0;index<labels.size();++index) {
        auto *button=new QPushButton(QString(labels[index]).replace(u"&"_s,u"&&"_s),owner);
        button->setObjectName(name+QString::number(index));
        button->setCheckable(true); button->setMinimumHeight(38);
        button->setCursor(Qt::PointingHandCursor);
        group->addButton(button,index);
        if (auto *grid = qobject_cast<QGridLayout *>(layout))
            grid->addWidget(button, index / 2, index % 2);
        else
            static_cast<QHBoxLayout *>(layout)->addWidget(button, 1);
    }
    return group;
}

QString surfaceStyle(bool dark)
{
    const QString background = dark ? u"#101619"_s : u"#f1f5f4"_s;
    const QString panel = dark ? u"#182125"_s : u"#ffffff"_s;
    const QString border = dark ? u"#354347"_s : u"#cddbd7"_s;
    const QString ink = dark ? u"#eaf6f2"_s : u"#162b29"_s;
    const QString muted = dark ? u"#a5b8b6"_s : u"#526763"_s;
    const QString accent = dark ? u"#79e2c6"_s : u"#126555"_s;
    const QString selected = dark ? u"#203d36"_s : u"#def1e9"_s;
    const QString onAccent = dark ? u"#0d2921"_s : u"#ffffff"_s;
    return QString::fromLatin1(R"(
        #surfaceSettings { background: %1; }
        #surfaceBody { background: %1; }
        #surfaceSettings QLabel { color: %4; }
        #surfaceSettings QLabel[secondary="true"] { color: %5; }
        #surfaceSettings #surfaceWordmark { color: %6; font-weight: bold; }
        #surfaceSettings #surfaceNavigation, #surfaceSettings #surfaceFooter {
            background: %2; border: 1px solid %3; border-radius: 10px;
        }
        #surfaceSettings QFrame#previewCard, #surfaceSettings QFrame#controlCard {
            background: %2; border: 1px solid %3; border-radius: 14px;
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
        #surfaceSettings QPushButton[cornerChoice="true"] { padding-left: 5px; padding-right: 5px; }
        #surfaceSettings QPushButton#surfaceApply { background: %6; color: %8; border-color: %6; font-weight: bold; }
        #surfaceSettings QPushButton:disabled, #surfaceSettings QPushButton#surfaceApply:disabled {
            background: %1; color: %5; border-color: %3;
        }
    )").arg(background, panel, border, ink, muted, accent, selected, onAccent);
}

QIcon cornerIcon(int style, const QColor &color)
{
    QPixmap icon(32, 32);
    icon.setDevicePixelRatio(2);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath stroke;
    stroke.moveTo(3, 13);
    if (style == 0) {
        stroke.lineTo(3, 3);
    } else if (style == 1) {
        stroke.lineTo(3, 7);
        stroke.quadTo(3, 3, 7, 3);
    } else if (style == launcherStyle) {
        stroke.arcTo(QRectF(3, 3, 20, 20), 180, -90);
    } else {
        stroke.cubicTo(3, 5, 5, 3, 13, 3);
    }
    stroke.lineTo(13, 3);
    painter.drawPath(stroke);
    if (style == launcherStyle) {
        QColor rim = color;
        rim.setAlphaF(0.45);
        painter.setPen(QPen(rim, 1));
        painter.drawArc(QRectF(6, 6, 14, 14), 90 * 16, 90 * 16);
    }
    return QIcon(icon);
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
    return QStringList{u"square"_s,u"small"_s,u"large"_s}.indexOf(v.value(u"radius"_s).toString());
}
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
        const QColor accent = dark ? QColor("#79e2c6") : QColor("#268270");
        const QRectF bounds = rect().adjusted(1, 1, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(bounds, 10, 10);
        p.setClipPath(clip);
        QLinearGradient backdrop(bounds.topLeft(), bounds.bottomRight());
        backdrop.setColorAt(0, dark ? QColor("#14252a") : QColor("#e1efec"));
        backdrop.setColorAt(1, dark ? QColor("#243d37") : QColor("#c8e1d7"));
        p.fillRect(bounds, backdrop);
        p.setPen(dark ? QColor(169, 222, 207, 26) : QColor(37, 99, 83, 24));
        for (int x = 20; x < width(); x += 20)
            for (int y = 20; y < height(); y += 20)
                p.drawPoint(x, y);

        // Keep the sample at the same proportions at different panel sizes.
        constexpr double canvasWidth = 530;
        constexpr double canvasHeight = 300;
        const double scale = qMin(bounds.width() / canvasWidth, bounds.height() / canvasHeight);
        p.translate(bounds.center());
        p.scale(scale, scale);
        p.translate(-canvasWidth / 2, -canvasHeight / 2);
        auto card=[&](QRectF box,double radius,bool shadow,bool glass,bool drawRim=true,double blend=0) {
            if(shadow) for(int i=12;i>0;--i) {p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,3));p.drawPath(previewCornerPath(box.adjusted(-i,-i/2,i,i),radius+i,blend));}
            QColor fill=palette().base().color();if(glass) fill.setAlphaF(1.0-value.value(u"transparency"_s).toInt(16)/100.0);
            p.setBrush(fill);
            if (drawRim)
                p.setPen(QPen(QColor(dark?"#62616c":"#c2c1cb"),1));
            else
                p.setPen(Qt::NoPen);
            p.drawPath(previewCornerPath(box,radius,blend));
        };
        auto text=[&](QRectF box,const QString &label,int size,bool bold=false) {QFont f=font();f.setPointSize(size);f.setBold(bold);p.setFont(f);p.setPen(ink);p.drawText(box,Qt::AlignVCenter|Qt::AlignLeft,label);};
        const double r=category==0?value.value(u"activeRadius"_s).toDouble():value.value(u"radius"_s)==u"square"_s?0:value.value(u"radius"_s)==u"small"_s?12:value.value(u"radius"_s)==u"medium"_s?18:24;
        setProperty("effectiveRadius",r);
        setProperty("category",category);
        const bool glass=value.value(u"glass"_s).toBool();
        if(category==0) {
            const QRectF box(38, 44, canvasWidth - 76, canvasHeight - 88);
            const bool shadow=value.value(u"nativeShadows"_s).toBool() || value.value(u"shadow"_s).toDouble()>0;
            const double blend = value.value(u"squircle"_s).toBool()
                ? value.value(u"squircleness"_s).toDouble() : 0;
            card(box,r,shadow,false,false,blend);
            const double outline = qBound(0.0, value.value(u"outline"_s).toDouble(), 8.0);
            if (outline > 0) {
                QColor rim(value.value(u"activePrimaryColor"_s).toString());
                if (value.value(u"activePrimaryPalette"_s).toBool()) {
                    const int role = qBound(0, value.value(u"activePrimaryRole"_s).toInt(), int(QPalette::NColorRoles) - 1);
                    rim = palette().color(QPalette::Active, static_cast<QPalette::ColorRole>(role));
                }
                if (!rim.isValid())
                    rim = ink;
                rim.setAlpha(qBound(0, value.value(u"activePrimaryAlpha"_s).toInt(255), 255));
                const double inset = outline / 2;
                const double rimRadius = qMax(0.0, r - inset);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(rim, outline));
                p.drawPath(previewCornerPath(box.adjusted(inset, inset, -inset, -inset), rimRadius, blend));
            }
            text(QRectF(box.x()+20,box.y()+8,box.width()-70,30),i18n("Files"),11,true);
            text(QRectF(box.right()-28,box.y()+8,20,30),u"×"_s,14);
            p.setPen(QPen(palette().mid().color(),1));p.drawLine(QPointF(box.left()+1,box.top()+46),QPointF(box.right()-1,box.top()+46));
            text(QRectF(box.x()+18,box.y()+60,85,25),i18n("Home"),10);
            text(QRectF(box.x()+18,box.y()+90,85,25),i18n("Downloads"),9);
            p.setPen(QPen(palette().mid().color(), 1));
            p.drawLine(QPointF(box.left()+108,box.top()+46), QPointF(box.left()+108,box.bottom()-16));
            const auto names=QStringList{i18n("Documents"),i18n("Pictures"),i18n("Music")};
            for(int i=0;i<3;++i) {const double x = box.x() + 142 + i * 98;
                p.setPen(Qt::NoPen);p.setBrush(accent);p.drawRoundedRect(QRectF(x,box.y()+80,43,31),5,5);p.drawRoundedRect(QRectF(x,box.y()+74,20,15),3,3);
                text(QRectF(x-5,box.y()+117,85,24),names[i],9);
            }
        } else if(category==1) {
            QRectF box(canvasWidth*0.13,canvasHeight/2.0-65,canvasWidth*0.74,130);card(box,r,true,glass);
            p.setBrush(accent);p.setPen(Qt::NoPen);p.drawRoundedRect(QRectF(box.x()+18,box.y()+24,44,44),12,12);
            text(QRectF(box.x()+31,box.y()+27,25,38),u"↓"_s,22,true);
            text(QRectF(box.x()+78,box.y()+18,box.width()-110,32),i18n("Download complete"),12,true);
            text(QRectF(box.x()+78,box.y()+52,box.width()-100,26),i18n("Your file is ready."),10);
            text(QRectF(box.right()-29,box.y()+10,20,25),u"×"_s,14);
            p.setPen(Qt::NoPen);p.setBrush(palette().mid());p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,box.width()-103,5),2,2);
            p.setBrush(accent);p.drawRoundedRect(QRectF(box.x()+78,box.y()+99,(box.width()-103)*0.6,5),2,2);
        } else {
            QRectF cal(canvasWidth*0.51,22,canvasWidth*0.34,canvasHeight-44);card(cal,r,true,glass);
            text(QRectF(cal.x()+18,cal.y()+12,cal.width()-30,26),i18n("Calendar"),11,true);
            for(int row=0;row<4;++row) for(int col=0;col<7;++col) {
                int day=row*7+col+1;QRectF cell(cal.x()+12+col*(cal.width()-24)/7,cal.y()+55+row*30,(cal.width()-24)/7,25);
                if(day==16){p.setBrush(accent);p.setPen(Qt::NoPen);p.drawRoundedRect(cell,6,6);}
                text(cell,QString::number(day),8);
            }
            QRectF volume(canvasWidth*0.1,canvasHeight*0.42,canvasWidth*0.52,85);card(volume,r,true,glass);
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
    const bool dark = palette().window().color().lightness() < 128;
    setStyleSheet(surfaceStyle(dark));

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(22, 18, 22, 18);
    outer->setSpacing(14);

    auto *wordmark = new QLabel(i18n("Rounded Setup"), this);
    wordmark->setObjectName(u"surfaceWordmark"_s);
    outer->addWidget(wordmark);

    auto *navigation = new QFrame(this);
    navigation->setObjectName(u"surfaceNavigation"_s);
    auto *nav = new QHBoxLayout(navigation);
    nav->setContentsMargins(5, 5, 5, 5);
    tabs = segments(nav, titles, u"surfaceTab"_s, navigation);
    for (auto *button : tabs->buttons())
        button->setProperty("section", true);
    outer->addWidget(navigation);

    auto *scroll = new QScrollArea(this);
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

    heading = new QLabel(body);
    QFont title = font();
    title.setPointSize(title.pointSize() + 10);
    title.setBold(true);
    heading->setFont(title);
    layout->addWidget(heading);
    subtitle = new QLabel(body);
    subtitle->setProperty("secondary", true);
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *workspace = new QHBoxLayout;
    workspace->setSpacing(14);
    layout->addLayout(workspace, 1);

    auto *controls = new QFrame(body);
    controls->setObjectName(u"controlCard"_s);
    controls->setMinimumWidth(292);
    controls->setMaximumWidth(310);
    auto *rows = new QVBoxLayout(controls);
    rows->setContentsMargins(16, 16, 16, 16);
    rows->setSpacing(12);
    QFont bold = font();
    bold.setBold(true);
    auto *cornerLabel = new QLabel(i18n("Corner style"), controls);
    cornerLabel->setFont(bold);
    rows->addWidget(cornerLabel);
    auto *cornerGrid = new QGridLayout;
    cornerGrid->setColumnStretch(0, 1);
    cornerGrid->setColumnStretch(1, 1);
    corners = segments(cornerGrid, windowCorners, u"surfaceCorner"_s, controls);
    for (auto *button : corners->buttons()) {
        button->setProperty("cornerChoice", true);
        button->setIcon(cornerIcon(corners->id(button), dark ? QColor("#79e2c6") : QColor("#126555")));
        button->setIconSize(QSize(16, 16));
    }
    corners->button(launcherStyle)->setToolTip(i18n("24 px circular corners with a subtle one-pixel rim."));
    rows->addLayout(cornerGrid);
    detail = new QLabel(controls);
    detail->setProperty("secondary", true);
    detail->setWordWrap(true);
    rows->addWidget(detail);

    auto *finishLabel = new QLabel(controls);
    finishLabel->setObjectName(u"surfaceFinishLabel"_s);
    finishLabel->setFont(bold);
    rows->addSpacing(6);
    rows->addWidget(finishLabel);
    auto *finishRow = new QHBoxLayout;
    finish = segments(finishRow, {i18n("Theme"), i18n("Off"), i18n("Soft")}, u"surfaceFinish"_s, controls);
    rows->addLayout(finishRow);
    custom = new QLabel(controls);
    custom->setWordWrap(true);
    custom->setProperty("secondary", true);
    rows->addWidget(custom);
    changes = new QLabel(controls);
    changes->setObjectName(u"surfaceChanges"_s);
    changes->setWordWrap(true);
    changes->setProperty("secondary", true);
    rows->addWidget(changes);
    workspace->addWidget(controls, 2, Qt::AlignTop);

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
    workspace->addWidget(card, 5);

    auto *actionBar = new QFrame(this);
    actionBar->setObjectName(u"surfaceFooter"_s);
    auto *footer = new QHBoxLayout(actionBar);
    footer->setContentsMargins(10, 7, 10, 7);
    more = new QPushButton(i18n("More settings…"), actionBar);
    more->setObjectName(u"surfaceMore"_s);
    auto *menu = new QMenu(more);
    menu->addAction(i18n("Recommended defaults for this tab"), this, &SurfacePage::defaults);
    menu->addAction(i18n("Detailed settings…"), this, [this] { Q_EMIT advancedRequested(); });
    more->setMenu(menu);
    footer->addWidget(more);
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
    footer->addWidget(apply);
    outer->addWidget(actionBar);
    select(comparison,1);select(tabs,0);
    connect(tabs,&QButtonGroup::idClicked,this,[this](int id){selected=id;error.clear();select(comparison,1);refresh();});
    connect(corners,&QButtonGroup::idClicked,this,&SurfacePage::setCorner);
    connect(finish,&QButtonGroup::idClicked,this,&SurfacePage::setFinish);
    connect(comparison,&QButtonGroup::idClicked,this,[this]{refresh();});
    connect(reset,&QPushButton::clicked,this,[this]{draft[selected]=saved[selected];error.clear();select(comparison,1);refresh();Q_EMIT edited();});
    connect(apply,&QPushButton::clicked,this,&SurfacePage::applyCurrent);
    process=new QProcess(this);
    connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus status){
        if(code==0 && status==QProcess::NormalExit) {saved[applying]=submitted;error=i18n("Applied to %1.",titles[applying].toLower());}
        else error=i18n("Could not apply: %1",QString::fromUtf8(process->readAllStandardError()).trimmed());
        applying=-1;refresh();Q_EMIT edited();
    });
    connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){if(e==QProcess::FailedToStart){applying=-1;error=process->errorString();refresh();Q_EMIT edited();}});
}
void SurfacePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if(host && host!=window())host->removeEventFilter(this);
    host=window();host->installEventFilter(this);
}
bool SurfacePage::eventFilter(QObject *watched,QEvent *event)
{
    if(watched==host && event->type()==QEvent::Close && (busy() || changed())) {
        auto *close=static_cast<QCloseEvent *>(event);
        if(busy()){close->ignore();return true;}
        QStringList pending;for(int i=0;i<3;++i)if(draft[i]!=saved[i])pending<<titles[i];
        const auto answer=QMessageBox::warning(this,i18n("Unapplied changes"),
            i18n("Changes in %1 have not been applied. Discard them and close?",pending.join(u", "_s)),
            QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Cancel);
        if(answer!=QMessageBox::Discard){close->ignore();return true;}
        draft=saved;Q_EMIT edited();
    }
    return QWidget::eventFilter(watched,event);
}
SurfacePage::~SurfacePage()
{
    // Let an in-flight atomic file update finish if the host is being torn down.
    if(process->state()!=QProcess::NotRunning) process->waitForFinished(30000);
}
bool SurfacePage::changed() const {return draft!=saved;}
bool SurfacePage::busy() const {return applying>=0;}
void SurfacePage::reload(const QJsonObject &windows)
{
    if(busy()) return;
    saved[0]=windows;
    QProcess reader;reader.start(u"python3"_s,{root()+u"/scripts/surface-style.py"_s,u"read"_s});reader.waitForFinished(10000);
    const auto values=QJsonDocument::fromJson(reader.readAllStandardOutput()).object();
    available=values.value(u"available"_s).toBool();
    saved[1]=values.value(u"notifications"_s).toObject();saved[2]=values.value(u"popups"_s).toObject();
    error=reader.exitCode()==0?QString():QString::fromUtf8(reader.readAllStandardError());
    draft=saved;select(comparison,1);refresh();
}
QString SurfacePage::cornerName(const QJsonObject &v) const {const int index=cornerIndex(v,selected==0);return index<0?i18n("Custom"):(selected==0?windowCorners:popupCorners).value(index);}
QString SurfacePage::finishName(const QJsonObject &v) const {
    if(selected!=0) return v.value(u"glass"_s).toBool()?i18n("Glass"):i18n("Solid");
    if(v.value(u"nativeShadows"_s).toBool()) return i18n("Theme");
    if(v.value(u"shadow"_s).toDouble()==0 && v.value(u"inactiveShadow"_s).toDouble()==0) return i18n("Off");
    if(v.value(u"shadow"_s).toDouble()==35 && v.value(u"inactiveShadow"_s).toDouble()==25) return i18n("Soft");
    return i18n("Custom");
}
void SurfacePage::setCorner(int index)
{
    auto &v=draft[selected];
    if (index == launcherStyle) {
        if (selected != 0)
            return;
        for (auto it = launcherCorners.constBegin(); it != launcherCorners.constEnd(); ++it)
            v.insert(it.key(), it.value());
    } else if(selected==0){v[u"activeRadius"_s]=QList<int>{0,12,24}[index];v[u"inactiveRadius"_s]=v[u"activeRadius"_s];v[u"squircle"_s]=true;v[u"squircleness"_s]=0.55;}
    else v[u"radius"_s]=QStringList{u"square"_s,u"small"_s,u"large"_s}[index];
    error.clear();select(comparison,1);refresh();Q_EMIT edited();
}
void SurfacePage::setFinish(int index)
{
    auto &v=draft[selected];
    if(selected==0) {
        v[u"nativeShadows"_s]=index==0;
        if(index!=0){v[u"shadow"_s]=index==1?0:35;v[u"inactiveShadow"_s]=index==1?0:25;
            for(auto side:{u"active"_s,u"inactive"_s}) {v[side+u"ShadowColor"_s]=u"#000000"_s;v[side+u"ShadowCustom"_s]=true;v[side+u"ShadowPalette"_s]=false;v[side+u"ShadowAlpha"_s]=index==1?0:side==u"active"_s?110:70;}}
    } else {v[u"glass"_s]=index==1;if(index==1)v[u"transparency"_s]=16;}
    error.clear();select(comparison,1);refresh();Q_EMIT edited();
}
void SurfacePage::defaults()
{
    setCorner(2);setFinish(selected==0?0:1);
}
void SurfacePage::refresh()
{
    heading->setText(titles[selected]);
    subtitle->setText(QStringList{i18n("Change the edges of your application windows."),i18n("Style the alerts that appear on your desktop."),i18n("Style volume, calendar and desktop menus.")}[selected]);
    const auto &v=draft[selected];const bool dirty=v!=saved[selected];
    corners->button(launcherStyle)->setVisible(selected==0);
    const auto &styles = selected == 0 ? windowCorners : popupCorners;
    for (int index = 0; index < styles.size(); ++index)
        corners->button(index)->setText(styles[index]);
    select(corners,cornerIndex(v,selected==0));
    const QStringList windowDescriptions{i18n("Straight edges and square corners."), i18n("A compact 12 px curve."),
        i18n("24 px squircle corners with flatter sides."), i18n("24 px circular corners with a thin rim.")};
    const QStringList popupDescriptions{i18n("Straight edges and square corners."), i18n("12 px circular corners."), i18n("24 px circular corners.")};
    detail->setText((selected == 0 ? windowDescriptions : popupDescriptions).value(corners->checkedId()));
    detail->setVisible(corners->checkedId() >= 0);
    findChild<QLabel *>(u"surfaceFinishLabel"_s)->setText(selected==0?i18n("Shadow"):i18n("Background"));
    const QStringList names=selected==0?QStringList{i18n("Theme"),i18n("Off"),i18n("Soft")}:QStringList{i18n("Solid"),i18n("Glass")};
    for(int i=0;i<3;++i){finish->button(i)->setVisible(i<names.size());if(i<names.size())finish->button(i)->setText(names[i]);}
    select(finish,names.indexOf(finishName(v)));
    custom->setVisible(corners->checkedId()<0 || finish->checkedId()<0);
    custom->setText(i18n("Your custom settings are kept. Choose a style above to replace that part."));
    QStringList lines;
    if(cornerName(v)!=cornerName(saved[selected]))lines<<i18n("Corners: %1 → %2",cornerName(saved[selected]),cornerName(v));
    if(finishName(v)!=finishName(saved[selected]))lines<<i18n("%1: %2 → %3",selected==0?i18n("Shadow"):i18n("Background"),finishName(saved[selected]),finishName(v));
    if(dirty && lines.isEmpty())lines<<i18n("The selected style will replace your custom values.");
    QString message = lines.join(u"\n"_s);
    if(!error.isEmpty())message=error;
    const bool coupled=selected==0 && v.value(u"includePopups"_s).toBool();
    if(coupled)message=i18n("Your detailed window rules also affect popups. Turn off “Round menus, tooltips and notifications” in More settings first.");
    if(selected!=0 && !available)message=i18n("Independent styling needs the updated notification applet. Install it, then sign out and back in.");
    changes->setText(busy() ? i18n("Applying changes…") : message);
    changes->setVisible(!changes->text().isEmpty());
    scope->setText(dirty ? i18n("Unapplied changes") : i18n("All changes saved in this tab"));
    apply->setEnabled(dirty && !busy() && !coupled && (selected==0 || available));
    reset->setEnabled(dirty && !busy());more->setEnabled(!busy());
    for(auto *group:{tabs,corners,finish,comparison})for(auto *button:group->buttons())button->setEnabled(!busy());
    for(int i=0;i<3;++i)tabs->button(i)->setText(QString(titles[i]).replace(u"&"_s,u"&&"_s)+(draft[i]!=saved[i]?u" •"_s:QString()));
    preview->category=selected;preview->value=comparison->checkedId()==0?saved[selected]:v;preview->update();
    setProperty("selectedCategory",selected);setProperty("pendingChanges",changed());
}
void SurfacePage::applyCurrent()
{
    if(!apply->isEnabled() || busy())return;
    applying=selected;submitted=draft[selected];error.clear();
    QStringList args;
    if(selected==0){QJsonObject patch;for(auto it=submitted.begin();it!=submitted.end();++it)if(it.value()!=saved[0].value(it.key()))patch.insert(it.key(),it.value());
        args={root()+u"/scripts/effect-controls.py"_s,u"apply"_s,QString::fromUtf8(QJsonDocument(patch).toJson(QJsonDocument::Compact))};}
    else args={root()+u"/scripts/surface-style.py"_s,u"apply"_s,selected==1?u"notifications"_s:u"popups"_s,QString::fromUtf8(QJsonDocument(submitted).toJson(QJsonDocument::Compact))};
    refresh();process->start(u"python3"_s,args);
}
