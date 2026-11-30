// TangibleObject.cpp -- see TangibleObject.h.
#include "CreatureArchive.h"      // Archive::get / put of CachedNetworkId, before the AutoDelta templates are instantiated
#include "TangibleObject.h"

#include "AlterResult.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CachedNetworkId.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "ClientObjectExternals.h"
#include "ExitChain.h"
#include "GameObjectTypes.h"
#include "ObjectExternals.h"
#include "Property.h"
#include "SharedObjectTemplate.h"
#include "SharedTangibleObjectTemplate.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace
{
    bool s_useTestDamageLevel = false;    // DebugFlags "ClientGame/TangibleObject" "useTestDamageLevel"
    bool s_logChangedConditions = false;  // "logChangedConditions"

    typedef MessageDispatch::Transceiver<const TangibleObject::Messages::DamageMsg &, TangibleObject::Messages::DamageTaken> DamageTransceiver;
    DamageTransceiver &damageTransceiver() { static DamageTransceiver *const t = new DamageTransceiver; return *t; }   // typeid string

    ClientObjectExternals::Hooks &hooks() { return ClientObjectExternals::hooks(); }

    const unsigned int s_conditionOnOff = 0x1u;

    const int s_gotToolCrafting = 0x8001;             // GOT_tool_crafting (the test)
    const int s_gotMiscCraftingStation = 0x2006;      // GOT_misc_crafting_station (the test)

    void enqueueCommandByName(const char *name, const NetworkId &target)
    {
        const ClientObjectExternals::Hooks &h = hooks();
        if (h.enqueueCommand)
            h.enqueueCommand(Crc::normalizeAndCalculate(name), target, Unicode::String());      // ClientCommandQueue::enqueueCommand(crc, id, "")
        else
            std::fprintf(stderr, "UNIMPLEMENTED: TangibleObject: ClientCommandQueue::enqueueCommand is not bound; \"%s\" is not sent\n", name);
    }
}

// The synchronized ui of a crafting tool (RTTI TangibleObject::CraftingToolSyncUi, vtable { 0 deleting destructor, 1 ClientSynchronizedUi::endBaselines }).
// Constructor: the base (owner, package), the two CachedNetworkId variables, then two registrations with the package.
// Destructor body: the members in reverse order, then the base.  The server's baseline for it carries the two ids in that order.
class TangibleObject::CraftingToolSyncUi : public ClientSynchronizedUi
{
public:
    explicit CraftingToolSyncUi(TangibleObject &owner)
        : ClientSynchronizedUi(&m_package), m_owner(&owner), m_package(), m_prototype(), m_manfSchematic()
    {
        m_package.addVariable(m_prototype);
        m_package.addVariable(m_manfSchematic);
    }
    const CachedNetworkId &getPrototype() const { return m_prototype.get(); }
    const CachedNetworkId &getManfSchematic() const { return m_manfSchematic.get(); }
    TangibleObject *getOwner() const { return m_owner; }
    Archive::AutoDeltaByteStream &getPackageForTesting() { return m_package; }

private:
    CraftingToolSyncUi(const CraftingToolSyncUi &);
    CraftingToolSyncUi &operator=(const CraftingToolSyncUi &);

    TangibleObject *m_owner;                                       // +4
    Archive::AutoDeltaByteStream m_package;                        // +8 (declared first: the variables register themselves with it)
    Archive::AutoDeltaVariable<CachedNetworkId> m_prototype;       // +0x28
    Archive::AutoDeltaVariable<CachedNetworkId> m_manfSchematic;   // +0x58
};

// ---------------------------------------------------------------------------------------------------------------------------------------
// install

// InstallTimer("TangibleObject::install"); registers the debug flags useTestDamageLevel / logChangedConditions and the ExitChain entry
// "TangibleObjectNamespace::remove" (which unregisters the flags)
void TangibleObject::install()
{
    s_useTestDamageLevel = false;
    s_logChangedConditions = false;
}

bool TangibleObject::getUseTestDamageLevel() { return s_useTestDamageLevel; }
void TangibleObject::setUseTestDamageLevel(bool enable) { s_useTestDamageLevel = enable; }

// ---------------------------------------------------------------------------------------------------------------------------------------
// construction

TangibleObject::TangibleObject(const SharedObjectTemplate *newTemplate)
    : ClientObject(newTemplate, hooks().getTangibleNotification()),
      m_appearanceData(),
      m_damageTaken(0),
      m_maxHitPoints(0),
      m_defenders(),
      m_components(),
      m_visible(true),
      m_count(0),
      m_condition(0u),
      m_reserved39c(0),
      m_pvpFlags(0),
      m_pvpFaction(0),
      m_lastDamageLevel(0.0f),
      m_testDamageLevel(0.0f),
      m_lastOnOffStatus(false),
      m_isReceivingCallbacks(false),
      m_interestingAttachedObject(),
      m_untargettableOverride(false),
      m_clientOnlyInteriorLayoutObjectList(0)
{
    m_appearanceData.setSourceObject(this);   // +0x2b4
    m_damageTaken.setSourceObject(this);      // +0x2d0
    m_maxHitPoints.setSourceObject(this);     // +0x2ec
    m_condition.setSourceObject(this);        // +0x398

    addSharedVariable(m_appearanceData);      // +0x28c
    addSharedVariable(m_components);          // +0x328
    addSharedVariable(m_condition);           // +0x380
    addSharedVariable(m_count);               // +0x36c
    addSharedVariable(m_damageTaken);         // +0x2b8
    addSharedVariable(m_maxHitPoints);        // +0x2d4
    addSharedVariable(m_visible);             // +0x35c
    addSharedVariable_np(m_defenders);        // +0x2f0

    initializeFromTemplate(newTemplate);

    if (Property *const collision = hooks().createClientCollisionProperty(*this))
        addProperty(*collision);

    // `cmp [esi+0x2e0],1000` / `lea ecx,[esi+0x2d4]` / `call [edx+0x1c]`: single player objects get 1000 HIT POINTS (m_maxHitPoints +0x2d4)
    if (hooks().getSinglePlayer())
    {
        if (m_maxHitPoints.get() != 1000)
            m_maxHitPoints.set(1000);
    }
}

TangibleObject::~TangibleObject()
{
    getWatchedByList().clear();

    if (Object *const interesting = m_interestingAttachedObject.getPointer())
    {
        delete interesting;       // virtual destructor, delete flag 1
        m_interestingAttachedObject = static_cast<Object *>(0);
    }

    if (m_isReceivingCallbacks)
    {
        if (hooks().callbackManagerIsInstalled())
            hooks().callbackManagerRemove(*this);
        m_isReceivingCallbacks = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// template initialisation

// `if (tool application || !template->getOnlyVisibleInTools)`: create the appearance from the template and (re)build the customization data
void TangibleObject::initializeFromTemplate(const SharedObjectTemplate *objectTemplate)
{
    if (!objectTemplate)
        return;
    const SharedTangibleObjectTemplate *const tangibleTemplate = dynamic_cast<const SharedTangibleObjectTemplate *>(objectTemplate);
    if (!tangibleTemplate)
        return;

    if (hooks().isToolApplication() || !tangibleTemplate->getOnlyVisibleInTools())
    {
        Appearance *appearance = 0;
        const std::string &appearanceName = tangibleTemplate->getAppearanceFilename();
        if (!appearanceName.empty())
            appearance = AppearanceTemplateList::createAppearance(appearanceName.c_str());

        // an existing customization data property is replaced
        if (Property *const existing = getProperty(PropertyIds::customizationDataProperty))
        {
            removeProperty(PropertyIds::customizationDataProperty);
            delete existing;
        }
        hooks().tangibleInitializeCustomization(*this, *tangibleTemplate, appearance);   // template vtable slot 17

        if (appearance)
            setAppearance(appearance);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// virtuals

TangibleObject *TangibleObject::asTangibleObject() { return this; }
const TangibleObject *TangibleObject::asTangibleObject() const { return this; }
void TangibleObject::doPostContainerChangeProcessing() {}
uint32_t TangibleObject::getPvpFlags() const { return m_pvpFlags; }
uint32_t TangibleObject::getPvpFaction() const { return m_pvpFaction; }
const void *TangibleObject::getInteriorLayout() const { return 0; }

float TangibleObject::alter(float time)
{
    const float result = ClientObject::alter(time);
    if (result == AlterResult::cms_kill)
        return result;

    if (const ClientDataFile *const clientData = getClientData())
    {
        // the damage level is a float10 in the original: the comparison with the last (float) level is done on the unrounded value
        const double unrounded = s_useTestDamageLevel ? static_cast<double>(m_testDamageLevel) : damageLevelUnrounded();
        const float level = static_cast<float>(unrounded);
        if (unrounded != static_cast<double>(m_lastDamageLevel))
        {
            hooks().clientDataFileApplyDamageLevel(clientData, *this, (m_condition.get() & s_conditionOnOff) != 0, m_lastDamageLevel, level);
            m_lastDamageLevel = level;
        }
    }

    // The tail of alter: while the object's appearance was rendered this frame the interesting object
    // disk (+0x3b8) is put a quarter metre above the smoothed head point: translation = Vector::unitY * 0.25 + CuiObjectTextManager::
    // getCurrentObjectHeadPoint_o (object space), written into the disk's object-to-parent transform (+0x5c / +0x6c / +0x7c), then positionChanged(false,
    // old position) (vtable +0x50) -- Object::setPosition_p.
    if (Object *const disk = m_interestingAttachedObject.getPointer())
    {
        const Appearance *const appearance = getAppearance();
        if (appearance && appearance->getRenderedThisFrame())
        {
            const float offsetX = Vector::unitY.x * 0.25f;
            const float offsetY = Vector::unitY.y * 0.25f;
            const float offsetZ = Vector::unitY.z * 0.25f;
            Vector head;
            if (hooks().getCurrentObjectHeadPoint_o(*this, head))
                disk->setPosition_p(Vector(offsetX + head.x, offsetY + head.y, offsetZ + head.z));
        }
    }
    return result;
}

void TangibleObject::addToWorld()
{
    Object::addToWorld();
    updateInterestingObject(m_condition.get());
}

void TangibleObject::removeFromWorld()
{
    if (m_clientOnlyInteriorLayoutObjectList)
    {
        for (size_t i = 0; i < m_clientOnlyInteriorLayoutObjectList->size(); ++i)
        {
            Object *const object = (*m_clientOnlyInteriorLayoutObjectList)[i].getPointer();
            if (object)
            {
                if (object->getAttachedTo())
                    object->detachFromObjectKeepCell();   // vtable slot 14 (+0x38)
                delete object;
            }
        }
        delete m_clientOnlyInteriorLayoutObjectList;
        m_clientOnlyInteriorLayoutObjectList = 0;
    }

    if (Object *const interesting = m_interestingAttachedObject.getPointer())
    {
        delete interesting;
        m_interestingAttachedObject = static_cast<Object *>(0);
    }
    Object::removeFromWorld();
}

void TangibleObject::endBaselines()
{
    ClientObject::endBaselines();
    applyConditionChange(0, m_condition.get());
    m_lastOnOffStatus = (m_condition.get() & s_conditionOnOff) != 0;
    setChildrenCondition(((m_condition.get() >> 14) & 1) != 0);
}

// `mov al,[ecx+0x3bc]; test al,al; jne (xor eax,eax; ret)`: while the UNtargettable override is set the object is not targettable
// otherwise the template's `targetable` parameter decides (SharedTangibleObjectTemplate, testData false)
bool TangibleObject::isTargettable() const
{
    if (m_untargettableOverride)
        return false;
    const SharedTangibleObjectTemplate *const t = dynamic_cast<const SharedTangibleObjectTemplate *>(getObjectTemplate());
    return t && t->getTargetable();
}

// a crafting tool (game object type 0x8001) creates its synchronized ui once (operator new(0x88) + the base / member constructors, then
// ClientObject::setSynchronizedUi) and asks the server for its data with the command "synchronizedUiListen" (the crc of the name, built on
// first use) aimed at itself with empty parameters.  Other types do nothing.
void TangibleObject::startCrafting()
{
    if (getGameObjectType() != s_gotToolCrafting)
        return;
    if (getClientSynchronizedUi() == nullptr)           // +0x164
        setSynchronizedUi(new CraftingToolSyncUi(*this));
    enqueueCommandByName("synchronizedUiListen", getNetworkId());
}

// the same type test; the command "synchronizedUiStopListening" at itself.  The synchronized ui stays (the original never deletes it here).
void TangibleObject::stopCrafting()
{
    if (getGameObjectType() != s_gotToolCrafting)
        return;
    enqueueCommandByName("synchronizedUiStopListening", getNetworkId());
}

// type 0x2006 only; the sync ui's second CachedNetworkId (+0x68 = the value of the variable at +0x58) resolves
Object *TangibleObject::getCraftingManfSchematicObject() const
{
    if (getGameObjectType() != s_gotMiscCraftingStation)
        return nullptr;
    const CraftingToolSyncUi *const sync = dynamic_cast<const CraftingToolSyncUi *>(getClientSynchronizedUi());   // the original: safe_cast (a checked cast in the debug build only)
    if (!sync)
        return nullptr;
    return sync->getManfSchematic().getObject();
}

ClientSynchronizedUi *TangibleObject::installCraftingToolSyncUiForTesting(TangibleObject &owner)
{
    CraftingToolSyncUi *const ui = new CraftingToolSyncUi(owner);
    owner.setSynchronizedUi(ui);
    return ui;
}

NetworkId TangibleObject::getCraftingPrototypeId() const
{
    const CraftingToolSyncUi *const sync = dynamic_cast<const CraftingToolSyncUi *>(getClientSynchronizedUi());
    return sync ? sync->getPrototype().getNetworkId() : NetworkId();
}

void TangibleObject::setUntargettableOverride(bool untargettableOverride) { m_untargettableOverride = untargettableOverride; }

// vehicles (game object type category 0x10000) show their disabled / destroyed state in the name
void TangibleObject::filterLocalizedName(Unicode::String &localizedName) const
{
    ClientObject::filterLocalizedName(localizedName);
    if (GameObjectTypes::isTypeOf(static_cast<unsigned int>(getGameObjectType()), 0x10000u))
    {
        const unsigned int condition = m_condition.get();
        if (getMaxHitPoints() == 0 && ((condition >> 8) & 1) == 0)
            hooks().tangibleDecorateName(*this, "shared", "vehicle_destroyed_name_prose", localizedName);   // StringId("shared", "vehicle_destroyed_name_prose")
        else
        {
            if (((condition >> 9) & 1) == 0)
                return;
            if (getMaxHitPoints() < 1)
                return;
            if (((condition >> 8) & 1) != 0)
                return;
            hooks().tangibleDecorateName(*this, "shared", "vehicle_disabled_name_prose", localizedName);    // StringId("shared", "vehicle_disabled_name_prose")
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// callbacks and the state they maintain

// CallbackReceiver slot 0: `if (isInWorld) updateInterestingObject(*(this - 0x288 + 0x38c))`
void TangibleObject::performCallback()
{
    if (isInWorld())
        updateInterestingObject(m_condition.get());
}

void TangibleObject::Callbacks::AppearanceData::modified(TangibleObject &target, const std::string &, const std::string &value, bool) const
{
    target.applyAppearanceData(value);
}

// a non-empty customization string is loaded into the customization data property; only when that property exists (getProperty
// with its id) the object is scheduled for alter
void TangibleObject::applyAppearanceData(const std::string &appearanceData)
{
    if (!appearanceData.empty())
    {
        if (hooks().tangibleApplyAppearanceData(*this, appearanceData))   // getCustomizationData, loadFromString, release
            scheduleForAlter();   // vtable slot 15 (+0x3c)
    }
}

// nothing when the string is unchanged
void TangibleObject::setAppearanceData(const std::string &appearanceData)
{
    if (appearanceData != m_appearanceData.get())
        m_appearanceData.set(appearanceData);   // vtable slot 7
}

void TangibleObject::Callbacks::DamageTaken::modified(TangibleObject &target, const int &oldValue, const int &value, bool) const
{
    target.damageTakenModified(oldValue, value);
}

// when the object is initialised and the damage grew, DamageTaken is sent with the added amount
void TangibleObject::damageTakenModified(int oldValue, int newValue)
{
    if (isInitialized() && oldValue < newValue)
    {
        const Messages::DamageMsg message(this, newValue - oldValue);
        damageTransceiver().emitMessage(message);
    }
}

// vtable slot 44 (+0xb0)
void TangibleObject::Callbacks::MaxHitPointsModified::modified(TangibleObject &target, const int &oldValue, const int &value, bool) const
{
    target.maxHitPointsModified(oldValue, value);
}

// the localized name changes when the hit points become zero / non-zero
void TangibleObject::maxHitPointsModified(int oldMaxHitPoints, int newMaxHitPoints)
{
    if (!isInitialized())
        return;
    if (oldMaxHitPoints < 1)
    {
        if (newMaxHitPoints > 0)
            setLocalizedNameDirty();
        return;
    }
    if (newMaxHitPoints > 0)
        return;
    setLocalizedNameDirty();
}

// vtable slot 43 (+0xac)
void TangibleObject::Callbacks::ConditionModified::modified(TangibleObject &target, const unsigned int &oldValue, const unsigned int &value, bool) const
{
    target.conditionModified(static_cast<int>(oldValue), static_cast<int>(value));
}

void TangibleObject::conditionModified(int oldCondition, int newCondition)
{
    if (isInitialized())
        applyConditionChange(static_cast<unsigned int>(oldCondition), static_cast<unsigned int>(newCondition));
}

void TangibleObject::applyConditionChange(unsigned int oldCondition, unsigned int newCondition)
{
    if (((oldCondition ^ newCondition) & 0x200u) != 0)
        setLocalizedNameDirty();

    if (const ClientDataFile *const clientData = getClientData())
    {
        const bool onOff = (newCondition & s_conditionOnOff) != 0;
        if (onOff != m_lastOnOffStatus)
        {
            hooks().clientDataFileApplyStaticEndBaselines(clientData, *this, onOff);   // clientData, object, on/off
            m_lastOnOffStatus = onOff;
        }
    }

    if (isInWorld())
        updateInterestingObject(newCondition);

    if (((newCondition >> 11) & 1) == 0 && ((newCondition >> 15) & 1) == 0)
    {
        if (m_isReceivingCallbacks)
        {
            hooks().callbackManagerRemove(*this);
            m_isReceivingCallbacks = false;
        }
    }
    else if (!m_isReceivingCallbacks)
    {
        hooks().callbackManagerAdd(*this);
        m_isReceivingCallbacks = true;
    }

    if ((((newCondition >> 14) & 1) != ((oldCondition >> 14) & 1)))
        setChildrenCondition(((newCondition >> 14) & 1) != 0);

    if (isInWorld())
        scheduleForAlter();   // vtable slot 15
}

// the child objects that are tangible objects get the hidden bit
void TangibleObject::setChildrenCondition(bool hidden)
{
    for (int i = 0; i < getNumberOfChildObjects(); ++i)   // re-evaluated each iteration
    {
        Object *const child = getChildObject(i);
        if (child && child->isChildObject())
        {
            ClientObject *const clientObject = child->asClientObject();
            if (clientObject)
            {
                if (TangibleObject *const tangible = clientObject->asTangibleObject())
                {
                    if (hidden)
                        tangible->setCondition(0x4000u);
                    else
                        tangible->clearCondition(0x4000u);
                }
            }
        }
    }
}

void TangibleObject::setCondition(unsigned int condition)
{
    const unsigned int old = m_condition.get();
    const unsigned int value = old | condition;
    if (value != m_condition.get())
        m_condition.set(value);
    if (hooks().getSinglePlayer())
        conditionModified(static_cast<int>(old), static_cast<int>(m_condition.get()));   // vtable slot 43
}

void TangibleObject::clearCondition(unsigned int condition)
{
    const unsigned int old = m_condition.get();
    const unsigned int value = ~condition & old;
    if (value != m_condition.get())
        m_condition.set(value);
    if (hooks().getSinglePlayer())
        conditionModified(static_cast<int>(old), static_cast<int>(m_condition.get()));
}

// only a single player client changes the count itself
void TangibleObject::setCount(int count)
{
    if (hooks().getSinglePlayer() && count != m_count.get())
        m_count.set(count);
}

void TangibleObject::setDamageTaken(int damageTaken)
{
    if (damageTaken != m_damageTaken.get())
        m_damageTaken.set(damageTaken);
}

void TangibleObject::setMaxHitPoints(int maxHitPoints)
{
    if (maxHitPoints != m_maxHitPoints.get())
        m_maxHitPoints.set(maxHitPoints);
}

// damage taken / max hit points (x87 float10 quotient; 0 without hit points)
double TangibleObject::damageLevelUnrounded() const
{
    const int maxHitPoints = getMaxHitPoints();
    if (maxHitPoints == 0)
        return 0.0;
    return static_cast<double>(getDamageTaken()) / static_cast<double>(maxHitPoints);
}

float TangibleObject::getDamageLevel() const { return static_cast<float>(damageLevelUnrounded()); }

void TangibleObject::setTestDamageLevel(float level)
{
    m_testDamageLevel = level;
    scheduleForAlter();   // vtable slot 15 (+0x3c)
}

// the "interesting object" disk that is attached to objects with condition bit 11 (ground) or 15 (space)
void TangibleObject::updateInterestingObject(unsigned int condition)
{
    if (Object *const old = m_interestingAttachedObject.getPointer())
    {
        delete old;
        m_interestingAttachedObject = static_cast<Object *>(0);
    }

    if (!hooks().showInterestingAppearance())   // CuiPreferences byte (image default 1), not a callback manager state
        return;
    if (((condition >> 11) & 1) == 0 && ((condition >> 15) & 1) == 0)
        return;

    Object *const disk = new Object();   // operator new(0xa0)
    m_interestingAttachedObject = disk;
    const char *const appearanceName = ((condition >> 15) & 1) == 0 ? "appearance/info_disk.apt" : "appearance/space_info_disk.apt";
    disk->setAppearance(AppearanceTemplateList::createAppearance(appearanceName));
    if (const ObjectNotification *const notification = hooks().getIntangibleNotification())
        disk->addNotification(*notification);
    hooks().renderWorldAddObjectNotifications(*disk);
    disk->attachToObject_p(this, false);
    disk->addToWorld();                                  // vtable slot 2
    if (Dynamics *const dynamics = hooks().createRotatingDynamics(*disk, 0.5f, 0.0f, 0.0f))   // the rotation rate
        disk->setDynamics(dynamics);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// misc accessors

// SharedTangibleObjectTemplate::getCertificationsRequired for every index (count, element)
void TangibleObject::getRequiredCertifications(std::vector<std::string> &out) const
{
    const SharedTangibleObjectTemplate *const t = dynamic_cast<const SharedTangibleObjectTemplate *>(getObjectTemplate());
    if (!t)
        return;
    const int count = t->getCertificationsRequiredCount();
    for (int i = 0; i < count; ++i)
        out.push_back(t->getCertificationsRequired(i));
}

void TangibleObject::addClientOnlyInteriorLayoutObject(Object *object)
{
    if (!m_clientOnlyInteriorLayoutObjectList)
        m_clientOnlyInteriorLayoutObjectList = new std::vector<Watcher<Object> >;
    m_clientOnlyInteriorLayoutObjectList->push_back(Watcher<Object>(object));
}

// appearance->findHardpoint("foot", transform)
bool TangibleObject::hasFootHardpoint() const
{
    const Appearance *const appearance = getAppearance();
    if (!appearance)
        return false;
    Transform transform;
    return appearance->findHardpoint(TemporaryCrcString("foot", true), transform);
}

// the closest tangible object with the foot hardpoint, recursively through the child objects
void TangibleObject::findClosestChairRecursive(const Vector &position, Object *object, TangibleObject **closest, float *closestDistanceSquared, float maxDistanceSquared)
{
    ClientObject *const clientObject = object->asClientObject();
    if (clientObject)
    {
        TangibleObject *const tangible = clientObject->asTangibleObject();
        if (tangible && tangible->hasFootHardpoint())
        {
            // *(+0x5c / +0x6c / +0x7c): the parent-space translation of the transform.  x87 at PC_53: only dx is stored as a float
            // (fstp [ebp+0x14]); dy, dz, the products and the sum (dz*dz + dy*dy) + dx*dx stay in registers, both comparisons use the unrounded sum and
            // the stored distance is rounded to float
            const Vector translation = tangible->getPosition_p();
            const double dx = static_cast<float>(static_cast<double>(position.x) - static_cast<double>(translation.x));
            const double dy = static_cast<double>(position.y) - static_cast<double>(translation.y);
            const double dz = static_cast<double>(position.z) - static_cast<double>(translation.z);
            const double distanceSquared = (dz * dz + dy * dy) + dx * dx;
            if (distanceSquared < static_cast<double>(*closestDistanceSquared) && distanceSquared < static_cast<double>(maxDistanceSquared))
            {
                *closestDistanceSquared = static_cast<float>(distanceSquared);
                *closest = tangible;
            }
        }
    }
    for (int i = 0; i < object->getNumberOfChildObjects(); ++i)
    {
        Object *const child = object->getChildObject(i);
        if (child)
            findClosestChairRecursive(position, child, closest, closestDistanceSquared, maxDistanceSquared);
    }
}

// `if (!(m_pvpFlags... +0x3a0 & 0x10)) return Game::getPlayer == this; return true`
bool TangibleObject::isPlayerOrAttackerFlagged() const
{
    if ((m_pvpFlags & 0x10u) == 0)
        return hooks().getPlayer() == this;
    return true;
}

bool TangibleObject::isAttackable() const
{
    if (hooks().getSinglePlayer())
        return true;
    if (((m_condition.get() >> 8) & 1) == 0 && (getPvpFlags() & 1u) != 0)
        return true;
    return false;
}

bool TangibleObject::isEnemyFlagSet() const { return ((getPvpFlags() >> 5) & 1u) != 0; }

bool TangibleObject::isSameNonZeroFaction(const TangibleObject &other) const
{
    const uint32_t faction = getPvpFaction();
    return faction != 0 && other.getPvpFaction() == faction;
}
