// SwgCuiSpaceGroup.cpp -- see SwgCuiSpaceGroup.h.
#include "SpaceRadarServices.h"
#include "SwgCuiSpaceGroup.h"

#include "SpaceRadarBlip.h"
#include "Camera.h"
#include "CreatureObject.h"
#include "Fatal.h"
#include "Game.h"
#include "GroundRadarCrtFormat.h"
#include "GroupObject.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ShipObject.h"
#include "StringId.h"
#include "Transceiver.h"
#include "Transform.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace SwgCuiSpaceGroupNamespace
{
    const char *const ShipNetworkID = "ShipNetworkID";
    const char *const LocalizedDisplayName = "LocalizedDisplayName";
    const char *const IsLeader = "IsLeader";
    const char *const IsPlayerShip = "IsPlayerShip";
    const char *const NumberOfPassengers = "NumberOfPassengers";
}

using namespace SwgCuiSpaceGroupNamespace;

namespace
{
    const float kPi = 3.14159265358979323846f;
    const float kTwoPi = 6.2831855f;

    UIPage *childPage(UIBaseObject *parent, const char *name)
    {
        return parent ? dynamic_cast<UIPage *>(parent->GetChild(name)) : nullptr;
    }

    UIWidget *childWidget(UIBaseObject *parent, const char *name)
    {
        return parent ? dynamic_cast<UIWidget *>(parent->GetChild(name)) : nullptr;
    }

    // Unicode::narrowToWide of a C string
    Unicode::String wide(const char *text) { return Unicode::narrowToWide(std::string(text)); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceGroupData::SwgCuiSpaceGroupData()
: ship(),
  name(),
  distanceFromPlayer(0.0f),
  numberOfPassengers(1),
  shield(0.0f),
  armor(0.0f),
  outOfRange(false),
  leader(false),
  playerShip(false)
{
}

// the distance between the player (Game::getPlayer) and the object.  The squares are summed in the order z, y, x: ((dz * dz) + (dy * dy)) + (dx * dx); dx is stored as a
// float ([ebp+8]) while dy and dz stay in registers, and the square root (fsqrt) is returned in the register
float SwgCuiSpaceGroupNamespace::distanceFromPlayer(const Object *object)
{
    const Object *const player = Game::getPlayer();
    if (player && object)
    {
        X87::Rounder r;
        const Transform &p = player->getTransform_o2w();
        const float px = p.getPosition_p().x;
        const float py = p.getPosition_p().y;
        const float pz = p.getPosition_p().z;
        const Vector o = object->getTransform_o2w().getPosition_p();
        const double dx = static_cast<float>(r(static_cast<double>(o.x) - static_cast<double>(px)));
        const double dy = r(static_cast<double>(o.y) - static_cast<double>(py));
        const double dz = r(static_cast<double>(o.z) - static_cast<double>(pz));
        const double sum = r(r(r(dz * dz) + r(dy * dy)) + r(dx * dx));
        return static_cast<float>(r.sqrt(r.e(sum)).v);
    }
    return 0.0f;
}

// the shield and armor bars of an entry are `health` children "shield" / "armor" next to a "spacer"; their width is half of the free width times the fraction
void SwgCuiSpaceGroupNamespace::setHealth(UIPage &entry, float shield, float armor)
{
    UIPage *const health = childPage(&entry, "health");
    if (!health)
        return;
    UIPage *const shieldPage = childPage(health, "shield");
    UIPage *const spacer = childPage(health, "spacer");
    UIPage *const armorPage = childPage(health, "armor");
    if (!shieldPage || !armorPage || !spacer)
        return;

    X87::Rounder r;
    const int totalWidth = health->GetWidth() - spacer->GetWidth();                          // ecx = [health+0x34] - [spacer+0x34]
    const double total = static_cast<double>(static_cast<float>(totalWidth));                // fild, fst dword
    const double halfFactor = 0.5;

    UISize size = shieldPage->GetSize();
    size.x = static_cast<long>(r(r(total * shield) * halfFactor));                           // fmul shield, fmul 0.5, __ftol
    shieldPage->SetSize(size);                                                               // vtable +0x78
    shieldPage->SetMaximumSize(size);
    shieldPage->SetMinimumSize(size);

    size = armorPage->GetSize();
    size.x = static_cast<long>(r(r(total * armor) * halfFactor));
    armorPage->SetSize(size);
    armorPage->SetMaximumSize(size);
    armorPage->SetMinimumSize(size);

    health->Pack();                                                                          // vtable +0xec
}

void SwgCuiSpaceGroupNamespace::populateMemberData(UIPage &entry, const SwgCuiSpaceGroupData &data)
{
    entry.SetPropertyNarrow(UILowerString(ShipNetworkID), data.ship.getValueString());
    entry.SetProperty(UILowerString(LocalizedDisplayName), data.name);                       // vtable +0x2c
    entry.SetPropertyBoolean(UILowerString(IsLeader), data.leader);
    entry.SetPropertyBoolean(UILowerString(IsPlayerShip), data.playerShip);
    entry.SetPropertyInteger(UILowerString(NumberOfPassengers), data.numberOfPassengers);

    Unicode::String text;
    UIPage *const nameArrow = childPage(&entry, "nameArrow");
    UIText *const nameText = dynamic_cast<UIText *>(childWidget(nameArrow, "name"));
    if (nameText)
    {
        if (data.leader)
            text = wide("\\#00ff44 (L) \\#.");
        text += data.name;
        if (data.numberOfPassengers > 1)
        {
            char number[16];
            std::snprintf(number, sizeof(number) - 1, "%d", data.numberOfPassengers);
            text += wide(" (");
            text += wide(number);
            text += wide(")");
        }
        if (data.outOfRange)
        {
            text += StringId("group", "out_of_range_suffix").localize();
        }
        else if (!data.playerShip)
        {
            // " \#ffffff(%.0fm)\#." (_vsnprintf into 0x7f characters; the CRT of the image rounds a tie up)
            text += wide((" \\#ffffff(" + GroundRadarCrtFormat::fixed(static_cast<double>(data.distanceFromPlayer), 0) + "m)\\#.").c_str());
        }
        nameText->SetText(text);
    }
    setHealth(entry, data.shield, data.armor);                                               // page, shield +0x1c, armor +0x20
}

void SwgCuiSpaceGroupNamespace::updateMemberLocationArrow(UIPage &entry, const Object *ship)
{
    UIPage *const nameArrow = childPage(&entry, "nameArrow");
    UIPage *const indicator = childPage(nameArrow, "indicator");
    if (!indicator)
        return;
    UIImage *const arrow = dynamic_cast<UIImage *>(indicator->GetChild("arrow"));
    UIImage *const circle = dynamic_cast<UIImage *>(indicator->GetChild("circle"));
    if (!arrow || !circle)
        return;

    const Object *const playerShip = SpaceRadarServices::getPlayerContainingShip();
    const NetworkId playerShipId = playerShip ? playerShip->getNetworkId() : NetworkId::cms_invalid;
    bool arrowVisible = ship != nullptr && playerShipId != ship->getNetworkId();
    if (arrowVisible)
    {
        const Camera *const camera = dynamic_cast<const Camera *>(Game::getCamera());
        if (camera)
        {
            X87::Rounder r;
            const Vector cameraPosition = camera->getTransform_o2w().getPosition_p();
            const Vector shipPosition = ship->getTransform_o2w().getPosition_p();
            Vector delta(shipPosition.x - cameraPosition.x, shipPosition.y - cameraPosition.y, shipPosition.z - cameraPosition.z);
            const Vector inCamera = camera->getTransform_o2w().rotate_p2l(delta);
            const bool normalized = delta.normalize();
            const float theta = static_cast<float>(std::atan2(static_cast<double>(inCamera.x), static_cast<double>(inCamera.y)));   // fpatan(x, y)
            const Vector frameK = camera->getTransform_o2w().getLocalFrameK_p();             // elements 8, 0x18, 0x28
            // (k.z * d.z + k.y * d.y) + k.x * d.x, stored as a float
            const float dot = static_cast<float>(r(r(r(static_cast<double>(frameK.z) * delta.z) + r(static_cast<double>(frameK.y) * delta.y)) + r(static_cast<double>(frameK.x) * delta.x)));
            arrowVisible = false;
            if (normalized)
            {
                const float horizontal = camera->getHorizontalFieldOfView();                 // +0x100
                const float vertical = camera->getVerticalFieldOfView();                     // +0x104
                const float smaller = horizontal < vertical ? horizontal : vertical;         // fcomp; test ah, 5; jnp: the vertical one unless the horizontal one is smaller
                const double angle = SpaceRadarBlip::crtAcos(r, static_cast<double>(dot));  // a domain error is the negative quiet NaN
                // fcompp; test ah, 0x41; je: the arrow shows unless half the field of view is greater than the angle (an unordered compare shows it)
                if (!(r(static_cast<double>(smaller) * 0.5) > angle))
                {
                    arrow->SetRotation(static_cast<float>(r(r(static_cast<double>(theta) / kTwoPi) - 0.25)));   // widget +0x4c: theta / 2pi - 0.25
                    arrowVisible = true;
                }
            }
        }
    }
    arrow->SetVisible(arrowVisible);
    circle->SetVisible(ship != nullptr && playerShip != ship && !arrowVisible);
}

void SwgCuiSpaceGroupNamespace::updateInformation(UIPage &entry)
{
    const NetworkId shipId = getShipNetworkId(entry);
    if (shipId.getValue() == 0)
        return;

    Object *const object = NetworkIdManager::getObjectById(shipId);
    ClientObject *const clientObject = object ? object->asClientObject() : nullptr;          // vtable +0x40
    ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;          // vtable +0x74

    SwgCuiSpaceGroupData data;
    data.ship = shipId;
    data.leader = getIsLeader(entry);
    data.playerShip = getIsPlayerShip(entry);
    data.numberOfPassengers = getNumberOfPassengers(entry);
    if (ship)
    {
        data.distanceFromPlayer = distanceFromPlayer(ship);
        data.name = ship->getLocalizedName();
        data.shield = ship->getShieldHealth();
        data.armor = ship->getArmorHealth();
    }
    else
    {
        data.name = getLocalizedDisplayName(entry);
        data.outOfRange = true;
    }
    populateMemberData(entry, data);
    updateMemberLocationArrow(entry, ship);
}

NetworkId SwgCuiSpaceGroupNamespace::getShipNetworkId(const UIBaseObject &entry)
{
    std::string text;
    entry.GetPropertyNarrow(UILowerString(ShipNetworkID), text);
    return NetworkId(text);
}

Unicode::String SwgCuiSpaceGroupNamespace::getLocalizedDisplayName(const UIBaseObject &entry)
{
    Unicode::String name;
    entry.GetProperty(UILowerString(LocalizedDisplayName), name);                            // vtable +0x34
    return name;
}

bool SwgCuiSpaceGroupNamespace::getIsLeader(const UIBaseObject &entry)
{
    bool value = false;
    entry.GetPropertyBoolean(UILowerString(IsLeader), value);
    return value;
}

bool SwgCuiSpaceGroupNamespace::getIsPlayerShip(const UIBaseObject &entry)
{
    bool value = false;
    entry.GetPropertyBoolean(UILowerString(IsPlayerShip), value);
    return value;
}

int SwgCuiSpaceGroupNamespace::getNumberOfPassengers(const UIBaseObject &entry)
{
    int value = 0;
    entry.GetPropertyInteger(UILowerString(NumberOfPassengers), value);
    return value;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
const char *const SwgCuiSpaceGroup::MediatorName = "SwgCuiSpaceGroupStatus";

SwgCuiSpaceGroup::SwgCuiSpaceGroup(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_members(nullptr),
  m_sample(nullptr),
  m_collapse(nullptr),
  m_expand(nullptr),
  m_numberOfMembers(0),
  m_collapsed(false),
  m_dirty(true)
{
    getCodeDataObject(TUIComposite, m_members, "members", false);
    getCodeDataObject(TUIPage, m_sample, "sample", false);
    getCodeDataObject(TUIButton, m_collapse, "buttoncollapse", false);
    getCodeDataObject(TUIButton, m_expand, "buttonexpand", false);
    registerMediatorObject(*m_collapse, true);
    registerMediatorObject(*m_expand, true);

    m_callback->connect(*this, &SwgCuiSpaceGroup::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onMemberShipsChanged, static_cast<GroupObject::Messages::MemberShipsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onMemberShipAdded, static_cast<GroupObject::Messages::MemberShipAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroup::onMemberShipRemoved, static_cast<GroupObject::Messages::MemberShipRemoved *>(nullptr));
}

SwgCuiSpaceGroup::~SwgCuiSpaceGroup()
{
    delete m_callback;                                                                       // virtual deleting destructor: disconnects every handler
    m_callback = nullptr;
    m_members = nullptr;
    m_sample = nullptr;
    m_collapse = nullptr;
    m_expand = nullptr;
}

SwgCuiSpaceGroup *SwgCuiSpaceGroup::createForHud(UIPage &groupStatusPage)
{
    groupStatusPage.SetEnabled(false);                                                       // page, false / true
    groupStatusPage.SetEnabled(true);
    SwgCuiSpaceGroup *const group = new SwgCuiSpaceGroup(groupStatusPage);
    group->setSettingsAutoSizeLocation(true, true);
    group->setStickyVisible(true);
    group->activate();
    return group;
}

void SwgCuiSpaceGroup::onMembersChanged(const GroupObject &) { m_dirty = true; }
void SwgCuiSpaceGroup::onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) { m_dirty = true; }
void SwgCuiSpaceGroup::onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) { m_dirty = true; }
void SwgCuiSpaceGroup::onGroupChanged(const CreatureObject &) { m_dirty = true; }
void SwgCuiSpaceGroup::onMemberShipsChanged(const GroupObject &) { m_dirty = true; }
void SwgCuiSpaceGroup::onMemberShipAdded(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &) { m_dirty = true; }
void SwgCuiSpaceGroup::onMemberShipRemoved(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &) { m_dirty = true; }

void SwgCuiSpaceGroup::performActivate()
{
    setIsUpdating(true);
    m_dirty = true;
}

void SwgCuiSpaceGroup::performDeactivate()
{
    setIsUpdating(false);
}

void SwgCuiSpaceGroup::OnButtonPressed(UIWidget *context)
{
    if (context == m_collapse)
    {
        m_collapsed = true;
        m_dirty = true;
        return;
    }
    m_dirty = true;
    if (context == m_expand)
        m_collapsed = false;
}

void SwgCuiSpaceGroup::update(float deltaTimeSecs)
{
    (void)deltaTimeSecs;                                                                     // the body starts with the dirty check: CuiMediator::update is not called
    if (m_dirty)
    {
        m_dirty = false;
        populateData();
    }
    bool hasMembers = false;
    if (m_members)
    {
        UIBaseObject::UIObjectList children;
        m_members->GetChildren(children);                                                    // vtable +0x50
        for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        {
            UIPage *const entry = dynamic_cast<UIPage *>(*i);
            if (entry)
            {
                updateInformation(*entry);
                hasMembers = true;
            }
        }
    }
    setEnabled(hasMembers);
}

void SwgCuiSpaceGroup::populateData()
{
    if (!m_sample)
        return;
    m_sample->SetVisible(false);

    std::vector<GroupObject::ShipMemberData> ships;
    CreatureObject *const player = Game::getPlayerCreature();
    if (player)
    {
        GroupObject *const group = dynamic_cast<GroupObject *>(player->getGroup().getObject());   // creature +0x7b8 (CachedNetworkId)
        if (group)
            ships = group->getMembersInShipsList();
    }

    std::vector<UIPage *> entries;
    int index = 0;
    for (std::vector<GroupObject::ShipMemberData>::const_iterator i = ships.begin(); i != ships.end(); ++i, ++index)
    {
        if (index >= 1 && m_collapsed)
            continue;
        SwgCuiSpaceGroupData data;
        data.ship = i->m_ship;
        data.numberOfPassengers = i->m_playerCount;
        data.leader = i->m_leader;
        data.playerShip = i == ships.begin();
        Object *const object = NetworkIdManager::getObjectById(i->m_ship);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;
        ShipObject *const ship = clientObject ? clientObject->asShipObject() : nullptr;
        if (!ship)
            data.outOfRange = true;
        else
        {
            data.outOfRange = false;
            data.distanceFromPlayer = distanceFromPlayer(ship);
            data.name = ship->getLocalizedName();
            data.shield = ship->getShieldHealth();
            data.armor = ship->getArmorHealth();
        }
        UIPage *const entry = dynamic_cast<UIPage *>(m_sample->DuplicateObject());           // vtable +0x6c
        populateMemberData(*entry, data);
        entries.push_back(entry);
    }

    if (!m_members)
        return;
    m_members->Clear();                                                                      // vtable +0xf0
    for (std::vector<UIPage *>::const_iterator i = entries.begin(); i != entries.end(); ++i)
    {
        (*i)->SetVisible(true);                                                              // vtable +0xb4
        m_members->AddChild(*i);                                                             // vtable +0x40
    }
    m_numberOfMembers = static_cast<int>(entries.size());
    getPage().SetHeight((getPage().GetSizeIncrement().y + m_sample->GetHeight()) * (m_numberOfMembers + 1));   // vtable +0x80: ([page+0xb8] + [sample+0x38]) * (n + 1)
    getPage().SetPackDirty(true);
    m_members->Link();                                                                       // vtable +0x68
    m_collapse->SetVisible(!m_collapsed);
    m_expand->SetVisible(m_collapsed);
}
