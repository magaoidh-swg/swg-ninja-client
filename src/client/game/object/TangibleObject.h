// TangibleObject.h -- a ClientObject that has an appearance, a condition and hit points (weapons, resource containers, installations, creatures ...).
//
#ifndef SWG_CLIENT_GAME_OBJECT_TANGIBLEOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_TANGIBLEOBJECT_H

#include "ClientObject.h"

#include "AutoDeltaSet.h"
#include "AutoDeltaVector.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

class SharedTangibleObjectTemplate;

class TangibleObject : public ClientObject
{
public:
    // the condition bits the client interprets (TangibleObject.cpp); the remaining bits are server defined
    enum ConditionBit
    {
        C_onOff = 0x1,                // lastOnOffStatus
        C_invulnerable = 0x100,       // bit 8: the object cannot be damaged (name decoration)
        C_insured = 0x200,            // bit 9: name decoration refresh
        C_interestingGround = 0x800,  // bit 11: interesting object marker (ground disk)
        C_hiddenChild = 0x4000,       // bit 14: propagated to the child objects
        C_interestingSpace = 0x8000   // bit 15: interesting object marker (space disk)
    };

    struct Messages
    {
        typedef std::pair<TangibleObject *, int> DamageMsg;   // the object and the damage that was added
        struct DamageTaken;
    };

    static void install();

public:
    explicit TangibleObject(const SharedObjectTemplate *newTemplate);
    virtual ~TangibleObject();

    virtual TangibleObject *asTangibleObject();
    virtual const TangibleObject *asTangibleObject() const;
    virtual float alter(float time);
    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual void endBaselines();
    virtual bool isTargettable() const;
    virtual void filterLocalizedName(Unicode::String &localizedName) const;
    virtual void doPostContainerChangeProcessing();
    virtual uint32_t getPvpFlags() const;
    virtual uint32_t getPvpFaction() const;
    // GroundScene::receiveMessage (UpdatePvpStatusMessage) writes +0x3a0 / +0x3a4 directly
    void setPvpStatus(uint32_t flags, uint32_t faction) { m_pvpFlags = flags; m_pvpFaction = faction; }
    virtual const void *getInteriorLayout() const;
    virtual void conditionModified(int oldCondition, int newCondition);
    virtual void maxHitPointsModified(int oldMaxHitPoints, int newMaxHitPoints);

    // CallbackReceiver (secondary base at +0x288): vtable slot 0 calls this when the receiver manager fires
    void performCallback();

    // ---- appearance data / customization
    const std::string &getAppearanceData() const { return m_appearanceData.get(); }
    void setAppearanceData(const std::string &appearanceData);
    void applyAppearanceData(const std::string &appearanceData);      // UNIMPLEMENTED beyond the hook: customization data
    void initializeFromTemplate(const SharedObjectTemplate *objectTemplate);   // appearance; customization through the hook

    // ---- condition / hit points / count
    unsigned int getCondition() const { return m_condition.get(); }
    bool hasCondition(unsigned int condition) const { return (m_condition.get() & condition) != 0; }
    void setCondition(unsigned int condition);
    void clearCondition(unsigned int condition);
    int getCount() const { return m_count.get(); }
    void setCount(int count);
    int getDamageTaken() const { return m_damageTaken.get(); }
    int getMaxHitPoints() const { return m_maxHitPoints.get(); }
    void setDamageTaken(int damageTaken);
    void setMaxHitPoints(int maxHitPoints);
    float getDamageLevel() const;
    void setTestDamageLevel(float level);                              // stores +0x3ac then scheduleForAlter
    bool getVisible() const { return m_visible.get(); }

    const std::set<int> &getVisibleComponents() const { return m_components.get(); }
    const std::vector<NetworkId> &getDefenders() const { return m_defenders.get(); }

    bool getUntargettableOverride() const { return m_untargettableOverride; }
    void setUntargettableOverride(bool untargettableOverride);

    // the required certifications of the template (SharedTangibleObjectTemplate::getCertificationsRequired)
    void getRequiredCertifications(std::vector<std::string> &out) const;

    // remembers an object that is created for the interior layout of this object
    void addClientOnlyInteriorLayoutObject(Object *object);

    // ---- crafting tools and stations.  CraftingToolSyncUi is the ClientSynchronizedUi a crafting tool creates when the player starts crafting with it
    //      (RTTI TangibleObject::CraftingToolSyncUi, vtable, operator new(0x88), base constructor): two AutoDeltaVariable<CachedNetworkId>
    //      (+0x28 the prototype, +0x58 the manufacture schematic), registered with the package in that order (twice)
    class CraftingToolSyncUi;
    void startCrafting();                                              // game object type 0x8001 = tool_crafting only
    void stopCrafting();                                               // same type test
    // the manufacture schematic object of the crafting session of a crafting station (game object type 0x2006 = misc_crafting_station): the object of the
    // CachedNetworkId at the sync ui's +0x58 (the original ends in a __RTDynamicCast to ManufactureSchematicObject, which this library cannot name: the caller casts)
    Object *getCraftingManfSchematicObject() const;
    // access for tests: the prototype id of the crafting tool sync ui (null id without one)
    NetworkId getCraftingPrototypeId() const;
    // test support: gives `owner` a CraftingToolSyncUi (ClientObject::setSynchronizedUi) and returns it; the crafting station case (getCraftingManfSchematicObject) never creates one itself
    static ClientSynchronizedUi *installCraftingToolSyncUiForTesting(TangibleObject &owner);

    // helpers of findClosestInRangeChair (the world query part is UNIMPLEMENTED)
    bool hasFootHardpoint() const;                                     // Appearance::findHardpoint("foot")
    // maxDistanceSquared is a global that the original writes at run time
    static void findClosestChairRecursive(const Vector &position, Object *object, TangibleObject **closest, float *closestDistanceSquared, float maxDistanceSquared);

    // unpredictable server driven predicates
    bool isPlayerOrAttackerFlagged() const;
    bool isAttackable() const;
    bool isEnemyFlagSet() const;
    bool isSameNonZeroFaction(const TangibleObject &other) const;

    static bool getUseTestDamageLevel();                               // DebugFlags ClientGame/TangibleObject useTestDamageLevel
    static void setUseTestDamageLevel(bool enable);

protected:
    struct Callbacks
    {
        struct AppearanceData
        {
            void modified(TangibleObject &target, const std::string &oldValue, const std::string &value, bool isLocal) const;
        };
        struct DamageTaken
        {
            void modified(TangibleObject &target, const int &oldValue, const int &value, bool isLocal) const;
        };
        struct MaxHitPointsModified
        {
            void modified(TangibleObject &target, const int &oldValue, const int &value, bool isLocal) const;
        };
        struct ConditionModified
        {
            void modified(TangibleObject &target, const unsigned int &oldValue, const unsigned int &value, bool isLocal) const;
        };
    };

    void applyConditionChange(unsigned int oldCondition, unsigned int newCondition);
    void setChildrenCondition(bool hidden);
    void updateInterestingObject(unsigned int condition);
    void damageTakenModified(int oldValue, int newValue);
    double damageLevelUnrounded() const;                               // the x87 quotient before it is rounded to float

private:
    TangibleObject(const TangibleObject &);
    TangibleObject &operator=(const TangibleObject &);

    // owner pointers for the callbacks (+0x2b4 / +0x2d0 / +0x2ec / +0x398)
    Archive::AutoDeltaVariableCallback<std::string, Callbacks::AppearanceData, TangibleObject> m_appearanceData;          // +0x28c
    Archive::AutoDeltaVariableCallback<int, Callbacks::DamageTaken, TangibleObject> m_damageTaken;                         // +0x2b8
    Archive::AutoDeltaVariableCallback<int, Callbacks::MaxHitPointsModified, TangibleObject> m_maxHitPoints;                // +0x2d4
    Archive::AutoDeltaVector<NetworkId> m_defenders;                                                                      // +0x2f0
    Archive::AutoDeltaSet<int> m_components;                                                                              // +0x328
    Archive::AutoDeltaVariable<bool> m_visible;                                                                           // +0x35c
    Archive::AutoDeltaVariable<int> m_count;                                                                              // +0x36c
    Archive::AutoDeltaVariableCallback<unsigned int, Callbacks::ConditionModified, TangibleObject> m_condition;            // +0x380

    uint32_t m_reserved39c;                                // +0x39c
    uint32_t m_pvpFlags;                                   // +0x3a0
    uint32_t m_pvpFaction;                                 // +0x3a4
    float m_lastDamageLevel;                               // +0x3a8
    float m_testDamageLevel;                               // +0x3ac
    bool m_lastOnOffStatus;                                // +0x3b0
    bool m_isReceivingCallbacks;                           // +0x3b1
    Watcher<Object> m_interestingAttachedObject;           // +0x3b4
    bool m_untargettableOverride;                          // 0x3bc (sets it; isTargettable returns false while it is set, else asks the template)
    std::vector<Watcher<Object> > *m_clientOnlyInteriorLayoutObjectList;   // +0x3c0
};

#endif
