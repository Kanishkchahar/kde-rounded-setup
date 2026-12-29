// SPDX-License-Identifier: GPL-2.0-or-later
// Uses KWin 6.8's background effect, damage and render view interfaces.
// See KDE/kwin src/plugins/blur/blur.cpp (Fredrik Höglund, Philipp Knechtges,
// Alex Nemeth) for the compositor's coordinate and repaint conventions.
#include "PlasmaBlur.h"
#include "BlurPasses.h"
#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/glutils.h>
#include <scene/backgroundeffectitem.h>
#include <scene/windowitem.h>
#include <wayland/backgroundeffect_v1.h>
#include <wayland/surface.h>
#include <wayland_server.h>
#include <array>

using namespace KWin;
using namespace Qt::StringLiterals;

namespace ShapeCorners
{
namespace
{
bool plasmaSurface(EffectWindow *w)
{
    if (!w->surface() || w->isDesktop() || w->isDeleted()) return false;
    const auto ids = w->windowClass().split(QChar::Space);
    if (ids.contains(u"krunner"_s) || ids.contains(u"org.kde.krunner"_s)) return true;
    if (!ids.contains(u"plasmashell"_s) && !ids.contains(u"org.kde.plasmashell"_s)) return false;
    return w->isDock() || w->isAppletPopup() || w->isPopupWindow() || w->isPopupMenu() ||
           w->isTooltip() || w->isNotification() || w->isCriticalNotification() || w->isOnScreenDisplay();
}

// Four bilinear samples per pass. Do the wide filtering at reduced resolution.
constexpr auto filter = R"(#version 140
uniform sampler2D sampler;
uniform vec2 stepSize;
uniform float weight;
in vec2 texcoord0;
out vec4 fragColor;
void main() {
    vec2 d = vec2(stepSize.x, -stepSize.y);
    vec3 rgb = texture(sampler, texcoord0 + stepSize).rgb
             + texture(sampler, texcoord0 - stepSize).rgb
             + texture(sampler, texcoord0 + d).rgb
             + texture(sampler, texcoord0 - d).rgb;
    fragColor = vec4(rgb * (0.25 * weight), weight);
}
)";

struct Level
{
    std::unique_ptr<GLTexture> texture;
    std::unique_ptr<GLFramebuffer> buffer;
};

struct Pyramid
{
    std::array<Level, 4> levels;
    bool prepare(QSize size, GLenum format)
    {
        const auto &first = levels.front().texture;
        if (first && first->size() == size && first->internalFormat() == format) return true;
        std::array<Level, 4> next;
        for (auto &level : next) {
            level.texture = GLTexture::allocate(format, size);
            if (!level.texture) return false;
            level.texture->setFilter(GL_LINEAR);
            level.texture->setWrapMode(GL_CLAMP_TO_EDGE);
            level.buffer = std::make_unique<GLFramebuffer>(level.texture.get());
            if (!level.buffer->valid()) return false;
            size = (size / 2).expandedTo(QSize(1, 1));
        }
        // The first frame may be partially occluded. Never sample uninitialized pixels.
        GLFramebuffer::pushFramebuffer(next.front().buffer.get());
        constexpr GLfloat clear[] = {0, 0, 0, 0};
        glClearBufferfv(GL_COLOR, 0, clear);
        GLFramebuffer::popFramebuffer();
        levels.swap(next);
        return true;
    }
};
}

struct PlasmaBlur::Backdrop
{
    std::unique_ptr<BackgroundEffectItem> item;
    RegionF shape;
    std::unordered_map<RenderView *, Pyramid> caches;
    QMetaObject::Connection changed;
};

PlasmaBlur::PlasmaBlur()
{
    connect(effects, &EffectsHandler::windowAdded, this, &PlasmaBlur::watch);
    connect(effects, &EffectsHandler::windowDeleted, this, &PlasmaBlur::forget);
    connect(effects, &EffectsHandler::viewRemoved, this, [this](RenderView *view) {
        effects->makeOpenGLContextCurrent();
        for (auto &[window, backdrop] : m_backdrops) backdrop->caches.erase(view);
    });
    const auto windows = effects->stackingOrder();
    for (auto *w : windows) watch(w);
    effects->addRepaintFull();
}

PlasmaBlur::~PlasmaBlur()
{
    effects->makeOpenGLContextCurrent();
    if (m_active && !effects->isEffectLoaded(u"blur"_s))
        waylandServer()->backgroundEffectManager()->removeBlurCapability();
    for (auto &[window, backdrop] : m_backdrops) disconnect(backdrop->changed);
    effects->addRepaintFull();
}

void PlasmaBlur::beginFrame(RenderView *view)
{
    m_view = view;
    // Loading KDE Blur manually must never stack two filters. Its Wayland
    // capability is shared, so only remove it when we are the last owner.
    const bool active = !effects->isEffectLoaded(u"blur"_s);
    if (active && !m_active) waylandServer()->backgroundEffectManager()->addBlurCapability();
    m_active = active;
}

void PlasmaBlur::watch(EffectWindow *w)
{
    if (!plasmaSurface(w) || m_backdrops.contains(w)) return;
    auto backdrop = std::make_unique<Backdrop>();
    backdrop->changed = connect(w->surface(), &SurfaceInterface::blurChanged, this, [this, w] { update(w); });
    m_backdrops.emplace(w, std::move(backdrop));
    connect(w, &EffectWindow::windowFrameGeometryChanged, this, [this, w](EffectWindow *, const RectF &old) {
        if (old.size() != w->frameGeometry().size()) update(w);
    });
    update(w);
}

void PlasmaBlur::forget(EffectWindow *w)
{
    const auto it = m_backdrops.find(w);
    if (it == m_backdrops.end()) return;
    disconnect(it->second->changed);
    effects->makeOpenGLContextCurrent();
    m_backdrops.erase(it);
}

void PlasmaBlur::update(EffectWindow *w)
{
    const auto it = m_backdrops.find(w);
    if (it == m_backdrops.end() || !w->surface()) return;
    auto &backdrop = *it->second;
    const auto content = w->contentsRect();
    backdrop.shape = w->surface()->blurRegion().translated(content.topLeft()) & content;
    if (backdrop.shape.isEmpty()) {
        // Stop expanding scene damage as soon as Plasma drops its request.
        backdrop.item.reset();
        if (!backdrop.caches.empty()) {
            effects->makeOpenGLContextCurrent();
            backdrop.caches.clear();
        }
    } else {
        if (!backdrop.item) {
            backdrop.item = std::make_unique<BackgroundEffectItem>(w->windowItem());
            backdrop.item->setPixelsToExpandRepaintsBelowOpaqueRegions(32);
        }
        backdrop.item->setEffectBoundingRect(backdrop.shape.boundingRect());
    }
    w->addRepaintFull();
}

void PlasmaBlur::paint(const RenderTarget &target, const RenderViewport &viewport, EffectWindow *w,
                       int mask, const Region &damage, const WindowPaintData &data)
{
    if (!m_active || !m_view || m_shaderFailed) return;
    const auto it = m_backdrops.find(w);
    if (it == m_backdrops.end() || it->second->shape.isEmpty()) return;
    if ((effects->activeFullScreenEffect() || (mask & Effect::PAINT_WINDOW_TRANSFORMED)
         || data.xTranslation() || data.yTranslation() || data.xScale() != 1 || data.yScale() != 1)
        && !w->data(WindowForceBlurRole).toBool()) return;

    auto &backdrop = *it->second;
    const auto shape = backdrop.shape.scaled(data.xScale(), data.yScale())
        .translated(w->pos() + QPointF(data.xTranslation(), data.yTranslation()));
    const Rect bounds = shape.boundingRect().rounded();
    if (bounds.isEmpty()) return;
    const auto origin = viewport.mapToDeviceCoordinates(bounds).rounded().topLeft();
    const auto pixels = bounds.scaled(viewport.scale()).rounded();
    const Region clip = shape.translated(-bounds.topLeft()).scaled(viewport.scale()).rounded()
                        & damage.translated(-origin);
    if (clip.isEmpty() || pixels.isEmpty()) return;

    if (!m_shader) {
        m_shader = ShaderManager::instance()->generateCustomShader(ShaderTrait::MapTexture, {}, filter);
        if (!m_shader) {
            m_shaderFailed = true;
            qWarning() << "Rounded Setup could not initialize the Plasma blur shader.";
            return;
        }
        m_stepSize = m_shader->uniformLocation("stepSize");
        m_weight = m_shader->uniformLocation("weight");
    }
    auto &cache = backdrop.caches[m_view];
    if (!cache.prepare(bounds.size(), target.texture() ? target.texture()->internalFormat() : GL_RGBA8)) return;
    // Pixels outside the current damage may already contain the panel. Keep
    // the previous unobscured background there, separately for each output.
    const Region dirty = viewport.mapFromDeviceCoordinatesContained(damage) & bounds;
    for (const auto &rect : dirty.rects()) {
        if (!cache.levels[0].buffer->blitFromRenderTarget(target, viewport, rect,
                                                         rect.translated(-bounds.topLeft()))) return;
    }

    // Crop intermediate draws to the pixels needed by this output. Keep the
    // exact visible bands of Plasma's rounded mask for the final composite.
    const auto box = clip.boundingRect();
    std::array<QSize, 4> sizes;
    for (size_t i = 0; i < sizes.size(); ++i) sizes[i] = cache.levels[i].texture->size();
    const auto draws = blurQuads(QRectF(box.x(), box.y(), box.width(), box.height()), pixels.size(), sizes);
    const bool full = draws.back().size() == QSizeF(pixels.size());
    const int firstClip = full ? 6 : 6 * int(draws.size());
    auto *vbo = GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setAttribLayout(std::span(GLVertexBuffer::GLVertex2DLayout), sizeof(GLVertex2D));
    const int count = 6 * clip.rects().size();
    auto vertices = vbo->map<GLVertex2D>(count + firstClip);
    if (!vertices) return;
    auto out = vertices->begin();
    auto quad = [&](const auto &r) {
        auto point = [&](float x, float y) {
            *out++ = GLVertex2D{{x, y}, {x / pixels.width(), 1.f - y / pixels.height()}};
        };
        point(r.left(), r.top()); point(r.right(), r.bottom()); point(r.left(), r.bottom());
        point(r.left(), r.top()); point(r.right(), r.top()); point(r.right(), r.bottom());
    };
    if (full) quad(draws.back());
    else for (const auto &rect : draws) quad(rect);
    for (const auto &rect : clip.rects()) quad(rect);
    vbo->unmap();
    vbo->bindArrays();
    glActiveTexture(GL_TEXTURE0);
    const ShaderBinder binder(m_shader.get());
    QMatrix4x4 projection;
    projection.ortho(QRectF(QPointF(), pixels.size()));
    m_shader->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, projection);
    m_shader->setUniform(m_weight, 1.f);
    auto sample = [&](int level, float offset) {
        auto &source = cache.levels[level].texture;
        source->bind();
        m_shader->setUniform(m_stepSize, QVector2D(offset / source->width(), offset / source->height()));
    };
    for (size_t i = 0; i < blurPasses.size(); ++i) {
        const auto pass = blurPasses[i];
        sample(pass.source, pass.offset);
        GLFramebuffer::pushFramebuffer(cache.levels[pass.target].buffer.get());
        vbo->draw(GL_TRIANGLES, full ? 0 : int(i) * 6, 6);
        GLFramebuffer::popFramebuffer();
    }
    sample(blurPasses.back().target, finalBlurOffset);
    projection = viewport.projectionMatrix();
    projection.translate(pixels.x(), pixels.y());
    m_shader->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, projection);
    const float opacity = w->opacity() * data.opacity();
    m_shader->setUniform(m_weight, opacity * opacity);
    if (opacity < 1.f) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }
    vbo->draw(GL_TRIANGLES, firstClip, count);
    if (opacity < 1.f) glDisable(GL_BLEND);
    vbo->unbindArrays();
}
}
