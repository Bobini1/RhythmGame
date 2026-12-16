#version 440

layout (location = 0) in vec2 qt_TexCoord0;
layout (location = 0) out vec4 fragColor;

layout (std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 qt_SubRect_source;
    vec4 sourceRect;
    vec2 sourceSize;
    float nearestMode;
} ubuf;

layout (binding = 1) uniform sampler2D source;

void main() {
    vec2 origin = ubuf.qt_SubRect_source.xy;
    vec2 extent = max(ubuf.qt_SubRect_source.zw, vec2(0.000001));
    vec2 local = (qt_TexCoord0 - origin) / extent;
    vec2 size = max(ubuf.sourceSize, vec2(1.0));
    vec2 start = ubuf.sourceRect.xy * size;
    vec2 span = max(ubuf.sourceRect.zw * size, vec2(1.0));
    vec2 pixel = local * span;
    if (ubuf.nearestMode > 0.5)
        pixel = floor(pixel) + 0.5;

    // Sample as if this frame were a separate, clamp-to-edge Image.
    pixel = clamp(pixel, vec2(0.5), span - 0.5);
    vec2 uv = origin + extent * ((start + pixel) / size);
    // Qt Quick textures already contain premultiplied color.
    fragColor = texture(source, uv) * ubuf.qt_Opacity;
}
