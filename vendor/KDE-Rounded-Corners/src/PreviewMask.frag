// SPDX-License-Identifier: GPL-2.0-or-later
#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float nearest;
    float dpr;
    vec2 extent;
    vec4 frameUV;
    vec2 pixels;
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    // The provider's texture includes the shadow. Sample only the frame.
    vec2 uv = frameUV.xy + qt_TexCoord0 * frameUV.zw;
    if (nearest > 0.5) {
        uv = (floor(uv * pixels) + 0.5) / pixels;
    }
    vec4 pixel = texture(source, uv) * qt_Opacity;
    vec2 edge = min(qt_TexCoord0, 1.0 - qt_TexCoord0) * extent;
    if (radius * dpr >= 0.5 && max(edge.x, edge.y) < radius) {
        float distanceInside = radius - length(vec2(radius) - edge);
        pixel *= clamp(0.5 + distanceInside * dpr, 0.0, 1.0);
    }
    fragColor = pixel;
}
