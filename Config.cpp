#include "Config.hpp"

#include <algorithm>
#include <hyprland/src/config/values/types/BoolValue.hpp>
#include <hyprland/src/config/values/types/ColorValue.hpp>
#include <hyprland/src/config/values/types/FloatValue.hpp>
#include <hyprland/src/config/values/types/IntValue.hpp>
#include <hyprland/src/config/values/types/StringValue.hpp>

namespace AltTab::Config {
    namespace {
        SP<::Config::Values::CBoolValue>   g_showIcons;
        SP<::Config::Values::CBoolValue>   g_showTitles;
        SP<::Config::Values::CBoolValue>   g_showPreviews;
        SP<::Config::Values::CBoolValue>   g_ignoreSpecial;
        SP<::Config::Values::CBoolValue>   g_dim;
        SP<::Config::Values::CBoolValue>   g_dimBlur;
        SP<::Config::Values::CBoolValue>   g_panelBlur;
        SP<::Config::Values::CIntValue>    g_iconSize;
        SP<::Config::Values::CIntValue>    g_padding;
        SP<::Config::Values::CIntValue>    g_gap;
        SP<::Config::Values::CIntValue>    g_titleMaxWidth;
        SP<::Config::Values::CFloatValue>  g_dimAmount;
        SP<::Config::Values::CFloatValue>  g_dimBlurA;
        SP<::Config::Values::CFloatValue>  g_panelOpacity;
        SP<::Config::Values::CFloatValue>  g_panelBlurA;
        SP<::Config::Values::CColorValue>  g_activeBorder;
        SP<::Config::Values::CColorValue>  g_inactiveBorder;
        SP<::Config::Values::CColorValue>  g_panelColor;
        SP<::Config::Values::CColorValue>  g_titleColor;
        SP<::Config::Values::CStringValue> g_iconTheme;
    }

    void registerConfig() {
        using namespace ::Config::Values;

        g_showIcons = makeShared<CBoolValue>("plugin:hypralttab:show_icons", "draw app icons in the switcher", true);
        g_showTitles =
            makeShared<CBoolValue>("plugin:hypralttab:show_titles", "draw window titles under icons (ellipsis when too long)", true);
        g_showPreviews = makeShared<CBoolValue>("plugin:hypralttab:show_previews", "window previews (not implemented in MVP)", false);
        g_ignoreSpecial =
            makeShared<CBoolValue>("plugin:hypralttab:ignore_special", "hide scratchpads / special workspaces", true);
        g_dim = makeShared<CBoolValue>("plugin:hypralttab:dim", "dim the monitor behind the switcher", true);
        g_dimBlur =
            makeShared<CBoolValue>("plugin:hypralttab:dim_blur", "live-blur the desktop under the dim overlay", false);
        g_panelBlur =
            makeShared<CBoolValue>("plugin:hypralttab:panel_blur", "live-blur the desktop under the panel", false);
        g_iconSize =
            makeShared<CIntValue>("plugin:hypralttab:icon_size", "icon size in layout px", 64, SIntValueOptions{.min = 16, .max = 256});
        g_padding =
            makeShared<CIntValue>("plugin:hypralttab:padding", "panel inner padding in layout px", 20, SIntValueOptions{.min = 0, .max = 128});
        g_gap = makeShared<CIntValue>("plugin:hypralttab:gap", "gap between entries in layout px", 16, SIntValueOptions{.min = 0, .max = 128});
        g_titleMaxWidth = makeShared<CIntValue>("plugin:hypralttab:title_max_width", "max title width in layout px (ellipsis)", 120,
                                                SIntValueOptions{.min = 32, .max = 800});
        g_dimAmount =
            makeShared<CFloatValue>("plugin:hypralttab:dim_amount", "dim overlay opacity", 0.45F, SFloatValueOptions{.min = 0.F, .max = 1.F});
        g_dimBlurA = makeShared<CFloatValue>("plugin:hypralttab:dim_blur_a", "blur strength (blurA) for the dim overlay", 1.F,
                                             SFloatValueOptions{.min = 0.F, .max = 1.F});
        g_panelOpacity = makeShared<CFloatValue>("plugin:hypralttab:panel_opacity", "multiplier on panel_color alpha", 1.F,
                                                 SFloatValueOptions{.min = 0.F, .max = 1.F});
        g_panelBlurA = makeShared<CFloatValue>("plugin:hypralttab:panel_blur_a", "blur strength (blurA) for the panel", 1.F,
                                               SFloatValueOptions{.min = 0.F, .max = 1.F});
        // ARGB defaults
        g_activeBorder   = makeShared<CColorValue>("plugin:hypralttab:active_border", "border around the selected entry", 0xFFFFFFFF);
        g_inactiveBorder = makeShared<CColorValue>("plugin:hypralttab:inactive_border", "border around inactive entries", 0x44FFFFFF);
        g_panelColor     = makeShared<CColorValue>("plugin:hypralttab:panel_color", "switcher panel background", 0xCC1E1E2E);
        g_titleColor     = makeShared<CColorValue>("plugin:hypralttab:title_color", "title text colour", 0xEEFFFFFF);
        g_iconTheme      = makeShared<CStringValue>("plugin:hypralttab:icon_theme", "icon theme before hicolor; empty = hicolor only",
                                                    Hyprlang::STRING{""});

        for (const auto& value : std::initializer_list<SP<::Config::Values::IValue>>{
                 g_showIcons, g_showTitles, g_showPreviews, g_ignoreSpecial, g_dim, g_dimBlur, g_panelBlur, g_iconSize, g_padding, g_gap,
                 g_titleMaxWidth, g_dimAmount, g_dimBlurA, g_panelOpacity, g_panelBlurA, g_activeBorder, g_inactiveBorder, g_panelColor,
                 g_titleColor, g_iconTheme}) {
            HyprlandAPI::addConfigValueV2(PHANDLE, value);
        }
        // Do not call reloadConfig() here: loading the plugin via hyprctl while holding the
        // IPC lock can deadlock. hyprpm reload / hyprctl reload after enable is enough.
    }

    bool        showIcons() { return g_showIcons && g_showIcons->value(); }
    bool        showTitles() { return g_showTitles && g_showTitles->value(); }
    bool        showPreviews() { return g_showPreviews && g_showPreviews->value(); }
    bool        ignoreSpecial() { return !g_ignoreSpecial || g_ignoreSpecial->value(); }
    bool        dim() { return g_dim && g_dim->value(); }
    bool        dimBlur() { return g_dimBlur && g_dimBlur->value(); }
    bool        panelBlur() { return g_panelBlur && g_panelBlur->value(); }
    int         iconSize() { return g_iconSize ? sc<int>(g_iconSize->value()) : 64; }
    int         padding() { return g_padding ? sc<int>(g_padding->value()) : 20; }
    int         gap() { return g_gap ? sc<int>(g_gap->value()) : 16; }
    int         titleMaxWidth() { return g_titleMaxWidth ? sc<int>(g_titleMaxWidth->value()) : 120; }
    float       dimAmount() { return g_dimAmount ? sc<float>(g_dimAmount->value()) : 0.45F; }
    float       dimBlurA() { return g_dimBlurA ? sc<float>(g_dimBlurA->value()) : 1.F; }
    float       panelOpacity() { return g_panelOpacity ? sc<float>(g_panelOpacity->value()) : 1.F; }
    float       panelBlurA() { return g_panelBlurA ? sc<float>(g_panelBlurA->value()) : 1.F; }
    CHyprColor  activeBorder() { return CHyprColor{sc<uint64_t>(g_activeBorder ? g_activeBorder->value() : 0xFFFFFFFF)}; }
    CHyprColor  inactiveBorder() { return CHyprColor{sc<uint64_t>(g_inactiveBorder ? g_inactiveBorder->value() : 0x44FFFFFF)}; }
    CHyprColor  panelColor() {
        CHyprColor c{sc<uint64_t>(g_panelColor ? g_panelColor->value() : 0xCC1E1E2E)};
        return c.modifyA(std::clamp(sc<float>(c.a) * panelOpacity(), 0.F, 1.F));
    }
    CHyprColor  titleColor() { return CHyprColor{sc<uint64_t>(g_titleColor ? g_titleColor->value() : 0xEEFFFFFF)}; }
    std::string iconTheme() { return g_iconTheme ? std::string{g_iconTheme->value()} : ""; }
}
