// brush.cpp — реализация на модул "brush" (Етап 3: форми на отпечатъка).
#include "brush/brush.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kotopaint {

namespace {
constexpr float kPi = 3.14159265358979f;

inline float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// Бърз детерминиран генератор (xorshift) — за разсейване на спрей/текстура.
inline std::uint32_t hashU32(std::uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Случайно число 0..1 от семе (обновява семето).
inline float rand01(std::uint32_t& seed) {
    seed = hashU32(seed);
    return static_cast<float>(seed & 0xFFFFFFu) / static_cast<float>(0x1000000u);
}

// Семе от позицията на отпечатъка — така съседните отпечатъци се различават.
inline std::uint32_t seedFromPos(float x, float y) {
    const std::uint32_t ix = static_cast<std::uint32_t>(static_cast<int>(x * 4.0f));
    const std::uint32_t iy = static_cast<std::uint32_t>(static_cast<int>(y * 4.0f));
    return hashU32(ix * 2654435761u ^ iy * 40503u ^ 0x9e3779b9u);
}

float patternAngle(float angle, const StampTransform* transform) {
    if (!transform) return angle;
    return transform->rotation + (transform->mirrorX ? kPi - angle : angle);
}

// Малка кръгла точка (използва се от спрея).
void splatDot(TileCanvas& canvas, float cx, float cy, float radius,
              Rgba8 color, float coverage, bool eraser) {
    if (coverage <= 0.0f) return;

    const int x0 = static_cast<int>(std::floor(cx - radius - 1.0f));
    const int x1 = static_cast<int>(std::ceil (cx + radius + 1.0f));
    const int y0 = static_cast<int>(std::floor(cy - radius - 1.0f));
    const int y1 = static_cast<int>(std::ceil (cy + radius + 1.0f));
    const float rOuter = radius + 1.0f;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dy = (static_cast<float>(y) + 0.5f) - cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 > rOuter * rOuter) continue;

            const float d = std::sqrt(d2);
            float a = (d <= radius) ? 1.0f : (radius + 1.0f - d);
            a *= coverage;
            if (a <= 0.0f) continue;
            if (a > 1.0f)  a = 1.0f;

            if (eraser) canvas.erasePixel(x, y, a);
            else        canvas.paintPixel(x, y, color, a);
        }
    }
}

// Кръгъл отпечатък с мек ръб.
void stampRound(TileCanvas& canvas, float cx, float cy, float radius,
                const BrushParams& brush, float opacity, Rgba8 color, bool eraser) {
    const float hardness = clamp01(brush.hardness);
    const float inner    = radius * hardness;
    const float feather  = std::max(radius - inner, 1.0f);   // поне ~1px антиалиасинг

    const int x0 = static_cast<int>(std::floor(cx - radius - 1.0f));
    const int x1 = static_cast<int>(std::ceil (cx + radius + 1.0f));
    const int y0 = static_cast<int>(std::floor(cy - radius - 1.0f));
    const int y1 = static_cast<int>(std::ceil (cy + radius + 1.0f));
    const float rOuter = radius + 1.0f;

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dy = (static_cast<float>(y) + 0.5f) - cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 > rOuter * rOuter) continue;

            const float d = std::sqrt(d2);
            float cov = (d <= inner) ? 1.0f : (radius - d) / feather;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f)  cov = 1.0f;
            cov *= opacity;

            if (eraser) canvas.erasePixel(x, y, cov);
            else        canvas.paintPixel(x, y, color, cov);
        }
    }
}

// Калиграфичен отпечатък: завъртяна елипса (плосък връх). Ъгълът може да следва
// наклона на писалката (tiltInfluence).
void stampCalligraphy(TileCanvas& canvas, float cx, float cy, float radius,
                      float tiltX, float tiltY, const BrushParams& brush,
                      float opacity, Rgba8 color, bool eraser) {
    float deg = brush.angle;
    if (brush.tiltInfluence > 0.0f) {
        const float tiltDeg = std::atan2(tiltY, tiltX) * 180.0f / kPi;
        deg += brush.tiltInfluence * (tiltDeg - 90.0f);
    }
    const float rad = deg * kPi / 180.0f;
    const float ca  = std::cos(rad);
    const float sa  = std::sin(rad);

    float aspect = brush.aspect;
    if (aspect < 0.02f) aspect = 0.02f;
    if (aspect > 1.0f)  aspect = 1.0f;
    const float semiMinor = radius * aspect;

    const float hardness = clamp01(brush.hardness);
    // Допускаме поне ~1px мек ръб (в нормализирани единици).
    const float featherN = std::max(1.0f - hardness, 1.0f / radius);

    const int x0 = static_cast<int>(std::floor(cx - radius - 1.0f));
    const int x1 = static_cast<int>(std::ceil (cx + radius + 1.0f));
    const int y0 = static_cast<int>(std::floor(cy - radius - 1.0f));
    const int y1 = static_cast<int>(std::ceil (cy + radius + 1.0f));

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) - cx;
            const float dy = (static_cast<float>(y) + 0.5f) - cy;
            // Координати на върха (обръщаме ротацията).
            const float lx =  dx * ca + dy * sa;
            const float ly = -dx * sa + dy * ca;
            // Нормализирано разстояние: 1.0 = ръб на елипсата.
            const float nx = lx / radius;
            const float ny = ly / semiMinor;
            const float n  = std::sqrt(nx * nx + ny * ny);
            if (n > 1.0f + featherN + 0.5f) continue;

            float cov = (n <= 1.0f - featherN) ? 1.0f
                      : (1.0f - n) / featherN;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f)  cov = 1.0f;
            cov *= opacity;

            if (eraser) canvas.erasePixel(x, y, cov);
            else        canvas.paintPixel(x, y, color, cov);
        }
    }
}

// Спрей: разпръснати малки точки; по-плътно в центъра.
void stampSpray(TileCanvas& canvas, float cx, float cy, float radius,
                const BrushParams& brush, float opacity, Rgba8 color, bool eraser,
                std::uint32_t seed, const StampTransform* transform) {
    const float spread = radius * std::max(brush.sprayRadius, 0.05f);
    const float dotR   = std::max(0.5f, radius * 0.12f);

    int count = static_cast<int>(brush.sprayDensity * radius * 1.5f);
    if (count < 1)   count = 1;
    if (count > 256) count = 256;

    for (int i = 0; i < count; ++i) {
        const float a = patternAngle(rand01(seed) * 2.0f * kPi, transform);
        const float r = std::sqrt(rand01(seed)) * spread;
        const float px = cx + std::cos(a) * r;
        const float py = cy + std::sin(a) * r;
        const float falloff = clamp01(1.0f - r / spread);
        splatDot(canvas, px, py, dotR, color, opacity * falloff, eraser);
    }
}

// Отпечатък без изглаждане за режим "Пиксел": покритието е 0 или 1 (твърд ръб),
// а центърът се придържа към средата на цял пиксел. Така пикселите остават
// ясни и подравнени към решетката.
void stampPixel(TileCanvas& canvas, float cx, float cy, float radius,
                float tiltX, float tiltY, const BrushParams& brush,
                float opacity, Rgba8 color, bool eraser,
                std::uint32_t seed, const StampTransform* transform) {
    if (opacity <= 0.0f) return;

    const int icx = static_cast<int>(std::floor(cx));
    const int icy = static_cast<int>(std::floor(cy));
    const float cov = clamp01(opacity);

    auto put = [&](int x, int y) {
        if (eraser) canvas.erasePixel(x, y, cov);
        else        canvas.paintPixel(x, y, color, cov);
    };

    // Спрей: разпръснати отделни пиксели.
    if (brush.shape == StampShape::Spray) {
        const float spread = radius * std::max(brush.sprayRadius, 0.05f);
        int count = static_cast<int>(brush.sprayDensity * radius * 1.5f);
        if (count < 1)   count = 1;
        if (count > 256) count = 256;
        for (int i = 0; i < count; ++i) {
            const float a  = patternAngle(rand01(seed) * 2.0f * kPi, transform);
            const float rr = std::sqrt(rand01(seed)) * spread;
            put(static_cast<int>(std::floor(cx + std::cos(a) * rr)),
                static_cast<int>(std::floor(cy + std::sin(a) * rr)));
        }
        return;
    }

    // Твърда кръгла форма или завъртяна елипса (калиграфия).
    float ca = 1.0f, sa = 0.0f;
    float majorR = radius;
    float minorR = radius;
    if (brush.shape == StampShape::Calligraphy) {
        float deg = brush.angle;
        if (brush.tiltInfluence > 0.0f) {
            const float tiltDeg = std::atan2(tiltY, tiltX) * 180.0f / kPi;
            deg += brush.tiltInfluence * (tiltDeg - 90.0f);
        }
        const float rad = deg * kPi / 180.0f;
        ca = std::cos(rad);
        sa = std::sin(rad);
        float aspect = brush.aspect;
        if (aspect < 0.05f) aspect = 0.05f;
        if (aspect > 1.0f)  aspect = 1.0f;
        minorR = radius * aspect;
    }

    const int reach = static_cast<int>(std::ceil(std::max(majorR, minorR) + 0.5f));
    const float rr2 = radius * radius;

    for (int y = icy - reach; y <= icy + reach; ++y) {
        for (int x = icx - reach; x <= icx + reach; ++x) {
            const float dx = static_cast<float>(x - icx);
            const float dy = static_cast<float>(y - icy);
            if (brush.shape == StampShape::Calligraphy) {
                const float lx =  dx * ca + dy * sa;
                const float ly = -dx * sa + dy * ca;
                const float nx = lx / majorR;
                const float ny = ly / minorR;
                if (nx * nx + ny * ny > 1.0f) continue;
            } else {
                if (dx * dx + dy * dy > rr2) continue;
            }
            put(x, y);
        }
    }
}

}  // namespace

void stampBrush(TileCanvas& canvas, float cx, float cy, float pressure,
                float tiltX, float tiltY,
                const BrushParams& brush, Rgba8 color, bool eraser,
                bool pixelMode, const StampTransform* transform) {
    const float p = clamp01(pressure);

    float radius = brush.size * 0.5f;
    // В режим "Пиксел" размерът не зависи от натиска — пикселите остават еднакви.
    if (brush.pressureSize && !pixelMode) radius *= (0.35f + 0.65f * p);
    if (radius < 0.5f) radius = 0.5f;

    float opacity = brush.opacity;
    if (brush.pressureOpacity) opacity *= (0.15f + 0.85f * p);
    if (opacity <= 0.0f) return;

    // Случайно отместване на целия отпечатък (текстура).
    float sourceX = transform ? transform->sourceX : cx;
    float sourceY = transform ? transform->sourceY : cy;
    if (brush.jitter > 0.0f) {
        std::uint32_t seed = seedFromPos(sourceX, sourceY);
        const float a = rand01(seed) * 2.0f * kPi;
        const float r = rand01(seed) * brush.jitter * brush.size;
        const float copyAngle = patternAngle(a, transform);
        cx += std::cos(copyAngle) * r;
        cy += std::sin(copyAngle) * r;
        sourceX += std::cos(a) * r;
        sourceY += std::sin(a) * r;
    }
    const std::uint32_t spraySeed = brush.shape == StampShape::Spray ? seedFromPos(sourceX, sourceY) : 0;

    // Режим "Пиксел": твърд отпечатък без изглаждане.
    if (pixelMode) {
        stampPixel(canvas, cx, cy, radius, tiltX, tiltY, brush, opacity, color, eraser, spraySeed, transform);
        return;
    }

    switch (brush.shape) {
        case StampShape::Spray:
            stampSpray(canvas, cx, cy, radius, brush, opacity, color, eraser, spraySeed, transform);
            break;
        case StampShape::Calligraphy:
            stampCalligraphy(canvas, cx, cy, radius, tiltX, tiltY, brush,
                             opacity, color, eraser);
            break;
        case StampShape::Round:
        default:
            stampRound(canvas, cx, cy, radius, brush, opacity, color, eraser);
            break;
    }
}

}  // namespace kotopaint
