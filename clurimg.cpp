#include "clurimg.hpp"

#include "recolor_pixels.hpp"

#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <vector>

namespace clurimg {
namespace {

Rgb parseColor(const Color& color) {
    if (const auto* rgb = std::get_if<Rgb>(&color)) return *rgb;

    std::string_view hex = std::get<std::string>(color);
    const auto first = hex.find_first_not_of(" \t\r\n\f\v");
    if (first != std::string_view::npos) {
        hex = hex.substr(first, hex.find_last_not_of(" \t\r\n\f\v") - first + 1);
    }
    if (!hex.empty() && hex.front() == '#') hex.remove_prefix(1);
    if (hex.size() != 3 && hex.size() != 6) {
        throw std::invalid_argument("Expected a 3- or 6-digit HEX color");
    }
    const std::size_t digits = hex.size() / 3;
    const auto channel = [&](std::size_t index) {
        const auto* start = hex.data() + index * digits;
        unsigned value = 0;
        const auto result = std::from_chars(start, start + digits, value, 16);
        if (result.ec != std::errc{} || result.ptr != start + digits) {
            throw std::invalid_argument("Invalid HEX color");
        }
        return static_cast<std::uint8_t>(digits == 1 ? value * 17 : value);
    };
    return {channel(0), channel(1), channel(2)};
}

using Png = std::shared_ptr<const std::string>;
using CacheKey = std::tuple<std::filesystem::path, std::uint8_t, std::uint8_t,
                            std::uint8_t, bool, int>;

struct State {
    std::mutex mutex;
    Rgb defaultColor{52, 152, 219};
    std::map<CacheKey, Png> cache;
    std::size_t generation = 0;
};

State& state() {
    static State instance;
    return instance;
}

std::vector<unsigned char> resizePixels(const unsigned char* pixels, int width, int height,
                                        int newWidth, int newHeight) {
    std::vector<unsigned char> scaled(static_cast<std::size_t>(newWidth) * newHeight * 4);
    for (int y = 0; y < newHeight; ++y) {
        const double sourceY = std::clamp((y + 0.5) * height / newHeight - 0.5, 0.0, height - 1.0);
        const int top = static_cast<int>(sourceY);
        const int bottom = std::min(top + 1, height - 1);
        const double fy = sourceY - top;
        for (int x = 0; x < newWidth; ++x) {
            const double sourceX = std::clamp((x + 0.5) * width / newWidth - 0.5, 0.0, width - 1.0);
            const int left = static_cast<int>(sourceX);
            const int right = std::min(left + 1, width - 1);
            const double fx = sourceX - left;
            const auto at = [&](int column, int row) {
                return pixels + (static_cast<std::size_t>(row) * width + column) * 4;
            };
            const unsigned char* neighbors[]{at(left, top), at(right, top),
                                              at(left, bottom), at(right, bottom)};
            const double weights[]{(1 - fx) * (1 - fy), fx * (1 - fy),
                                   (1 - fx) * fy, fx * fy};
            double rgba[4]{};
            for (int i = 0; i < 4; ++i) {
                const double alpha = weights[i] * neighbors[i][3];
                rgba[3] += alpha;
                for (int c = 0; c < 3; ++c) rgba[c] += alpha * neighbors[i][c];
            }
            auto* out = scaled.data() + (static_cast<std::size_t>(y) * newWidth + x) * 4;
            out[3] = static_cast<unsigned char>(std::round(rgba[3]));
            if (out[3]) {
                for (int c = 0; c < 3; ++c) {
                    out[c] = static_cast<unsigned char>(std::round(rgba[c] / rgba[3]));
                }
            }
        }
    }
    return scaled;
}

Png render(const std::filesystem::path& source, Rgb accent, const Options& options) {
    std::ifstream input(source, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Could not read image or file size is unsupported");
    }
    std::vector<unsigned char> bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) {
        throw std::runtime_error("Could not read image");
    }

    int width = 0;
    int height = 0;
    const std::unique_ptr<unsigned char, decltype(&stbi_image_free)> image(
        stbi_load_from_memory(bytes.data(), static_cast<int>(size), &width, &height, nullptr, 4),
        stbi_image_free);
    if (!image) throw std::runtime_error("Could not decode image");

    auto* pixels = image.get();
    std::vector<unsigned char> resized;
    const int longest = std::max(width, height);
    if (options.maxResize > 0 && longest > options.maxResize) {
        const double scale = static_cast<double>(options.maxResize) / longest;
        const int newWidth = std::max(1, static_cast<int>(std::round(width * scale)));
        const int newHeight = std::max(1, static_cast<int>(std::round(height * scale)));
        resized = resizePixels(pixels, width, height, newWidth, newHeight);
        pixels = resized.data();
        width = newWidth;
        height = newHeight;
    }
    const detail::PixelRgb color{accent.r, accent.g, accent.b};
    if (!detail::recolorPixels(pixels, static_cast<std::size_t>(width) * height,
                               color, options.fullFill)) return {};

    int encodedSize = 0;
    const std::unique_ptr<unsigned char, decltype(&std::free)> png(
        stbi_write_png_to_mem(pixels, 0, width, height, 4, &encodedSize), std::free);
    if (!png) throw std::runtime_error("Could not encode PNG");
    return std::make_shared<const std::string>(reinterpret_cast<const char*>(png.get()), encodedSize);
}

Png recoloredPng(const std::filesystem::path& source, const Options& options) {
    if (options.maxResize < 0) throw std::invalid_argument("maxResize must be nonnegative");
    const auto path = std::filesystem::absolute(source);
    auto& data = state();
    std::unique_lock lock(data.mutex);
    const Rgb color = options.color ? parseColor(*options.color) : data.defaultColor;
    const CacheKey key{path, color.r, color.g, color.b, options.fullFill, options.maxResize};
    const auto cached = data.cache.find(key);
    if (cached != data.cache.end()) return cached->second;
    const auto generation = data.generation;
    lock.unlock();

    auto png = render(path, color, options);

    lock.lock();
    if (generation == data.generation) data.cache.emplace(key, png);
    return png;
}

} // namespace

std::optional<std::string> recolor(const std::filesystem::path& source, const Options& options) {
    const auto png = recoloredPng(source, options);
    if (!png) return std::nullopt;
    constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string url = "data:image/png;base64,";
    for (std::size_t i = 0; i < png->size(); i += 3) {
        const auto remaining = png->size() - i;
        const unsigned a = static_cast<unsigned char>((*png)[i]);
        const unsigned b = remaining > 1 ? static_cast<unsigned char>((*png)[i + 1]) : 0;
        const unsigned c = remaining > 2 ? static_cast<unsigned char>((*png)[i + 2]) : 0;
        url += alphabet[a >> 2];
        url += alphabet[((a & 3) << 4) | (b >> 4)];
        url += remaining > 1 ? alphabet[((b & 15) << 2) | (c >> 6)] : '=';
        url += remaining > 2 ? alphabet[c & 63] : '=';
    }
    return url;
}

bool apply(const std::filesystem::path& source, const std::filesystem::path& destination,
           const Options& options) {
    const auto png = recoloredPng(source, options);
    if (!png) return false;
    if (png->size() > static_cast<std::size_t>(std::numeric_limits<std::streamsize>::max())) {
        throw std::runtime_error("PNG is too large to write");
    }
    std::ofstream output(destination, std::ios::binary);
    output.exceptions(std::ios::failbit | std::ios::badbit);
    output.write(png->data(), static_cast<std::streamsize>(png->size()));
    output.close();
    return true;
}

std::optional<std::string> process(const std::filesystem::path& source,
                                   std::optional<Color> color,
                                   const std::function<void(const std::string&)>& callback) {
    auto result = recolor(source, Options{color});
    if (result && callback) callback(*result);
    return result;
}

void setDefaultColor(Color color) {
    const auto rgb = parseColor(color);
    auto& data = state();
    const std::lock_guard lock(data.mutex);
    data.defaultColor = rgb;
}

void clearCache() {
    auto& data = state();
    const std::lock_guard lock(data.mutex);
    data.cache.clear();
    ++data.generation;
}

} // namespace clurimg
