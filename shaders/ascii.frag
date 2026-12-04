#version 440
// Живые ASCII-обои: картинка → символы или полутоновые точки, один цвет на чёрном.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 resolution;   // размер в пикселях
    vec2 cell;         // размер ячейки в пикселях
    vec2 mouse;        // курсор в пикселях
    float time;
    float mode;        // 0 — точки, 1 — символы
    float glyphCount;
    float glow;        // сила подсветки вокруг курсора
    vec4 tint;
};
layout(binding = 1) uniform sampler2D source;
layout(binding = 2) uniform sampler2D glyphs;

void main() {
    vec2 px = qt_TexCoord0 * resolution;
    vec2 id = floor(px / cell);
    vec2 uv = fract(px / cell);
    vec2 center = (id + 0.5) * cell / resolution;
    float l = dot(texture(source, center).rgb, vec3(0.299, 0.587, 0.114));
    l = smoothstep(0.04, 0.92, l);
    // «живость»: медленные волны яркости
    l += 0.05 * sin(time * 0.9 + id.x * 0.31 + id.y * 0.17) * sin(time * 0.6 - id.y * 0.23);
    // ярче вокруг курсора
    float d = distance(px, mouse) / resolution.y;
    float g = glow * exp(-d * d * 14.0);
    l = clamp(l * (1.0 + g * 1.4) + g * 0.18, 0.0, 1.0);

    float a;
    if (mode < 0.5) {
        float r = sqrt(l) * 0.56;
        a = (l < 0.02) ? 0.0 : 1.0 - smoothstep(r - 0.07, r + 0.03, length(uv - 0.5));
    } else {
        float idx = min(floor(l * glyphCount), glyphCount - 1.0);
        a = texture(glyphs, vec2((idx + uv.x) / glyphCount, uv.y)).a;
    }
    vec3 col = tint.rgb * a * (0.45 + 0.55 * l + g * 0.4);
    fragColor = vec4(col, 1.0) * qt_Opacity;
}
