//
// Created by matin on 8/3/25.
//

#include "Animation.h"
#include <QDebug>
#include <effect/effectwindow.h>
#include "Config.h"
#include "Window.h"
#include "WindowConfig.h"

ShapeCorners::Animation::Animation() = default;

void ShapeCorners::Animation::update(Window &window)
{
    const auto palette = window.outlinePalette();
    auto target = window.isActive() ? WindowConfig::activeWindowConfig(palette)
                                    : WindowConfig::inactiveWindowConfig(palette);
    if (window.rule.width >= 0) target.outline.size = window.rule.width;
    window.currentConfig = window.transition.update(target, Config::animationDuration());
}

void ShapeCorners::Animation::setActiveWindowChanged(Window *window)
{
#ifdef QT_DEBUG
    if (window != nullptr) {
        qDebug() << "ShapeCorners: Window activated" << *window;
    } else {
        qDebug() << "ShapeCorners: No window activated";
    }
#endif

    // Duplicate activation signals must not restart or reverse the transition.
    if (currentActiveWindow == window) {
        return;
    }
    lastActiveWindow = currentActiveWindow;
    currentActiveWindow = window;
    const auto now = Transition<WindowConfig>::Clock::now();
    for (Window *changed : {currentActiveWindow.data(), lastActiveWindow.data()}) {
        if (changed == nullptr) {
            continue;
        }
        // Start from the last painted appearance, including interrupted fades.
        changed->transition.start(changed->currentConfig, now);
        update(*changed);
        changed->w->addRepaintFull();
    }
}
