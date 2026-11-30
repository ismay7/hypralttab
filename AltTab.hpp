#pragma once

#include "globals.hpp"

#include <hyprland/src/desktop/DesktopTypes.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/helpers/math/Math.hpp>
#include <hyprland/src/helpers/memory/Memory.hpp>
#include <hyprland/src/helpers/signal/Signal.hpp>
#include <hyprland/src/workspace/AbstractWorkspace.hpp>

#include <string>
#include <vector>

namespace Render {
    class ITexture;
}

namespace AltTab {
    // Entry kept while the overlay is open (stable list; no MRU reshuffle on Tab).
    struct SEntry {
        PHLWINDOWREF                        window;
        std::string                         title;
        std::string                         appID;
        Workspace::WorkspaceIDContainer     workspaceId = 0;
        // previewTexture reserved for a later screencopy pass (show_previews).
        SP<Render::ITexture> previewTexture;
        SP<Render::ITexture> icon;
        SP<Render::ITexture> titleTex;
        CBox                 hitBox; // monitor-local, updated each render
    };

    class CManager {
      public:
        void init();
        void destroy();
        void setPrecommitEvent(SP<Event::CEventBus::CCustomEvent> event);

        bool isOpen() const;
        void open();
        void close(bool commit);
        void next();
        void prev();
        void toggle();
        void cancel();
        void commit();
        void selectIndex(size_t index);

        // Hover: update selection from monitor-local pointer; returns true if over a slot.
        bool hoverAt(const Vector2D& local);
        // Click: select + commit if over a slot.
        bool clickAt(const Vector2D& local);

        size_t                           selectedIndex() const;
        PHLWINDOW                        selectedWindow() const;
        Workspace::WorkspaceIDContainer  selectedWorkspaceId() const;
        std::string                      selectedAddress() const;

        void onRender(PHLMONITOR monitor);
        void damage();

        const std::vector<SEntry>& entries() const;

      private:
        void rebuildList();
        void ensureIconsAndTitles();
        void scheduleRedraw();

        bool                   m_open = false;
        size_t                 m_selected = 0;
        std::vector<SEntry>    m_entries;
        PHLMONITORREF          m_monitor;
        SP<Event::CEventBus::CCustomEvent> m_precommit;

        CHyprSignalListener    m_renderHook;
        CHyprSignalListener    m_mouseMoveHook;
        CHyprSignalListener    m_mouseButtonHook;
        CHyprSignalListener    m_keyboardHook;
    };

    CManager& manager();
}
