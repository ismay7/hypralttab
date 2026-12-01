# hypralttab

macOS-style **Alt+Tab** for [Hyprland](https://hypr.land): centered overlay, MRU window list, app icons, optional titles with ellipsis. Scratchpads / `special:*` are hidden by default.

Window previews are reserved in the entry model and config (`show_previews`) but **not implemented** in the MVP.

## Requirements

- Hyprland **0.57.2** (commit `11cbc6c…`)
- Config is **Lua only** (`hyprland.lua`)
- `hyprpm`, build deps: `hyprland` headers, `pangocairo`, `pixman`, `wayland`, `lua`

## Install

```bash
hyprpm add https://github.com/ismay7/hypralttab
hyprpm update
hyprpm enable hypralttab
hyprpm reload
```

Load enabled plugins when Hyprland starts (`hyprland.lua`):

```lua
hl.on("hyprland.start", function()
    hl.exec_cmd("hyprpm reload")
end)
```

Or from a local clone:

```bash
hyprpm add /path/to/hypralttab
hyprpm enable hypralttab
```

### Binds (required)

The plugin registers no keybinds. Until you bind something, Alt+Tab does nothing from the keyboard:

```lua
hl.bind("ALT + Tab", function()
    if hl.plugin and hl.plugin.hypralttab then
        hl.plugin.hypralttab.next()
    end
end)

hl.bind("ALT + SHIFT + Tab", function()
    if hl.plugin and hl.plugin.hypralttab then
        hl.plugin.hypralttab.prev()
    end
end)
```

While the overlay is open the plugin itself: **Alt release** or **click** → commit, **Escape** → cancel, **hover** → select.

### Optional: starter module

For plugin options, safe binds, and an optional [Grid Overview](https://github.com/ismay7/hyprland-grid-overview) precommit hook (workspace slides), copy [examples/hypralttab.lua](examples/hypralttab.lua) to `~/.config/hypr/hypralttab.lua` and require it from `hyprland.lua`:

```lua
require("hypralttab")
```

Tweak the `settings` table in that file. Plugin keys are applied only once `hl.plugin.hypralttab` exists (same pattern as the gridoverview starter).

## Dispatchers

| Command | Effect |
|---------|--------|
| `hypralttab next` | Open (if closed) or select next |
| `hypralttab prev` | Open or select previous |
| `hypralttab commit` | Focus selected window and close |
| `hypralttab cancel` | Close without focusing |
| `hypralttab toggle` | Open / cancel |
| `hypralttab open` | Open without advancing |

Query selection: `hyprctl -j hypralttabselected` or Lua `hl.plugin.hypralttab.selected()`.

Lua helpers: `hl.plugin.hypralttab.next|prev|commit|cancel|toggle|open|selected|is_open`.

### Grid Overview (optional)

Before focus, the plugin emits `hypralttabprecommit` with the target workspace id. The starter module wires that to `GridOverview.prepareSlideTo` when gridoverview is loaded:

```lua
hl.on("hypralttabprecommit", function(workspaceId)
    if GridOverview and GridOverview.prepareSlideTo and workspaceId then
        GridOverview.prepareSlideTo(workspaceId)
    end
end)
```

(`hl.on` only accepts the event after the plugin is loaded — the starter retries on start / reload.)

## Config (`plugin:hypralttab`)

| Key | Default | Notes |
|-----|---------|-------|
| `show_icons` | `true` | App icons |
| `show_titles` | `true` | Titles under icons (ellipsis) |
| `show_previews` | `false` | Reserved; no-op in MVP |
| `ignore_special` | `true` | Hide scratchpads |
| `icon_size` | `64` | Layout px |
| `padding` | `20` | Panel padding |
| `gap` | `16` | Gap between entries |
| `title_max_width` | `120` | Ellipsis width |
| `dim` | `true` | Dim behind panel |
| `dim_amount` | `0.45` | Dim opacity (0–1) |
| `dim_blur` | `false` | Live-blur desktop under dim |
| `dim_blur_a` | `1.0` | Dim blur strength (`blurA`) |
| `panel_color` | `0xCC1E1E2E` | Panel background (ARGB) |
| `panel_opacity` | `1.0` | Multiplier on `panel_color` alpha |
| `panel_blur` | `false` | Live-blur desktop under panel |
| `panel_blur_a` | `1.0` | Panel blur strength (`blurA`) |
| `active_border` / `inactive_border` | … | ARGB colours |
| `title_color` | … | ARGB colour |
| `icon_theme` | `""` | Theme before `hicolor` |

Example (inline, if you skip the starter module):

```lua
if hl.plugin and hl.plugin.hypralttab then
  hl.config({
    plugin = {
      hypralttab = {
        dim_amount = 0.35,
        panel_opacity = 0.70,
        panel_blur = true,
      },
    },
  })
end
```

## License

GPL-3.0-or-later
