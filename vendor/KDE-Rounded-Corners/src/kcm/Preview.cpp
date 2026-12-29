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

// A scalable dusk landscape makes changes to glass and window edges visible.
void ShapeCorners::paintLandscape(QPainter &p, const QRectF &bounds, bool dark)
{
    p.save();
    p.translate(bounds.topLeft());
    const double w = bounds.width(), h = bounds.height();
    QLinearGradient sky(0, 0, 0, h * .72);
    sky.setColorAt(0, QColor(dark ? "#282953" : "#70b4eb"));
    sky.setColorAt(.58, QColor(dark ? "#9069b8" : "#c3c9f8"));
    sky.setColorAt(1, QColor(dark ? "#ffad94" : "#ffe0bf"));
    p.fillRect(QRectF(0, 0, w, h), sky);
    p.setPen(Qt::NoPen);
    const QPointF sun(w > 3*h ? .5*w : .74*w, .17*h);
    const double r = qMin(w, h) * .049;
    QRadialGradient halo(sun, 4*r);
    halo.setColorAt(0, QColor(255,228,190,92));
    halo.setColorAt(1, Qt::transparent);
    p.setBrush(halo);
    p.drawEllipse(sun, 4*r, 4*r);
    p.setBrush(QColor("#fff2d8"));
    p.drawEllipse(sun, r, r);
    if (dark) {
        for (int i=1; i<=76; ++i) {
            p.setBrush(QColor(255,255,255,70+i*23%155));
            const double size = i%7 == 1 ? 1.05 : .58;
            p.drawEllipse(QPointF(w*(i*73%97)/97., h*(i*i*7%103)/234.), size, size);
        }
    }
    const auto ridge = [&](const QPolygonF &points, const QColor &top, const QColor &bottom) {
        QLinearGradient slope(0, .38*h, 0, h);
        slope.setColorAt(0, top);
        slope.setColorAt(1, bottom);
        p.setBrush(slope);
        p.drawPolygon(points);
    };
    ridge({{0,.35*h},{.1*w,.42*h},{.22*w,.37*h},{.61*w,.56*h},{.92*w,.38*h},
           {w,.32*h},{w,h},{0,h}}, "#8273bb", "#f0afad");
    ridge({{0,.5*h},{.16*w,.6*h},{.32*w,.52*h},{.59*w,.67*h},{.82*w,.57*h},
           {w,.46*h},{w,h},{0,h}}, "#52539a", "#baa3d7");
    ridge({{0,.54*h},{.32*w,.71*h},{.68*w,.82*h},{w,.68*h},{w,h},{0,h}},
          "#343d78", "#737bb3");
    ridge({{0,.87*h},{.22*w,.8*h},{.4*w,.84*h},{.76*w,.74*h},{w,.62*h},{w,h},{0,h}},
          "#162954", "#4d5990");
    ridge({{0,.72*h},{.18*w,.84*h},{.52*w,.93*h},{.72*w,.91*h},{w,.79*h},{w,h},{0,h}},
          "#121d3d", "#23355d");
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
    QImage backdrop(size(), QImage::Format_ARGB32_Premultiplied);
    backdrop.fill(palette().alternateBase().color());
    {
        QPainter b(&backdrop); b.setRenderHint(QPainter::Antialiasing);
        paintLandscape(b, rect(), palette().window().color().lightness() < 128);
    }
    p.setClipPath(previewCornerPath(rect(), 14, 0));
    p.drawImage(0, 0, backdrop);
    const double cardWidth = (width()-84)/2.0;
    const QRectF card(28+(1-motion)*40, 18, cardWidth, height()-36);
    const QRectF popup(width()/2.0+14, 23, cardWidth, height()-46);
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
    p.drawText(card.adjusted(18,14,-18,-12),Qt::AlignLeft|Qt::AlignTop,title);
    p.setFont(font());
    p.setPen(mix(palette().text().color(),palette().base().color(),0.35));
    p.drawText(card.adjusted(18,42,-18,-12),Qt::AlignLeft|Qt::AlignTop,
               i18n("%1 · %2 px",focus > 0.5 ? i18n("Unfocused") : i18n("Focused"),qRound(radius/zoom)));
    QColor bar(accent); bar.setAlpha(100); p.setPen(Qt::NoPen); p.setBrush(bar);
    p.drawRoundedRect(card.adjusted(18,card.height()-31,-18,-24),3,3);
    p.restore();

    const int popupRadius = popups.value(u"radius"_s)==u"square"_s ? 0 : (QStringList{u"small"_s,u"medium"_s,u"large"_s}.indexOf(popups.value(u"radius"_s).toString())+2)*6;
    const auto popupPath = previewCornerPath(popup,popupRadius*zoom,0);
    p.save(); p.setClipPath(popupPath,Qt::IntersectClip);
    if (popups.value(u"blur"_s).toBool() && popups.value(u"glass"_s).toBool()) {
        const auto blurred = backdrop.scaled(qMax(1,width()/16),qMax(1,height()/16),Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                                      .scaled(size(),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
        p.drawImage(0,0,blurred);
    }
    auto fill = palette().base().color();
    fill.setAlphaF(popups.value(u"glass"_s).toBool() ? 1-popups.value(u"transparency"_s).toDouble(16)/100 : 1);
    p.fillPath(popupPath,fill);
    p.setPen(palette().text().color());
    p.setFont(heading);
    p.drawText(popup.adjusted(18,14,-18,-12),Qt::AlignLeft|Qt::AlignTop,i18n("Plasma popup"));
    p.setFont(font());
    p.drawText(popup.adjusted(18,42,-18,-12),Qt::AlignLeft|Qt::AlignTop,i18n("%1 px · %2% transparent",popupRadius,
        popups.value(u"glass"_s).toBool() ? popups.value(u"transparency"_s).toInt(16):0));
    p.setPen(QPen(accent,4,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(popup.bottomLeft()+QPointF(18,-23),popup.bottomRight()+QPointF(-18,-23));
    p.restore();
}
