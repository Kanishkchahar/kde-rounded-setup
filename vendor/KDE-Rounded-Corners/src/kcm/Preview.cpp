#include "Preview.h"
#include "../AppRule.h"
#include <KLocalizedString>
#include <QPainter>
#include <QPainterPath>
#include <cmath>

using namespace ShapeCorners;
using namespace Qt::StringLiterals;

namespace {
QColor mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() * (1-t) + b.redF()*t, a.greenF()*(1-t) + b.greenF()*t,
                           a.blueF()*(1-t) + b.blueF()*t, a.alphaF()*(1-t) + b.alphaF()*t);
}
}

QPainterPath ShapeCorners::previewCornerPath(QRectF box, double radius, double blend)
{
    QPainterPath path;
    if (box.width() <= 0 || box.height() <= 0) return path;
    radius = qBound(0.0, radius, qMin(box.width(), box.height()) / 2);
    if (radius < 0.1) { path.addRect(box); return path; }
    const QPointF centers[] = {{box.right()-radius, box.top()+radius},
                               {box.right()-radius, box.bottom()-radius},
                               {box.left()+radius, box.bottom()-radius},
                               {box.left()+radius, box.top()+radius}};
    // The same homogeneous circle/superellipse blend as the bundled shader.
    for (int corner = 0; corner < 4; ++corner) {
        for (int step = 0; step <= 32; ++step) {
            const double angle = (corner * 90 - 90 + step * 90.0/32) * M_PI/180;
            const double x = std::cos(angle), y = std::sin(angle);
            const double norm = (1-blend) + blend * std::pow(std::pow(x,4)+std::pow(y,4), 0.25);
            const QPointF point = centers[corner] + QPointF(x,y) * (radius/norm);
            if (corner == 0 && step == 0) path.moveTo(point); else path.lineTo(point);
        }
    }
    path.closeSubpath();
    return path;
}
namespace {
bool matches(const QString &entries, const QString &sample)
{
    for (const auto &part : entries.split(u',', Qt::SkipEmptyParts))
        if (sample.contains(part, Qt::CaseInsensitive)) return true;
    return false;
}
}

Preview::Preview(QWidget *parent) : QWidget(parent)
{
    setObjectName(u"previewScene"_s);
    setAccessibleName(i18n("Illustrated window and popup preview"));
    setMinimumSize(0, 172);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    setFixedHeight(172);
    connect(&focusAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        focus = v.toDouble(); update();
    });
    connect(&motionAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        motion = v.toDouble(); update();
    });
    motionAnimation.setEasingCurve(QEasingCurve::OutCubic);
}

void Preview::setState(const QJsonObject &w, const QJsonObject &p, bool unfocused,
                       int s, int t, const QString &app, double z)
{
    windows = w; popups = p; state = s; type = t; application = app; zoom = z;
    const auto rule = AppRule::forClass(w.value(u"appRules"_s).toString(), app);
    int radius = rule.radius;
    if (s == 1 || s == 2) {
        const int override = w.value(s == 1 ? u"tiledRadius"_s : u"maximizedRadius"_s).toInt(-1);
        if (override >= 0) radius = override;
    }
    if (radius >= 0) {
        windows[u"activeRadius"_s] = radius;
        windows[u"inactiveRadius"_s] = radius;
    }
    if (rule.width >= 0) {
        windows[u"outline"_s] = rule.width;
        windows[u"inactiveOutline"_s] = rule.width;
    }
    focusAnimation.stop(); motionAnimation.stop();
    inactive = unfocused; focus = inactive ? 1 : 0; motion = 1;
    setProperty("effectiveRadius", eligible() && !skipRound() ? number(u"activeRadius"_s, u"inactiveRadius"_s) : 0);
    setProperty("effectEligible", eligible());
    setProperty("revision", property("revision").toInt()+1);
    update();
}

double Preview::number(const QString &a, const QString &b) const
{ return windows.value(a).toDouble()*(1-focus) + windows.value(b).toDouble()*focus; }

bool Preview::eligible() const
{
    if (!windows.value(u"roundNormalWindows"_s).toBool(true)) return false;
    if (matches(windows.value(u"exclusions"_s).toString(), application)) return false;
    return matches(windows.value(u"inclusions"_s).toString(), application) ||
           windows.value(type == 0 ? u"includeNormal"_s : type == 1 ? u"includeDialogs"_s : u"includePopups"_s).toBool();
}
bool Preview::skipRound() const
{
    return state && windows.value(QStringList{u""_s,u"skipTiled"_s,u"skipMaximized"_s,u"skipFullscreen"_s}[state]).toBool();
}
bool Preview::skipOutline() const
{
    return state && windows.value(QStringList{u""_s,u"skipTileOutline"_s,u"skipMaxOutline"_s,u"skipFullOutline"_s}[state]).toBool();
}

void ShapeCorners::paintPreviewOutlines(QPainter &p, const QRectF &card, double radius, double blend,
                                        const QJsonObject &windows, const QPalette &palette,
                                        double focus, double zoom)
{
    const auto windowPath = previewCornerPath(card, radius, blend);
    const auto number = [&](const QString &on, const QString &off) {
        return std::lerp(windows.value(on).toDouble(), windows.value(off).toDouble(), focus);
    };
    const auto color = [&](const QString &stem, bool off, bool second = false) {
        const auto prefix = (off ? u"inactive"_s : u"active"_s) + stem;
        QColor result;
        if (second) result = QColor(windows.value(prefix+u"Color2"_s).toString(u"#000000"_s));
        else {
            result = windows.value(prefix+u"Palette"_s).toBool()
                ? palette.color(off ? QPalette::Inactive : QPalette::Active,
                    static_cast<QPalette::ColorRole>(qBound(0, windows.value(prefix+u"Role"_s).toInt(), 20)))
                : QColor(windows.value(prefix+u"Color"_s).toString(u"#000000"_s));
            result.setAlpha(qBound(0, windows.value(prefix+u"Alpha"_s).toInt(255), 255));
        }
        return result;
    };
    double inset = 0;
    for (const auto &layer : {u"Primary"_s,u"Second"_s,u"Outer"_s}) {
        const double thickness = (layer == u"Primary"_s ? number(u"outline"_s,u"inactiveOutline"_s)
            : number(u"active"_s+layer+u"Width"_s,u"inactive"_s+layer+u"Width"_s))*zoom;
        if (thickness <= 0) continue;
        const auto c1 = mix(color(layer,false),color(layer,true),focus);
        const auto stop = [&](bool off) {
            return color(layer,off,windows.value((off ? u"inactive"_s:u"active"_s)+layer+u"Gradient"_s).toBool());
        };
        const auto c2 = mix(stop(false),stop(true),focus);
        const double angle = number(u"active"_s+layer+u"Angle"_s,u"inactive"_s+layer+u"Angle"_s)*M_PI/180;
        const QPointF d(std::cos(angle)*card.width()/2,std::sin(angle)*card.height()/2);
        QLinearGradient gradient(card.center()-d,card.center()+d);
        gradient.setColorAt(0,c1); gradient.setColorAt(1,c2);
        QPainterPath ring;
        if (layer == u"Outer"_s)
            ring = previewCornerPath(card.adjusted(-thickness,-thickness,thickness,thickness),radius+thickness,blend).subtracted(windowPath);
        else {
            const auto outside = previewCornerPath(card.adjusted(inset,inset,-inset,-inset),qMax(0.0,radius-inset),blend);
            inset += thickness;
            const auto inside = previewCornerPath(card.adjusted(inset,inset,-inset,-inset),qMax(0.0,radius-inset),blend);
            ring = outside.subtracted(inside);
        }
        p.fillPath(ring,gradient);
    }
}

void Preview::replayFocus()
{
    focusAnimation.stop();
    const int duration = windows.value(u"duration"_s).toInt();
    focusAnimation.setDuration(duration);
    focusAnimation.setStartValue(inactive ? 0.0 : 1.0);
    focusAnimation.setEndValue(inactive ? 1.0 : 0.0);
    focusAnimation.start();
}
void Preview::replayMotion()
{
    motionAnimation.stop();
    motionAnimation.setDuration(popups.value(u"motion"_s).toBool() ? 750 : 1000);
    motionAnimation.setStartValue(0.0); motionAnimation.setEndValue(1.0); motionAnimation.start();
}

QString Preview::explanation() const
{
    QStringList notes;
    notes << (eligible() ? (skipRound() ? i18n("Square in this window state") : i18n("Rounding enabled for this sample"))
                         : i18n("Sample excluded or window type disabled"));
    if (skipOutline()) notes << i18n("Outlines skipped in this state");
    const bool apps = popups.value(u"windowBlur"_s).toBool();
    if (popups.value(u"blur"_s).toBool())
        notes << (apps ? i18n("Plasma and app blur") : i18n("Plasma-only blur"));
    else
        notes << (apps ? i18n("App blur") : i18n("Blur off"));
    notes << (windows.value(u"markTranslucent"_s).toBool() ? i18n("Background repaint on") : i18n("Background repaint off"));
    notes << (popups.value(u"sync"_s).toBool() ? i18n("Automatic color sync on") : i18n("Automatic color sync off"));
    return notes.join(u" · "_s);
}

// Resolution-independent wallpaper shared by both preview sizes.
void ShapeCorners::paintWallpaper(QPainter &p, const QRectF &bounds, bool dark)
{
    p.save();
    p.translate(bounds.topLeft());
    // Normalized curves keep the folds visible even in the short advanced preview.
    p.scale(bounds.width(),bounds.height());
    QLinearGradient sky(0,0,1,.4);
    sky.setColorAt(0,QColor(dark ? "#12284c" : "#7fcbec"));
    sky.setColorAt(.48,QColor(dark ? "#51378a" : "#9392f5"));
    sky.setColorAt(1,QColor(dark ? "#d57798" : "#ffba9c"));
    p.fillRect(QRectF(0,0,1,1),sky);
    auto fold = [&](double from, QPointF a, QPointF b, double to,
                    const char *left, const char *middle, const char *right) {
        QPainterPath path;
        path.moveTo(0,from);
        path.cubicTo(a,b,QPointF(1,to));
        path.lineTo(1,1);
        path.lineTo(0,1);
        path.closeSubpath();
        QLinearGradient gradient(0,.25,1,.75);
        gradient.setColorAt(0,QColor(left));
        gradient.setColorAt(.56,QColor(middle));
        gradient.setColorAt(1,QColor(right));
        p.fillPath(path,gradient);
        QPen rim(QColor(255,255,255,55),0);
        p.strokePath(path,rim);
    };
    fold(.63,{.26,.83},{.56,-.45},.22,"#33b9dd","#6962ec","#f88fa8");
    fold(.36,{.32,-.40},{.55,1.26},.12,"#a8f0f6","#6c90f8","#a971ee");
    fold(.16,{.27,.41},{.5,1.45},.33,"#22aace","#5042bd","#bf59ab");
    fold(.84,{.37,-.23},{.76,.20},.92,"#057499","#3b54c1","#ff97ab");
    fold(.96,{.22,.75},{.60,-.08},.85,"#144179","#6555e4","#de77c1");
    fold(.51,{.32,1.16},{.72,1.15},.43,"#18467e","#211d70","#713da0");
    fold(.76,{.20,.35},{.44,1.15},1.08,"#06849e","#262177","#421961");
    if (dark)
        p.fillRect(QRectF(0,0,1,1),QColor(12,8,42,48));
    p.restore();
}

void Preview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto accentName = popups.value(u"accent"_s).toString();
    QColor accent = palette().highlight().color();
    if (accentName.startsWith(u'#')) accent = QColor(accentName);
    else if (accentName == u"lavender"_s) accent = QColor(u"#c4a7e7"_s);
    else if (accentName == u"blue"_s) accent = QColor(u"#64a0eb"_s);
    else if (accentName == u"neutral"_s) accent = QColor(u"#969696"_s);
    const bool dark = palette().window().color().lightness() < 128;
    const auto dpr = devicePixelRatioF();
    if (backdrop.size() != size()*dpr || backdrop.devicePixelRatio() != dpr || dark != darkBackdrop) {
        darkBackdrop = dark;
        backdrop = QImage(size()*dpr, QImage::Format_ARGB32_Premultiplied);
        backdrop.setDevicePixelRatio(dpr);
        blurred = {};
        QPainter b(&backdrop); b.setRenderHint(QPainter::Antialiasing);
        paintWallpaper(b, rect(), dark);
    }
    p.setClipPath(previewCornerPath(rect(), 14, 0));
    p.drawImage(0, 0, backdrop);
    const double cardWidth = (width()-84)/2.0;
    const bool compact = height() < 126;
    const double inset = compact ? 10 : 18;
    const QRectF card(28+(1-motion)*40, inset, cardWidth, height()-2*inset);
    const QRectF popup(width()/2.0+14, inset+3, cardWidth, height()-2*inset-6);
    const int top = compact ? 10 : 14;
    const int info = compact ? 32 : 42;
    const bool enabled = eligible();
    const double radius = enabled && !skipRound() ? number(u"activeRadius"_s,u"inactiveRadius"_s)*zoom : 0;
    const double blend = windows.value(u"squircle"_s).toBool() ? windows.value(u"squircleness"_s).toDouble() : 0;
    const auto windowPath = previewCornerPath(card,radius,blend);
    p.fillPath(windowPath,palette().base());
    if (enabled && !skipOutline()) {
        paintPreviewOutlines(p, card, radius, blend, windows, palette(), focus, zoom);
    }
    p.save(); p.setClipPath(windowPath,Qt::IntersectClip);
    p.setPen(palette().text().color());
    const QString title = QStringList{i18n("Documents"),i18n("Dialog"),i18n("Application menu"),i18n("Link preview"),i18n("Download complete")}.value(type);
    auto heading = font();
    heading.setBold(true);
    p.setFont(heading);
    p.drawText(card.adjusted(18,top,-18,-6),Qt::AlignLeft|Qt::AlignTop,title);
    p.setFont(font());
    p.setPen(mix(palette().text().color(),palette().base().color(),0.35));
    p.drawText(card.adjusted(18,info,-18,-6),Qt::AlignLeft|Qt::AlignTop,
               i18n("%1 · %2 px",focus > 0.5 ? i18n("Unfocused") : i18n("Focused"),qRound(radius/zoom)));
    p.setPen(QPen(palette().text().color(),1.3,Qt::SolidLine,Qt::RoundCap));
    const double x = card.right()-24, y = card.top()+23;
    if (card.width() > 240) {
        p.drawLine(QPointF(x-54,y+4),QPointF(x-46,y+4));
        p.drawRoundedRect(QRectF(x-29,y-4,8,8),1,1);
        p.drawLine(QPointF(x-4,y-4),QPointF(x+4,y+4));
        p.drawLine(QPointF(x-4,y+4),QPointF(x+4,y-4));
    }
    p.setPen(Qt::NoPen);
    QColor bar(palette().text().color());
    bar.setAlpha(40);
    p.setBrush(bar);
    if (!compact) {
        p.drawRoundedRect(card.adjusted(18,card.height()-28,-card.width()*.46,-23),2.5,2.5);
        p.drawRoundedRect(card.adjusted(18,card.height()-17,-card.width()*.64,-12),2.5,2.5);
    }
    p.restore();

    const int popupRadius = popups.value(u"radius"_s)==u"square"_s ? 0 : (QStringList{u"small"_s,u"medium"_s,u"large"_s}.indexOf(popups.value(u"radius"_s).toString())+2)*6;
    const auto popupPath = previewCornerPath(popup,popupRadius*zoom,0);
    p.save(); p.setClipPath(popupPath,Qt::IntersectClip);
    if (popups.value(u"blur"_s).toBool() && popups.value(u"glass"_s).toBool()) {
        if (blurred.isNull()) blurred = backdrop.scaled(qMax(1,width()/16),qMax(1,height()/16),Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                                      .scaled(backdrop.size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        p.drawImage(0,0,blurred);
    }
    auto fill = palette().base().color();
    fill.setAlphaF(popups.value(u"glass"_s).toBool() ? 1-popups.value(u"transparency"_s).toDouble(16)/100 : 1);
    p.fillPath(popupPath,fill);
    p.setPen(palette().text().color());
    p.setFont(heading);
    p.drawText(popup.adjusted(18,top,-18,-6),Qt::AlignLeft|Qt::AlignTop,i18n("Plasma popup"));
    p.setFont(font());
    p.drawText(popup.adjusted(18,info,-18,-6),Qt::AlignLeft|Qt::AlignTop,i18n("%1 px · %2% transparent",popupRadius,
        popups.value(u"glass"_s).toBool() ? popups.value(u"transparency"_s).toInt(16):0));
    if (!compact) {
        const auto start = popup.bottomLeft()+QPointF(18,-21);
        const auto end = popup.bottomRight()+QPointF(-18,-21);
        const auto handle = start + (end-start)*.67;
        p.setPen(QPen(bar,4,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(start,end);
        p.setPen(QPen(accent,4,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(start,handle);
        p.setBrush(accent);
        p.drawEllipse(handle,4,4);
    }
    p.restore();
}
