// ClientMissionObject.cpp -- see ClientMissionObject.h.
#include "ClientMissionObject.h"

#include "CrcStrings.h"
#include "ObjectSocialExternals.h"
#include "Transceiver.h"

#include <cstring>

namespace
{
    // The twenty eight mission type crcs, CrcLowerString::calculateCrc of the names; the static initialiser (in this order)
    struct TypeNames
    {
        uint32_t destroy, recon, deliver, escorttocreator, escort, bounty, survey, crafting, musician, dancer, entertainer, hunting;
        uint32_t spaceAssassination, spaceDelivery, spaceDeliveryDuty, spaceDestroy, spaceDestroyDuty, spaceSurpriseAttack, spaceEscort, spaceEscortDuty,
            spaceInspection, spacePatrol, spaceRecovery, spaceRecoveryDuty, spaceRescue, spaceRescueDuty, spaceBattle, spaceSurvival;
        TypeNames()
            : destroy(ClientMissionObject::getTypeCrc("destroy")),
              recon(ClientMissionObject::getTypeCrc("recon")),
              deliver(ClientMissionObject::getTypeCrc("deliver")),
              escorttocreator(ClientMissionObject::getTypeCrc("escorttocreator")),
              escort(ClientMissionObject::getTypeCrc("escort")),
              bounty(ClientMissionObject::getTypeCrc("bounty")),
              survey(ClientMissionObject::getTypeCrc("survey")),
              crafting(ClientMissionObject::getTypeCrc("crafting")),
              musician(ClientMissionObject::getTypeCrc("musician")),
              dancer(ClientMissionObject::getTypeCrc("dancer")),
              entertainer(ClientMissionObject::getTypeCrc("entertainer")),
              hunting(ClientMissionObject::getTypeCrc("hunting")),
              spaceAssassination(ClientMissionObject::getTypeCrc("space_assassination")),
              spaceDelivery(ClientMissionObject::getTypeCrc("space_delivery")),
              spaceDeliveryDuty(ClientMissionObject::getTypeCrc("space_delivery_duty")),
              spaceDestroy(ClientMissionObject::getTypeCrc("space_destroy")),
              spaceDestroyDuty(ClientMissionObject::getTypeCrc("space_destroy_duty")),
              spaceSurpriseAttack(ClientMissionObject::getTypeCrc("space_surprise_attack")),
              spaceEscort(ClientMissionObject::getTypeCrc("space_escort")),
              spaceEscortDuty(ClientMissionObject::getTypeCrc("space_escort_duty")),
              spaceInspection(ClientMissionObject::getTypeCrc("space_inspection")),
              spacePatrol(ClientMissionObject::getTypeCrc("space_patrol")),
              spaceRecovery(ClientMissionObject::getTypeCrc("space_recovery")),
              spaceRecoveryDuty(ClientMissionObject::getTypeCrc("space_recovery_duty")),
              spaceRescue(ClientMissionObject::getTypeCrc("space_rescue")),
              spaceRescueDuty(ClientMissionObject::getTypeCrc("space_rescue_duty")),
              spaceBattle(ClientMissionObject::getTypeCrc("space_battle")),
              spaceSurvival(ClientMissionObject::getTypeCrc("space_survival"))
        {
        }
    };

    const TypeNames &types()
    {
        static const TypeNames t;
        return t;
    }

    // the icon file names (static std::strings initialised)
    const char kDestroyIcon[] = "appearance/ui_destroy.spr";
    const char kDeliverIcon[] = "appearance/ui_deliver.spr";
    const char kBountyIcon[] = "appearance/ui_bounty.spr";
    const char kSurveyIcon[] = "appearance/ui_survey.spr";
    const char kPerformIcon[] = "appearance/ui_perform.spr";
    const char kCraftIcon[] = "appearance/ui_craft.spr";
    const char kReconIcon[] = "appearance/ui_recon.spr";
    const char kEscortIcon[] = "appearance/ui_escort.spr";

    typedef MessageDispatch::Transceiver<const ClientMissionObject::Messages::EnteredMissionBag::Payload &, ClientMissionObject::Messages::EnteredMissionBag> EnteredMissionBagTransceiver;
    typedef MessageDispatch::Transceiver<const ClientMissionObject::Messages::LeftMissionBag::Payload &, ClientMissionObject::Messages::LeftMissionBag> LeftMissionBagTransceiver;
    EnteredMissionBagTransceiver &enteredMissionBag() { static EnteredMissionBagTransceiver *const t = new EnteredMissionBagTransceiver; return *t; }
    LeftMissionBagTransceiver &leftMissionBag() { static LeftMissionBagTransceiver *const t = new LeftMissionBagTransceiver; return *t; }

    // map<Watcher<ClientMissionObject>, NetworkId> ordered by the watched pointer
    struct WatcherLess
    {
        bool operator()(const Watcher<ClientMissionObject> &a, const Watcher<ClientMissionObject> &b) const { return a.getPointer() < b.getPointer(); }
    };
    typedef std::map<Watcher<ClientMissionObject>, NetworkId, WatcherLess> DeferredMap;
    DeferredMap &deferredMap() { static DeferredMap m; return m; }
}

uint32_t ClientMissionObject::getTypeCrc(const char *typeName)
{
    return CrcLowerString::calculateCrc(typeName);
}

// the body that selects the icon
const char *ClientMissionObject::getTypeAppearancePath(uint32_t value)
{
    const TypeNames &t = types();
    if (value == t.destroy) return kDestroyIcon;
    if (value == t.deliver) return kDeliverIcon;
    if (value == t.bounty) return kBountyIcon;
    if (value == t.survey) return kSurveyIcon;
    if (value == t.entertainer || value == t.musician || value == t.dancer) return kPerformIcon;
    if (value == t.crafting) return kCraftIcon;
    if (value == t.recon) return kReconIcon;
    if (value == t.escort || value == t.escorttocreator) return kEscortIcon;
    if (value == t.hunting) return kDestroyIcon;
    if (value == t.spaceAssassination || value == t.spaceDelivery || value == t.spaceDeliveryDuty || value == t.spaceDestroy || value == t.spaceDestroyDuty ||
        value == t.spaceSurpriseAttack || value == t.spaceEscort || value == t.spaceEscortDuty || value == t.spaceInspection || value == t.spacePatrol ||
        value == t.spaceRecovery || value == t.spaceRecoveryDuty || value == t.spaceRescue || value == t.spaceRescueDuty || value == t.spaceBattle ||
        value == t.spaceSurvival)
        return kEscortIcon;
    return kDestroyIcon;   // the destroy icon, set before the chain, is used when nothing matches
}

ClientMissionObject::ClientMissionObject(const SharedObjectTemplate *newTemplate)
    : IntangibleObject(newTemplate),
      m_description(),
      m_difficulty(),
      m_endLocation(),
      m_missionCreator(),
      m_missionType(),
      m_reward(),
      m_startLocation(),
      m_targetAppearanceCrc(),
      m_title(),
      m_status(),
      m_targetName(),
      m_waypoint(),
      m_localWaypoint()
{
    m_missionType.setSourceObject(this);   // +0x384
    m_status.setSourceObject(this);        // +0x460
    m_waypoint.setSourceObject(this);      // +0x510

    // the registration order of the constructor (ClientObject::addSharedVariable)
    addSharedVariable(m_difficulty);           // +0x2e4
    addSharedVariable(m_endLocation);          // +0x2f8
    addSharedVariable(m_missionCreator);       // +0x348
    addSharedVariable(m_reward);               // +0x388
    addSharedVariable(m_startLocation);        // +0x3a0
    addSharedVariable(m_targetAppearanceCrc);  // +0x3f0
    addSharedVariable(m_description);          // +0x2a0
    addSharedVariable(m_title);                // +0x404
    addSharedVariable(m_status);               // +0x448
    addSharedVariable(m_missionType);          // +0x36c
    addSharedVariable(m_targetName);           // +0x464
    addSharedVariable(m_waypoint);             // +0x488
}

// the local waypoint is removed from the alter scheduler and deleted
ClientMissionObject::~ClientMissionObject()
{
    if (m_localWaypoint.getPointer())
        ObjectSocialExternals::hooks().destroyWaypointObject(m_localWaypoint.getPointer());
}

void ClientMissionObject::updateName()
{
    if (getTitle().isValid())
        setObjectName(getTitle().localize());
}

void ClientMissionObject::Callbacks::StatusChange::modified(ClientMissionObject &target, const int &, const int &, bool)
{
    enteredMissionBag().emitMessage(target);
    target.updateName();
}

void ClientMissionObject::Callbacks::TypeChange::modified(ClientMissionObject &target, const unsigned int &oldValue, const unsigned int &newValue, bool)
{
    if (oldValue == newValue)
        return;
    ObjectSocialExternals::hooks().setMissionAppearance(target, ClientMissionObject::getTypeAppearancePath(newValue));
    target.updateName();
}

void ClientMissionObject::Callbacks::WaypointChange::modified(ClientMissionObject &target, const Waypoint &oldValue, const Waypoint &newValue, bool)
{
    ObjectSocialExternals::Hooks &hooks = ObjectSocialExternals::hooks();
    ClientWaypointObject *wp = hooks.findWaypointObject(oldValue.getNetworkId());
    bool wpAlive = true;
    if (wp)
    {
        hooks.assignWaypoint(*wp, newValue);
    }
    else
    {
        // the bag OBJECT (NetworkIdManager::getObjectById of the slot content) must exist and differ from the container OBJECT of the
        // mission (ContainedByProperty::getContainedBy, NULL when the mission is contained by nothing).  A mission contained by nothing therefore gets
        // its waypoint object too: only "inside the bag" suppresses it.
        const NetworkId missionBag = hooks.getMissionBagId();
        const NetworkId containedBy = hooks.getContainerId(target);
        if (missionBag != NetworkId::cms_invalid && missionBag != containedBy)
        {
            // create the client only waypoint object and put it into the mission's container
            wp = hooks.createClientWaypoint(newValue);
            if (wp)
            {
                if (ClientWaypointObject *const current = target.getLocalWaypoint())
                    hooks.destroyWaypointObject(current);
                if (hooks.addToMissionContainer(target, *wp))
                {
                    target.setLocalWaypoint(wp);
                }
                else
                {
                    // the original deletes the new waypoint, stores NULL and then still names the deleted object (a use after free in the original); here the
                    // name is simply not applied
                    hooks.destroyWaypointObject(wp);
                    target.setLocalWaypoint(0);
                    wpAlive = false;
                }
            }
        }
    }

    if (wp && wpAlive)
        wp->setObjectName(target.getLocalizedName());
    target.updateName();
}

void ClientMissionObject::movedFromMissionBag()
{
    ObjectSocialExternals::Hooks &hooks = ObjectSocialExternals::hooks();
    if (m_waypoint.get().getColor() != Waypoint::Invisible)
    {
        if (!m_localWaypoint.getPointer())
            m_localWaypoint = hooks.createClientWaypoint(m_waypoint.get());

        if (m_localWaypoint.getPointer())
        {
            hooks.addToMissionContainer(*this, *m_localWaypoint.getPointer());
            m_localWaypoint.getPointer()->setObjectName(getLocalizedName());
        }
        leftMissionBag().emitMessage(*this);
    }
    updateName();
}

void ClientMissionObject::containedByModified(const NetworkId &oldValue, const NetworkId &newValue, bool local)
{
    const NetworkId missionBag = ObjectSocialExternals::hooks().getMissionBagId();
    if (missionBag == NetworkId::cms_invalid)
    {
        // the player has not been set up yet (loading): defer
        addDeferredMissionObject(this, newValue);
    }
    else if (oldValue == missionBag && newValue != missionBag)
    {
        movedFromMissionBag();
    }

    updateName();
    IntangibleObject::containedByModified(oldValue, newValue, local);
}

void ClientMissionObject::addDeferredMissionObject(ClientMissionObject *mission, const NetworkId &newValue)
{
    if (mission)
    {
        Watcher<ClientMissionObject> w(mission);
        deferredMap()[w] = newValue;
    }
}

void ClientMissionObject::applyDeferredMissionObjectProcessing()
{
    const NetworkId missionBag = ObjectSocialExternals::hooks().getMissionBagId();
    DeferredMap &m = deferredMap();
    for (DeferredMap::iterator i = m.begin(); i != m.end(); ++i)
    {
        ClientMissionObject *const mission = i->first.getPointer();
        if (mission != 0 && i->second != missionBag)
            mission->movedFromMissionBag();
    }
    m.clear();
}

bool ClientMissionObject::isSpaceMission() const
{
    const TypeNames &t = types();
    const uint32_t v = m_missionType.get();
    return v == t.spaceAssassination || v == t.spaceDelivery || v == t.spaceDeliveryDuty || v == t.spaceDestroy || v == t.spaceDestroyDuty ||
           v == t.spaceSurpriseAttack || v == t.spaceEscort || v == t.spaceEscortDuty || v == t.spaceInspection || v == t.spacePatrol ||
           v == t.spaceRecovery || v == t.spaceRecoveryDuty || v == t.spaceRescue || v == t.spaceRescueDuty || v == t.spaceBattle || v == t.spaceSurvival;
}

bool ClientMissionObject::isDuty() const
{
    const TypeNames &t = types();
    const uint32_t v = m_missionType.get();
    return v == t.spaceDeliveryDuty || v == t.spaceDestroyDuty || v == t.spaceEscortDuty || v == t.spaceRecoveryDuty || v == t.spaceRescueDuty;
}
