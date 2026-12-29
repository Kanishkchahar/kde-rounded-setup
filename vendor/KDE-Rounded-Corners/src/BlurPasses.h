// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QRectF>
#include <array>
#include <cmath>

namespace ShapeCorners
{
struct BlurPass
{
    int source;
    int target;
    float offset;
};

// The last draw samples level 1 directly into the screen's damage region.
inline constexpr std::array<BlurPass, 5> blurPasses = {{
    {0, 1, 0.5f}, {1, 2, 0.5f}, {2, 3, 1.5f}, {3, 2, 1.0f}, {2, 1, 0.75f},
}};
inline constexpr float finalBlurOffset = 0.5f;

// Work backwards from the final clip, in normalized texture coordinates.
// Each previous draw must cover all four taps plus their bilinear footprint.
// Levels 1 and 2 are overwritten during upsampling, so no intermediate pixel
// outside this frame's draws can be assumed valid. Round out in each level's
// own texel grid, including odd sizes and fractional output scales.
inline auto blurQuads(const QRectF &clip, const QSize &pixels, const std::array<QSize, 4> &sizes)
{
    std::array<QRectF, blurPasses.size()> draws;
    const QRectF full(QPointF(), pixels);
    if (clip.contains(full)) {
        draws.fill(full);
        return draws;
    }
    QRectF needed = clip;
    double offset = finalBlurOffset;
    for (int i = int(blurPasses.size()) - 1; i >= 0; --i) {
        const auto pass = blurPasses[i];
        const QSize size = sizes[pass.target];
        const double dx = double(pixels.width()) / size.width();
        const double dy = double(pixels.height()) / size.height();
        const double pad = offset + 0.5;
        const QPointF start(std::floor(needed.left() / dx - pad) * dx,
                            std::floor(needed.top() / dy - pad) * dy);
        const QPointF end(std::ceil(needed.right() / dx + pad) * dx,
                          std::ceil(needed.bottom() / dy + pad) * dy);
        needed = QRectF(start, end).intersected(full);
        draws[i] = needed;
        offset = pass.offset;
    }
    return draws;
}
}
