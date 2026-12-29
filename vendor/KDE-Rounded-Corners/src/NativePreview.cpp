// SPDX-License-Identifier: GPL-2.0-or-later
#include "NativePreview.h"
#ifdef ROUNDED_PROFILE_PREVIEWS
#include "PreviewProbe.h"
#endif
#include <compositor.h>
#include <core/pixelgrid.h>
#include <core/renderviewport.h>
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <opengl/eglcontext.h>
#include <opengl/glframebuffer.h>
#include <scene/itemrenderer.h>
#include <scene/windowitem.h>
#include <scene/workspacescene.h>
#include <QOpenGLContext>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <cmath>

namespace ShapeCorners
{
// Only for near-native, fractional-scale cards. Render the frame on the
// output pixel grid, before any logical-size rounding can stretch its pixels.
class NativePreview final : public QQuickItem
{
public:
    NativePreview(QQuickItem *overlay, KWin::EffectWindow *window)
        : QQuickItem(overlay), m_overlay(overlay), m_window(window)
    {
        setFlag(ItemHasContents);
        setVisible(false);
        connect(window, &KWin::EffectWindow::windowDamaged, this, [this] { m_dirty = true; });
        connect(window, &KWin::EffectWindow::windowFrameGeometryChanged, this, [this] { m_dirty = true; });
        connect(KWin::Compositor::self(), &KWin::Compositor::aboutToStop, this, [this] {
            setSize({});
            releaseFrame();
        });
        connect(KWin::effects->scene(), &KWin::WorkspaceScene::preFrameRender,
                this, [this] { prepare(); });
    }

    ~NativePreview() override { releaseFrame(); }

private:
    void releaseFrame()
    {
        if (m_texture && (QOpenGLContext::currentContext() || m_context->makeCurrent())) {
            if (m_ready) glDeleteSync(m_ready);
            m_ready = nullptr;
            m_buffer.reset();
            m_texture.reset();
        }
    }

    void prepare()
    {
        if (!m_dirty || m_ready || !window() || !m_overlay->property("nearNative").toBool()
            || m_overlay->scale() != 1 || KWin::effects->isScreenLocked()) return;
        // A zero size leaves the existing KWin thumbnail in use. Retry on
        // the next damage rather than displaying stale or uninitialized pixels.
        m_dirty = false;
        if (!m_window || m_window->isDeleted() || !capture()) setSize({});
    }

    bool capture()
    {
        const qreal scale = window()->devicePixelRatio();
        const auto frame = KWin::snapToPixels(m_window->frameGeometry(), scale);
        const QSize size = (QSizeF(frame.size()) * scale).toSize();
        if (size.isEmpty() || !m_window->windowItem()) return false;

        auto *device = KWin::Compositor::self()->primaryDevice();
        if (!device) return false;
        auto *renderer = KWin::effects->scene()->renderer(device);
        if (!renderer || !renderer->context()) return false;
        if (!m_context) m_context = renderer->context()->weak_from_this().lock();
        if (!m_context || m_context.get() != renderer->context() || !m_context->makeCurrent()) return false;
        if (!m_texture || m_texture->size() != size) {
#ifdef ROUNDED_PROFILE_PREVIEWS
            ++Probe::nativeAllocations;
#endif
            m_buffer.reset();
            m_texture = KWin::GLTexture::allocate(GL_RGBA8, size);
            if (!m_texture) return false;
            m_newTexture = true;
            m_texture->setContentTransform(KWin::OutputTransform::FlipY);
            m_texture->setFilter(GL_NEAREST);
            m_texture->setWrapMode(GL_CLAMP_TO_EDGE);
        }
        if (!m_buffer) m_buffer = std::make_unique<KWin::GLFramebuffer>(m_texture.get());
        if (!m_buffer->valid()) return false;
        KWin::RenderTarget target(m_buffer.get());
        KWin::RenderViewport viewport(frame, scale, target, {});
        if (!renderer->beginFrame(target, viewport)) return false;
        renderer->renderBackground(target, viewport, target.transformedRect());
        const bool ok = renderer->renderItem(target, viewport, m_window->windowItem(),
            KWin::Scene::PAINT_WINDOW_TRANSFORMED, KWin::Region::infinite(), KWin::WindowPaintData{}, {}, {});
        renderer->endFrame();
        if (!ok) return false;
        // Share the completed frame with Qt Quick without a CPU readback.
#ifdef ROUNDED_PROFILE_PREVIEWS
        ++Probe::nativeCaptures;
#endif
        m_ready = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        if (!m_ready) return false;
        glFlush();
        setSize(QSizeF(frame.size()));
        update();
        return true;
    }

    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override
    {
        if (!m_texture) return oldNode;
        if (m_ready) {
            glWaitSync(m_ready, 0, GL_TIMEOUT_IGNORED);
            glDeleteSync(m_ready);
            m_ready = nullptr;
        }
        auto *node = static_cast<QSGImageNode *>(oldNode);
        if (!node) {
            node = window()->createImageNode();
            node->setOwnsTexture(true);
            node->setFiltering(QSGTexture::Nearest);
        }
        if (!oldNode || m_newTexture) {
            node->setTexture(QNativeInterface::QSGOpenGLTexture::fromNative(m_texture->texture(),
                window(), m_texture->size(), QQuickWindow::TextureHasAlphaChannel));
            m_newTexture = false;
        }
        node->markDirty(QSGNode::DirtyMaterial);
        node->setRect(boundingRect());
        return node;
    }

    QQuickItem *m_overlay;
    QPointer<KWin::EffectWindow> m_window;
    std::shared_ptr<KWin::EglContext> m_context;
    std::unique_ptr<KWin::GLTexture> m_texture;
    std::unique_ptr<KWin::GLFramebuffer> m_buffer;
    GLsync m_ready = nullptr;
    bool m_dirty = true;
    bool m_newTexture = true;
};

void updateNativePreview(QQuickItem *overlay, KWin::EffectWindow *window)
{
    auto *view = overlay->window();
    auto *source = overlay->property("nativeFrame").value<QQuickItem *>();
    const bool needed = view && overlay->isVisible() && overlay->scale() == 1
        && !qFuzzyIsNull(std::remainder(view->devicePixelRatio(), 1.0))
        && overlay->property("nearNative").toBool() && !window->isDeleted()
        && view->rendererInterface()->graphicsApi() == QSGRendererInterface::OpenGL;
    if (needed && !source) {
        source = new NativePreview(overlay, window);
        overlay->setProperty("nativeFrame", QVariant::fromValue(source));
        view->update();
    } else if (!needed && source) {
        overlay->setProperty("nativeFrame", QVariant::fromValue<QQuickItem *>(nullptr));
        delete source;
    }
}
}
