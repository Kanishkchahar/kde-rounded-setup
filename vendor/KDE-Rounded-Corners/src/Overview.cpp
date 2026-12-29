// SPDX-License-Identifier: GPL-2.0-or-later
#include "WindowManager.h"
#include "Window.h"
#include "Config.h"
#ifdef ROUNDED_PROFILE_PREVIEWS
#include "PreviewProbe.h"
#endif
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <effect/quickeffect.h>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>
#include <QVector4D>
#include <algorithm>
#include <utility>
#include <window.h>
#ifdef ROUNDED_NATIVE_PREVIEW
#include "NativePreview.h"
#endif

namespace ShapeCorners
{
class Overview final : public QObject
{
    Q_OBJECT
public:
    Overview(QObject *owner, const WindowManager *windows)
        : QObject(owner), m_windows(windows)
    {
        m_timer.setSingleShot(true);
        m_settle.setSingleShot(true);
        connect(&m_timer, &QTimer::timeout, this, &Overview::refresh);
        connect(&m_settle, &QTimer::timeout, this, &Overview::settled);
        m_warm.setSingleShot(true);
        connect(&m_warm, &QTimer::timeout, this, &Overview::warmMasks);
        connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged,
                this, &Overview::activate);
        connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, &Overview::schedule);
        connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, &Overview::schedule);
        connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, [this] {
            if (m_scene && Config::size() != Config::inactiveCornerRadius()) schedule();
        });
        connect(KWin::effects, &KWin::EffectsHandler::windowAdded, this, [this] {
            if (!m_scene && !m_warm.isActive() && m_idle.size() < MaxIdleMasks && previewsEnabled())
                m_warm.start(150);
        });
        connect(KWin::effects, &KWin::EffectsHandler::windowDeleted, this, [this] {
            if (!m_scene && !m_warm.isActive() && !m_idle.isEmpty()) m_warm.start(1000);
        });
        connect(m_windows, &WindowManager::renderingSettingsChanged, this, &Overview::activate);
        activate();
    }

    ~Overview() override { clear(false); }

private:
    void prepareComponent(QQmlEngine *engine)
    {
        if (!engine || m_component) return;
        m_component = new QQmlComponent(engine, QUrl(QStringLiteral("qrc:/rounded/Overview.qml")), this);
        if (m_component->isError())
            qWarning() << "Rounded Setup: unavailable Overview mask" << m_component->errors();
    }

    struct Card {
        QQuickItem *mask = nullptr;
        QObject *connections = nullptr;
        QPointer<KWin::EffectWindow> window;
        QSizeF frame;
        QSize source;
        QVector4D uv;
        float corner = 0;
    };

    // Only detached, unbound QML items are kept between activations. Never
    // retain a client texture, its native capture, or a reference to a heap.
    static constexpr int MaxIdleMasks = 64;

    QQuickItem *createMask()
    {
        if (!m_component || !m_component->isReady()) return nullptr;
        auto *object = m_component->create();
        auto *mask = qobject_cast<QQuickItem *>(object);
        if (!mask) delete object;
        return mask;
    }

    void warmMasks()
    {
        if (KWin::effects->activeFullScreenEffect() || !previewsEnabled()) return;
        prepareComponent(KWin::effects->qmlEngine());
        const int target = std::min<std::size_t>(MaxIdleMasks, m_windows->getWindows().size());
        // Grow and trim the pool in small batches outside active animations.
        for (int i = 0; i < 4 && m_idle.size() != target; ++i) {
            if (m_idle.size() > target) {
                delete m_idle.takeLast();
                continue;
            }
            auto *mask = createMask();
            if (!mask) return;
            mask->setParent(this);
            m_idle.append(mask);
        }
        if (m_idle.size() != target) m_warm.start(20);
    }

    static bool previewsEnabled()
    {
        return Config::roundOverviewPreviews() || Config::roundDesktopGrid() || Config::roundPresentWindows();
    }

    void clear(bool reuse = true)
    {
        m_heaps.clear();
        m_rescan = true;
        const auto cards = std::exchange(m_overlays, {});
        for (const auto &card : cards) {
            auto *mask = card.mask;
            if (!reuse || m_idle.size() >= MaxIdleMasks || mask->property("nativeFrame").value<QQuickItem *>()) {
                delete mask;
                continue;
            }
            delete card.connections;
            mask->setProperty("thumbnail", QVariant::fromValue<QQuickItem *>(nullptr));
            mask->setProperty("highlight", QVariant::fromValue<QQuickItem *>(nullptr));
            mask->setParentItem(nullptr);
            mask->setParent(this);
            m_idle.append(mask);
        }
    }

    void activate()
    {
        m_warm.stop();
        m_timer.stop();
        m_settle.stop();
        if (m_scene) disconnect(m_scene, nullptr, this, nullptr);
        m_scene = nullptr;
        clear();
        auto *active = KWin::effects->activeFullScreenEffect();
        if (!previewsEnabled()) {
            qDeleteAll(m_idle);
            m_idle.clear();
            return;
        }
        if (!active) {
            m_warm.start(100);
            return;
        }
        m_present = active == KWin::effects->findEffect(QStringLiteral("windowview"));
        if (m_present && !Config::roundPresentWindows()) return;
        if (!m_present && active != KWin::effects->findEffect(QStringLiteral("overview"))) return;
        m_scene = qobject_cast<KWin::QuickSceneEffect *>(active);
        if (!m_scene) return;
        m_grid = false;
        m_retries = 0;
        // Grid and Overview share an effect. organizedGrid is only a layout preference.
        if (!m_present && (!Config::roundDuringAnimations() ||
                           Config::roundOverviewPreviews() != Config::roundDesktopGrid())) {
            for (auto name : {"gridPartialActivationFactor", "transitionPartialActivationFactor",
                              "overviewPartialActivationFactor"})
                QQmlProperty(m_scene, QString::fromLatin1(name)).connectNotifySignal(this, SLOT(modeChanged()));
        } else if (!Config::roundDuringAnimations()) {
            QQmlProperty(m_scene, QStringLiteral("partialActivationFactor")).connectNotifySignal(this, SLOT(modeChanged()));
        }
        settle();
        schedule();
    }

    void settle()
    {
        // Wait until shrinking cards reach their destination before deciding
        // whether a fractional-scale native capture is necessary.
        m_settle.start(m_scene->property("animationDuration").toInt() + 40);
    }

private Q_SLOTS:
    void schedule()
    {
        m_rescan = true;
        if (m_scene && !m_timer.isActive()) m_timer.start(0);
    }

    void heapChanged()
    {
        if (!m_scene || m_rescan) return;
        auto *heap = qobject_cast<QQuickItem *>(sender());
        if (heap && !m_heaps.contains(heap)) m_heaps.append(heap);
        if (!m_timer.isActive()) m_timer.start(0);
    }

    void settled()
    {
#ifdef ROUNDED_PROFILE_PREVIEWS
        Probe::Discovery measure;
#endif
        if (!m_scene) return;
        if (!Config::roundDuringAnimations() || m_overlays.isEmpty()) {
            schedule();
            return;
        }
#ifdef ROUNDED_NATIVE_PREVIEW
        // Shrinking has finished. The live bindings already tracked geometry.
        // Only fractional outputs can need the native pixel-grid correction.
        for (const auto &card : std::as_const(m_overlays))
            if (card.window) updateNativePreview(card.mask, card.window);
#endif
    }

#ifdef ROUNDED_NATIVE_PREVIEW
    void nativeSizeChanged()
    {
        if (!m_scene || m_settle.isActive()) return;
        auto *overlay = qobject_cast<QQuickItem *>(sender());
        auto *item = overlay ? qobject_cast<QQuickItem *>(overlay->parent()) : nullptr;
        const auto it = m_overlays.constFind(item);
        if (it != m_overlays.cend() && it->mask == overlay && it->window)
            updateNativePreview(overlay, it->window);
    }
#endif

    void thumbnailChanged()
    {
        // Recycled delegates need fresh geometry connections and native frames.
        if (auto *item = qobject_cast<QQuickItem *>(sender())) delete m_overlays.take(item).mask;
        schedule();
    }

    void modeChanged()
    {
        if (!m_scene) return;
        if (!Config::roundDuringAnimations()) {
            clear();
            settle();
        }
        if (!m_present && gridActive() != m_grid) schedule();
    }

private:
    bool gridActive() const
    {
        if (m_scene->property("gridPartialActivationFactor").toReal() > 0 ||
            m_scene->property("transitionPartialActivationFactor").toReal() > 0.5)
            return true;
        if (m_scene->property("overviewPartialActivationFactor").toReal() > 0 ||
            m_scene->property("transitionGestureInProgress").toBool())
            return false;
        return m_grid;
    }

    void refresh()
    {
#ifdef ROUNDED_PROFILE_PREVIEWS
        Probe::Discovery measure;
#endif
        if (!m_scene || m_scene != KWin::effects->activeFullScreenEffect()) return;
        if (!Config::roundDuringAnimations() && m_settle.isActive()) return;
        if (!m_present) m_grid = gridActive();
        if (!(m_present ? Config::roundPresentWindows() :
              m_grid ? Config::roundDesktopGrid() : Config::roundOverviewPreviews())) {
            clear();
            return;
        }
        // Views can arrive asynchronously. Once instantiated, only changes
        // to the heap, window geometry or settings require another visit.
        QList<QPointer<QQuickItem>> thumbnails;
        const auto heaps = std::exchange(m_heaps, {});
        if (std::exchange(m_rescan, false)) {
            bool pending = false;
            for (auto *screen : KWin::effects->screens()) {
                if (auto *view = m_scene->viewForScreen(screen); view && view->rootItem())
                    collect(view->rootItem(), thumbnails);
                else
                    pending = true;
            }
            if (pending && m_retries++ < 8) {
                m_rescan = true;
                m_timer.start(16);
            }
        } else {
            for (const auto &heap : heaps) {
                if (!heap) continue;
                // Overview can visually parent the cell's content outside the
                // ExpoLayout (e.g. to support dragging across desktops).
                for (auto *cell : heap->childItems()) {
                    auto *content = cell->property("contentItem").value<QQuickItem *>();
                    collect(content ? content : cell, thumbnails);
                }
            }
        }
        // Attaching or dropping a mask mutates the thumbnail's sibling list.
        // Finish traversal first, including when a closing client loses its wId.
        for (const auto &item : std::as_const(thumbnails))
            if (item) attach(item);
    }

    void collect(QQuickItem *item, QList<QPointer<QQuickItem>> &thumbnails)
    {
#ifdef ROUNDED_PROFILE_PREVIEWS
        ++Probe::visited;
#endif
        if (item->inherits("KWin::ExpoLayout"))
            connect(item, &QQuickItem::childrenChanged, this, &Overview::heapChanged, Qt::UniqueConnection);
        if (item->inherits("KWin::WindowThumbnailItem")) {
            thumbnails.append(item);
            return;
        }
        const auto children = item->childItems();
        for (auto *child : children)
            collect(child, thumbnails);
    }

    static QQuickItem *selectionRing(QQuickItem *item)
    {
        for (auto *child : item->childItems())
            if (child->metaObject()->indexOfProperty("border") >= 0) return child;
        return nullptr;
    }

    void attach(QQuickItem *item, bool geometryChanged = false)
    {
        // Reject desktop strip copies before window lookups and geometry work.
        auto it = m_overlays.find(item);
        auto *highlight = it == m_overlays.end() ? selectionRing(item) : nullptr;
        if (it == m_overlays.end() && !highlight) return;
        // wIdChanged drops the entry before a delegate can be recycled.
        auto *client = it == m_overlays.end() ? nullptr : it->window.data();
        if (!client) {
            const auto id = item->property("wId").toUuid();
            if (!id.isNull()) client = KWin::effects->findWindow(id);
        }
        auto *window = client ? m_windows->findWindow(client) : nullptr;
        const float corner = window ? window->thumbnailRadius() : 0;
        if (!window || !window->w->window() || !window->isEligible() || corner <= 0) {
            delete m_overlays.take(item).mask;
            return;
        }
        if (it != m_overlays.end() && !geometryChanged) {
            // Existing cards track frame and shadow bounds via window signals.
            if (it->corner != corner) {
                it->corner = corner;
                it->mask->setProperty("corner", corner);
            }
#ifdef ROUNDED_PROFILE_PREVIEWS
            else ++Probe::unchanged;
#endif
            return;
        }
        const QSizeF frame(window->w->width(), window->w->height());
        const auto visible = window->w->window()->visibleGeometry();
        const auto bounds = window->w->frameGeometry();
        if (visible.isEmpty()) {
            delete m_overlays.take(item).mask;
            return;
        }
        const QVector4D uv((bounds.x() - visible.x()) / visible.width(), (bounds.y() - visible.y()) / visible.height(),
                           bounds.width() / visible.width(), bounds.height() / visible.height());
        const QSize source = visible.toAlignedRect().size();
        if (it != m_overlays.end()) {
            auto &card = it.value();
            if (card.frame == frame && card.source == source && card.uv == uv && card.corner == corner) {
#ifdef ROUNDED_PROFILE_PREVIEWS
                ++Probe::unchanged;
#endif
                return;
            }
            if (card.source != source) card.mask->setProperty("sourceSize", source);
            if (card.uv != uv) card.mask->setProperty("frameUV", uv);
            if (card.frame != frame) card.mask->setProperty("frameSize", frame);
            if (card.corner != corner) card.mask->setProperty("corner", corner);
            card.source = source;
            card.uv = uv;
            card.frame = frame;
            card.corner = corner;
#ifdef ROUNDED_NATIVE_PREVIEW
            if (!m_settle.isActive()) updateNativePreview(card.mask, window->w);
#endif
            return;
        }
        if (!item->parentItem()) return;
        prepareComponent(qmlEngine(item));
#ifdef ROUNDED_PROFILE_PREVIEWS
        Probe::Creation creation;
        if (!m_idle.isEmpty()) ++Probe::pooled;
#endif
        auto *overlay = m_idle.isEmpty() ? createMask() : m_idle.takeLast();
        if (!overlay) return;
        overlay->setParent(item);
        overlay->setProperty("frameSize", frame);
        overlay->setProperty("frameUV", uv);
        overlay->setProperty("sourceSize", source);
        overlay->setProperty("corner", corner);
        overlay->setProperty("highlight", QVariant::fromValue(highlight));
        overlay->setProperty("thumbnail", QVariant::fromValue(item));
        overlay->setParentItem(item->parentItem());
        overlay->stackAfter(item);
        auto *connections = new QObject(overlay);
        m_overlays.insert(item, {overlay, connections, window->w, frame, source, uv, corner});
#ifdef ROUNDED_PROFILE_PREVIEWS
        ++Probe::cards;
#endif
        connect(item, SIGNAL(wIdChanged()), this, SLOT(thumbnailChanged()), Qt::UniqueConnection);
        auto updateGeometry = [this, item] {
            if (m_scene) attach(item, true);
        };
        connect(window->w, &KWin::EffectWindow::windowFrameGeometryChanged, connections, updateGeometry);
        connect(window->w, &KWin::EffectWindow::windowExpandedGeometryChanged, connections, updateGeometry);
#ifdef ROUNDED_NATIVE_PREVIEW
        if (!m_settle.isActive()) updateNativePreview(overlay, window->w);
        connect(overlay, SIGNAL(nearNativeChanged()), this, SLOT(nativeSizeChanged()), Qt::UniqueConnection);
#endif
        connect(item, &QObject::destroyed, connections, [this, item] { m_overlays.remove(item); });
    }

    const WindowManager *m_windows;
    QPointer<KWin::QuickSceneEffect> m_scene;
    QTimer m_timer, m_settle;
    bool m_present = false;
    bool m_grid = false;
    int m_retries = 0;
    QQmlComponent *m_component = nullptr;
    QHash<QQuickItem *, Card> m_overlays;
    QList<QPointer<QQuickItem>> m_heaps;
    bool m_rescan = true;
    QTimer m_warm;
    QList<QQuickItem *> m_idle;
};

void watchOverview(QObject *owner, const WindowManager *windows)
{
    new Overview(owner, windows);
}
}

#include "Overview.moc"
