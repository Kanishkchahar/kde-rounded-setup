// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <effect/effect.h>
#include <unordered_map>

namespace KWin {
class GLShader;
}

namespace ShapeCorners
{
class PlasmaBlur final : public QObject
{
public:
    PlasmaBlur();
    ~PlasmaBlur() override;
    void beginFrame(KWin::RenderView *view);
    void paint(const KWin::RenderTarget &target, const KWin::RenderViewport &viewport,
               KWin::EffectWindow *window, int mask, const KWin::Region &damage,
               const KWin::WindowPaintData &data);

private:
    struct Backdrop;
    void watch(KWin::EffectWindow *window);
    void update(KWin::EffectWindow *window);
    void forget(KWin::EffectWindow *window);

    std::unordered_map<KWin::EffectWindow *, std::unique_ptr<Backdrop>> m_backdrops;
    KWin::RenderView *m_view = nullptr;
    std::unique_ptr<KWin::GLShader> m_shader;
    int m_stepSize = -1;
    int m_weight = -1;
    bool m_shaderFailed = false;
    bool m_active = false;
};
}
