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
    bool        dimBlur();
    bool        panelBlur();
    int         iconSize();
    int         padding();
    int         gap();
    int         titleMaxWidth();
    float       dimAmount();
    float       dimBlurA();
    float       panelOpacity();
    float       panelBlurA();
    CHyprColor  activeBorder();
    CHyprColor  inactiveBorder();
    CHyprColor  panelColor(); // RGB from config; alpha already multiplied by panel_opacity
    CHyprColor  titleColor();
    std::string iconTheme();
}
