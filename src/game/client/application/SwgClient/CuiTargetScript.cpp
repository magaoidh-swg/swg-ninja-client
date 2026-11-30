// see CuiTargetScript.h
#include "CuiTargetScript.h"

#include "ClientObject.h"
#include "ClientWorld.h"
#include "ControllerWireBridge.h"
#include "GameNetworkWireLog.h"   // test infrastructure: the outgoing message stream of an offline run
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCombatActions.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiWorkspace.h"
#include "CuiRadialMenuManager.h"
#include "Game.h"
#include "GroundScene.h"
#include "HudTargeting.h"
#include "Log.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "ScreenHostsInternal.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiHudServices.h"
#include "TangibleObject.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIText.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cmath>
#include <cstdlib>
#include "ScriptSettle.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    std::string s_reportPath;
    std::vector<std::string> s_lines;

    void record(const char *format, ...)
    {
        char buffer[700];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        s_lines.push_back(buffer);
        Log::write("TargetScript: %s", buffer);
    }
    void check(const char *name, bool ok, const char *detail) { record("check.%s=%d %s", name, ok ? 1 : 0, detail); }

    void flush()
    {
        if (s_reportPath.empty())
            return;
        if (FILE *const f = std::fopen(s_reportPath.c_str(), "w"))
        {
            for (size_t i = 0; i < s_lines.size(); ++i)
                std::fprintf(f, "%s\n", s_lines[i].c_str());
            std::fclose(f);
        }
    }

    // ---- what the client sent (ControllerWireBridge sink): the replay has no connection ---------------------------------------------------------------------------------
    int s_menuRequests = 0;
    int64_t s_lastRequestTarget = 0;
    int s_lastRequestSequence = -1;
    std::vector<RadialMenuEntry> s_lastRequestEntries;
    int s_commandEnqueues = 0;
    int s_targetUpdates = 0;
    int64_t s_lastTargetUpdate = 0;

    void sink(const ObjControllerMessage &message, bool reliable)
    {
        if (GameNetworkWireLog::enabled())   // the message the production sink hands to GameNetwork::send (the replay has no connection)
            GameNetworkWireLog::record(GameNetworkWireLog::D_none, message.pack(), reliable);
        if (message.getMessageId() == ControllerMessageId::ObjectMenuRequest)
        {
            if (const ObjectMenuData *const d = message.dataAs<ObjectMenuData>())
            {
                ++s_menuRequests;
                s_lastRequestTarget = d->target;
                s_lastRequestSequence = d->sequence;
                s_lastRequestEntries = d->entries;
            }
        }
        else if (message.getMessageId() == ControllerMessageId::CommandQueueEnqueue)
            ++s_commandEnqueues;
        else if (message.getMessageId() == ControllerMessageId::TargetUpdate)
        {
            if (const TargetUpdateData *const d = message.dataAs<TargetUpdateData>())
            {
                ++s_targetUpdates;
                s_lastTargetUpdate = d->target;
            }
        }
    }

    int s_selects = 0;
    int64_t s_lastSelectTarget = 0;
    int s_lastSelection = -1;
    void observeSelect(const NetworkId &target, uint8_t selection)
    {
        ++s_selects;
        s_lastSelectTarget = target.getValue();
        s_lastSelection = selection;
    }

    // ---- the scripted mouse ---------------------------------------------------------------------------------------------------------------------------------------------
    bool s_mouseScripted = false;
    UIPoint s_mouse(0, 0);
    std::function<UIPoint()> s_originalMouse;

    void scriptMouse(const UIPoint &point)
    {
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        if (!s_mouseScripted)
        {
            s_originalMouse = s.getMouseLocation;
            s_mouseScripted = true;
        }
        s_mouse = point;
        s.getMouseLocation = []() { return s_mouse; };
    }
    void restoreMouse()
    {
        if (s_mouseScripted)
            SwgCuiHudServices::services().getMouseLocation = s_originalMouse;
        s_mouseScripted = false;
    }

    // "tab targeting" (CuiPreferences, the draw object names preference): a quick click selects the target; off, the press selects it and holds the radial menu
    bool s_tabMode = false;
    bool s_tabScripted = false;
    std::function<bool()> s_originalTabMode;
    void scriptTabMode(bool on)
    {
        SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        if (!s_tabScripted)
        {
            s_originalTabMode = s.getShowPlayerNames;
            s_tabScripted = true;
        }
        s_tabMode = on;
        s.getShowPlayerNames = []() { return s_tabMode; };
    }
    void restoreTabMode()
    {
        if (s_tabScripted)
            SwgCuiHudServices::services().getShowPlayerNames = s_originalTabMode;
        s_tabScripted = false;
    }

    // ---- the candidate --------------------------------------------------------------------------------------------------------------------------------------------------
    struct Candidate
    {
        Candidate() : found(false), creature(false) {}
        bool found;
        NetworkId id;
        HudTargeting::ScreenRect rect;
        UIPoint centre;
        std::string name;
        bool creature;
    };
    Candidate s_candidate;
    NetworkId s_hovered;
    int s_findAttempts = 0;
    int s_inRange = 0;
    int s_targettable = 0;

    SwgCuiHud *hud() { return dynamic_cast<SwgCuiHud *>(SwgCuiHudFactory::getHud()); }

    std::string narrow(const Unicode::String &text)
    {
        std::string out;
        for (size_t i = 0; i < text.size(); ++i)
            out.push_back(text[i] < 128 ? static_cast<char>(text[i]) : '?');
        return out;
    }

    // an object near the player whose box projects completely into the middle of the screen; creatures first, then the one nearest to the centre of the view
    void findCandidate(GroundScene &scene)
    {
        Object *const player = scene.getPlayer();
        UIPage *const root = UIManager::gUIManager().GetRootPage();
        if (!player || !root)
            return;
        const float width = static_cast<float>(root->GetSize().x);
        const float height = static_cast<float>(root->GetSize().y);
        ClientWorld::ObjectVector objects;
        ClientWorld::findObjectsInRange(player->getPosition_w(), 120.0f, objects);
        s_inRange = static_cast<int>(objects.size());
        s_targettable = 0;
        float bestScore = 1e30f;
        for (size_t i = 0; i < objects.size(); ++i)
        {
            Object *const object = objects[i];
            if (!object || object == player || object->getNetworkId() == NetworkId::cms_invalid)
                continue;
            ClientObject *const client = object->asClientObject();
            TangibleObject *const tangible = client ? client->asTangibleObject() : nullptr;
            if (!tangible || !client->isTargettable())
                continue;
            ++s_targettable;
            HudTargeting::ScreenRect rect;
            if (!HudTargeting::projectObjectBounds(object->getNetworkId(), rect))
                continue;
            // completely inside the middle 70 % of the screen, a box the mouse can be put in
            if (rect.right - rect.left < 16 || rect.bottom - rect.top < 16 || rect.left < width * 0.15f || rect.right > width * 0.85f || rect.top < height * 0.15f || rect.bottom > height * 0.8f)
                continue;
            // and visible: an object hidden behind a wall (answers no centre, CuiObjectTextManager::canSee) cannot be hovered, the pick ray
            // names the wall (the nearest box to the centre can be an occluded creature)
            UIPoint visibleCentre;
            if (!HudTargeting::projectObjectCenter(object->getNetworkId(), visibleCentre))
                continue;
            const bool creature = client->asCreatureObject() != nullptr;
            const float cx = (rect.left + rect.right) * 0.5f - width * 0.5f;
            const float cy = (rect.top + rect.bottom) * 0.5f - height * 0.5f;
            const float score = std::sqrt(cx * cx + cy * cy) - (creature ? 100000.0f : 0.0f);
            if (score < bestScore)
            {
                bestScore = score;
                s_candidate.found = true;
                s_candidate.id = object->getNetworkId();
                s_candidate.rect = rect;
                s_candidate.creature = creature;
                s_candidate.name = narrow(client->getLocalizedName());
            }
        }
        if (s_candidate.found)
        {
            UIPoint centre;
            HudTargeting::getRectCenter(s_candidate.rect, centre);
            s_candidate.centre = centre;
        }
    }

    Object *candidateObject() { return s_candidate.found ? NetworkIdManager::getObjectById(s_candidate.id) : nullptr; }

    // ---- the steps ------------------------------------------------------------------------------------------------------------------------------------------------------
    typedef void (*Action)(GroundScene &scene);
    struct Step
    {
        const char *name;
        int frames;
        Action begin;
        Action end;
    };

    void beginFind(GroundScene &scene)
    {
        if (s_candidate.found)
            return;
        ++s_findAttempts;
        findCandidate(scene);
        if (!s_candidate.found && scene.getPlayer())
            scene.getPlayer()->yaw_o(0.7853982f);            // 45 degrees: the next attempt looks another way
    }
    void endFind(GroundScene &)
    {
        char detail[400];
        std::snprintf(detail, sizeof(detail), "attempts=%d inRange=%d targettable=%d id=%lld name=[%s] creature=%d rect=(%d,%d,%d,%d)", s_findAttempts, s_inRange, s_targettable,
                      static_cast<long long>(s_candidate.id.getValue()), s_candidate.name.c_str(), s_candidate.creature ? 1 : 0, s_candidate.rect.left, s_candidate.rect.top,
                      s_candidate.rect.right, s_candidate.rect.bottom);
        check("targetCandidate", s_candidate.found, detail);
    }

    // the centre of the box, through the HUD service (which also asks CuiObjectTextManager::canSee)
    void endProject(GroundScene &)
    {
        UIPoint centre(0, 0);
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        const bool viaService = s_candidate.found && s.projectObjectCenter && s.projectObjectCenter(s_candidate.id, centre);
        HudTargeting::ScreenRect rect;
        const bool bounds = s_candidate.found && s.projectObjectBounds && s.projectObjectBounds(s_candidate.id, rect);
        char detail[400];
        std::snprintf(detail, sizeof(detail), "bounds=%d centreService=%d centre=(%ld,%ld) own=(%ld,%ld)", bounds ? 1 : 0, viaService ? 1 : 0, static_cast<long>(centre.x), static_cast<long>(centre.y), static_cast<long>(s_candidate.centre.x), static_cast<long>(s_candidate.centre.y));
        // the bounds are the ones the finder used; the centre service answers the same centre whenever the object can be seen (it can be hidden behind a wall)
        check("boundsProject", bounds && std::labs(rect.left - s_candidate.rect.left) <= 24 && std::labs(rect.right - s_candidate.rect.right) <= 24 && (!viaService || (std::labs(centre.x - s_candidate.centre.x) <= 12 && std::labs(centre.y - s_candidate.centre.y) <= 12)), detail);
    }

    void beginHover(GroundScene &)
    {
        if (s_candidate.found)
            scriptMouse(s_candidate.centre);
    }
    void endHover(GroundScene &)
    {
        SwgCuiHud *const h = hud();
        s_hovered = h ? h->getHoveredId() : NetworkId::cms_invalid;
        UIWidget *const box = h ? h->getSelectionBox(SwgCuiHud::kHoverBox) : nullptr;
        char detail[400];
        std::snprintf(detail, sizeof(detail), "hovered=%lld candidate=%lld hoverBox=%d", static_cast<long long>(s_hovered.getValue()), static_cast<long long>(s_candidate.id.getValue()),
                      box && box->IsEnabled() ? 1 : 0);
        // the pick is a ray through the real collision world: it names the object (or one of its parents) under the mouse; the hover box shows it
        check("hoverPicks", s_hovered != NetworkId::cms_invalid && box && box->IsEnabled(), detail);
        record("info.hoverIsCandidate=%d", s_hovered == s_candidate.id ? 1 : 0);
        // diagnostics: what is under the mouse and what the pick service answers there
        {
            UIPage *const root = UIManager::gUIManager().GetRootPage();
            UIWidget *const under = root ? root->GetWidgetFromPoint(s_mouse, true) : nullptr;
            const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
            const NetworkId player = s.getPlayerId ? s.getPlayerId() : NetworkId::cms_invalid;
            const NetworkId picked = s.pickObject ? s.pickObject(s_mouse, player) : NetworkId::cms_invalid;
            record("info.hoverDiag mouse=(%ld,%ld) widgetUnder=[%s] hudPage=[%s] pickService=%lld pointerEnabled=%d radialActive=%d", static_cast<long>(s_mouse.x), static_cast<long>(s_mouse.y),
                   under ? under->GetFullPath().c_str() : "<none>", h ? h->getPage().GetFullPath().c_str() : "<no hud>", static_cast<long long>(picked.getValue()),
                   h && h->getPointerEnabled() ? 1 : 0, CuiRadialMenuManager::isActive() ? 1 : 0);
        }
    }

    // tab targeting: a quick click (press and release within 0.25 s) targets the hovered object
    float s_tabPressSeconds = 0.0f;    // diagnostics: the game time of the tab press (the quick click must be shorter than 0.25 s of it)
    void beginTabPress(GroundScene &)
    {
        s_targetUpdates = 0;
        scriptTabMode(true);
        s_tabPressSeconds = Game::getElapsedTime();
        CuiActionManager::performAction("targetAtCursor", Unicode::String());
    }
    void beginTabRelease(GroundScene &)
    {
        record("tabClick released %.3f s of game time after the press (a quick click is shorter than 0.25 s)", static_cast<double>(Game::getElapsedTime() - s_tabPressSeconds));
        CuiActionManager::performAction("targetAtCursorStop", Unicode::String());
    }
    void beginUntarget(GroundScene &) { CuiActionManager::performAction("untarget", Unicode::String()); }
    void endUntarget(GroundScene &scene)
    {
        const CreatureObject *const creature = scene.getPlayer() && scene.getPlayer()->asClientObject() ? scene.getPlayer()->asClientObject()->asCreatureObject() : nullptr;
        const NetworkId lookAt = creature ? NetworkId(creature->getLookAtTarget().getValue()) : NetworkId::cms_invalid;
        SwgCuiHud *const h = hud();
        UIWidget *const box = h ? h->getSelectionBox(SwgCuiHud::kTargetBox) : nullptr;
        char detail[200];
        std::snprintf(detail, sizeof(detail), "lookAt=%lld targetBox=%d", static_cast<long long>(lookAt.getValue()), box && box->IsEnabled() ? 1 : 0);
        check("untargetClears", lookAt == NetworkId::cms_invalid && !(box && box->IsEnabled()), detail);
    }

    // the radial mode: the press targets the object and the held button opens the menu after 0.25 s
    void beginClick(GroundScene &)
    {
        s_targetUpdates = 0;
        scriptTabMode(false);
        CuiActionManager::performAction("targetAtCursor", Unicode::String());       // the press: SwgCuiHud::selectTargetKey(true) -> the object is targeted, the radial menu is pending
    }
    void endClickTargets(GroundScene &scene)
    {
        const CreatureObject *const creature = scene.getPlayer() ? scene.getPlayer()->asClientObject() ? scene.getPlayer()->asClientObject()->asCreatureObject() : nullptr : nullptr;
        const NetworkId lookAt = creature ? NetworkId(creature->getLookAtTarget().getValue()) : NetworkId::cms_invalid;
        SwgCuiHud *const h = hud();
        UIWidget *const box = h ? h->getSelectionBox(SwgCuiHud::kTargetBox) : nullptr;
        char detail[400];
        std::snprintf(detail, sizeof(detail), "lookAt=%lld hovered=%lld targetUpdates=%d lastTargetUpdate=%lld targetBox=%d", static_cast<long long>(lookAt.getValue()),
                      static_cast<long long>(s_hovered.getValue()), s_targetUpdates, static_cast<long long>(s_lastTargetUpdate), box && box->IsEnabled() ? 1 : 0);
        check(s_tabMode ? "tabClickTargets" : "clickTargets", s_hovered != NetworkId::cms_invalid && lookAt == s_hovered && s_targetUpdates >= 1 && s_lastTargetUpdate == s_hovered.getValue() && box && box->IsEnabled(), detail);
    }

    // the button is held: after 0.25 s the radial menu opens on the target (SwgCuiHud::update -> CuiRadialMenuManager::createMenu)
    void endHoldOpensRadial(GroundScene &)
    {
        char detail[400];
        std::snprintf(detail, sizeof(detail), "active=%d requests=%d requestTarget=%lld sequence=%d entries=%d", CuiRadialMenuManager::isActive() ? 1 : 0, s_menuRequests,
                      static_cast<long long>(s_lastRequestTarget), s_lastRequestSequence, static_cast<int>(s_lastRequestEntries.size()));
        check("radialOpens", CuiRadialMenuManager::isActive() && s_menuRequests >= 1 && s_lastRequestTarget == s_hovered.getValue() && !s_lastRequestEntries.empty(), detail);
    }

    // the server's answer: the request's entries plus one entry of its own (type 70, enabled, server notified) merged into the open menu
    int s_helperBefore = 0;
    void beginResponse(GroundScene &scene)
    {
        s_helperBefore = static_cast<int>(CuiRadialMenuManager::getHelper().getDataVector().size());
        ObjectMenuData response(ControllerMessageId::ObjectMenuResponse);
        response.target = s_lastRequestTarget;
        response.requestor = scene.getPlayer() ? scene.getPlayer()->getNetworkId().getValue() : 0;
        response.entries = s_lastRequestEntries;
        RadialMenuEntry server;
        server.id = 0;
        for (size_t i = 0; i < response.entries.size(); ++i)
            if (response.entries[i].id >= server.id)
                server.id = static_cast<uint8_t>(response.entries[i].id + 1);
        server.parent = 0;
        server.radialType = 70;
        server.flags = 3;
        server.label = u"Scripted";
        response.entries.push_back(server);
        response.sequence = static_cast<uint8_t>(s_lastRequestSequence);
        CuiRadialMenuManager::handleObjectMenuRequestMessage(response);          // PlayerCreatureController::handleMessage 0x147
    }
    void endResponse(GroundScene &)
    {
        const CuiMenuInfoHelper &helper = CuiRadialMenuManager::getHelper();
        bool hasServerEntry = false;
        for (size_t i = 0; i < helper.getDataVector().size(); ++i)
            hasServerEntry = hasServerEntry || helper.getDataVector()[i].m_menuItemType == 70;
        char detail[300];
        std::snprintf(detail, sizeof(detail), "items before=%d after=%d serverEntry=%d radial=%d", s_helperBefore, static_cast<int>(helper.getDataVector().size()), hasServerEntry ? 1 : 0,
                      CuiRadialMenuManager::getRadial() ? 1 : 0);
        check("radialMerges", hasServerEntry && static_cast<int>(helper.getDataVector().size()) > s_helperBefore && CuiRadialMenuManager::getRadial() != nullptr, detail);
    }

    // choosing the server's entry: the selection is sent as ObjectMenuSelectMessage (the observer stands in for the missing connection)
    void beginSelect(GroundScene &)
    {
        s_selects = 0;
        ScreenHostsInternal::setObjectMenuSelectObserver(&observeSelect);
        CuiRadialMenuManager::performMenuAction(70, -1, true, static_cast<uint8_t>(s_lastRequestSequence), true);
    }
    void endSelect(GroundScene &)
    {
        ScreenHostsInternal::setObjectMenuSelectObserver(nullptr);
        char detail[200];
        std::snprintf(detail, sizeof(detail), "selects=%d target=%lld selection=%d", s_selects, static_cast<long long>(s_lastSelectTarget), s_lastSelection);
        check("selectSent", s_selects == 1 && s_lastSelectTarget == s_hovered.getValue() && s_lastSelection == 70, detail);
    }

    // the button released: the menu goes away and nothing else happens
    void beginRelease(GroundScene &)
    {
        CuiActionManager::performAction("targetAtCursorStop", Unicode::String());
        restoreMouse();
        restoreTabMode();
    }
    void endRelease(GroundScene &)
    {
        char detail[100];
        std::snprintf(detail, sizeof(detail), "active=%d", CuiRadialMenuManager::isActive() ? 1 : 0);
        check("releaseClosesRadial", !CuiRadialMenuManager::isActive(), detail);
    }

    // the routes of the HUD action handler -
    int s_routeRequests = 0;
    void beginRadialRoute(GroundScene &)
    {
        s_routeRequests = s_menuRequests;
        CuiRadialMenuManager::setObjectMenuDirty(s_candidate.id);                       // the earlier requests are cached for 30 s
        CuiActionManager::performAction("radialMenu", Unicode::narrowToWide(s_candidate.id.getValueString()));
    }
    void endRadialRoute(GroundScene &)
    {
        char detail[240];
        std::snprintf(detail, sizeof(detail), "active=%d requests +%d", CuiRadialMenuManager::isActive() ? 1 : 0, s_menuRequests - s_routeRequests);
        check("radialRouteOpens", CuiRadialMenuManager::isActive() && s_menuRequests > s_routeRequests && s_lastRequestTarget == s_candidate.id.getValue(), detail);
    }
    void beginRadialRouteClose(GroundScene &) { CuiActionManager::performAction("radialMenu", Unicode::String()); }
    void endRadialRouteClose(GroundScene &)
    {
        char detail[100];
        std::snprintf(detail, sizeof(detail), "active=%d", CuiRadialMenuManager::isActive() ? 1 : 0);
        check("radialRouteCloses", !CuiRadialMenuManager::isActive(), detail);
    }

    int s_enqueuesBefore = 0;
    void beginDefaultAction(GroundScene &)
    {
        s_enqueuesBefore = s_commandEnqueues;
        s_routeRequests = s_menuRequests;
        CuiRadialMenuManager::setObjectMenuDirty(s_candidate.id);                       // the earlier request is cached for 30 s: a stale cache asks the server again
        CuiActionManager::performAction("defaultAction", Unicode::narrowToWide(s_candidate.id.getValueString()));
    }
    void endDefaultAction(GroundScene &)
    {
        // the default action is a client command (radial_menu.iff column 2: examine for an object, attack / mount ... for creatures) or a request for the server's menu
        char detail[240];
        std::snprintf(detail, sizeof(detail), "commands +%d menu requests +%d", s_commandEnqueues - s_enqueuesBefore, s_menuRequests - s_routeRequests);
        check("defaultActionRuns", s_commandEnqueues > s_enqueuesBefore || s_menuRequests > s_routeRequests, detail);
    }

    bool s_examineRoute = false;
    void beginExamine(GroundScene &)
    {
        s_examineRoute = CuiActionManager::performAction("examine", Unicode::narrowToWide(s_candidate.id.getValueString()));
        const bool direct = HudTargeting::examineObject(s_candidate.id);
        UIPage *const root = UIManager::gUIManager().GetRootPage();
        record("info.examineDirect=%d route=%d registered=%d pdaExaminePage=%d pdaPage=%d", direct ? 1 : 0, s_examineRoute ? 1 : 0, CuiMediatorFactory::isValidName("WS_Examine") ? 1 : 0,
               root && root->GetObjectFromPath("/pda.examine", TUIPage) ? 1 : 0, root && root->GetObjectFromPath("/pda", TUIPage) ? 1 : 0);
    }
    void endExamine(GroundScene &)
    {
        // the factory finds a workspace window through the game workspace service, which CuiWorkspace::setGameWorkspace binds for good
        CuiMediator *const examine = CuiMediatorFactory::get("WS_Examine", false);
        const bool active = examine && examine->isActive();
        char detail[160];
        std::snprintf(detail, sizeof(detail), "WS_Examine=%d active=%d", examine ? 1 : 0, active ? 1 : 0);
        check("examineOpens", active, detail);
    }

    // the combat manager's target cycling: CuiCombatManager::install registered the twelve CuiActions through the CuiManagerManager step -
    int s_combatTargetUpdates = 0;
    bool s_combatCycleHandled = false;
    void beginCombatCycle(GroundScene &)
    {
        if (CreatureObject *const player = Game::getPlayerCreature())
            player->setLookAtTarget(CachedNetworkId());
        s_combatTargetUpdates = s_targetUpdates;
        s_combatCycleHandled = CuiActionManager::performAction("cycleTargetsOutwardAll", Unicode::String());
    }
    void endCombatCycle(GroundScene &)
    {
        bool actions = CuiCombatActions::isInstalled();
        int missing = 0;
        for (int i = 0; i < CuiCombatActions::NumberOfActions; ++i)
            if (!CuiActionManager::hasAction(CuiCombatActions::getActionId(i)))
            {
                actions = false;
                ++missing;
            }
        char detail[200];
        std::snprintf(detail, sizeof(detail), "installed=%d missing=%d", CuiCombatActions::isInstalled() ? 1 : 0, missing);
        check("combatActions", actions, detail);

        const CreatureObject *const player = Game::getPlayerCreature();
        const NetworkId id = player ? player->getLookAtTarget().getNetworkId() : NetworkId::cms_invalid;
        const bool exists = id.isValid() && NetworkIdManager::getObjectById(id) != nullptr;
        std::snprintf(detail, sizeof(detail), "handled=%d target=%lld exists=%d targetUpdates +%d", s_combatCycleHandled ? 1 : 0, static_cast<long long>(id.getValue()), exists ? 1 : 0,
                      s_targetUpdates - s_combatTargetUpdates);
        check("combatCycleTargets", s_combatCycleHandled && exists && s_targetUpdates > s_combatTargetUpdates, detail);

        // the look-at change pushed the target to the history
        const std::vector<NetworkId> history = CuiCombatActions::getTargetHistory();
        std::snprintf(detail, sizeof(detail), "entries=%d", static_cast<int>(history.size()));
        check("combatHistory", !history.empty() && history.back() == id, detail);
    }

    void beginCombatDefault(GroundScene &)
    {
        s_enqueuesBefore = s_commandEnqueues;
        s_routeRequests = s_menuRequests;
        const CreatureObject *const player = Game::getPlayerCreature();
        const NetworkId id = player ? player->getLookAtTarget().getNetworkId() : NetworkId::cms_invalid;
        if (id.isValid())
            CuiRadialMenuManager::setObjectMenuDirty(id);
        // the parameterless route performs the default action of the look-at target (the creature the cycling acquired): "attack" for an attackable one
        CuiActionManager::performAction("defaultAction", Unicode::String());
    }
    void endCombatDefault(GroundScene &)
    {
        const CreatureObject *const player = Game::getPlayerCreature();
        const Object *const target = player ? player->getLookAtTarget().getObject() : nullptr;
        const ClientObject *const client = target ? target->asClientObject() : nullptr;
        const TangibleObject *const tangible = client ? client->asTangibleObject() : nullptr;
        char detail[240];
        std::snprintf(detail, sizeof(detail), "attackable=%d commands +%d menu requests +%d", tangible && tangible->isAttackable() ? 1 : 0, s_commandEnqueues - s_enqueuesBefore,
                      s_menuRequests - s_routeRequests);
        check("combatDefaultAction", s_commandEnqueues > s_enqueuesBefore || s_menuRequests > s_routeRequests, detail);
    }

    // the name of the target in a text of the target window (informational: where the Targets window sits depends on the saved layout)
    bool findNameText(UIBaseObject *object, const std::string &name, std::string &found)
    {
        UIPage *const page = dynamic_cast<UIPage *>(object);
        if (!page)
            return false;
        const UIBaseObject::UIObjectList &children = page->GetChildrenRef();
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            UIBaseObject *const child = *i;
            if (UIText *const text = dynamic_cast<UIText *>(child))
                if (text->GetName() == "textName" && narrow(Unicode::String(text->GetLocalText().begin(), text->GetLocalText().end())).find(name) != std::string::npos && !name.empty())
                {
                    found = text->GetFullPath();
                    return true;
                }
            if (findNameText(child, name, found))
                return true;
        }
        return false;
    }
    void endTargetWindow(GroundScene &)
    {
        std::string path;
        const bool found = findNameText(UIManager::gUIManager().GetRootPage(), s_candidate.name, path);
        record("info.targetWindowName=%d path=%s", found ? 1 : 0, path.c_str());
    }

    const Step s_steps[] = {
        { "settle", 30, nullptr, nullptr },
        { "find0", 4, beginFind, nullptr }, { "find1", 4, beginFind, nullptr }, { "find2", 4, beginFind, nullptr }, { "find3", 4, beginFind, nullptr },
        { "find4", 4, beginFind, nullptr }, { "find5", 4, beginFind, nullptr }, { "find6", 4, beginFind, nullptr }, { "find7", 4, beginFind, endFind },
        { "project", 2, nullptr, endProject },
        { "hover", 12, beginHover, endHover },
        // The quick click of tab targeting must be shorter than 0.25 s of game time.  The script runs once per frame of the original's pacing
        // (WorldReplay) and the hidden window of an automated run can draw frames of about 250 ms, so a press and a release two script frames apart would be
        // a hold, not a click.  Pressed and released in one script frame the click is quick at any frame rate.
        { "tabPress", 1, beginTabPress, beginTabRelease },
        { "tabSettle", 6, nullptr, endClickTargets },
        { "untarget", 6, beginUntarget, endUntarget },
        { "click", 4, beginClick, nullptr },
        { "clickSettle", 6, nullptr, endClickTargets },
        { "hold", 60, nullptr, endHoldOpensRadial },
        { "response", 4, beginResponse, endResponse },
        { "select", 4, beginSelect, endSelect },
        { "release", 6, beginRelease, endRelease },
        { "radialRoute", 6, beginRadialRoute, endRadialRoute },
        { "radialRouteClose", 4, beginRadialRouteClose, endRadialRouteClose },
        { "defaultAction", 8, beginDefaultAction, endDefaultAction },
        { "examine", 8, beginExamine, endExamine },
        { "combatCycle", 8, beginCombatCycle, endCombatCycle },
        { "combatDefault", 8, beginCombatDefault, endCombatDefault },
        { "targetWindow", 4, nullptr, endTargetWindow },
    };

    int s_step = 0;
    int s_stepFrame = 0;
    ScriptSettle::Gate s_settle;      // the "settle" step also waits for the asynchronous loader to be idle (ScriptSettle.h)
}

void CuiTargetScript::setReportPath(const std::string &path) { s_reportPath = path; }

bool CuiTargetScript::frame(int frame, GroundScene &scene)
{
    if (frame == 0)
    {
        ControllerWireBridge::install(&sink);
        scene.setCurrentCamera(GroundScene::CI_freeChase);   // the camera of a played scene
        s_step = 0;
        s_stepFrame = 0;
        s_settle.reset();
        record("start hud=%d candidate=%d", hud() ? 1 : 0, s_candidate.found ? 1 : 0);
    }
    if (!scene.getPlayer())
    {
        record("failure=the scene has no player");
        flush();
        return false;
    }
    if (s_step >= static_cast<int>(sizeof(s_steps) / sizeof(s_steps[0])))
    {
        restoreMouse();
        restoreTabMode();
        record("done");
        flush();
        return false;
    }
    const Step &step = s_steps[s_step];
    // after a failed find the later steps have nothing to work on: they are skipped (their checks are written as failures by the report reader)
    const bool needsCandidate = s_step > 8;
    if (needsCandidate && !s_candidate.found)
    {
        record("skip %s: no candidate", step.name);
        s_step = static_cast<int>(sizeof(s_steps) / sizeof(s_steps[0]));
        return true;
    }
    if (s_stepFrame == 0 && step.begin)
        step.begin(scene);
    ++s_stepFrame;
    if (s_stepFrame >= step.frames)
    {
        if (s_step == 0 && !s_settle.mayLeave())
            return true;                                    // the frames of the settle step are over, the loader is not: one more frame
        if (step.end)
            step.end(scene);
        ++s_step;
        s_stepFrame = 0;
    }
    return true;
}
