// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
class QQuickItem;
namespace KWin { class EffectWindow; }
namespace ShapeCorners {
void updateNativePreview(QQuickItem *overlay, KWin::EffectWindow *window);
}
