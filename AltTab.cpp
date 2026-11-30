#include "AltTab.hpp"
#include "Config.hpp"
#include "Icons.hpp"
#include "OverlayPassElement.hpp"

#include <hyprland/src/Compositor.hpp>
#include <hyprland/src/config/shared/complex/ComplexDataTypes.hpp>
#include <hyprland/src/desktop/history/WindowHistoryTracker.hpp>
#include <hyprland/src/desktop/state/FocusState.hpp>
#include <hyprland/src/desktop/view/window/Window.hpp>
#include <hyprland/src/devices/IKeyboard.hpp>
#include <hyprland/src/devices/IPointer.hpp>
#include <hyprland/src/event/EventBus.hpp>
#include <hyprland/src/managers/input/InputManager.hpp>
#include <hyprland/src/output/Monitor.hpp>
#include <hyprland/src/render/OpenGL.hpp>
#include <hyprland/src/render/Renderer.hpp>
#include <hyprland/src/render/pass/BorderPassElement.hpp>
#include <hyprland/src/render/pass/RectPassElement.hpp>
#include <hyprland/src/render/pass/TexPassElement.hpp>
#include <hyprland/src/workspace/HLWorkspace.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <linux/input-event-codes.h>

namespace AltTab {
    namespace {
        CManager g_manager;

        bool entryValid(const SEntry& e) {
            const auto w = e.window.lock();
            return w && w->mapped() && !w->isHidden();
        }

        Workspace::WorkspaceIDContainer workspaceIdOf(PHLWINDOW w) {
            if (!w || !w->m_workspace)
                return 0;
            return w->m_workspace->numberedID().value_or(0);
        }
    }

    CManager& manager() {
        return g_manager;
    }

    void CManager::setPrecommitEvent(SP<Event::CEventBus::CCustomEvent> event) {
        m_precommit = std::move(event);
    }

    void CManager::init() {
        m_renderHook = Event::bus()->m_events.render.stage.listen([this](Event::SRenderStageEvent ev) {
            if (!m_open || ev.stage != RENDER_LAST_MOMENT || !ev.context)
                return;
            const auto mon = m_monitor.lock();
            if (!mon || ev.monitor != mon)
                return;
            onRender(mon, ev.context->get());
        });

        m_mouseMoveHook = Event::bus()->m_events.input.mouse.move.listen([this](Vector2D, Event::SCallbackInfo& info) {
            if (!m_open)
                return;
            // Modal: stop client pointer / follow_mouse while the switcher is up.
            info.cancelled = true;
            const auto mon = m_monitor.lock();
            if (!mon)
                return;
            const auto cursor = g_pInputManager->getMouseCoordsInternal();
            const Vector2D local = cursor - mon->m_position;
            if (hoverAt(local))
                scheduleRedraw();
        });

        m_mouseButtonHook = Event::bus()->m_events.input.mouse.button.listen([this](IPointer::SButtonEvent event, Event::SCallbackInfo& info) {
            if (!m_open || event.state != WL_POINTER_BUTTON_STATE_PRESSED)
                return;
            info.cancelled = true;
            const auto mon = m_monitor.lock();
            if (!mon)
                return;
            const auto cursor = g_pInputManager->getMouseCoordsInternal();
            const Vector2D local = cursor - mon->m_position;
            if (!clickAt(local))
                cancel();
        });

        m_mouseAxisHook = Event::bus()->m_events.input.mouse.axis.listen([this](IPointer::SAxisEvent, Event::SCallbackInfo& info) {
            if (!m_open)
                return;
            info.cancelled = true;
        });

        m_keyboardHook = Event::bus()->m_events.input.keyboard.key.listen([this](IKeyboard::SKeyEvent event, Event::SCallbackInfo& info) {
            // EventBus runs *before* keybinds: cancel + handle here so Lua binds don't double-fire
            // and open/cycle share one path (press, not release).
            if (event.state == WL_KEYBOARD_KEY_STATE_PRESSED && event.keycode == KEY_TAB && g_pInputManager) {
                const auto mods = g_pInputManager->getModsFromAllKBs();
                if (mods & Input::HL_MODIFIER_ALT) {
                    info.cancelled = true;
                    if (!m_open)
                        open();
                    else if (mods & Input::HL_MODIFIER_SHIFT)
                        prev();
                    else
                        next();
                    return;
                }
            }

            if (!m_open)
                return;

            info.cancelled = true;

            if (event.state == WL_KEYBOARD_KEY_STATE_PRESSED && event.keycode == KEY_ESC) {
                cancel();
                return;
            }

            // Alt release confirms selection (macOS-style).
            if (event.state == WL_KEYBOARD_KEY_STATE_RELEASED && (event.keycode == KEY_LEFTALT || event.keycode == KEY_RIGHTALT))
                commit();
        });
    }

    void CManager::destroy() {
        close(false);
        m_renderHook.reset();
        m_mouseMoveHook.reset();
        m_mouseButtonHook.reset();
        m_mouseAxisHook.reset();
        m_keyboardHook.reset();
        m_openFlashHook.reset();
        m_entries.clear();
    }

    bool CManager::isOpen() const {
        return m_open;
    }

    void CManager::rebuildList() {
        m_entries.clear();

        const auto& HISTORY = Desktop::History::windowTracker()->fullHistory();
        // History is old → new; we want MRU first (newest first).
        for (auto it = HISTORY.rbegin(); it != HISTORY.rend(); ++it) {
            const auto w = it->lock();
            if (!w || !w->mapped() || w->isHidden())
                continue;
            if (Config::ignoreSpecial() && w->onSpecialWorkspace())
                continue;

            SEntry e;
            e.window      = w;
            e.title       = w->metadata().title();
            e.appID       = w->metadata().appID();
            e.workspaceId = workspaceIdOf(w);
            // previewTexture: TODO screencopy / unsuspend when show_previews is implemented
            m_entries.emplace_back(std::move(e));
        }
    }

    void CManager::open() {
        if (m_open)
            return;

        rebuildList();
        if (m_entries.empty())
            return;

        m_monitor = Desktop::focusState()->monitor();
        if (!m_monitor)
            return;

        // Start on the second-most-recent (typical Alt+Tab), or first if only one.
        m_selected           = m_entries.size() > 1 ? 1 : 0;
        m_panelBox           = {};
        m_openingFullDamage  = true;
        m_open               = true;
        scheduleRedrawFull();
    }

    void CManager::close(bool /*commit*/) {
        if (!m_open)
            return;
        m_open              = false;
        m_openingFullDamage = false;
        m_openFlashHook.reset();
        scheduleRedrawFull();
        m_entries.clear();
        m_selected = 0;
        m_panelBox = {};
    }

    void CManager::next() {
        if (!m_open) {
            open();
            return;
        }
        if (m_entries.empty())
            return;
        m_selected = (m_selected + 1) % m_entries.size();
        scheduleRedraw();
    }

    void CManager::prev() {
        if (!m_open) {
            open();
            if (m_entries.size() > 1)
                m_selected = m_entries.size() - 1;
            scheduleRedraw();
            return;
        }
        if (m_entries.empty())
            return;
        m_selected = (m_selected + m_entries.size() - 1) % m_entries.size();
        scheduleRedraw();
    }

    void CManager::toggle() {
        if (m_open)
            cancel();
        else
            open();
    }

    void CManager::cancel() {
        close(false);
    }

    void CManager::commit() {
        if (!m_open) {
            return;
        }

        const auto w = selectedWindow();
        const auto wsId = selectedWorkspaceId();
        close(true);
        if (!w)
            return;

        // Grid-aware slide: event for Lua listeners + direct eval so it still works after
        // plugin hot-reload (hl.on("hypralttabprecommit") often never re-binds).
        if (m_precommit)
            (void)m_precommit->emit({sc<int>(wsId)});
        if (wsId != 0) {
            HyprlandAPI::invokeHyprctlCommand(
                "eval", std::format("if GridOverview and GridOverview.prepareSlideTo then GridOverview.prepareSlideTo({}) end", wsId));
        }

        Desktop::focusState()->fullWindowFocus(w, Desktop::FOCUS_REASON_KEYBIND);
    }

    void CManager::selectIndex(size_t index) {
        if (index >= m_entries.size())
            return;
        m_selected = index;
        scheduleRedraw();
    }

    bool CManager::hoverAt(const Vector2D& local) {
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].hitBox.containsPoint(local)) {
                if (m_selected != i) {
                    m_selected = i;
                    return true;
                }
                return false;
            }
        }
        return false;
    }

    bool CManager::clickAt(const Vector2D& local) {
        for (size_t i = 0; i < m_entries.size(); ++i) {
            if (m_entries[i].hitBox.containsPoint(local)) {
                m_selected = i;
                commit();
                return true;
            }
        }
        return false;
    }

    size_t CManager::selectedIndex() const {
        return m_selected;
    }

    PHLWINDOW CManager::selectedWindow() const {
        if (m_selected >= m_entries.size())
            return nullptr;
        return m_entries[m_selected].window.lock();
    }

    Workspace::WorkspaceIDContainer CManager::selectedWorkspaceId() const {
        if (m_selected >= m_entries.size())
            return 0;
        return m_entries[m_selected].workspaceId;
    }

    std::string CManager::selectedAddress() const {
        const auto w = selectedWindow();
        if (!w)
            return "";
        return std::format("0x{:x}", rc<uintptr_t>(w.get()));
    }

    const std::vector<SEntry>& CManager::entries() const {
        return m_entries;
    }

    void CManager::scheduleRedraw() {
        damagePanel();
        if (const auto mon = m_monitor.lock())
            mon->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_DAMAGE);
    }

    void CManager::scheduleRedrawFull() {
        damage();
        const auto mon = m_monitor.lock();
        if (!mon)
            return;
        // AQ_SCHEDULE_DAMAGE alone can be skipped under VFR when the damage ring
        // reports no *new* region (common right after a full-screen frame). NEEDS_FRAME
        // forces the first overlay paint so the panel shows on the opening Tab.
        mon->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_NEEDS_FRAME);
        mon->scheduleFrame(Aquamarine::IOutput::AQ_SCHEDULE_DAMAGE);
    }

    void CManager::damage() {
        const auto mon = m_monitor.lock();
        if (!mon)
            return;
        // Prefer an explicit monitor box: damageMonitor's INT16_MAX sentinel sometimes
        // fails to dirty the ring when it is already "full".
        g_pHyprRenderer->damageBox(CBox{mon->m_position, mon->m_size});
        g_pHyprRenderer->damageMonitor(mon);
    }

    void CManager::damagePanel() {
        const auto mon = m_monitor.lock();
        if (!mon)
            return;
        if (m_panelBox.empty()) {
            damage();
            return;
        }
        // damageBox expects global layout coords. Expand a bit for borders / live blur bleed.
        CBox box = m_panelBox.copy().translate(mon->m_position).expand(48);
        g_pHyprRenderer->damageBox(box);
    }

    void CManager::ensureIconsAndTitles() {
        const auto theme    = Config::iconTheme();
        const auto titleCol = Config::titleColor();
        // renderText sizes are framebuffer pixels — multiply by monitor scale (HiDPI), else glyphs
        // look soft next to scale-correct icons.
        const float scale   = m_monitor ? std::max(0.01F, sc<float>(m_monitor->m_scale)) : 1.F;
        const int   titlePt = std::max(1, sc<int>(std::lround(13.0 * scale)));
        const int   titleW  = std::max(1, sc<int>(std::lround(Config::titleMaxWidth() * scale)));

        for (auto& e : m_entries) {
            if (!entryValid(e))
                continue;
            if (Config::showIcons() && !e.icon)
                e.icon = AltTabIcons::iconForAppID(e.appID, theme);
            if (Config::showTitles() && !e.titleTex && !e.title.empty())
                e.titleTex = g_pHyprRenderer->renderText(e.title, titleCol, titlePt, false, "", titleW, 600);
        }
    }

    void CManager::onRender(PHLMONITOR monitor, Render::CRenderContext& ctx) {
        if (!m_open || !monitor)
            return;

        // Drop dead entries without reshuffling selection more than needed.
        std::erase_if(m_entries, [](const SEntry& e) { return !entryValid(e); });
        if (m_entries.empty()) {
            close(false);
            return;
        }
        if (m_selected >= m_entries.size())
            m_selected = m_entries.size() - 1;

        ensureIconsAndTitles();

        // Hit boxes in layout (logical) coords — cursor is logical. Drawing scales by m_scale.
        const int  iconSize = Config::iconSize();
        const int  padding  = Config::padding();
        const int  gap      = Config::gap();
        const bool titles   = Config::showTitles();
        const int  titleH   = titles ? 18 : 0;
        const int  slotW    = std::max(iconSize, Config::titleMaxWidth()) + 12;
        const int  slotH    = iconSize + (titles ? titleH + 8 : 0) + 12;
        const int  count    = sc<int>(m_entries.size());
        const int  panelW   = padding * 2 + count * slotW + std::max(0, count - 1) * gap;
        const int  panelH   = padding * 2 + slotH;
        const double panelX = (monitor->m_size.x - panelW) * 0.5;
        const double panelY = (monitor->m_size.y - panelH) * 0.5;
        m_panelBox = CBox{{panelX, panelY}, {panelW, panelH}};
        for (int i = 0; i < count; ++i) {
            const double slotX = panelX + padding + i * (slotW + gap);
            const double slotY = panelY + padding;
            m_entries[sc<size_t>(i)].hitBox = CBox{{slotX, slotY}, {slotW, slotH}};
        }

        auto& pass = Render::IHyprRenderer::currentPass(ctx);
        pass.removeAllOfType("CAltTabOverlayPassElement");
        pass.add(makeUnique<CAltTabOverlayPassElement>());
    }
}

// drawCustom() only paints elements *returned* from draw() — not ones pushed onto currentPass.
std::vector<UP<IPassElement>> CAltTabOverlayPassElement::draw(Render::CRenderContext& ctx) {
    auto& mgr = AltTab::manager();
    if (!mgr.isOpen())
        return {};

    const auto mon = Desktop::focusState()->monitor();
    if (!mon)
        return {};

    const auto& entries = mgr.entries();
    if (entries.empty())
        return {};

    // Pass elements are drawn in framebuffer/pixel space (see window render: box.scale(m_scale)).
    // CRectPassElement does not enable blending itself. After opaque windows / HW cursor,
    // GL_BLEND is often off; a translucent black rect then replaces the FB (full black).
    // Toggle off→on so setCapStatus cannot early-return on a stale m_capStatus==true.
    // Draw dim/panel immediately here so blend cannot be lost before deferred children.
    auto forceBlendOn = [] {
        if (!g_pHyprRenderer)
            return;
        g_pHyprRenderer->blend(false);
        g_pHyprRenderer->blend(true);
    };
    forceBlendOn();

    const float s        = std::max(0.01F, sc<float>(mon->m_scale));
    const int   iconSize = AltTab::Config::iconSize();
    const int   padding  = AltTab::Config::padding();
    const int   gap      = AltTab::Config::gap();
    const bool  titles   = AltTab::Config::showTitles();
    const bool  icons    = AltTab::Config::showIcons();
    const int   slotW    = std::max(iconSize, AltTab::Config::titleMaxWidth()) + 12;
    const int   count    = sc<int>(entries.size());
    const int   panelW   = padding * 2 + count * slotW + std::max(0, count - 1) * gap;
    const int   panelH   = padding * 2 + (iconSize + (titles ? 26 : 0) + 12);

    const Vector2D monPx  = mon->m_transformedSize;
    const double   panelX = (mon->m_size.x - panelW) * 0.5;
    const double   panelY = (mon->m_size.y - panelH) * 0.5;
    const CRegion& damage = ctx.m_data.damage;

    auto pxBox = [s](double x, double y, double w, double h) {
        return CBox{{x * s, y * s}, {w * s, h * s}}.round();
    };

    std::vector<UP<IPassElement>> out;
    out.reserve(sc<size_t>(4 + count * 4));

    if (AltTab::Config::dim()) {
        CRectPassElement::SRectData dim;
        dim.box   = CBox{{0, 0}, monPx};
        dim.color = Colors::BLACK.modifyA(std::clamp(AltTab::Config::dimAmount(), 0.F, 1.F));
        if (AltTab::Config::dimBlur()) {
            dim.blur  = true;
            dim.xray  = false;
            dim.blurA = std::clamp(AltTab::Config::dimBlurA(), 0.F, 1.F);
        }
        forceBlendOn();
        g_pHyprRenderer->draw(ctx, dim, damage);
    }

    {
        CRectPassElement::SRectData panel;
        panel.box   = pxBox(panelX, panelY, panelW, panelH);
        panel.color = AltTab::Config::panelColor();
        panel.round = std::max(1, sc<int>(std::lround(16 * s)));
        if (AltTab::Config::panelBlur()) {
            panel.blur  = true;
            panel.xray  = false;
            panel.blurA = std::clamp(AltTab::Config::panelBlurA(), 0.F, 1.F);
        }
        forceBlendOn();
        g_pHyprRenderer->draw(ctx, panel, damage);
    }

    forceBlendOn();

    for (int i = 0; i < count; ++i) {
        const auto& entry = entries[sc<size_t>(i)];
        const CBox  slotL = entry.hitBox.width > 0 ? entry.hitBox :
                                                       CBox{Vector2D{panelX + padding + i * (slotW + gap), panelY + padding},
                                                            Vector2D{sc<double>(slotW), sc<double>(panelH) - 2.0 * padding}};
        const CBox  slot  = pxBox(slotL.x, slotL.y, slotL.w, slotL.h);
        const bool  active = sc<size_t>(i) == mgr.selectedIndex();
        const int   round  = std::max(1, sc<int>(std::lround(12 * s)));

        {
            CRectPassElement::SRectData plate;
            plate.box   = slot;
            plate.color = active ? CHyprColor{1.F, 1.F, 1.F, 0.12F} : CHyprColor{1.F, 1.F, 1.F, 0.04F};
            plate.round = round;
            out.emplace_back(makeUnique<CRectPassElement>(plate));
        }

        {
            Config::CGradientValueData gradient;
            gradient.m_colors = {active ? AltTab::Config::activeBorder() : AltTab::Config::inactiveBorder()};
            gradient.updateColorsOk();
            out.emplace_back(makeUnique<CBorderPassElement>(CBorderPassElement::SBorderData{
                .box        = slot,
                .grad1      = gradient,
                .round      = round,
                .borderSize = std::max(1, sc<int>(std::lround((active ? 2 : 1) * s))),
            }));
        }

        if (icons) {
            const double ix = slotL.x + (slotW - iconSize) * 0.5;
            const double iy = slotL.y + 6;
            if (entry.icon) {
                CTexPassElement::SRenderData data;
                data.tex = entry.icon;
                data.box = pxBox(ix, iy, iconSize, iconSize);
                data.a   = 1.F;
                out.emplace_back(makeUnique<CTexPassElement>(std::move(data)));
            } else {
                CRectPassElement::SRectData ph;
                ph.box   = pxBox(ix, iy, iconSize, iconSize);
                ph.color = CHyprColor{1.F, 1.F, 1.F, 0.2F};
                ph.round = std::max(1, sc<int>(std::lround(8 * s)));
                out.emplace_back(makeUnique<CRectPassElement>(ph));
            }
        }

        if (titles && entry.titleTex) {
            const double twLogic = std::min(entry.titleTex->m_size.x / s, sc<double>(slotW - 8));
            const double tx      = slotL.x + (slotW - twLogic) * 0.5;
            const double ty      = slotL.y + 6 + iconSize + 4;
            CTexPassElement::SRenderData data;
            data.tex = entry.titleTex;
            // Texture is scale-correct pixels; snap the dest box so filtering doesn't soften glyphs.
            data.box = CBox{{tx * s, ty * s}, {entry.titleTex->m_size.x, entry.titleTex->m_size.y}}.round();
            data.a   = active ? 1.F : 0.75F;
            out.emplace_back(makeUnique<CTexPassElement>(std::move(data)));
        }
    }

    AltTab::manager().markOpeningPainted();
    return out;
}

bool CAltTabOverlayPassElement::needsLiveBlur(Render::CRenderContext&) {
    // Children from drawCustom are not scanned by the pass; advertise blur here so damage expands.
    return (AltTab::Config::dim() && AltTab::Config::dimBlur()) || AltTab::Config::panelBlur();
}

bool CAltTabOverlayPassElement::needsPrecomputeBlur(Render::CRenderContext&) {
    return false;
}

bool CAltTabOverlayPassElement::requiresFullDamage(Render::CRenderContext&) {
    // While opening, force full pass damage even if the monitor damage ring is empty
    // (NEEDS_FRAME with empty damage would otherwise skip drawing entirely).
    return AltTab::manager().needsOpeningFullDamage();
}

std::optional<CBox> CAltTabOverlayPassElement::boundingBox(Render::CRenderContext&) {
    const auto mon = Desktop::focusState()->monitor();
    if (!mon)
        return std::nullopt;
    // Dim covers the monitor — keep full logical BB so underlay damage still composites the overlay.
    // Damage math scales boundingBox by m_scale.
    return CBox{{}, mon->m_size};
}

CRegion CAltTabOverlayPassElement::opaqueRegion(Render::CRenderContext&) {
    return CRegion{};
}
