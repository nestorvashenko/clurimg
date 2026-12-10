#ifndef CLURIMG_HPP
#define CLURIMG_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <variant>

namespace clurimg {

struct Rgb {
    std::uint8_t r, g, b;
};

using Color = std::variant<std::string, Rgb>;

struct Options {
    std::optional<Color> color;
    bool fullFill = false;
    int maxResize = 0;
};

// Return a PNG data URL, or std::nullopt if no pixels matched.
std::optional<std::string> recolor(const std::filesystem::path& source,
                                   const Options& options = {});

// Write a PNG and return true if pixels matched.
bool apply(const std::filesystem::path& source, const std::filesystem::path& destination,
           const Options& options = {});

std::optional<std::string> process(
    const std::filesystem::path& source, std::optional<Color> color = {},
    const std::function<void(const std::string&)>& callback = {});

void setDefaultColor(Color color);
void clearCache();

} // namespace clurimg

#endif
