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
inline int cards = 0;
inline qint64 discovery = 0;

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
                    qInfo() << "RoundedProbe" << first << discovery / 1000 << cards << redirects << frames << longest;
                    start.invalidate();
                }
                return;
            }
            redirects = cards = frames = 0;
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
