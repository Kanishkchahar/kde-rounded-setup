
#include "Window.h"
#include <effect/effecthandler.h>
#include <QGuiApplication>
#include <window.h>
#include "Config.h"
#include "WindowConfig.h"
#ifdef ROUNDED_BLUR_RADIUS
#include <wayland/surface.h>
#endif

ShapeCorners::Window::Window(KWin::EffectWindow *kwindow) :
    w(kwindow), currentConfig(WindowConfig::inactiveWindowConfig(outlinePalette()))
{
    connect(Config::self(), &Config::configChanged, this, &Window::configChanged);
    const auto invalidateGeometry = [this] { shaderGeometry.scale = 0; };
    connect(w, &KWin::EffectWindow::windowFrameGeometryChanged, this, invalidateGeometry);
    connect(w, &KWin::EffectWindow::windowExpandedGeometryChanged, this, invalidateGeometry);
    if (auto *native = w->window()) {
        connect(native, &KWin::Window::paletteChanged, this, [this] {
            appearanceDirty = true;
            w->addRepaintFull();
        });
    }
    configChanged();
}

QPalette ShapeCorners::Window::outlinePalette() const
{
    // KWin resolves the app's decoration scheme and falls back to kdeglobals.
    auto *native = w->window();
    return native && !native->isDeleted() ? native->palette() : QGuiApplication::palette();
}

ShapeCorners::Window::~Window()
{
#ifdef ROUNDED_BLUR_RADIUS
    releaseBlurRadius();
#endif
}

#ifdef ROUNDED_BLUR_RADIUS
void ShapeCorners::Window::releaseBlurRadius()
{
    if (m_blurWindow && !m_blurWindow->isDeleted() &&
        m_blurWindow->borderRadius() == KWin::BorderRadius(m_blurRadius)) {
        m_blurWindow->setBorderRadius({});
    }
    m_blurWindow.clear();
    m_blurRadius = 0;
}

void ShapeCorners::Window::syncBlurRadius(bool rounded)
{
    // KWin draws background blur before the window shader. Its mask reads
    // the native frame radius, which is normally zero on a frameless client.
    if (!rounded || Config::useSquircleShape() || !w->isWaylandClient() || w->hasDecoration() ||
        !(w->isNormalWindow() || w->isDialog()) || !w->surface() || w->surface()->blurRegion().isEmpty()) {
        if (m_blurWindow) releaseBlurRadius();
        return;
    }
    auto *native = w->window();
    if (!native || native->isDeleted()) return;
    const auto current = native->borderRadius();
    // Leave existing radii and any subsequent changes by other owners alone.
    if (!current.isNull() && (native != m_blurWindow || current != KWin::BorderRadius(m_blurRadius))) {
        m_blurWindow.clear();
        return;
    }
    const auto bounds = w->frameGeometry();
    const qreal target = std::min<qreal>(radius(), 0.5 * std::min(bounds.width(), bounds.height()));
    if (current == KWin::BorderRadius(target)) return;
    m_blurWindow = native;
    m_blurRadius = target;
    native->setBorderRadius(KWin::BorderRadius(target));
}
#endif

bool ShapeCorners::Window::isActive() const { return KWin::effects->activeWindow() == w; }

bool ShapeCorners::Window::isEligible() const
{
    if (!w->expandedGeometry().isValid()) {
        return false;
    }
    const bool popup = Config::includePopups() &&
                       (w->isPopupMenu() || w->isDropdownMenu() || w->isMenu() || w->isTooltip() || w->isNotification());
    if (!popup && !(w->isNormalWindow() && Config::includeNormalWindows()) && !(w->isDialog() && Config::includeDialogs()) &&
        !isIncluded) {
        return false;
    }
    return !isExcluded;
}

bool ShapeCorners::Window::hasEffect(const bool isPainting) const
{
    if (!Config::roundNormalWindows() || !isEligible() || (!hasRoundCorners() && !hasOutline())) {
        return false;
    }
    // Paint passes keep windows KWin still draws while they animate out, such as a window being minimized.
    if (!isPainting && !w->isVisible()) {
        return false;
    }
    // Outside paint passes, windows hidden by Show Desktop have no effect.
    if (!isPainting && w->isHiddenByShowDesktop()) {
        return false;
    }
    return true;
}

// A thumbnail is a floating card even when its window fills the screen.
// Keep per-app exceptions, independent of the real window's edge policy.
float ShapeCorners::Window::thumbnailRadius() const
{
    // A picker can cover the desktop before its last focus transition completes.
    if (rule.radius >= 0) return rule.radius;
    return isActive() ? Config::size() : Config::inactiveCornerRadius();
}

float ShapeCorners::Window::radius() const
{
    if (rule.radius == 0) return 0;
    if (!w->isFullScreen()) {
        if (isMaximized && Config::maximizedRadius() >= 0) return Config::maximizedRadius();
        if (!isMaximized && isTiled && Config::tiledRadius() >= 0) return Config::tiledRadius();
    }
    return rule.radius >= 0 ? rule.radius : currentConfig.cornerRadius;
}

bool ShapeCorners::Window::hasRoundCorners() const
{
    if (radius() <= 0) {
        return false;
    }
    if (w->isFullScreen()) {
        return !Config::disableRoundFullScreen();
    }
    if (isMaximized) {
        return !Config::disableRoundMaximize();
    }
    if (isTiled) {
        return !Config::disableRoundTile();
    }
    return true;
}

bool ShapeCorners::Window::hasOutline() const
{
    const auto visible = [](const OutlineConfig &line) { return line.size > 0 && line.color1.a > 0; };
    if (!visible(currentConfig.outline) && !visible(currentConfig.secondOutline) &&
        !visible(currentConfig.outerOutline)) return false;
    if (w->isFullScreen()) {
        return !Config::disableOutlineFullScreen();
    }
    if (isMaximized) {
        return !Config::disableOutlineMaximize();
    }
    if (isTiled) {
        return !Config::disableOutlineTile();
    }
    return true;
}

#ifdef QT_DEBUG
QDebug KWin::operator<<(const QDebug &debug, const EffectWindow &kwindow)
{
    return (debug << kwindow.windowType() << kwindow.windowClass() << kwindow.caption());
}
#endif

void ShapeCorners::Window::configChanged()
{
    appearanceDirty = true;
    rule = AppRule::forClass(Config::appRules(), w->windowClass());
    isExcluded = false;
    isIncluded = false;
    for (const auto &exclusion: Config::exclusions()) {
        if (w->windowClass().contains(exclusion, Qt::CaseInsensitive) ||
            captionAfterDash().contains(exclusion, Qt::CaseInsensitive)) {
            isExcluded = true;
#ifdef DEBUG_INCLUSIONS
            qDebug() << "ShapeCorners: Excluded window:" << *this;
#endif
            return;
        }
    }
    for (const auto &inclusion: Config::inclusions()) {
        if (w->windowClass().contains(inclusion, Qt::CaseInsensitive) ||
            captionAfterDash().contains(inclusion, Qt::CaseInsensitive)) {
            isIncluded = true;
#ifdef DEBUG_INCLUSIONS
            qDebug() << "ShapeCorners: Included window:" << *this;
#endif
            return;
        }
    }
}

QJsonObject ShapeCorners::Window::toJson() const
{
    QJsonObject json;
    json.insert(QStringLiteral("class"), w->windowClass());
    json.insert(QStringLiteral("caption"), w->caption());
    return json;
}

QString ShapeCorners::Window::captionAfterDash() const
{
    const auto sep   = QStringLiteral(" — ");
    const auto index = w->caption().indexOf(sep);
    if (index == -1) {
        return w->caption();
    }
    return w->caption().mid(index + sep.size());
}
