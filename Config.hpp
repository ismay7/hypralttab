#pragma once

#include "globals.hpp"

#include <hyprland/src/helpers/Color.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>

#include <string>

namespace AltTab::Config {
    void registerConfig();

    bool        showIcons();
    bool        showTitles();
    bool        showPreviews(); // reserved; MVP no-op
    bool        ignoreSpecial();
    bool        dim();
    int         iconSize();
    int         padding();
    int         gap();
    int         titleMaxWidth();
    float       dimAmount();
    CHyprColor  activeBorder();
    CHyprColor  inactiveBorder();
    CHyprColor  panelColor();
    CHyprColor  titleColor();
    std::string iconTheme();
}
