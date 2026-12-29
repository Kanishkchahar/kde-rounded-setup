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
        connect(&m_settle, &QTimer::timeout, this, &Overview::refresh);
        connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged,
                this, &Overview::activate);
        connect(KWin::effects, &KWin::EffectsHandler::screenAdded, this, &Overview::schedule);
        connect(KWin::effects, &KWin::EffectsHandler::desktopChanged, this, &Overview::schedule);
        connect(KWin::effects, &KWin::EffectsHandler::windowActivated, this, &Overview::schedule);
        connect(m_windows, &WindowManager::renderingSettingsChanged, this, &Overview::activate);
        // Compile the small delegate once, outside the first picker activation.
        QTimer::singleShot(0, this, [this] { prepareComponent(KWin::effects->qmlEngine()); });
        activate();
    }

    ~Overview() override { clear(); }

private:
    void prepareComponent(QQmlEngine *engine)
    {
        if (!engine || m_component) return;
        m_component = new QQmlComponent(engine, QUrl(QStringLiteral("qrc:/rounded/Overview.qml")), this);
        if (m_component->isError())
            qWarning() << "Rounded Setup: unavailable Overview mask" << m_component->errors();
    }

    void clear()
    {
        qDeleteAll(m_overlays);
        m_overlays.clear();
    }

    void activate()
    {
        m_timer.stop();
        m_settle.stop();
        if (m_scene) disconnect(m_scene, nullptr, this, nullptr);
        m_scene = nullptr;
        clear();
        auto *active = KWin::effects->activeFullScreenEffect();
        if (!active) return;
        m_present = active == KWin::effects->findEffect(QStringLiteral("windowview"));
        if (!m_present && active != KWin::effects->findEffect(QStringLiteral("overview"))) return;
        m_scene = qobject_cast<KWin::QuickSceneEffect *>(active);
        if (!m_scene) return;
        m_grid = false;
        m_retries = 0;
        // Grid and Overview share an effect. organizedGrid is only a layout preference.
        if (!m_present) {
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
        if (m_scene && !m_timer.isActive()) m_timer.start(0);
    }

#ifdef ROUNDED_NATIVE_PREVIEW
    void nativeSizeChanged()
    {
        if (!m_scene || m_settle.isActive()) return;
        auto *overlay = qobject_cast<QQuickItem *>(sender());
        auto *item = overlay ? qobject_cast<QQuickItem *>(overlay->parent()) : nullptr;
        if (item && m_overlays.value(item) == overlay) {
            if (auto *window = KWin::effects->findWindow(item->property("wId").toUuid()))
                updateNativePreview(overlay, window);
        }
    }
#endif

    void thumbnailChanged()
    {
        // Recycled delegates need fresh geometry connections and native frames.
        if (auto *item = qobject_cast<QQuickItem *>(sender())) delete m_overlays.take(item);
        schedule();
    }

    void modeChanged()
    {
        if (!m_scene) return;
        if (!Config::roundDuringAnimations()) {
            clear();
            settle();
        }
        if (!m_present && Config::roundOverviewPreviews() != Config::roundDesktopGrid())
            schedule();
    }

private:
    void refresh()
    {
#ifdef ROUNDED_PROFILE_PREVIEWS
        Probe::Discovery measure;
#endif
        if (!m_scene || m_scene != KWin::effects->activeFullScreenEffect()) return;
        if (!Config::roundDuringAnimations() && m_settle.isActive()) return;
        if (!m_present) {
            if (m_scene->property("gridPartialActivationFactor").toReal() > 0 ||
                m_scene->property("transitionPartialActivationFactor").toReal() > 0.5)
                m_grid = true;
            else if (m_scene->property("overviewPartialActivationFactor").toReal() > 0 ||
                     m_scene->property("transitionGestureInProgress").toBool())
                m_grid = false;
        }
        if (!(m_present ? Config::roundPresentWindows() :
              m_grid ? Config::roundDesktopGrid() : Config::roundOverviewPreviews())) {
            clear();
            return;
        }
        // Views can arrive asynchronously. Once instantiated, only changes
        // to the heap, window geometry or settings require another visit.
        QList<QPointer<QQuickItem>> thumbnails;
        for (auto *screen : KWin::effects->screens()) {
            if (auto *view = m_scene->viewForScreen(screen); view && view->rootItem())
                collect(view->rootItem(), thumbnails);
            else if (m_retries++ < 8)
                m_timer.start(16);
        }
        // Attaching or dropping a mask mutates the thumbnail's sibling list.
        // Finish traversal first, including when a closing client loses its wId.
        for (const auto &item : std::as_const(thumbnails))
            if (item) attach(item);
    }

    void collect(QQuickItem *item, QList<QPointer<QQuickItem>> &thumbnails)
    {
        if (item->inherits("KWin::ExpoLayout"))
            connect(item, &QQuickItem::childrenChanged, this, &Overview::schedule, Qt::UniqueConnection);
        if (item->inherits("KWin::WindowThumbnailItem")) {
            thumbnails.append(item);
            return;
        }
        const auto children = item->childItems();
        for (auto *child : children)
            collect(child, thumbnails);
    }

    void attach(QQuickItem *item)
    {
        const auto id = item->property("wId").toUuid();
        auto *window = id.isNull() ? nullptr : m_windows->findWindow(KWin::effects->findWindow(id));
        if (!window || !window->w->window() || !window->isEligible() || window->thumbnailRadius() <= 0) {
            delete m_overlays.take(item);
            return;
        }
        const QSizeF frame(window->w->width(), window->w->height());
        const auto visible = window->w->window()->visibleGeometry();
        const auto bounds = window->w->frameGeometry();
        if (visible.isEmpty()) {
            delete m_overlays.take(item);
            return;
        }
        const QVector4D uv((bounds.x() - visible.x()) / visible.width(), (bounds.y() - visible.y()) / visible.height(),
                           bounds.width() / visible.width(), bounds.height() / visible.height());
        if (auto *overlay = m_overlays.value(item)) {
            overlay->setProperty("sourceSize", visible.toAlignedRect().size());
            overlay->setProperty("frameUV", uv);
            overlay->setProperty("frameSize", frame);
            overlay->setProperty("corner", window->thumbnailRadius());
#ifdef ROUNDED_NATIVE_PREVIEW
            if (!m_settle.isActive()) updateNativePreview(overlay, window->w);
#endif
            return;
        }
        if (!item->parentItem()) return;
        prepareComponent(qmlEngine(item));
        if (!m_component || !m_component->isReady()) return;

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
            {QStringLiteral("frameUV"), uv},
            {QStringLiteral("sourceSize"), visible.toAlignedRect().size()},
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
#ifdef ROUNDED_PROFILE_PREVIEWS
        ++Probe::cards;
#endif
        connect(item, SIGNAL(wIdChanged()), this, SLOT(thumbnailChanged()), Qt::UniqueConnection);
        connect(window->w, &KWin::EffectWindow::windowFrameGeometryChanged, overlay, [this, item] {
            if (m_scene) attach(item);
        });
        connect(window->w, &KWin::EffectWindow::windowExpandedGeometryChanged, overlay, [this, item] {
            if (m_scene) attach(item);
        });
#ifdef ROUNDED_NATIVE_PREVIEW
        if (!m_settle.isActive()) updateNativePreview(overlay, window->w);
        // Keep per-frame layout changes out of the discovery path.
        connect(overlay, SIGNAL(nearNativeChanged()), this, SLOT(nativeSizeChanged()));
#endif
        connect(item, &QObject::destroyed, overlay, [this, item] { m_overlays.remove(item); });
    }

    const WindowManager *m_windows;
    QPointer<KWin::QuickSceneEffect> m_scene;
    QTimer m_timer, m_settle;
    bool m_present = false;
    bool m_grid = false;
    int m_retries = 0;
    QQmlComponent *m_component = nullptr;
    QHash<QQuickItem *, QQuickItem *> m_overlays;
};

void watchOverview(QObject *owner, const WindowManager *windows)
{
    new Overview(owner, windows);
}
}

#include "Overview.moc"
