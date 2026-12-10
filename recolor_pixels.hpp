#pragma once
#include <stddef.h>

namespace clurimg::detail {

struct PixelRgb {
    unsigned char r, g, b;
};

struct Hsl {
    double h, s, l;
};

inline Hsl toHsl(PixelRgb color) {
    const double r = color.r / 255.0;
    const double g = color.g / 255.0;
    const double b = color.b / 255.0;
    const double lowRG = r < g ? r : g;
    const double highRG = r > g ? r : g;
    const double low = lowRG < b ? lowRG : b;
    const double high = highRG > b ? highRG : b;
    const double lightness = (high + low) / 2;
    if (low == high) return {0, 0, lightness};

    const double delta = high - low;
    const double saturation = lightness > 0.5 ? delta / (2 - high - low)
                                               : delta / (high + low);
    double hue;
    if (high == r) hue = (g - b) / delta + (g < b ? 6 : 0);
    else if (high == g) hue = (b - r) / delta + 2;
    else hue = (r - g) / delta + 4;
    return {hue / 6, saturation, lightness};
}

inline double hueChannel(double p, double q, double t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0 / 6) return p + (q - p) * 6 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
    return p;
}

inline PixelRgb toRgb(Hsl color) {
    const auto byte = [](double channel) {
        const double bounded = channel < 0 ? 0 : (channel > 1 ? 1 : channel);
        return static_cast<unsigned char>(bounded * 255 + 0.5);
    };
    const auto [h, s, l] = color;
    if (s == 0) return {byte(l), byte(l), byte(l)};

    const double q = l < 0.5 ? l * (1 + s) : l + s - l * s;
    const double p = 2 * l - q;
    return {byte(hueChannel(p, q, h + 1.0 / 3)), byte(hueChannel(p, q, h)),
            byte(hueChannel(p, q, h - 1.0 / 3))};
}

inline bool recolorPixels(unsigned char* pixels, size_t count, PixelRgb accent, bool fullFill) {
    const auto target = toHsl(accent);
    const bool keepLightness = target.s > 0.1 && target.l > 0.1 && target.l < 0.9;
    bool matched = false;
    for (size_t i = 0; i < count; ++i) {
        auto* pixel = pixels + i * 4;
        if (pixel[3] == 0) continue;
        PixelRgb replacement = accent;
        if (!fullFill) {
            const auto [h, s, l] = toHsl({pixel[0], pixel[1], pixel[2]});
            if (h > 0.1 && h < 0.9) continue;

            double lightness = l;
            if (!keepLightness) {
                lightness = l <= 0.5 ? (l / 0.5) * target.l
                                     : target.l + ((l - 0.5) / 0.5) * (1 - target.l);
            }
            replacement = toRgb({target.h, s * target.s, lightness});
        }
        pixel[0] = replacement.r;
        pixel[1] = replacement.g;
        pixel[2] = replacement.b;
        matched = true;
    }
    return matched;
}

} // namespace clurimg::detail
