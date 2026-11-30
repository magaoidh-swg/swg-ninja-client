// HudTestSupport.h -- TEST-ONLY helpers shared by the HUD unit tests: a scripted world behind the CuiRadialMenuManager hooks.
#ifndef SWG_TESTS_HUD_SUPPORT_H
#define SWG_TESTS_HUD_SUPPORT_H

#include "CuiCoreTestSupport.h"

#include "CuiMediator.h"
#include "CuiMediatorHost.h"
#include "CuiMenuInfoHelper.h"
#include "CuiRadialMenuManager.h"
#include "Fatal.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "UIManager.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

typedef CuiRadialMenuManager CRM;
typedef CuiRadialMenuManager::ObjectFacts Facts;
typedef CuiRadialMenuManager::ObjectMenuRequestDataVector DataVector;

namespace HudTest
{
    inline UIString W(const char *s) { return UIUnicode::narrowToWide(s); }
    inline std::string N(const UIString &s) { return UIUnicode::wideToNarrow(s); }

    inline ObjectMenuRequestData item(int id, int parent, int type, int flags = 1, const char *label = "")
    {
        ObjectMenuRequestData d;
        d.m_id = static_cast<uint8_t>(id);
        d.m_parent = static_cast<uint8_t>(parent);
        d.m_menuItemType = static_cast<uint8_t>(type);
        d.m_flags = static_cast<uint8_t>(flags);
        d.m_label = W(label);
        return d;
    }

    inline std::string describeVector(const std::vector<ObjectMenuRequestData> &v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i)
        {
            char b[64];
            std::snprintf(b, sizeof(b), "%s%d.%d/%d:%02x", i ? " " : "", v[i].m_id, v[i].m_parent, v[i].m_menuItemType, v[i].m_flags);
            s += b;
        }
        return s;
    }

    // the world the manager hooks look at
    struct Env
    {
        Env() : now(100.0f), frame(0.0f), single(false), controller(true), warpedTo(-1, -1) {}
        std::map<int64_t, Facts> facts;
        CRM::PlayerFacts player;
        Object *playerObject = nullptr;
        float now, frame;
        bool single, controller;
        struct Sent { NetworkId target, requestor; DataVector data; uint8_t sequence; };
        std::vector<Sent> requests;
        std::vector<std::pair<NetworkId, uint8_t> > selects;
        std::vector<std::string> log;
        UIPoint warpedTo;
        UIPage *contextParent = nullptr;
        std::map<int64_t, bool> fakeIds;
        std::map<int64_t, bool> waypointIds;
    };
    inline Env *&envPtr() { static Env *p = nullptr; return p; }
#define g_env HudTest::envPtr()

    inline void installHost(Env &env)
    {
        g_env = &env;
        CRM::Host &h = CRM::host();
        h = CRM::Host();
        h.getElapsedTime = [] { return g_env->now; };
        h.getFrameTime = [] { return g_env->frame; };
        h.getSinglePlayer = [] { return g_env->single; };
        h.getPlayer = [] { return g_env->playerObject; };
        h.describePlayer = [] { return g_env->player; };
        h.describeObject = [](const Object &o, Facts &f) {
            std::map<int64_t, Facts>::const_iterator it = g_env->facts.find(o.getNetworkId().getValue());
            if (it != g_env->facts.end())
                f = it->second;
        };
        h.sendObjectMenuRequest = [](const NetworkId &t, const NetworkId &r, const DataVector &d, uint8_t s) {
            if (!g_env->controller)
                return false;
            Env::Sent sent;
            sent.target = t;
            sent.requestor = r;
            sent.data = d;
            sent.sequence = s;
            g_env->requests.push_back(sent);
            return true;
        };
        h.sendObjectMenuSelect = [](const NetworkId &t, uint8_t s) { g_env->selects.push_back(std::make_pair(t, s)); };
        h.isFakeNetworkId = [](const NetworkId &id) { return g_env->fakeIds.count(id.getValue()) != 0; };
        h.isWaypointId = [](const NetworkId &id) { return g_env->waypointIds.count(id.getValue()) != 0; };
        h.getTopmostContainer = [](const Object &o) { return &o; };
        h.pushContextWidget = [](UIWidget &w, int dir, bool) {
            g_env->log.push_back("push:" + std::to_string(dir));
            if (g_env->contextParent)
                g_env->contextParent->AddChild(&w);
        };
        h.popContextWidgets = [](UIWidget *) { g_env->log.push_back("pop"); };
        h.playNegativeSound = [] { g_env->log.push_back("negative"); };
        h.playActionSound = [] { g_env->log.push_back("select"); };
        h.warpCursor = [](int x, int y) { g_env->warpedTo = UIPoint(x, y); };
        h.reportOutOfRange = [](const Object &, const UIString &label) { g_env->log.push_back("outOfRange:" + N(label)); };
        h.getLocalizedLabel = [](int type, int got) { return W(("L" + std::to_string(type) + "/" + std::to_string(got)).c_str()); };
        h.getUiManagerCursorWarpFlag = [] { return true; };
        h.actions.executeMenuCommand = [](int type, const NetworkId &, int) {
            g_env->log.push_back("cmd:" + std::to_string(type));
            return false;
        };
        h.actions.performAction = [](const char *a, const UIString &p) { g_env->log.push_back(std::string("action:") + a + ":" + N(p)); };
        h.actions.conversationRespond = [](const NetworkId &, int i) { g_env->log.push_back("respond:" + std::to_string(i)); };
        h.actions.startCrafting = [](const NetworkId &) { g_env->log.push_back("craft"); };
        h.actions.missionRemove = [](const NetworkId &) { g_env->log.push_back("missionRemove"); };
        h.actions.missionSetDetails = [](const NetworkId &) { g_env->log.push_back("missionDetails"); };
        h.actions.missionSetTerminal = [](const NetworkId &) { g_env->log.push_back("missionTerminal"); };
        h.actions.craftHopperInput = [](const NetworkId &) { g_env->log.push_back("hopper"); };
        h.actions.localizeWaypointName = [] { return W("WP"); };
    }

    inline Object *makeObject(Env &env, int64_t id, float x = 0.0f)
    {
        Object *o = new Object();
        o->setNetworkId(NetworkId(id));
        o->setPosition_p(Vector(x, 0.0f, 0.0f));
        NetworkIdManager::addObject(*o);
        (void)env;
        return o;
    }

    inline void freshManager(Env &env)
    {
        CRM::resetForTests();
        CuiMediatorHost::reset();
        CuiMenuInfoHelper::resetServices();
        installHost(env);
        CRM::install();
    }

}

using namespace HudTest;

#endif
