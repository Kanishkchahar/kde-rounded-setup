/*
 *   Copyright © 2015 Robert Metsäranta <therealestrob@gmail.com>
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *   General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; see the file COPYING.  if not, write to
 *   the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 *   Boston, MA 02110-1301, USA.
 */

#include "Effect.h"
#include <KConfig>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <core/output.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glutils.h>
#include <ranges>
#ifdef ROUNDED_PLASMA_BLUR
#include "PlasmaBlur.h"
#include <effect/quickeffect.h>
#include <scene/scene.h>
#include <KConfigGroup>
#include <QQuickRenderTarget>
#include <QQuickWindow>
#include <QScopedValueRollback>
#endif
#ifdef ROUNDED_PROFILE_PREVIEWS
#include "PreviewProbe.h"
#endif
#include "Animation.h"
#include "BreezeConfig.h"
#include "Config.h"
#include "Window.h"
#include "WindowManager.h"

#if KWIN_PLUGIN_VERSION_NUM < QT_VERSION_CHECK(6, 6, 80)
#include "Utils.h"
#endif

#ifdef ROUNDED_OVERVIEW
namespace ShapeCorners { void watchOverview(QObject *, const WindowManager *); }
#endif

namespace
{
// Plasma owns its theme independently of KWin. Reconcile the saved Desktop
// Effects preference outside the compositor, without a resident watcher.
void syncDesktopStyle(bool loading)
{
    if (QCoreApplication::closingDown())
        return;
    const QDir state(qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + QStringLiteral("/.local/state"))
                     + QStringLiteral("/kde-rounded-setup"));
    if (!state.exists(loading ? QStringLiteral("paused.json") : QStringLiteral("settings.json")))
        return;
    const auto helper = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
        QStringLiteral("kde-rounded-setup/runtime/scripts/master.py"));
    if (!helper.isEmpty() && !QProcess::startDetached(QStringLiteral("python3"), {helper, QStringLiteral("sync")}))
        qWarning() << "Rounded Setup could not refresh the Plasma style.";
}
}

void ShapeCorners::Effect::setBreezeDecorationSuppressed(bool suppress)
{
    KConfig config(QStringLiteral("breezerc"), KConfig::SimpleConfig);
    if (!updateBreezeConfig(config, suppress)) {
        return;
    }
    KSharedConfig::openConfig(QStringLiteral("breezerc"), KConfig::NoGlobals)->reparseConfiguration();

    // Rate-limit reload messages to avoid X11 reconfigure loops. Always save the
    // original preferences on unload, even when the effect was just enabled.
    const auto now = std::chrono::steady_clock::now();
    if (lastConfigReloadTime && now - *lastConfigReloadTime < std::chrono::seconds(10)) {
        return;
    }
    QDBusConnection::sessionBus().send(QDBusMessage::createSignal(
            QStringLiteral("/KWin"), QStringLiteral("org.kde.KWin"), QStringLiteral("reloadConfig")));
    lastConfigReloadTime = now;
}

ShapeCorners::Effect::Effect()
{
    // Read configuration and initialize the effect.
    reconfigure(ReconfigureAll);

    // If the shader is valid, create the window manager and connect the windowAdded signal.
    if (m_shaderManager.IsValid()) {
        // Disable Breeze window outline when this effect loads:
        setBreezeDecorationSuppressed(true);
        // Create the window manager with the inactive configuration.
        m_windowManager = std::make_unique<WindowManager>();
        // Connect the windowAdded signal to handle new windows.
        connect(KWin::effects, &KWin::EffectsHandler::windowAdded, this, &Effect::windowAdded);
        // Focus transitions start even when both clients are idle.
        connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, [this](KWin::EffectWindow *kwindow) {
            auto *const window = m_windowManager->findWindow(kwindow);
            m_animation->setActiveWindowChanged(window);
        });
        m_animation->setActiveWindowChanged(m_windowManager->findWindow(KWin::effects->activeWindow()));
#ifdef ROUNDED_OVERVIEW
#ifdef ROUNDED_PROFILE_PREVIEWS
        new Probe::Session(this);
#endif
        watchOverview(this, m_windowManager.get());
#endif
        syncDesktopStyle(true);
    }
}

ShapeCorners::Effect::~Effect()
{
    // If the shader manager is valid, then the effect has been active, so some cleanup is needed.
    if (m_shaderManager.IsValid()) {
        // Restore Breeze outline setting when effect is unloaded:
        setBreezeDecorationSuppressed(false);
        syncDesktopStyle(false);
    }
};

void ShapeCorners::Effect::reconfigure(const ReconfigureFlags flags)
{
    Q_UNUSED(flags)

    // Reload configuration settings.
    Config::self()->config()->reparseConfiguration();
    Config::self()->read();
#ifdef ROUNDED_PLASMA_BLUR
    auto *config = Config::self()->config();
    if (m_shaderManager.IsValid() && config->group(QStringLiteral("Round-Corners")).readEntry("PlasmaOnlyBlur", false)
        && !config->group(QStringLiteral("Plugins")).readEntry("blurEnabled", true)) {
        if (!m_plasmaBlur) m_plasmaBlur = std::make_unique<PlasmaBlur>();
    } else {
        m_plasmaBlur.reset();
    }
#endif

    if (!m_animation) {
        m_animation = std::make_unique<Animation>();
    }
    if (m_windowManager) {
        // A square tiled window can fail hasEffect() before the next animation
        // update. Refresh its radius first, even when the client is idle.
        for (const auto &window : m_windowManager->getWindows() | std::views::values) {
            // A removed tile override must not survive the last tile scan.
            window->isTiled = false;
            window->configChanged();
            window->transition = {};
            m_animation->update(*window);
            window->w->addRepaintFull();
        }
        m_windowManager->checkTiled();
        Q_EMIT m_windowManager->renderingSettingsChanged();
    }
}

#if KWIN_EFFECT_API_VERSION >= 237
#if KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
void ShapeCorners::Effect::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *kwindow,
                                          KWin::WindowPrePaintData &data)
#else
void ShapeCorners::Effect::prePaintWindow(KWin::RenderView *view, KWin::EffectWindow *kwindow,
                                          KWin::WindowPrePaintData &data, std::chrono::milliseconds time)
#endif // KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
#else
void ShapeCorners::Effect::prePaintWindow(KWin::EffectWindow *kwindow, KWin::WindowPrePaintData &data,
                                          std::chrono::milliseconds time)
#endif // KWIN_EFFECT_API_VERSION >= 237
{
    // Find the managed window structure.
#ifdef ROUNDED_PLASMA_BLUR
    if (m_pickerCoversOutput) {
        OffscreenEffect::prePaintWindow(view, kwindow, data);
        return;
    }
#endif
    auto *window = m_windowManager->findWindow(kwindow);

    // Update even if the previous radius and outlines were zero.
    if (window && Config::roundNormalWindows()) {
        m_animation->update(*window);
        if (window->transition.isRunning() && window->isEligible())
            m_transitionRepaints.append(window);
    }

    // If the shader is not valid or the window is not managed or doesn't need the effect, fall back to default.
    if (!m_shaderManager.IsValid() || window == nullptr || !window->hasEffect(true)) {
#ifdef ROUNDED_BLUR_RADIUS
        if (window) window->syncBlurRadius(false);
#endif
#if KWIN_EFFECT_API_VERSION >= 237
#if KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
        OffscreenEffect::prePaintWindow(view, kwindow, data);
#else
        OffscreenEffect::prePaintWindow(view, kwindow, data, time);
#endif // KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
#else
        OffscreenEffect::prePaintWindow(kwindow, data, time);
#endif // KWIN_EFFECT_API_VERSION >= 237
        return;
    }

#ifdef ROUNDED_BLUR_RADIUS
    window->syncBlurRadius(!m_plasmaBlur && window->hasRoundCorners());
#endif

    // If the window should have rounded corners, adjust the paint and opaque regions.
    if (window->hasRoundCorners()) {

#if KWIN_PLUGIN_VERSION_NUM < QT_VERSION_CHECK(6, 6, 80)
        // Calculate geometry and corner size.
        const auto geo  = (kwindow->frameGeometry() * kwindow->screen()->scale()).toRect();
        const auto size = (int) (window->radius() * kwindow->screen()->scale());

        // Create a region for each rounded corner.
#if KWIN_EFFECT_API_VERSION >= 237
        KWin::Region reg{};
#else
        QRegion reg{};
#endif // KWIN_EFFECT_API_VERSION >= 237
        reg += QRect(geo.x(), geo.y(), size, size);
        reg += QRect(geo.x() + geo.width() - size, geo.y(), size, size);
        reg += QRect(geo.x(), geo.y() + geo.height() - size, size, size);
        reg += QRect(geo.x() + geo.width() - size, geo.y() + geo.height() - size, size, size);

// Remove the rounded corners from the opaque region and add them to the paint region.
#if KWIN_EFFECT_API_VERSION >= 237
        data.deviceOpaque -= reg;
        data.devicePaint += reg;
#else
        data.opaque -= reg;
        data.paint += reg;
#endif // KWIN_EFFECT_API_VERSION >= 237
#endif // KWIN_PLUGIN_VERSION_NUM < QT_VERSION_CHECK(6, 6, 80)

        // Reporting the window as translucent empties its opaque region, so KWin repaints
        // everything behind it. Optional because that costs GPU time, see issue #207.
        if (Config::markWindowsTranslucent()) {
            data.setTranslucent();
        }
    }

    // Call the base implementation.
#if KWIN_EFFECT_API_VERSION >= 237
#if KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
    OffscreenEffect::prePaintWindow(view, kwindow, data);
#else
    OffscreenEffect::prePaintWindow(view, kwindow, data, time);
#endif // KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 6, 80)
#else
    OffscreenEffect::prePaintWindow(kwindow, data, time);
#endif // KWIN_EFFECT_API_VERSION >= 237
}

#ifdef ROUNDED_PLASMA_BLUR
static KWin::QuickSceneView *opaquePicker(KWin::LogicalOutput *screen)
{
    auto *picker = qobject_cast<KWin::QuickSceneEffect *>(KWin::effects->activeFullScreenEffect());
    if (!screen || !picker || (picker != KWin::effects->findEffect(QStringLiteral("overview")) &&
                               picker != KWin::effects->findEffect(QStringLiteral("windowview"))))
        return nullptr;
    auto *view = picker->viewForScreen(screen);
    if (!view || !view->isVisible() || view->hasAlphaChannel() ||
        view->opacity() != 1 || view->geometry() != screen->geometry())
        return nullptr;
    return view;
}

void ShapeCorners::Effect::prePaintScreen(KWin::ScreenPrePaintData &data)
{
    m_pickerCoversOutput = opaquePicker(data.screen) != nullptr;
    // Offscreen views (including captures) may share the output geometry.
    m_pickerOutput = m_pickerCoversOutput && Config::skipCoveredWindows() && data.frame &&
                     data.view && data.view->backendOutput() && data.view->layer() ? data.screen : nullptr;
    if (m_plasmaBlur) m_plasmaBlur->beginFrame(data.view);
    KWin::effects->prePaintScreen(data);
}

bool ShapeCorners::Effect::paintScreen(const KWin::RenderTarget &target, const KWin::RenderViewport &viewport,
                                       int mask, const KWin::Region &region, KWin::LogicalOutput *screen)
{
    // QuickSceneEffect updates its buffer during pre-paint. Recheck coverage
    // now, including scene graph readiness and the current target scale.
    bool covered = false;
    if (screen && screen == m_pickerOutput && (mask & PAINT_SCREEN_TRANSFORMED) &&
        viewport.renderRect() == KWin::RectF(screen->geometry()) && !KWin::effects->isScreenLocked()) {
        if (auto *view = opaquePicker(screen); view && view->rootItem() && view->window()) {
            const auto buffer = view->window()->renderTarget();
            covered = view->window()->isSceneGraphInitialized() && !buffer.isNull() &&
                      view->size() * buffer.devicePixelRatio() == viewport.deviceSize();
        }
    }
    // Restrict the empty clip to this pass, even when another effect renders
    // a window into a separate target while painting the same output.
    QScopedValueRollback targetGuard(m_coveredTarget, covered ? &target : nullptr);
    QScopedValueRollback viewportGuard(m_coveredViewport, covered ? &viewport : nullptr);
    return KWin::effects->paintScreen(target, viewport, mask, region, screen);
}
#endif

void ShapeCorners::Effect::postPaintScreen()
{
#ifdef ROUNDED_PLASMA_BLUR
    m_pickerOutput = nullptr;
    m_pickerCoversOutput = false;
#endif
    KWin::effects->postPaintScreen();
    // Queue damage once after painting, only for ongoing focus transitions.
    for (const auto &window : std::as_const(m_transitionRepaints)) {
        if (window && window->transition.isRunning()) window->w->addRepaintFull();
    }
    m_transitionRepaints.clear();
}

bool ShapeCorners::Effect::supported()
{
#if KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 8, 80)
    // KWin 6.8.80 offers no compositing check, so the effect always loads.
    return true;
#else
    // The effect is supported if OpenGL compositing is enabled.
    return KWin::effects->isOpenGLCompositing();
#endif
}

#if KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 7, 80)
bool ShapeCorners::Effect::drawWindow(
#else
void ShapeCorners::Effect::drawWindow(
#endif // KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 7, 80)
#if KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 8, 80)
        KWin::RenderDevice *device,
#endif
        const KWin::RenderTarget &renderTarget, const KWin::RenderViewport &viewport, KWin::EffectWindow *kwindow,
        int mask,
#if KWIN_EFFECT_API_VERSION >= 237
        const KWin::Region &region,
#else
        const QRegion &region,
#endif
        KWin::WindowPaintData &data)
{
    // Find the managed window structure.
#ifdef ROUNDED_PLASMA_BLUR
    // KWin already has the thumbnail texture, and this opaque view covers
    // the desktop. Keep existing redirects warm without drawing them.
    if (m_pickerCoversOutput) {
        if (m_coveredTarget == &renderTarget && m_coveredViewport == &viewport &&
            (mask & PAINT_SCREEN_TRANSFORMED) && kwindow->isNormalWindow()) {
            // Preserve downstream effect callbacks. KWin's OpenGL renderer
            // returns before collecting geometry for an empty device region.
#ifdef ROUNDED_PROFILE_PREVIEWS
            ++Probe::clippedDraws;
#endif
            return KWin::effects->drawWindow(renderTarget, viewport, kwindow, mask, KWin::Region{}, data);
        }
        return KWin::effects->drawWindow(renderTarget, viewport, kwindow, mask, region, data);
    }
    // Plasma panels aren't managed app windows. Paint their backdrop first.
    if (m_plasmaBlur) m_plasmaBlur->paint(renderTarget, viewport, kwindow, mask, region, data);
#endif
    const auto *window = m_windowManager->findWindow(kwindow);

    const bool skipTransform = !Config::roundDuringAnimations() &&
        ((mask & PAINT_WINDOW_TRANSFORMED) || data.scale() != QVector3D(1, 1, 1) || !data.translation().isNull());
    // If the shader is not valid or the window is not managed or doesn't need the effect, unredirect and use default
    // drawing.
    if (skipTransform || !m_shaderManager.IsValid() || window == nullptr || !window->hasEffect(true)) {
        unredirect(kwindow);
#if KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 8, 80)
        return OffscreenEffect::drawWindow(device, renderTarget, viewport, kwindow, mask, region, data);
#elif KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 7, 80)
        return OffscreenEffect::drawWindow(renderTarget, viewport, kwindow, mask, region, data);
#else
        OffscreenEffect::drawWindow(renderTarget, viewport, kwindow, mask, region, data);
        return;
#endif
    }

    // Get the scale factor.
    // KWin renders the offscreen texture at the scale of the screen the window belongs to,
    // which is not the scale of the output being painted.
    const auto scale = kwindow->screen()->scale();

#ifdef ROUNDED_PROFILE_PREVIEWS
    ++Probe::redirects;
#endif
    // Redirect the window for offscreen rendering.
    redirect(kwindow);
    // Set the custom shader for the window.
    setShader(kwindow, m_shaderManager.GetShader().get());
#if KWIN_EFFECT_API_VERSION < 237 || KWIN_PLUGIN_VERSION_NUM < QT_VERSION_CHECK(6, 8, 80)
    // GL uniforms target the currently bound program. Newer KWin binds the shader itself.
    const KWin::ShaderBinder binder(m_shaderManager.GetShader().get());
#endif
    m_shaderManager.setUniforms(*window, scale);
    // Activate the first texture unit which is the window content.
    glActiveTexture(GL_TEXTURE0);

    // Call the base implementation to actually draw the window.
#if KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 8, 80)
    return OffscreenEffect::drawWindow(device, renderTarget, viewport, kwindow, mask, region, data);
#elif KWIN_EFFECT_API_VERSION >= 237 && KWIN_PLUGIN_VERSION_NUM >= QT_VERSION_CHECK(6, 7, 80)
    return OffscreenEffect::drawWindow(renderTarget, viewport, kwindow, mask, region, data);
#else
    OffscreenEffect::drawWindow(renderTarget, viewport, kwindow, mask, region, data);
#endif
}

void ShapeCorners::Effect::windowAdded(KWin::EffectWindow *kwindow)
{
    // Add the new window to the manager.
    if (m_windowManager->addWindow(kwindow)) {
        // Windows that KWin activates before adding them start their focus transition here.
        auto *const window = m_windowManager->findWindow(kwindow);
        if (window->isActive()) {
            m_animation->setActiveWindowChanged(window);
        }
    }
}
