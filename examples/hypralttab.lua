-- Optional starter module for hypralttab (not required to use the plugin).
--
-- Minimum install is: hyprpm enable hypralttab + ALT+Tab binds (see README).
-- This file adds plugin options, safe binds (no-op if the plugin is missing), and an optional
-- Grid Overview precommit hook for workspace slides.
--
-- Save as ~/.config/hypr/hypralttab.lua and add `require("hypralttab")` to hyprland.lua.
--
-- ALT + Tab / SHIFT + Tab   next / previous (MRU). Plugin: Alt release or click = commit, Esc = cancel.

local settings = {
    show_icons = true,
    show_titles = true,
    show_previews = false, -- reserved / no-op in MVP
    ignore_special = true, -- hide scratchpads / special:*
    icon_size = 64,
    padding = 20,
    gap = 16,
    title_max_width = 120,
    dim = true,
    dim_amount = 0.45,
    dim_blur = false,
    dim_blur_a = 1.0,
    panel_color = "rgba(1e1e2ecc)",
    panel_opacity = 1.0,
    panel_blur = false,
    panel_blur_a = 1.0,
    active_border = "rgba(ffffffff)",
    inactive_border = "rgba(ffffff44)",
    title_color = "rgba(ffffffee)",
    icon_theme = "", -- empty = hicolor only
}

-- plugin.hypralttab keys are unknown until the plugin is loaded and would abort the config
local function applyPluginConfig()
    if not (hl.plugin and hl.plugin.hypralttab) then
        return false
    end
    hl.config({ plugin = { hypralttab = settings } })
    return true
end

applyPluginConfig()

-- Optional: grid-aware workspace slide before focus (needs hyprland-grid-overview + its Lua module).
-- hl.on() only accepts known events — hypralttabprecommit exists after the plugin loads.
local altTabPrecommitBound = false
local function bindAltTabPrecommit()
    if altTabPrecommitBound then
        return true
    end
    local ok = pcall(function()
        hl.on("hypralttabprecommit", function(workspaceId)
            if GridOverview and GridOverview.prepareSlideTo and workspaceId then
                GridOverview.prepareSlideTo(workspaceId)
            end
        end)
    end)
    altTabPrecommitBound = ok
    return ok
end

bindAltTabPrecommit()

local function afterPluginsReady()
    applyPluginConfig()
    altTabPrecommitBound = false
    bindAltTabPrecommit()
end

hl.on("hyprland.start", function()
    afterPluginsReady()
    -- hyprpm reload is often async on start; retry once plugins are back
    hl.timer(function()
        afterPluginsReady()
    end, { timeout = 1500, type = "oneshot" })
end)

hl.on("config.reloaded", function()
    afterPluginsReady()
end)

-- Tab open/cycle is also handled in the plugin key hook. These binds are the public API /
-- fallback if the hook is unavailable.
local function altTab(action)
    local plug = hl.plugin and hl.plugin.hypralttab
    if plug and plug[action] then
        plug[action]()
    end
end

hl.bind("ALT + Tab", function() altTab("next") end)
hl.bind("ALT + SHIFT + Tab", function() altTab("prev") end)
