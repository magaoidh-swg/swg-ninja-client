// W2302Support.h -- TEST-ONLY helpers of the space HUD tests: a page loader with the real Data / Text / Image / Button / Ellipse / Composite widgets, string helpers and a
// fake SpaceHud::Host over a small world (the player, his creature, ships with chassis slots).
#ifndef SWG_TESTS_W23_02_SUPPORT_H
#define SWG_TESTS_W23_02_SUPPORT_H

#include "SpaceHudHost.h"

#include "CuiMediator.h"
#include "UIBaseObject.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIData.h"
#include "UIEllipse.h"
#include "UIImage.h"
#include "UILoader.h"
#include "UILoaderExtension.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UIWidget.h"

#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace W2302
{
    class Loader : public UILoader
    {
    public:
        Loader()
        {
            AddToken("Data", &m_data);
            AddToken("Text", &m_text);
            AddToken("Image", &m_image);
            AddToken("Button", &m_button);
            AddToken("Ellipse", &m_ellipse);
            AddToken("Composite", &m_composite);
        }

    private:
        UIStandardLoader<UIData> m_data;
        UIStandardLoader<UIText> m_text;
        UIStandardLoader<UIImage> m_image;
        UIStandardLoader<UIButton> m_button;
        UIStandardLoader<UIEllipse> m_ellipse;
        UIStandardLoader<UIComposite> m_composite;
    };

    inline UIPage *loadPage(const std::string &doc, const char *pageName)
    {
        Loader loader;
        UILoader::UIObjectList tops;
        if (!loader.LoadFromString(doc, tops) || tops.empty())
            return nullptr;
        UIBaseObject *const root = tops.front();
        return root ? dynamic_cast<UIPage *>(pageName ? root->GetObjectFromPath(pageName) : root) : nullptr;
    }

    inline UIString W(const char *s) { return UIString(s, s + std::strlen(s)); }
    inline std::string N(const UIString &s)
    {
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
            r += static_cast<char>(s[i]);
        return r;
    }

    inline void collect()
    {
        for (int i = 0; i < 2; ++i)
        {
            CuiMediator::updateAll(0.0f);
            CuiMediator::garbageCollect(true);
        }
    }

    // the gauge page of CuiArcGuage: ArcGauge / ArcGaugeOverdrive (required), ArcTick / ArcOverlay / Text (optional)
    inline std::string gaugeXml(const char *name, bool withOptional = true)
    {
        std::string s = std::string("<Page Name='") + name + "' Size='100,100'>";
        s += withOptional ? "<Data Name='CodeData' ArcGauge='arc' ArcGaugeOverdrive='over' ArcTick='tick' ArcOverlay='overlay' Text='text'/>"
                          : "<Data Name='CodeData' ArcGauge='arc' ArcGaugeOverdrive='over'/>";
        s += "<Ellipse Name='arc' Size='100,100' ArcBegin='0.1' ArcEnd='0.9'/><Ellipse Name='over' Size='100,100'/>";
        if (withOptional)
            s += "<Ellipse Name='tick' Size='100,100'/><Ellipse Name='overlay' Size='100,100'/><Text Name='text' Size='50,20'/>";
        s += "</Page>";
        return s;
    }

    // ---- the fake world -----------------------------------------------------------------------------------------------------------------------------------
    struct Component
    {
        Component() : crc(0), demolished(false), efficiency(1.0f), hp(0.0f), hpMax(0.0f), armor(0.0f), armorMax(0.0f), ammo(0), ammoMax(0) {}
        uint32_t crc;
        bool demolished;
        float efficiency;
        float hp, hpMax, armor, armorMax;
        int ammo, ammoMax;
    };

    struct FakeObject
    {
        FakeObject() : id(), isShip(false), isCreature(false), isPlayerCharacter(false), condition(0), station(0), lookAtSlot(SpaceHud::kNumSlots), containingShip(nullptr),
                   chassis(0x51e1c0deu), speedModifier(1.0f), engineSpeedMaximum(0.0f), currentSpeed(0.0f), hasController(true), throttle(0.0f), capacitor(0.0f),
                   capacitorMax(0.0f), booster(0.0f), boosterMax(0.0f), boosterActive(false), shieldFront(0.0f), shieldFrontMax(0.0f), shieldBack(0.0f),
                   shieldBackMax(0.0f), chassisHp(0.0f), chassisHpMax(0.0f), pob(false), playerControlled(false), pilot(nullptr), missileAcquisition(false),
                   acquisitionTime(0.0f)
        {
            position[0] = position[1] = position[2] = 0.0f;
        }
        NetworkId id;
        std::string name;
        bool isShip;
        bool isCreature;
        bool isPlayerCharacter;
        uint32_t condition;
        float position[3];
        // creature
        int station;
        int lookAtSlot;
        NetworkId lookAtTarget;
        FakeObject *containingShip;
        // ship
        uint32_t chassis;
        std::map<int, Component> slots;
        float speedModifier, engineSpeedMaximum, currentSpeed;
        bool hasController;
        float throttle;
        float capacitor, capacitorMax, booster, boosterMax;
        bool boosterActive;
        float shieldFront, shieldFrontMax, shieldBack, shieldBackMax, chassisHp, chassisHpMax;
        bool pob;
        bool playerControlled;
        FakeObject *pilot;
        std::map<int, std::pair<float, float> > refire;     // weapon index -> (remaining, total)
        bool missileAcquisition;
        float acquisitionTime;
        std::string mobileType, difficulty, faction;
    };

    class FakeHost : public SpaceHud::Host
    {
    public:
        FakeHost() : player(nullptr), creature(nullptr), pilotedShip(nullptr), containingShip(nullptr), singlePlayer(false), freeCamera(false), elapsed(0.0f), timeMs(1000),
                     cockpitCamera(true), lockTarget(false), reticleSelect(0), useSpaceDebugWindows(false), closestCap(nullptr), stationTableLoaded(false)
        {
            hue[0] = hue[1] = hue[2] = hue[3] = 0.0f;
        }

        FakeObject *add(int64_t id, const char *name)
        {
            objects.push_back(std::unique_ptr<FakeObject>(new FakeObject));
            FakeObject *const o = objects.back().get();
            o->id = NetworkId(id);
            o->name = name;
            return o;
        }
        static FakeObject *O(SpaceHud::ObjectHandle h) { return static_cast<FakeObject *>(h); }

        // the world
        std::vector<std::unique_ptr<FakeObject> > objects;
        FakeObject *player;          // Game::getPlayer
        FakeObject *creature;        // Game::getPlayerCreature
        FakeObject *pilotedShip;
        FakeObject *containingShip;
        bool singlePlayer, freeCamera;
        float elapsed;
        int timeMs;
        bool cockpitCamera, lockTarget;
        float hue[4];
        int reticleSelect;
        std::map<const void *, std::function<void()> > reticleCallbacks;
        bool useSpaceDebugWindows;
        FakeObject *closestCap;
        std::vector<FakeObject *> targetingPlayer;
        std::vector<SpaceHud::StationHudElement> stationRows;
        bool stationTableLoaded;
        std::map<std::string, std::function<CuiMediator *(UIPage &)> > creators;
        // the recorded calls
        std::vector<std::string> commands;           // "name|target"
        std::vector<std::string> systemMessages;
        std::vector<std::string> spatialChats;
        std::vector<std::string> componentActivations;   // "slot=0/1"
        std::vector<std::string> viewerCalls;
        int autopilotCalls = 0;
        std::vector<std::string> lookAtChanges;

        // ---- Game
        virtual SpaceHud::ObjectHandle getPlayer() { return player; }
        virtual SpaceHud::ObjectHandle getPlayerCreature() { return creature; }
        virtual SpaceHud::ObjectHandle getPlayerContainingShip() { return containingShip; }
        virtual SpaceHud::ObjectHandle getPlayerPilotedShip() { return pilotedShip; }
        virtual bool isSinglePlayer() { return singlePlayer; }
        virtual bool isFreeCameraActive() { return freeCamera; }
        virtual float getElapsedTime() { return elapsed; }
        virtual int getTimeMs() { return timeMs; }
        virtual bool getCockpitCameraLockTarget(bool &locked) { locked = lockTarget; return cockpitCamera; }
        virtual void setCockpitCameraLockTarget(bool locked) { lockTarget = locked; }
        virtual void getNebulaCameraHue(float argb[4]) { for (int i = 0; i < 4; ++i) argb[i] = hue[i]; }

        // ---- objects
        virtual SpaceHud::ObjectHandle findObject(const NetworkId &id)
        {
            for (size_t i = 0; i < objects.size(); ++i)
                if (objects[i]->id == id)
                    return objects[i].get();
            return nullptr;
        }
        virtual NetworkId getNetworkId(SpaceHud::ObjectHandle o) { return o ? O(o)->id : NetworkId::cms_invalid; }
        virtual SpaceHud::ObjectHandle asShip(SpaceHud::ObjectHandle o) { return o && O(o)->isShip ? o : nullptr; }
        virtual SpaceHud::ObjectHandle asTangible(SpaceHud::ObjectHandle o) { return o; }
        virtual SpaceHud::ObjectHandle asCreature(SpaceHud::ObjectHandle o) { return o && O(o)->isCreature ? o : nullptr; }
        virtual SpaceHud::ObjectHandle getContainingShip(SpaceHud::ObjectHandle o) { return !o ? nullptr : O(o)->isShip ? o : O(o)->containingShip; }
        virtual UIString getLocalizedName(SpaceHud::ObjectHandle o) { return o ? W(O(o)->name.c_str()) : UIString(); }
        virtual UIString getObjectName(SpaceHud::ObjectHandle o) { return o ? W(O(o)->name.c_str()) : UIString(); }
        virtual bool getPosition_w(SpaceHud::ObjectHandle o, float p[3])
        {
            if (!o)
                return false;
            for (int i = 0; i < 3; ++i)
                p[i] = O(o)->position[i];
            return true;
        }
        virtual uint32_t getCondition(SpaceHud::ObjectHandle o) { return o ? O(o)->condition : 0; }
        virtual bool isPlayerCharacter(SpaceHud::ObjectHandle o) { return o && O(o)->isPlayerCharacter; }
        virtual void getConColor(SpaceHud::ObjectHandle, UIColor &color) { color = UIColor(255, 0, 0, 255); }

        // ---- the creature
        virtual int getShipStation(SpaceHud::ObjectHandle c) { return c ? O(c)->station : 0; }
        virtual int getLookAtTargetSlot(SpaceHud::ObjectHandle c) { return c ? O(c)->lookAtSlot : SpaceHud::kNumSlots; }
        virtual NetworkId getLookAtTarget(SpaceHud::ObjectHandle c) { return c ? O(c)->lookAtTarget : NetworkId::cms_invalid; }
        virtual void setLookAtTarget(SpaceHud::ObjectHandle c, const NetworkId &t)
        {
            if (c)
                O(c)->lookAtTarget = t;
            lookAtChanges.push_back(t.getValueString());
        }

        // ---- ships
        const Component *slot(SpaceHud::ObjectHandle s, int i) const
        {
            if (!s)
                return nullptr;
            std::map<int, Component>::const_iterator it = O(s)->slots.find(i);
            return it == O(s)->slots.end() ? nullptr : &it->second;
        }
        virtual uint32_t getChassisType(SpaceHud::ObjectHandle s) { return s ? O(s)->chassis : 0; }
        virtual bool isSlotInstalled(SpaceHud::ObjectHandle s, int i) { return slot(s, i) != nullptr; }
        virtual uint32_t getComponentCrc(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->crc : 0; }
        virtual bool isComponentDemolished(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c && c->demolished; }
        virtual float getComponentEfficiencyGeneral(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->efficiency : 0.0f; }
        virtual float getComponentHitpointsCurrent(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->hp : 0.0f; }
        virtual float getComponentHitpointsMaximum(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->hpMax : 0.0f; }
        virtual float getComponentArmorHitpointsCurrent(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->armor : 0.0f; }
        virtual float getComponentArmorHitpointsMaximum(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->armorMax : 0.0f; }
        virtual float getChassisSpeedMaximumModifier(SpaceHud::ObjectHandle s) { return s ? O(s)->speedModifier : 0.0f; }
        virtual float getEngineSpeedMaximum(SpaceHud::ObjectHandle s) { return s ? O(s)->engineSpeedMaximum : 0.0f; }
        virtual float getCurrentSpeed(SpaceHud::ObjectHandle s) { return s ? O(s)->currentSpeed : 0.0f; }
        virtual bool getThrottlePosition(SpaceHud::ObjectHandle s, float &t)
        {
            if (!s || !O(s)->hasController)
                return false;
            t = O(s)->throttle;
            return true;
        }
        virtual float getCapacitorEnergyCurrent(SpaceHud::ObjectHandle s) { return s ? O(s)->capacitor : 0.0f; }
        virtual float getCapacitorEnergyMaximum(SpaceHud::ObjectHandle s) { return s ? O(s)->capacitorMax : 0.0f; }
        virtual float getBoosterEnergyCurrent(SpaceHud::ObjectHandle s) { return s ? O(s)->booster : 0.0f; }
        virtual float getBoosterEnergyMaximum(SpaceHud::ObjectHandle s) { return s ? O(s)->boosterMax : 0.0f; }
        virtual bool isBoosterActive(SpaceHud::ObjectHandle s) { return s && O(s)->boosterActive; }
        virtual void clientSetComponentActive(SpaceHud::ObjectHandle s, int i, bool active)
        {
            componentActivations.push_back(std::to_string(i) + "=" + (active ? "1" : "0"));
            if (s && i == SpaceHud::kSlotBooster)
                O(s)->boosterActive = active;
        }
        virtual int getWeaponAmmoCurrent(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->ammo : 0; }
        virtual int getWeaponAmmoMaximum(SpaceHud::ObjectHandle s, int i) { const Component *c = slot(s, i); return c ? c->ammoMax : 0; }
        virtual void getWeaponRefireTimeRemaining(SpaceHud::ObjectHandle s, int weapon, float &remaining, float &total)
        {
            remaining = total = 0.0f;
            if (!s)
                return;
            std::map<int, std::pair<float, float> >::const_iterator it = O(s)->refire.find(weapon);
            if (it != O(s)->refire.end())
            {
                remaining = it->second.first;
                total = it->second.second;
            }
        }
        virtual bool hasMissileTargetAcquisition(SpaceHud::ObjectHandle s) { return s && O(s)->missileAcquisition; }
        virtual float getTimeUntilMissileTargetAcquisition(SpaceHud::ObjectHandle s) { return s ? O(s)->acquisitionTime : 0.0f; }
        virtual std::vector<SpaceHud::ObjectHandle> getShipsTargetingPlayer() { return std::vector<SpaceHud::ObjectHandle>(targetingPlayer.begin(), targetingPlayer.end()); }
        virtual float getShieldHitpointsFrontCurrent(SpaceHud::ObjectHandle s) { return s ? O(s)->shieldFront : 0.0f; }
        virtual float getShieldHitpointsFrontMaximum(SpaceHud::ObjectHandle s) { return s ? O(s)->shieldFrontMax : 0.0f; }
        virtual float getShieldHitpointsBackCurrent(SpaceHud::ObjectHandle s) { return s ? O(s)->shieldBack : 0.0f; }
        virtual float getShieldHitpointsBackMaximum(SpaceHud::ObjectHandle s) { return s ? O(s)->shieldBackMax : 0.0f; }
        virtual float getCurrentChassisHitPoints(SpaceHud::ObjectHandle s) { return s ? O(s)->chassisHp : 0.0f; }
        virtual float getMaximumChassisHitPoints(SpaceHud::ObjectHandle s) { return s ? O(s)->chassisHpMax : 0.0f; }
        virtual bool isValidTargetableSlot(SpaceHud::ObjectHandle s, int i) { return slot(s, i) != nullptr; }
        virtual bool isPobShip(SpaceHud::ObjectHandle s) { return s && O(s)->pob; }
        virtual bool isPlayerControlledShip(SpaceHud::ObjectHandle s) { return s && O(s)->playerControlled; }
        virtual SpaceHud::ObjectHandle getPilot(SpaceHud::ObjectHandle s) { return s ? O(s)->pilot : nullptr; }
        virtual std::string getSpaceMobileType(SpaceHud::ObjectHandle s) { return s ? O(s)->mobileType : std::string(); }
        virtual std::string getSpaceDifficulty(SpaceHud::ObjectHandle s) { return s ? O(s)->difficulty : std::string(); }
        virtual std::string getSpaceFaction(SpaceHud::ObjectHandle s) { return s ? O(s)->faction : std::string(); }
        // the weapon component crcs of the tests: 0x1000 .. 0x1fff missiles, 0x2000 .. 0x2fff countermeasures, 0x3000 .. 0x3fff ammunition guns, others energy
        virtual bool isAmmoConsuming(uint32_t crc) { return crc >= 0x1000 && crc < 0x4000; }
        virtual bool isMissile(uint32_t crc) { return crc >= 0x1000 && crc < 0x2000; }
        virtual bool isCountermeasure(uint32_t crc) { return crc >= 0x2000 && crc < 0x3000; }
        virtual std::string getSlotName(int i) { return "slot" + std::to_string(i); }
        virtual SpaceHud::ObjectHandle closestCapShip(SpaceHud::ObjectHandle) { return closestCap; }
        virtual void engageAutopilotFullyLevel(SpaceHud::ObjectHandle) { ++autopilotCalls; }
        virtual bool isShipDamageLocalHit(const ShipDamageMessage &) { return false; }

        // ---- commands, chat, messages
        virtual void enqueueCommand(const std::string &command, const NetworkId &target, const UIString &) { commands.push_back(command + "|" + target.getValueString()); }
        virtual void sendSystemMessage(const UIString &text) { systemMessages.push_back(N(text)); }
        virtual void showSpatialChat(const NetworkId &source, const NetworkId &listener, const UIString &text)
        {
            spatialChats.push_back(source.getValueString() + ">" + listener.getValueString() + ":" + N(text));
        }
        virtual bool setSpaceConversation(CuiMediator &, const NetworkId &, const UIString &, int) { return false; }
        virtual bool setShipComponentDetail(CuiMediator &, SpaceHud::ObjectHandle) { return false; }

        // ---- preferences, ui
        virtual int getReticleSelect() { return reticleSelect; }
        virtual void connectReticleSelectChanged(const void *owner, const std::function<void()> &changed) { reticleCallbacks[owner] = changed; }
        virtual void disconnectReticleSelectChanged(const void *owner) { reticleCallbacks.erase(owner); }
        void setReticleSelect(int value)
        {
            reticleSelect = value;
            std::map<const void *, std::function<void()> > copy = reticleCallbacks;
            for (std::map<const void *, std::function<void()> >::iterator i = copy.begin(); i != copy.end(); ++i)
                i->second();
        }
        virtual bool getUseSpaceDebugWindows() { return useSpaceDebugWindows; }
        virtual UIString localize(const std::string &table, const std::string &key) { return W(("[" + table + ":" + key + "]").c_str()); }
        virtual bool isObjectViewer(UIWidget &) { return true; }
        virtual void setObjectViewerPaused(UIWidget &, bool paused) { viewerCalls.push_back(paused ? "pause" : "resume"); }
        virtual void setObjectViewerObject(UIWidget &, SpaceHud::ObjectHandle o, bool setup)
        {
            viewerCalls.push_back(std::string("object ") + (o ? O(o)->name : std::string("none")) + (setup ? " setup" : ""));
        }
        virtual bool loadStationHudElements(std::vector<SpaceHud::StationHudElement> &rows)
        {
            rows = stationRows;
            return stationTableLoaded;
        }
        virtual CuiMediator *createHudMediator(const char *kind, UIPage &page)
        {
            std::map<std::string, std::function<CuiMediator *(UIPage &)> >::const_iterator it = creators.find(kind);
            return it == creators.end() ? nullptr : it->second(page);
        }
    };
}

#endif
