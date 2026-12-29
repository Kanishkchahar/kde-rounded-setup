// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <effect/effecthandler.h>
#include <scene/workspacescene.h>
#include <QElapsedTimer>
#include <QDebug>

// Opt-in test build only. Times compositor callbacks, not GPU completion or scanout.
namespace ShapeCorners::Probe
{
inline int redirects = 0;
inline int clippedDraws = 0;
inline int cards = 0;
inline qint64 discovery = 0;
inline qint64 creation = 0;
inline int visited = 0;
inline int pooled = 0;
inline int unchanged = 0;
inline int nativeCaptures = 0;
inline int nativeAllocations = 0;

struct Creation {
    QElapsedTimer timer;
    Creation() { timer.start(); }
    ~Creation() { creation += timer.nsecsElapsed(); }
};

struct Discovery {
    QElapsedTimer timer;
    Discovery() { timer.start(); }
    ~Discovery() { discovery += timer.nsecsElapsed(); }
};

class Session : public QObject
{
public:
    explicit Session(QObject *owner) : QObject(owner)
    {
        connect(KWin::effects, &KWin::EffectsHandler::activeFullScreenEffectChanged, this, [this] {
            if (!KWin::effects->activeFullScreenEffect()) {
                if (start.isValid()) {
                    qInfo() << "RoundedProbe" << first << discovery / 1000 << cards << redirects << frames << longest
                            << creation / 1000 << visited << pooled << unchanged << nativeCaptures << nativeAllocations
                            << clippedDraws;
                    start.invalidate();
                }
                return;
            }
            redirects = clippedDraws = cards = frames = 0;
            creation = visited = pooled = unchanged = nativeCaptures = nativeAllocations = 0;
            discovery = first = last = longest = 0;
            start.start();
        });
        connect(KWin::effects->scene(), &KWin::WorkspaceScene::frameRendered, this, [this] {
            if (!start.isValid()) return;
            const auto us = start.nsecsElapsed() / 1000;
            if (!first) first = us;
            if (us <= 300000) {
                if (frames) longest = std::max(longest, us - last);
                ++frames;
                last = us;
            }
        });
    }
private:
    QElapsedTimer start;
    int frames = 0;
    qint64 first = 0, last = 0, longest = 0;
};
}
