// SPDX-License-Identifier: GPL-2.0-or-later
#include "WindowManager.h"
#include "Window.h"
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <effect/quickeffect.h>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTimer>
#ifdef ROUNDED_NATIVE_PREVIEW
#include "NativePreview.h"
#endif

namespace ShapeCorners
{
class Overview final : public QObject
{
public:
    Overview(QObject *owner, const WindowManager *windows)
        : QObject(owner), m_windows(windows)
    {
        connect(&m_timer, &QTimer::timeout, this, [this] { refresh(); });
        connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged,
                this, [this] { activate(); });
        activate();
    }

    ~Overview() override { clear(); }

private:
    void clear()
    {
        m_timer.stop();
        qDeleteAll(m_overlays);
        m_overlays.clear();
        delete m_component;
        m_component = nullptr;
    }

    void activate()
    {
        clear();
        auto *active = KWin::effects->activeFullScreenEffect();
        if (!active) return;
        for (const auto &name : m_windows->thumbnailEffects()) {
            if (active == KWin::effects->findEffect(name)) {
                // The scene can still be under construction during the signal.
                m_timer.start(0);
                break;
            }
        }
    }

    void refresh()
    {
        auto *scene = qobject_cast<KWin::QuickSceneEffect *>(KWin::effects->activeFullScreenEffect());
        if (!scene) {
            clear();
            return;
        }
        // Only while a window picker is active. Delegates can be added after entry,
        // including when moving windows between virtual desktops.
        if (!m_timer.interval()) m_timer.setInterval(150);
        for (auto *screen : KWin::effects->screens()) {
            if (auto *view = scene->viewForScreen(screen); view && view->rootItem())
                visit(view->rootItem());
        }
    }

    void visit(QQuickItem *item)
    {
        if (item->inherits("KWin::WindowThumbnailItem")) {
            attach(item);
            return;
        }
        const auto children = item->childItems();
        for (auto *child : children)
            visit(child);
    }

    void attach(QQuickItem *item)
    {
        const auto id = item->property("wId").toUuid();
        auto *window = id.isNull() ? nullptr : m_windows->findWindow(KWin::effects->findWindow(id));
        if (!window || !window->isEligible() || window->thumbnailRadius() <= 0) {
            delete m_overlays.take(item);
            return;
        }
        const QSizeF frame(window->w->width(), window->w->height());
        if (auto *overlay = m_overlays.value(item)) {
            overlay->setProperty("frameSize", frame);
            overlay->setProperty("corner", window->thumbnailRadius());
#ifdef ROUNDED_NATIVE_PREVIEW
            // Wait for the first layout pass so large shrinking cards don't
            // allocate a full-size capture during the entrance animation.
            updateNativePreview(overlay, window->w);
#endif
            return;
        }
        auto *engine = qmlEngine(item);
        if (!engine || !item->parentItem()) return;
        if (!m_component) {
            m_component = new QQmlComponent(engine, QUrl(QStringLiteral("qrc:/rounded/Overview.qml")), this);
            if (m_component->isError())
                qWarning() << "Rounded Setup: unavailable Overview mask" << m_component->errors();
        }
        if (!m_component->isReady()) return;

        QQuickItem *highlight = nullptr;
        for (auto *child : item->childItems()) {
            if (child->metaObject()->indexOfProperty("border") >= 0) {
                highlight = child;
                break;
            }
        }
        // Only the interactive window heap has this ring. Desktop strip
        // thumbnails also have a wId but paint a whole desktop at full size.
        if (!highlight) return;
        auto *object = m_component->createWithInitialProperties({
            {QStringLiteral("thumbnail"), QVariant::fromValue(item)},
            {QStringLiteral("highlight"), QVariant::fromValue(highlight)},
            {QStringLiteral("frameSize"), frame},
            {QStringLiteral("corner"), window->thumbnailRadius()}
        });
        auto *overlay = qobject_cast<QQuickItem *>(object);
        if (!overlay) {
            delete object;
            return;
        }
        overlay->setParent(item);
        overlay->setParentItem(item->parentItem());
        overlay->stackAfter(item);
        m_overlays.insert(item, overlay);
        connect(item, &QObject::destroyed, overlay, [this, item] { m_overlays.remove(item); });
    }

    const WindowManager *m_windows;
    QTimer m_timer;
    QQmlComponent *m_component = nullptr;
    QHash<QQuickItem *, QQuickItem *> m_overlays;
};

void watchOverview(QObject *owner, const WindowManager *windows)
{
    new Overview(owner, windows);
}
}
