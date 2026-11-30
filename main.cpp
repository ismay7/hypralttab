#define WLR_USE_UNSTABLE

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/ipc/s1/S1.hpp>
#include <hyprland/src/plugins/PluginAPI.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/version.h>

#include <format>

#include "AltTab.hpp"
#include "Config.hpp"
#include "globals.hpp"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

namespace {
    SP<IPC::Socket1::SCommand> g_selectedCmd;

    SDispatchResult onDispatcher(const std::string& arg) {
        auto& mgr = AltTab::manager();
        if (arg == "next" || arg.empty()) {
            mgr.next();
            return {};
        }
        if (arg == "prev") {
            mgr.prev();
            return {};
        }
        if (arg == "commit") {
            mgr.commit();
            return {};
        }
        if (arg == "cancel") {
            mgr.cancel();
            return {};
        }
        if (arg == "toggle") {
            mgr.toggle();
            return {};
        }
        if (arg == "open") {
            mgr.open();
            return {};
        }
        return {.success = false, .error = "expected next|prev|commit|cancel|toggle|open"};
    }

    // hl.plugin.hypralttab.selected() → { open, address, workspace, index } or nil fields when closed
    int selectedLua(lua_State* L) {
        auto& mgr = AltTab::manager();
        lua_createtable(L, 0, 4);
        lua_pushboolean(L, mgr.isOpen());
        lua_setfield(L, -2, "open");
        if (!mgr.isOpen()) {
            lua_pushnil(L);
            lua_setfield(L, -2, "address");
            lua_pushnil(L);
            lua_setfield(L, -2, "workspace");
            lua_pushnil(L);
            lua_setfield(L, -2, "index");
            return 1;
        }
        lua_pushstring(L, mgr.selectedAddress().c_str());
        lua_setfield(L, -2, "address");
        lua_pushinteger(L, sc<lua_Integer>(mgr.selectedWorkspaceId()));
        lua_setfield(L, -2, "workspace");
        lua_pushinteger(L, sc<lua_Integer>(mgr.selectedIndex()));
        lua_setfield(L, -2, "index");
        return 1;
    }

    int isOpenLua(lua_State* L) {
        lua_pushboolean(L, AltTab::manager().isOpen());
        return 1;
    }

    int dispatchLua(lua_State* L, const char* arg) {
        const auto result = onDispatcher(arg);
        if (!result.success)
            return luaL_error(L, "hypralttab: %s", result.error.c_str());
        return 0;
    }

    int nextLua(lua_State* L) {
        return dispatchLua(L, "next");
    }
    int prevLua(lua_State* L) {
        return dispatchLua(L, "prev");
    }
    int commitLua(lua_State* L) {
        return dispatchLua(L, "commit");
    }
    int cancelLua(lua_State* L) {
        return dispatchLua(L, "cancel");
    }
    int toggleLua(lua_State* L) {
        return dispatchLua(L, "toggle");
    }
    int openLua(lua_State* L) {
        return dispatchLua(L, "open");
    }
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    PHANDLE = handle;

    const auto VERSION = HyprlandAPI::getHyprlandVersion(handle);
    if (VERSION.hash != GIT_COMMIT_HASH) {
        HyprlandAPI::addNotification(handle, "[hypralttab] Mismatched Hyprland version; built for a different commit",
                                     CHyprColor{1.0, 0.2, 0.2, 1.0}, 5000);
    }

    AltTab::Config::registerConfig();
    AltTab::manager().init();

    auto precommit = makeShared<Event::CEventBus::CCustomEvent>(
        "hypralttabprecommit", std::vector<Event::CEventBus::CCustomEvent::eType>{Event::CEventBus::CCustomEvent::TYPE_INT});
    (void)HyprlandAPI::addEvent(handle, precommit);
    AltTab::manager().setPrecommitEvent(precommit);

    HyprlandAPI::addDispatcherV2(handle, "hypralttab", onDispatcher);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "selected", selectedLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "is_open", isOpenLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "next", nextLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "prev", prevLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "commit", commitLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "cancel", cancelLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "toggle", toggleLua);
    HyprlandAPI::addLuaFunction(handle, "hypralttab", "open", openLua);

    g_selectedCmd = HyprlandAPI::registerHyprCtlCommand(handle, IPC::Socket1::SCommand{
        .name    = "hypralttabselected",
        .match   = IPC::Socket1::COMMAND_MATCH_EXACT,
        .handler = [](const IPC::Socket1::SRequest& req) -> IPC::Socket1::SResponse {
            auto& mgr = AltTab::manager();
            if (req.format == IPC::Socket1::FORMAT_JSON) {
                if (!mgr.isOpen())
                    return std::string{R"({"open":false})"};
                return std::format(R"({{"open":true,"address":"{}","workspace":{},"index":{}}})", mgr.selectedAddress(),
                                   mgr.selectedWorkspaceId(), mgr.selectedIndex());
            }
            if (!mgr.isOpen())
                return std::string{"closed"};
            return std::format("open address:{} workspace:{} index:{}", mgr.selectedAddress(), mgr.selectedWorkspaceId(),
                               mgr.selectedIndex());
        },
    });

    return {"hypralttab", "macOS-like Alt+Tab switcher (icons-first)", "maxg", "0.1.0"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    AltTab::manager().destroy();
    if (g_pHyprRenderer)
        Render::IHyprRenderer::currentPass(g_pHyprRenderer->context()).removeAllOfType("CAltTabOverlayPassElement");
    g_selectedCmd.reset();
}
