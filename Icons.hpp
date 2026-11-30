#pragma once

#include "globals.hpp"

#include <string>

namespace Render {
    class ITexture;
}

namespace AltTabIcons {
    // Resolve app icon from .desktop Icon= / StartupWMClass / class via icon theme.
    // Call while the renderer's GL context is current. nullptr if none found.
    SP<Render::ITexture> iconForAppID(const std::string& appID, const std::string& iconTheme);
}
