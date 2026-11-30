#include "Icons.hpp"

#include <hyprgraphics/image/Image.hpp>
#include <hyprland/src/render/Renderer.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {
    constexpr int ICON_RASTER = 256;

    std::string lower(std::string s) {
        std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    std::vector<std::string> dataDirs() {
        std::vector<std::string> dirs;
        const char*              home     = std::getenv("HOME");
        const char*              dataHome = std::getenv("XDG_DATA_HOME");
        dirs.emplace_back(dataHome && *dataHome ? std::string{dataHome} : std::string{home ? home : ""} + "/.local/share");

        const char*       dataDirsEnv = std::getenv("XDG_DATA_DIRS");
        std::stringstream all(dataDirsEnv && *dataDirsEnv ? dataDirsEnv : "/usr/local/share:/usr/share");
        for (std::string dir; std::getline(all, dir, ':');) {
            if (!dir.empty())
                dirs.emplace_back(dir);
        }
        return dirs;
    }

    struct SDesktopEntry {
        std::string icon;
    };

    struct SDesktopIndex {
        bool                                           built = false;
        std::unordered_map<std::string, SDesktopEntry> byWmClass, byFileName;
    };

    SDesktopIndex& desktopIndex() {
        static SDesktopIndex index;
        if (index.built)
            return index;
        index.built = true;

        for (const auto& base : dataDirs()) {
            std::error_code ec;
            const auto      applications = fs::path{base} / "applications";
            if (!fs::is_directory(applications, ec))
                continue;

            for (auto it = fs::recursive_directory_iterator(applications, fs::directory_options::skip_permission_denied, ec);
                 !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (!it->is_regular_file(ec) || it->path().extension() != ".desktop")
                    continue;

                std::ifstream file(it->path());
                std::string   icon, wmClass;
                bool          inEntry = false;
                for (std::string line; std::getline(file, line);) {
                    if (!line.empty() && line.front() == '[') {
                        inEntry = line == "[Desktop Entry]";
                        continue;
                    }
                    if (!inEntry)
                        continue;
                    if (line.starts_with("Icon="))
                        icon = line.substr(5);
                    else if (line.starts_with("StartupWMClass="))
                        wmClass = line.substr(15);
                }

                if (icon.empty())
                    continue;

                SDesktopEntry entry{.icon = icon};
                const auto    STEM = lower(it->path().stem().string());
                index.byFileName.try_emplace(STEM, entry);
                if (!wmClass.empty())
                    index.byWmClass.try_emplace(lower(wmClass), entry);
            }
        }
        return index;
    }

    std::string iconNameForAppID(const std::string& appID) {
        if (appID.empty())
            return "application-x-executable";

        const auto KEY = lower(appID);
        const auto& IDX = desktopIndex();
        if (const auto it = IDX.byWmClass.find(KEY); it != IDX.byWmClass.end())
            return it->second.icon;
        if (const auto it = IDX.byFileName.find(KEY); it != IDX.byFileName.end())
            return it->second.icon;

        // Strip reverse-DNS prefixes: org.foo.Bar → Bar, then try again as stem
        if (const auto pos = KEY.rfind('.'); pos != std::string::npos && pos + 1 < KEY.size()) {
            const auto stem = KEY.substr(pos + 1);
            if (const auto it = IDX.byFileName.find(stem); it != IDX.byFileName.end())
                return it->second.icon;
            return stem;
        }
        return KEY;
    }

    std::optional<std::string> findIconFile(const std::string& name, const std::string& iconTheme) {
        if (name.empty())
            return std::nullopt;

        std::error_code ec;
        if (name.front() == '/' && fs::is_regular_file(name, ec))
            return name;

        std::vector<std::string> themes;
        if (!iconTheme.empty())
            themes.push_back(iconTheme);
        themes.emplace_back("hicolor");

        static constexpr const char* SIZES[] = {"256x256", "128x128", "96x96", "64x64", "48x48", "32x32", "scalable"};
        static constexpr const char* CATS[]  = {"apps", "applications", "mimetypes", "places", "status", "devices"};

        for (const auto& theme : themes) {
            for (const auto& base : dataDirs()) {
                const auto themeRoot = fs::path{base} / "icons" / theme;
                for (const auto* size : SIZES) {
                    for (const auto* cat : CATS) {
                        for (const auto* ext : {".svg", ".png"}) {
                            const auto candidate = themeRoot / size / cat / (name + ext);
                            if (fs::is_regular_file(candidate, ec))
                                return candidate.string();
                        }
                    }
                }
            }
        }

        for (const auto& base : dataDirs()) {
            for (const auto* ext : {".svg", ".png"}) {
                const auto candidate = fs::path{base} / "pixmaps" / (name + ext);
                if (fs::is_regular_file(candidate, ec))
                    return candidate.string();
            }
        }
        return std::nullopt;
    }
}

SP<Render::ITexture> AltTabIcons::iconForAppID(const std::string& appID, const std::string& iconTheme) {
    static std::unordered_map<std::string, SP<Render::ITexture>> cache;

    const auto KEY = iconTheme + "\n" + appID;
    if (const auto it = cache.find(KEY); it != cache.end())
        return it->second;

    SP<Render::ITexture> texture;
    if (const auto FILE = findIconFile(iconNameForAppID(appID), iconTheme)) {
        Hyprgraphics::CImage image(*FILE, {ICON_RASTER, ICON_RASTER});
        if (image.success()) {
            if (const auto SURFACE = image.cairoSurface(); SURFACE && SURFACE->cairo())
                texture = g_pHyprRenderer->createTexture(SURFACE->cairo());
        }
    }

    // Generic fallback
    if (!texture) {
        if (const auto FILE = findIconFile("application-x-executable", iconTheme)) {
            Hyprgraphics::CImage image(*FILE, {ICON_RASTER, ICON_RASTER});
            if (image.success()) {
                if (const auto SURFACE = image.cairoSurface(); SURFACE && SURFACE->cairo())
                    texture = g_pHyprRenderer->createTexture(SURFACE->cairo());
            }
        }
    }

    cache.emplace(KEY, texture);
    return texture;
}
