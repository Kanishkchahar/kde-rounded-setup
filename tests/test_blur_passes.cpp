// SPDX-License-Identifier: GPL-2.0-or-later
// Check that a cropped blur never samples stale pixels from a prior draw.
#include "BlurPasses.h"
#include <algorithm>
#include <cstdio>

using namespace ShapeCorners;

static bool covered(double begin, double end, int count, double inputBegin, double inputEnd, int inputCount, double offset)
{
    // Bilinear filtering reads the adjacent texels either side of each tap.
    // Mapping is monotonic, so the two outermost taps bound every sample.
    const int first = std::lround(begin * count);
    const int last = std::lround(end * count) - 1;
    const auto left = std::max(0, int(std::floor((first + .5) * inputCount / count - offset - .5)));
    const auto right = std::min(inputCount - 1, int(std::ceil((last + .5) * inputCount / count + offset - .5)));
    return first <= last && left >= std::lround(inputBegin * inputCount) && right < std::lround(inputEnd * inputCount);
}

int main()
{
    for (const QSize logical : {QSize(1, 1), QSize(15, 7), QSize(301, 119), QSize(2560, 56), QSize(703, 512)}) {
        std::array<QSize, 4> sizes{logical};
        for (size_t i = 1; i < sizes.size(); ++i)
            sizes[i] = (sizes[i-1] / 2).expandedTo(QSize(1, 1));
        for (const auto scale : {1., 1.25, 1.5, 1.75, 2.}) {
            const auto pixels = logical * scale;
            const QRectF full(QPointF(), pixels);
            for (auto area : {full, QRectF(0, 0, 1, 1), QRectF(pixels.width()-1, pixels.height()-1, 1, 1),
                              QRectF(pixels.width()/2, pixels.height()/3, 19, 11)}) {
                area = area.intersected(full);
                auto draws = blurQuads(area, pixels, sizes);
                if (logical.width() == 2560 && area != full && draws.front().width() > pixels.width()/4)
                    return 1;
                for (size_t i = 0; i < draws.size(); ++i) {
                    const auto input = sizes[blurPasses[i].target];
                    const bool final = i+1 == draws.size();
                    const auto output = final ? pixels : sizes[blurPasses[i+1].target];
                    const auto offset = final ? finalBlurOffset : blurPasses[i+1].offset;
                    const auto dst = final ? area : draws[i+1];
                    const auto src = draws[i];
                    if (!covered(dst.left()/pixels.width(), dst.right()/pixels.width(), output.width(),
                                 src.left()/pixels.width(), src.right()/pixels.width(), input.width(), offset) ||
                        !covered(dst.top()/pixels.height(), dst.bottom()/pixels.height(), output.height(),
                                 src.top()/pixels.height(), src.bottom()/pixels.height(), input.height(), offset))
                        return 2;
                }
            }
        }
    }
    std::puts("Blur sample coverage passed for edges, partial damage, odd sizes and fractional scales.");
}
