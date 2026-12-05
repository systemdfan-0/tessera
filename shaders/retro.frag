#version 440
// Ретро-режим: крупные пиксели, янтарный люминофор, строки развёртки, лёгкая бочка и мерцание.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 resolution;
    float pixel;       // размер «пикселя» в экранных пикселях
    float time;
    vec4 phosphor;     // цвет люминофора
};
layout(binding = 1) uniform sampler2D source;

void main() {
    // бочкообразное искажение кинескопа
    vec2 uv = qt_TexCoord0 * 2.0 - 1.0;
    uv *= 1.0 + 0.035 * dot(uv, uv);
    uv = uv * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) { fragColor = vec4(0.0, 0.0, 0.0, 1.0) * qt_Opacity; return; }

    vec2 px = floor(uv * resolution / pixel) * pixel;
    // максимум по блоку: тонкие буквы не теряются при укрупнении
    float l = 0.0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            vec3 c = texture(source, (px + (vec2(i, j) + 0.5) * pixel / 3.0) / resolution).rgb;
            l = max(l, dot(c, vec3(0.299, 0.587, 0.114)));
        }
    l = smoothstep(0.08, 1.0, l);
    l = floor(l * 5.0 + 0.5) / 5.0;                     // пять уровней яркости
    vec3 col = phosphor.rgb * (0.08 + l * 1.05);

    float y = uv.y * resolution.y;
    col *= 0.78 + 0.22 * sin(y * 3.14159 / pixel * 2.0);  // строки развёртки
    float v = smoothstep(1.25, 0.35, length(qt_TexCoord0 * 2.0 - 1.0));
    col *= v;                                            // виньетка
    col *= 0.97 + 0.03 * sin(time * 50.0);               // мерцание
    col += phosphor.rgb * 0.04 * sin(y * 0.02 - time * 3.0) * 0.5;  // бегущая полоса
    fragColor = vec4(col, 1.0) * qt_Opacity;
}
