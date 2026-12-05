#version 440
// Матовое стекло для плиток Tessera: преломление по краям 6–10px, тинт цветом плитки и блик за курсором.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 tileSize;     // размер плитки в логических пикселях
    vec2 sourceSize;   // размер всего элемента обоев в логических пикселях
    vec4 tileRect;     // прямоугольник плитки (x, y, w, h) в координатах обоев
    vec2 pointer;      // позиция курсора в локальных координатах плитки (px)
    float bevelWidth;  // ширина кромки преломления (6–10 px)
    float refraction;  // сила преломления (сдвиг выборки обоев в px)
    float dispersion;  // лёгкая хроматическая дисперсия на кромке (0..1)
    float tintAlpha;   // плотность цветового тинта (~0.35)
    float highlight;   // сила блика от курсора (0..1)
    float frostBlur;   // запасное матовое размытие в шейдере (0 если source уже размыт MultiEffect)
    float cornerRadius;// радиус скругления углов (0 для острых Metro-плиток)
    vec4 tint;         // цвет плитки
};

layout(binding = 1) uniform sampler2D source;

// Расстояние до скруглённого прямоугольника (< 0 внутри)
float sdRoundedBox(vec2 p, vec2 halfSize, float r) {
    vec2 q = abs(p) - halfSize + vec2(r);
    return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

// Внешняя нормаль к границе прямоугольника со сглаженным углом (без заломов на 90°)
vec2 boxOutwardNormal(vec2 p, vec2 halfSize, float rGrad) {
    vec2 inner = max(halfSize - vec2(rGrad), vec2(0.0));
    vec2 q = abs(p) - inner;
    vec2 g;
    if (q.x > 0.0 && q.y > 0.0) {
        g = normalize(q);
    } else if (q.x > q.y) {
        g = vec2(1.0, 0.0);
    } else {
        g = vec2(0.0, 1.0);
    }
    return g * vec2(p.x < 0.0 ? -1.0 : 1.0, p.y < 0.0 ? -1.0 : 1.0);
}

// Выборка обоев: прямое чтение (когда уже есть MultiEffect) или 9-точечное матовое размытие
vec3 sampleBg(vec2 uv, vec2 texelStep) {
    if (frostBlur <= 0.001) {
        return texture(source, uv).rgb;
    }
    vec2 r = texelStep * (frostBlur * 6.0);
    vec3 acc = texture(source, uv).rgb * 0.20;
    acc += texture(source, clamp(uv + vec2( 1.0000,  0.0000) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2( 0.7071,  0.7071) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2( 0.0000,  1.0000) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2(-0.7071,  0.7071) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2(-1.0000,  0.0000) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2(-0.7071, -0.7071) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2( 0.0000, -1.0000) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    acc += texture(source, clamp(uv + vec2( 0.7071, -0.7071) * r, vec2(0.001), vec2(0.999))).rgb * 0.10;
    return acc;
}

void main() {
    vec2 safeTile = max(tileSize, vec2(1.0));
    vec2 safeSrc = max(sourceSize, vec2(1.0));
    vec2 halfSize = safeTile * 0.5;
    vec2 px = qt_TexCoord0 * safeTile;
    vec2 localCentered = px - halfSize;

    float maxR = min(halfSize.x, halfSize.y);
    float r = clamp(cornerRadius, 0.0, maxR);
    float sdf = sdRoundedBox(localCentered, halfSize, r);
    float edgeDist = max(0.0, -sdf);
    float mask = r > 0.5 ? (1.0 - smoothstep(-0.75, 0.75, sdf)) : 1.0;
    if (mask <= 0.001) {
        fragColor = vec4(0.0);
        return;
    }

    // Профиль кромки преломления (6–10 px, гладкая производная у внутренней границы)
    float bw = clamp(bevelWidth, 1.0, maxR);
    float t = clamp(1.0 - edgeDist / bw, 0.0, 1.0);
    float slope = t * t * (3.0 - 2.0 * t);

    float rGrad = clamp(max(r, bw * 0.5), 1.0, maxR);
    vec2 edgeNormal = boxOutwardNormal(localCentered, halfSize, rGrad);

    // Координаты куска обоев под плиткой
    vec2 baseUv = (tileRect.xy + qt_TexCoord0 * tileRect.zw) / safeSrc;
    vec2 invSrc = 1.0 / safeSrc;
    vec2 refractUv = (-edgeNormal * slope * refraction) * invSrc;

    vec3 bg;
    if (slope > 0.001 && dispersion > 0.001) {
        float disp = clamp(dispersion, 0.0, 1.0) * 0.18;
        vec2 uvR = clamp(baseUv + refractUv * (1.0 + disp), vec2(0.001), vec2(0.999));
        vec2 uvG = clamp(baseUv + refractUv, vec2(0.001), vec2(0.999));
        vec2 uvB = clamp(baseUv + refractUv * (1.0 - disp), vec2(0.001), vec2(0.999));
        bg.r = sampleBg(uvR, invSrc).r;
        bg.g = sampleBg(uvG, invSrc).g;
        bg.b = sampleBg(uvB, invSrc).b;
    } else {
        vec2 uv = clamp(baseUv + refractUv, vec2(0.001), vec2(0.999));
        bg = sampleBg(uv, invSrc);
    }

    // Лёгкая «сочность» стекла + тинт цветом плитки (альфа ~0.35)
    float lum = dot(bg, vec3(0.299, 0.587, 0.114));
    vec3 vibrantBg = mix(vec3(lum), bg, 1.15);
    float ta = clamp(tintAlpha * tint.a, 0.0, 1.0);
    vec3 col = mix(vibrantBg, tint.rgb, ta);

    // Фоновый вертикальный отблеск стекла и объём фаски по краю
    col += vec3(0.045) * (1.0 - qt_TexCoord0.y);
    float topLeftLit = dot(edgeNormal, normalize(vec2(-0.75, -1.0)));
    col += vec3(0.09) * slope * max(topLeftLit, 0.0);
    col -= vec3(0.05) * slope * max(-topLeftLit, 0.0);

    // Блик, смещающийся за курсором (pointer)
    float hl = clamp(highlight, 0.0, 1.5);
    if (hl > 0.001) {
        vec2 toCursor = px - pointer;
        float normScale = max(min(safeTile.x, safeTile.y), 140.0);
        float d = length(toCursor) / normScale;

        float broad = exp(-d * d * 1.8) * 0.14;
        float tight = exp(-d * d * 8.5) * 0.14;
        vec2 dirToCursor = normalize(pointer - px + vec2(0.0001));
        float rimCursor = max(dot(edgeNormal, dirToCursor), 0.0);
        float edgeGlow = slope * rimCursor * exp(-d * 0.55) * 0.34;

        col += mix(vec3(1.0), tint.rgb * 0.4 + vec3(0.6), 0.25) * hl * (broad + tight + edgeGlow);
    }

    // Тонкая внутренняя стеклянная кромка (~1.5px)
    float hairline = 1.0 - smoothstep(0.0, 1.6, edgeDist);
    float rimDir = 0.35 + 0.45 * max(topLeftLit, 0.0);
    if (hl > 0.001) {
        vec2 dirToCursor = normalize(pointer - px + vec2(0.0001));
        float dRim = length(px - pointer) / max(min(safeTile.x, safeTile.y), 160.0);
        rimDir += hl * max(dot(edgeNormal, dirToCursor), 0.0) * exp(-dRim * 0.45) * 0.55;
    }
    col += vec3(1.0) * hairline * clamp(rimDir, 0.15, 0.72) * 0.52;

    fragColor = vec4(clamp(col, 0.0, 1.0) * mask, mask) * qt_Opacity;
}
