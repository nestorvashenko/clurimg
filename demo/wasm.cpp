#include "../recolor_pixels.hpp"

extern "C" int recolor_rgba(unsigned char* pixels, unsigned count, unsigned color, int fullFill) {
    const clurimg::detail::PixelRgb rgb{static_cast<unsigned char>(color >> 16),
                                       static_cast<unsigned char>(color >> 8),
                                       static_cast<unsigned char>(color)};
    return clurimg::detail::recolorPixels(pixels, count, rgb, fullFill != 0);
}
