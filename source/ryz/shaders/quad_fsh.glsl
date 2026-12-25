#version 460
// Ryazhenka Updater — пиксели прямоугольников: материал Nintendo (lerp чёрный/белый по текстуре), скругление,
// кольцо-обводка, текст, перелив обводки Ryzhand, тень. Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
layout (location = 0) in vec2 vUv;
layout (location = 1) in vec2 vLocal;
layout (location = 2) flat in vec2 vSize;
layout (location = 3) flat in vec4 vParam;   // радиус, толщина, мягкость, режим
layout (location = 4) flat in vec4 vBlack;
layout (location = 5) flat in vec4 vWhite;
layout (location = 6) flat in vec4 vMul;

layout (binding = 0) uniform sampler2D tex;
layout (std140, binding = 0) uniform Wheel {
    vec4 anchor[4];      // rgb опор перелива (уже с пульсом)
    vec4 misc;           // x — поворот [0,1)
} wheel;

layout (location = 0) out vec4 outColor;

float rrSdf(vec2 p, vec2 size, float r) {
    vec2 c = abs(p - size * 0.5) - (size * 0.5 - vec2(r));
    return length(max(c, 0.0)) + min(max(c.x, c.y), 0.0) - r;
}

float cover(float sdf) { return clamp(0.5 - sdf, 0.0, 1.0); }

vec3 wheelColor(float s) {
    s = fract(s - wheel.misc.x);
    float k = s * 4.0;
    int i0 = int(floor(k)) & 3;
    float f = k - floor(k);
    return mix(wheel.anchor[i0].rgb, wheel.anchor[(i0 + 1) & 3].rgb, f);
}

void main() {
    float rad = vParam.x, thick = vParam.y, soft = vParam.z;
    int mode = int(vParam.w + 0.5);
    vec4 col;
    if (mode == 0 || mode == 1) {
        // материал: цвет = lerp(чёрный, белый, текстура); режим 1 — альфа из текстуры (флаг 0x40000)
        vec4 t = texture(tex, vUv);
        col = mix(vBlack, vWhite, t);
        if (mode == 1) col.a = vWhite.a * t.a;
        col *= vMul;
        if (rad > 0.0) col.a *= cover(rrSdf(vLocal, vSize, rad));
    } else if (mode == 2) {
        // процедурная рамка S_Border: кольцо толщиной thick снаружи, цвет — градиент текстуры
        vec4 t = texture(tex, vUv);
        col = mix(vBlack, vWhite, t) * vMul;
        float outer = cover(rrSdf(vLocal, vSize, rad > 0.0 ? rad + thick : 0.0));
        float inner = cover(rrSdf(vLocal - vec2(thick), vSize - vec2(2.0 * thick), rad));
        col.a *= clamp(outer - inner, 0.0, 1.0);
    } else if (mode == 3) {
        // текст: атлас R8
        float a = texture(tex, vUv).r;
        col = vec4(vMul.rgb, vMul.a * a);
    } else if (mode == 9) {
        // Closest point on the surviving arc. Both rounded ends coalesce at the gap.
        vec2 p = vLocal - vSize * 0.5 - vec2(thick, 0.0);
        float side = vBlack.r > 0.5 ? 1.0 : -1.0;
        float t = vBlack.g;
        float a = min(atan(abs(p.y), side*p.x), soft);
        vec2 rim = vec2(side*cos(a), sign(p.y + 0.00001)*sin(a))*rad;
        float d = length(p-rim) - 2.5 - 3.5*t*t*t;
        float light = exp(-max(d,0.0)*max(d,0.0)/72.0);
        float ang = atan(p.y,p.x)/6.2831853+0.25;
        vec3 rgb = wheelColor(mix(ang,0.25,t*t*t*t));
        col = vec4(rgb, mix(0.48*light,1.0,cover(d))*vMul.a);
    } else if (mode == 4) {
        // обводка Switch 2 / Ryzhand: перелив по углу, кольцо толщиной thick; soft > 0 — свечение
        vec2 c = vLocal - vSize * 0.5;
        float ang = fract(atan(c.y, c.x) / 6.2831853 + 0.25);
        vec3 rgb = vBlack.a > 0.5 ? clamp(abs(fract(ang + vBlack.r + vec3(0.0, 0.6666667, 0.3333333)) * 6.0 - 3.0) - 1.0, 0.0, 1.0) : wheelColor(ang);    // black.a — a whole rainbow
        float so = rrSdf(vLocal, vSize, rad + thick);
        float si = rrSdf(vLocal - vec2(thick), vSize - vec2(2.0 * thick), rad);
        float a;
        if (soft > 0.0) {
            float d = max(so, -si);
            a = d <= 0.0 ? 0.8 : 0.8 * exp(-d * d / (2.0 * soft * soft));
            a *= 0.6;
        } else {
            a = clamp(cover(so) - cover(si), 0.0, 1.0);
        }
        col = vec4(rgb, a * vMul.a);
    } else if (mode == 5) {
        // тень: размытая форма (скруглённый прямоугольник vSize в начале координат vLocal)
        float d = rrSdf(vLocal, vSize, rad);
        if (thick > 0.0)    // тень рамки: кольцо толщиной thick
            d = max(d, -rrSdf(vLocal - vec2(thick), vSize - vec2(2.0 * thick), max(rad - thick, 0.0)));
        float a = 1.0 - smoothstep(-soft, soft, d);
        col = vec4(vMul.rgb, vMul.a * a);
    } else if (mode == 8) {
        // размытие по Гауссу в одну сторону: шаг выборки (thick, soft) в UV, 9 отсчётов
        vec2 st = vec2(thick, soft);
        const float w[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
        vec4 acc = texture(tex, vUv) * w[0];
        for (int i = 1; i < 5; i++) {
            acc += texture(tex, vUv + st * float(i)) * w[i];
            acc += texture(tex, vUv - st * float(i)) * w[i];
        }
        col = vec4(acc.rgb, 1.0) * vMul;
    } else if (mode == 7) {
        // стекло: заливка black.a, светлая кромка white.a, блик-полоса по диагонали в позиции soft (< -1 — без блика)
        float sd = rrSdf(vLocal, vSize, rad);
        float inside = cover(sd);
        float rim = clamp(1.0 - abs(sd + 1.0) / 1.5, 0.0, 1.0);
        vec2 q = vLocal / max(vSize, vec2(1.0));
        float band = soft < -1.0 ? 0.0 : exp(-pow((q.x + q.y * 0.55 - soft) * 5.0, 2.0)) * thick;
        float top = smoothstep(1.0, 0.0, q.y) * 0.5;      // верх светлее — как у стекла под светом
        float a = inside * (vBlack.a * (0.6 + top) + band) + rim * vWhite.a * (0.5 + top);
        col = vec4(vMul.rgb, a * vMul.a);
    } else if (mode == 10) {
        // кадр ролика NV12 одной текстурой R8: строки [0, h) — яркость, ниже h/2 строк цветности парами U,V.
        // Яркость — выборкой с фильтром, цветность — вручную по четырём соседям (фильтр смешал бы U с V).
        // thick — полный диапазон (1) или 16–235 (0); soft — матрица: 0 BT.709, 1 BT.601, 2 BT.2020
        ivec2 ts = textureSize(tex, 0);
        int hY = (2 * ts.y) / 3, wC = ts.x / 2, hC = ts.y - hY;
        float yy = texture(tex, vec2(vUv.x, min(vUv.y * float(hY), float(hY) - 0.5) / float(ts.y))).r;
        vec2 cp = vec2(vUv.x * float(wC), vUv.y * float(hC)) - 0.5;
        vec2 fl = floor(cp);
        vec2 f = cp - fl;
        ivec2 lo = clamp(ivec2(fl), ivec2(0), ivec2(wC - 1, hC - 1));
        ivec2 hi = clamp(ivec2(fl) + 1, ivec2(0), ivec2(wC - 1, hC - 1));
        vec2 c00 = vec2(texelFetch(tex, ivec2(2 * lo.x, hY + lo.y), 0).r, texelFetch(tex, ivec2(2 * lo.x + 1, hY + lo.y), 0).r);
        vec2 c10 = vec2(texelFetch(tex, ivec2(2 * hi.x, hY + lo.y), 0).r, texelFetch(tex, ivec2(2 * hi.x + 1, hY + lo.y), 0).r);
        vec2 c01 = vec2(texelFetch(tex, ivec2(2 * lo.x, hY + hi.y), 0).r, texelFetch(tex, ivec2(2 * lo.x + 1, hY + hi.y), 0).r);
        vec2 c11 = vec2(texelFetch(tex, ivec2(2 * hi.x, hY + hi.y), 0).r, texelFetch(tex, ivec2(2 * hi.x + 1, hY + hi.y), 0).r);
        vec2 uv = mix(mix(c00, c10, f.x), mix(c01, c11, f.x), f.y) - vec2(128.0 / 255.0);
        if (thick < 0.5) { yy = (yy - 16.0 / 255.0) * (255.0 / 219.0); uv *= 255.0 / 224.0; }
        int mtx = int(soft + 0.5);
        vec3 rgb = mtx == 1 ? vec3(yy + 1.402 * uv.y, yy - 0.344136 * uv.x - 0.714136 * uv.y, yy + 1.772 * uv.x)
                 : mtx == 2 ? vec3(yy + 1.4746 * uv.y, yy - 0.16455 * uv.x - 0.57135 * uv.y, yy + 1.8814 * uv.x)
                            : vec3(yy + 1.5748 * uv.y, yy - 0.1873 * uv.x - 0.4681 * uv.y, yy + 1.8556 * uv.x);
        col = vec4(clamp(rgb, 0.0, 1.0), 1.0) * vMul;
        if (rad > 0.0) col.a *= cover(rrSdf(vLocal, vSize, rad));
    } else if (mode == 11) {
        // фон «ярче 100 %»: thick — насыщенность, soft — контраст (1 — как есть)
        vec4 t = texture(tex, vUv);
        float l = dot(t.rgb, vec3(0.2126, 0.7152, 0.0722));
        vec3 c = (mix(vec3(l), t.rgb, thick) - 0.5) * soft + 0.5;
        col = vec4(clamp(c, 0.0, 1.0), t.a) * vMul;
        if (rad > 0.0) col.a *= cover(rrSdf(vLocal, vSize, rad));
    } else if (mode == 12) {
        // a field of distances: one channel of the picture, 0.5 — the edge
        float d = (0.5 - dot(texture(tex, vUv), vBlack)) * soft - rad;
        col = thick > 0.5 ? mix(vMul, vWhite, clamp(vLocal.x, 0.0, 1.0)) : vMul;     // thick — the colour changes along the part
        col.a *= cover(d);
    } else if (mode == 13) {
        // a rounded card with a disc of another colour on it
        col = mix(vBlack, vWhite, 1.0 - smoothstep(-soft, soft, length(vUv) - thick)) * vMul;
        col.a *= cover(rrSdf(vLocal, vSize, rad));
    } else {
        // картинка от кода (иконка игры, аватар): как есть.
        // soft > 0 — мягкий край; thick — доля второй картинки, которая ляжет поверх: её часть края здесь вычтена,
        // поэтому вдвоём край тот же, что у одной, а середина непрозрачна
        col = texture(tex, vUv) * vMul;
        if (vBlack.a > 0.0) {       // a slanting light runs over it: black.r — where, black.a — how strong
            float b = (vUv.x + vUv.y * 0.45 - (vBlack.r * 2.45 - 0.5)) * 5.0;
            col.rgb += exp(-b * b) * vBlack.a;
        }
        if (soft > 0.0) {
            float a = col.a * (1.0 - smoothstep(-soft, soft, rrSdf(vLocal, vSize, rad)));
            col.a = a * (1.0 - thick) / max(1.0 - a * thick, 0.001);
        } else if (rad > 0.0) col.a *= cover(rrSdf(vLocal, vSize, rad));
    }
    outColor = col;
}
