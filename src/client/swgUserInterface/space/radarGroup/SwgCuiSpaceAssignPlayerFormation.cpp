// SwgCuiSpaceAssignPlayerFormation.cpp -- see SwgCuiSpaceAssignPlayerFormation.h.
#include "SwgCuiSpaceAssignPlayerFormation.h"

#include "CachedNetworkId.h"
#include "ClientCommandQueue.h"
#include "ClientObject.h"
#include "Crc.h"
#include "CuiManager.h"
#include "Fatal.h"
#include "Game.h"
#include "PlayerFormationManager.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIVolumePage.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cmath>

const char *const SwgCuiSpaceAssignPlayerFormation::MediatorName = "SwgCuiSpaceAssignPlayerFormation";
const char *const SwgCuiSpaceAssignPlayerFormation::PagePath = "/space.formation";

namespace SwgCuiSpaceAssignPlayerFormationNamespace
{
    const char *const IsPlayer = "IsPlayer";
    const char *const IsShip = "IsShip";
    const char *const IsFormationName = "IsFormationName";
    const char *const Index = "Index";
    const char *const ShipCurrentPlayerIndex = "ShipCurrentPlayerIndex";
    const char *const PlayerCurrentShipIndex = "PlayerCurrentShipIndex";
    const char *const PlayerName = "PlayerName";
    const char *const PlayerNetworkID = "PlayerNetworkID";
    const char *const FormationNameIndex = "FormationNameIndex";

    namespace
    {
        const int kTextBufferLength = 32;           // cs_textBufferLength
        char s_textBuffer[kTextBufferLength];
    }

    void setTextValue(UIText *uiText, const std::string &text)
    {
        if (!uiText)
            return;
        _snprintf(s_textBuffer, kTextBufferLength, "%s", text.c_str());
        s_textBuffer[kTextBufferLength - 1] = '\0';
        uiText->SetPreLocalized(true);
        uiText->SetLocalText(Unicode::narrowToWide(std::string(s_textBuffer)));
    }

    void setTextValue(const UIPage *uiPage, const std::string &text)
    {
        UIText *const uiText = dynamic_cast<UIText *>(uiPage->GetChild("text"));       // vtable +0x4c
        if (uiText)
            setTextValue(uiText, text);
    }

    void setTextValue(UIButton *uiButton, const std::string &text)
    {
        uiButton->SetText(Unicode::narrowToWide(text));
    }

    UIBaseObject *duplicateObjectAsPlayer(const UIBaseObject *uiBaseObject)
    {
        UIBaseObject *const player = uiBaseObject->DuplicateObject();                  // vtable +0x6c
        player->SetPropertyBoolean(UILowerString(IsPlayer), true);
        return player;
    }

    UIBaseObject *duplicateObjectAsShip(const UIBaseObject *uiBaseObject)
    {
        UIBaseObject *const ship = uiBaseObject->DuplicateObject();
        ship->SetPropertyBoolean(UILowerString(IsShip), true);
        return ship;
    }

    UIBaseObject *duplicateObjectAsFormationName(const UIBaseObject *uiBaseObject)
    {
        UIBaseObject *const formationName = uiBaseObject->DuplicateObject();
        formationName->SetPropertyBoolean(UILowerString(IsFormationName), true);
        return formationName;
    }

    bool isPlayer(const UIBaseObject *uiBaseObject)
    {
        bool value = false;
        return uiBaseObject->GetPropertyBoolean(UILowerString(IsPlayer), value) && value;
    }

    bool isShip(const UIBaseObject *uiBaseObject)
    {
        bool value = false;
        return uiBaseObject->GetPropertyBoolean(UILowerString(IsShip), value) && value;
    }

    bool isFormationName(const UIBaseObject *uiBaseObject)
    {
        bool value = false;
        return uiBaseObject->GetPropertyBoolean(UILowerString(IsFormationName), value) && value;
    }

    int getPlayerIndex(const UIBaseObject *uiBaseObject)
    {
        if (!isPlayer(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getPlayerIndex");
        int index = 0;
        return uiBaseObject->GetPropertyInteger(UILowerString(Index), index) ? index : -1;
    }

    void setPlayerIndex(UIBaseObject *uiBaseObject, int index)
    {
        if (!isPlayer(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::setPlayerIndex");
        uiBaseObject->SetPropertyInteger(UILowerString(Index), index);
    }

    int getPlayerCurrentShipIndex(const UIBaseObject *uiBaseObject)
    {
        if (!isPlayer(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getPlayerCurrentShipIndex");
        int index = 0;
        return uiBaseObject->GetPropertyInteger(UILowerString(PlayerCurrentShipIndex), index) ? index : -1;
    }

    void setPlayerCurrentShipIndex(UIBaseObject *uiBaseObject, int index)
    {
        if (!isPlayer(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::setPlayerCurrentShipIndex");
        uiBaseObject->SetPropertyInteger(UILowerString(PlayerCurrentShipIndex), index);
    }

    int getShipIndex(const UIBaseObject *uiBaseObject)
    {
        if (!isShip(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getShipIndex");
        int index = 0;
        return uiBaseObject->GetPropertyInteger(UILowerString(Index), index) ? index : -1;
    }

    void setShipIndex(UIBaseObject *uiBaseObject, int index)
    {
        if (!isShip(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::setShipIndex");
        uiBaseObject->SetPropertyInteger(UILowerString(Index), index);
    }

    int getShipCurrentPlayerIndex(const UIBaseObject *uiBaseObject)
    {
        if (!isShip(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getShipCurrentPlayerIndex");
        int index = 0;
        return uiBaseObject->GetPropertyInteger(UILowerString(ShipCurrentPlayerIndex), index) ? index : -1;
    }

    void setShipCurrentPlayerIndex(UIBaseObject *uiBaseObject, int index)
    {
        if (!isShip(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::setShipCurrentPlayerIndex");
        uiBaseObject->SetPropertyInteger(UILowerString(ShipCurrentPlayerIndex), index);
    }

    void populatePlayerData(UIPage *uiPlayerPage, const GroupObject::GroupMember &data)
    {
        if (!isPlayer(uiPlayerPage))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::populatePlayerData");
        setTextValue(uiPlayerPage, data.second);
        uiPlayerPage->SetPropertyNarrow(UILowerString(PlayerNetworkID), data.first.getValueString());
        uiPlayerPage->SetPropertyNarrow(UILowerString(PlayerName), data.second);
    }

    void populateShipData(UIPage *uiShipPage, const GroupObject::GroupMember &data)
    {
        if (!isShip(uiShipPage))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::populateShipData");
        setTextValue(uiShipPage, data.second);
        uiShipPage->SetPropertyNarrow(UILowerString(PlayerNetworkID), data.first.getValueString());
        uiShipPage->SetPropertyNarrow(UILowerString(PlayerName), data.second);
    }

    void clearShipOfPlayerData(UIPage *uiShipPage)
    {
        if (!isShip(uiShipPage))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::clearShipOfPlayerData");
        setTextValue(uiShipPage, std::string());
        uiShipPage->RemoveProperty(UILowerString(ShipCurrentPlayerIndex));             // vtable +0x24
        uiShipPage->RemoveProperty(UILowerString(PlayerName));
        uiShipPage->RemoveProperty(UILowerString(PlayerNetworkID));
    }

    void populateShipWithPlayerData(UIPage *uiShipPage, UIPage *uiPlayerPage)
    {
        if (!isShip(uiShipPage))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::populateShipWithPlayerData");
        if (!isPlayer(uiPlayerPage))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::populateShipWithPlayerData");

        std::string playerName;
        std::string playerNetworkID;
        uiPlayerPage->GetPropertyNarrow(UILowerString(PlayerName), playerName);
        uiPlayerPage->GetPropertyNarrow(UILowerString(PlayerNetworkID), playerNetworkID);

        setTextValue(uiShipPage, playerName);
        uiShipPage->SetPropertyNarrow(UILowerString(PlayerName), playerName);
        uiShipPage->SetPropertyNarrow(UILowerString(PlayerNetworkID), playerNetworkID);

        // the index associations
        setShipCurrentPlayerIndex(uiShipPage, getPlayerIndex(uiPlayerPage));
        setPlayerCurrentShipIndex(uiPlayerPage, getShipIndex(uiShipPage));
    }

    NetworkId getPlayerNetworkId(const UIBaseObject *uiBaseObject)
    {
        if (!isPlayer(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getPlayerNetworkId");
        std::string playerNetworkID;
        uiBaseObject->GetPropertyNarrow(UILowerString(PlayerNetworkID), playerNetworkID);
        return NetworkId(playerNetworkID);
    }

    NetworkId getShipNetworkId(const UIBaseObject *uiBaseObject)
    {
        if (!isShip(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getShipNetworkId");
        std::string playerNetworkID;
        uiBaseObject->GetPropertyNarrow(UILowerString(PlayerNetworkID), playerNetworkID);
        return NetworkId(playerNetworkID);
    }

    int getFormationNameIndex(const UIBaseObject *uiBaseObject)
    {
        if (!isFormationName(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::getFormationNameIndex");
        int index = 0;
        return uiBaseObject->GetPropertyInteger(UILowerString(FormationNameIndex), index) ? index : -1;
    }

    void setFormationNameIndex(UIBaseObject *uiBaseObject, int index)
    {
        if (!isFormationName(uiBaseObject))
            Fatal("SwgCuiSpaceAssignPlayerFormationNamespace::setFormationNameIndex");
        uiBaseObject->SetPropertyInteger(UILowerString(FormationNameIndex), index);
    }

    // the min / max helpers compare with `<=` and pick the first operand on a tie
    Vector minimumValues(const Vector &vector1, const Vector &vector2)
    {
        return Vector(vector1.x <= vector2.x ? vector1.x : vector2.x, vector1.y <= vector2.y ? vector1.y : vector2.y, vector1.z <= vector2.z ? vector1.z : vector2.z);
    }

    Vector maximumValues(const Vector &vector1, const Vector &vector2)
    {
        return Vector(vector2.x <= vector1.x ? vector1.x : vector2.x, vector2.y <= vector1.y ? vector1.y : vector2.y, vector2.z <= vector1.z ? vector1.z : vector2.z);
    }

    Vector2d minimumValues(const Vector2d &vector2d1, const Vector2d &vector2d2)
    {
        return Vector2d(vector2d1.x <= vector2d2.x ? vector2d1.x : vector2d2.x, vector2d1.y <= vector2d2.y ? vector2d1.y : vector2d2.y);
    }

    Vector2d maximumValues(const Vector2d &vector2d1, const Vector2d &vector2d2)
    {
        return Vector2d(vector2d2.x <= vector2d1.x ? vector2d1.x : vector2d2.x, vector2d2.y <= vector2d1.y ? vector2d1.y : vector2d2.y);
    }
}

using namespace SwgCuiSpaceAssignPlayerFormationNamespace;

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceAssignPlayerFormation::SwgCuiSpaceAssignPlayerFormation(UIPage &page)
: UIEventCallback(),
  CuiMediator(MediatorName, page),
  m_callback(new MessageDispatch::Callback),                                       // 0x10 bytes
  m_done(nullptr),
  m_volumeMembers(nullptr),
  m_volumeFormations(nullptr),
  m_formgraphShips(nullptr),
  m_formationNameText(nullptr),
  m_formationButtonNameSample(nullptr),
  m_playerSample(nullptr),
  m_shipSample(nullptr),
  m_playerData(),
  m_playerShips(),
  m_formationNames(),
  m_currentFormation(0),
  m_elapsedTime(0.0f)
{
    getCodeDataObject(TUIButton, m_done, "buttonDone", false);
    getCodeDataObject(TUIVolumePage, m_volumeMembers, "volumeMembers", false);
    getCodeDataObject(TUIVolumePage, m_volumeFormations, "volumeFormations", false);
    getCodeDataObject(TUIPage, m_formgraphShips, "formationShips", false);
    getCodeDataObject(TUIText, m_formationNameText, "formationNameText", false);
    getCodeDataObject(TUIButton, m_formationButtonNameSample, "formationButtonNameSample", false);
    getCodeDataObject(TUIPage, m_playerSample, "playerSample", false);
    getCodeDataObject(TUIPage, m_shipSample, "shipSample", false);

    registerMediatorObject(*m_done, true);

    populateFormationNames();

    setState(MS_closeable);                                                        // |= 4
    setState(MS_closeDeactivates);                                                 // |= 0x4000
}

SwgCuiSpaceAssignPlayerFormation::~SwgCuiSpaceAssignPlayerFormation()
{
    delete m_callback;                                                             // vtable +0 (deleting)
    m_callback = nullptr;

    m_done = nullptr;
    m_volumeMembers = nullptr;
    m_volumeFormations = nullptr;
    m_formgraphShips = nullptr;
    m_formationNameText = nullptr;
    m_formationButtonNameSample = nullptr;
    m_playerSample = nullptr;
    m_shipSample = nullptr;

    m_playerData.clear();
    m_playerShips.clear();
    m_formationNames.clear();
}

void SwgCuiSpaceAssignPlayerFormation::performActivate()
{
    CuiMediator::performActivate();
    CuiManager::requestPointer(true);
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipsChanged, static_cast<GroupObject::Messages::MemberShipsChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipAdded, static_cast<GroupObject::Messages::MemberShipAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipRemoved, static_cast<GroupObject::Messages::MemberShipRemoved *>(nullptr));

    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::performDeactivate()
{
    CuiMediator::performDeactivate();
    CuiManager::requestPointer(false);
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipsChanged, static_cast<GroupObject::Messages::MemberShipsChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipAdded, static_cast<GroupObject::Messages::MemberShipAdded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceAssignPlayerFormation::onMemberShipRemoved, static_cast<GroupObject::Messages::MemberShipRemoved *>(nullptr));
}

void SwgCuiSpaceAssignPlayerFormation::OnButtonPressed(UIWidget *context)
{
    if (isFormationName(context))
    {
        m_currentFormation = getFormationNameIndex(context);
        updateShipLayoutForCurrentFormation();
        return;
    }
    if (context == m_done)
    {
        closeThroughWorkspace();
        updateServer();
    }
}

bool SwgCuiSpaceAssignPlayerFormation::OnMessage(UIWidget *context, const UIMessage &message)
{
    if (message.Type == UIMessage::DragEnd)                                        // 0x1a
    {
        for (PageList::const_iterator i = m_playerShips.begin(); i != m_playerShips.end(); ++i)
        {
            UIPage *const ship = *i;
            if (ship == context && message.DragSource != context)
                associatePlayerWithShip(message.DragSource, context);
        }
    }
    return true;
}

// the seven group messages: the lists are rebuilt and laid out again
void SwgCuiSpaceAssignPlayerFormation::onMembersChanged(const GroupObject &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onGroupChanged(const CreatureObject &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onMemberShipsChanged(const GroupObject &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onMemberShipAdded(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::onMemberShipRemoved(const std::pair<GroupObject *, const GroupObject::GroupShipFormationMember *> &)
{
    populateGroupMembersAndShips();
    updateShipLayoutForCurrentFormation();
}

void SwgCuiSpaceAssignPlayerFormation::associatePlayerWithShip(UIWidget *playerWidget, UIWidget *shipWidget) const
{
    UIPage *const player = isPlayer(playerWidget) ? static_cast<UIPage *>(playerWidget) : nullptr;
    UIPage *const ship = isShip(shipWidget) ? static_cast<UIPage *>(shipWidget) : nullptr;

    if (!player)
        Fatal("SwgCuiSpaceAssignPlayerFormation::AssociatePlayerWithShip: playerWidget is not a player.");
    if (!ship)
        Fatal("SwgCuiSpaceAssignPlayerFormation::AssociatePlayerWithShip: shipWidget is not a ship.");
    if (m_playerShips.size() < m_playerData.size())
        Fatal("SwgCuiSpaceAssignPlayerFormation::associatePlayerWithShip: m_playerData <= m_playerShips");

    const int currentShipIndex = getPlayerCurrentShipIndex(player);
    if (currentShipIndex >= 0 && currentShipIndex < static_cast<int>(m_playerShips.size()))
    {
        UIPage *const previousShip = m_playerShips[static_cast<size_t>(currentShipIndex)];
        const int currentPlayerIndex = getShipCurrentPlayerIndex(ship);

        clearShipOfPlayerData(previousShip);

        if (currentPlayerIndex >= 0 && currentPlayerIndex < static_cast<int>(m_playerData.size()))
            populateShipWithPlayerData(previousShip, m_playerData[static_cast<size_t>(currentPlayerIndex)]);
    }

    populateShipWithPlayerData(ship, player);
}

void SwgCuiSpaceAssignPlayerFormation::populateFormationNames()
{
    PlayerFormationManager::getFormationNames(m_formationNames);

    if (m_formationButtonNameSample)
    {
        std::vector<UIButton *> buttons;
        const int numberOfFormationNames = static_cast<int>(m_formationNames.size());
        buttons.reserve(static_cast<size_t>(numberOfFormationNames));
        for (int i = 0; i < numberOfFormationNames; ++i)
        {
            UIButton *const button = dynamic_cast<UIButton *>(duplicateObjectAsFormationName(m_formationButtonNameSample));
            if (button)
            {
                setTextValue(button, m_formationNames[static_cast<size_t>(i)]);
                setFormationNameIndex(button, i);
                buttons.push_back(button);
            }
        }

        m_volumeFormations->Clear();                                               // vtable +0xf0: the other buttons leave the page

        for (std::vector<UIButton *>::const_iterator i = buttons.begin(); i != buttons.end(); ++i)
        {
            UIButton *const button = *i;
            button->SetVisible(true);                                              // vtable +0xb4
            registerMediatorObject(*button, true);
            m_volumeFormations->AddChild(button);                                  // vtable +0x40
        }
        m_volumeFormations->Link();                                                // vtable +0x68
    }
}

void SwgCuiSpaceAssignPlayerFormation::populateGroupMembersAndShips()
{
    m_playerData.clear();
    m_playerShips.clear();

    // the player pages: one for every member of the group that has a ship (at most as many as the formation has places)
    if (m_playerSample)
    {
        m_playerSample->SetVisible(false);

        Object *const playerObject = Game::getPlayer();
        ClientObject *const playerClientObject = playerObject ? playerObject->asClientObject() : nullptr;       // vtable +0x40
        CreatureObject *const playerCreature = playerClientObject ? playerClientObject->asCreatureObject() : nullptr;     // vtable +0x5c
        if (playerCreature)
        {
            const CachedNetworkId groupId(playerCreature->getGroup());
            if (const GroupObject *const group = dynamic_cast<const GroupObject *>(groupId.getObject()))
            {
                const GroupObject::GroupMemberVector &members = group->getGroupMembers();
                const int numberOfGroupMembers = static_cast<int>(members.size());
                const int maximumShips = PlayerFormationManager::getMaximumFormationGroupMembers();
                int i = 0;
                for (GroupObject::GroupMemberVector::const_iterator member = members.begin(); i < numberOfGroupMembers && i < maximumShips && member != members.end(); ++member, ++i)
                {
                    const NetworkId &shipId = group->getShipFromMember(member->first);
                    if (shipId != NetworkId::cms_invalid)
                    {
                        UIPage *const player = dynamic_cast<UIPage *>(duplicateObjectAsPlayer(m_playerSample));
                        setPlayerIndex(player, i);
                        m_playerData.push_back(player);
                        populatePlayerData(player, *member);
                    }
                }
            }
        }

        m_volumeMembers->Clear();                                                  // vtable +0xf0
        for (PageList::const_iterator i = m_playerData.begin(); i != m_playerData.end(); ++i)
        {
            UIPage *const player = *i;
            player->SetVisible(true);
            registerMediatorObject(*player, true);
            m_volumeMembers->AddChild(player);
        }
        m_volumeMembers->Link();
    }

    // the ship pages: one for every place of the formation while the player is in a group
    if (m_shipSample)
    {
        m_shipSample->SetVisible(false);

        Object *const playerObject = Game::getPlayer();
        ClientObject *const playerClientObject = playerObject ? playerObject->asClientObject() : nullptr;
        CreatureObject *const playerCreature = playerClientObject ? playerClientObject->asCreatureObject() : nullptr;
        if (playerCreature)
        {
            const CachedNetworkId groupId(playerCreature->getGroup());
            if (groupId.getObject())
            {
                const int maximumShips = PlayerFormationManager::getMaximumFormationGroupMembers();
                for (int i = 0; i < maximumShips; ++i)
                {
                    UIPage *const ship = dynamic_cast<UIPage *>(duplicateObjectAsShip(m_shipSample));
                    setShipIndex(ship, i);
                    setTextValue(ship, std::string());
                    m_playerShips.push_back(ship);
                }
            }
        }

        m_formgraphShips->Clear();
        for (PageList::const_iterator i = m_playerShips.begin(); i != m_playerShips.end(); ++i)
        {
            UIPage *const ship = *i;
            ship->SetVisible(true);
            registerMediatorObject(*ship, true);
            m_formgraphShips->AddChild(ship);
        }
        m_formgraphShips->Link();
    }

    // every player takes the ship of the same index
    for (size_t i = 0; i < m_playerData.size(); ++i)
        associatePlayerWithShip(m_playerData[i], m_playerShips[i]);
}

void SwgCuiSpaceAssignPlayerFormation::updateShipLayoutForCurrentFormation()
{
    // the original indexes the name list unchecked (an access violation without formation tables, which every install has); here nothing happens without a current formation
    if (m_currentFormation < 0 || m_currentFormation >= static_cast<int>(m_formationNames.size()))
        return;
    const X87::Rounder r;

    // the name of the formation
    const std::string &currentFormationName = m_formationNames[static_cast<size_t>(m_currentFormation)];
    const StringId currentFormationNameId("space/space_formation", currentFormationName);
    m_formationNameText->SetPreLocalized(false);
    m_formationNameText->SetText(currentFormationNameId.localize());

    const uint32_t currentFormationCrc = Crc::normalizeAndCalculate(currentFormationName.c_str());

    // the offsets of the places (at most as many as there are ship pages)
    const int shipCount = static_cast<int>(m_playerShips.size());
    const int placeCount = PlayerFormationManager::getMaximumFormationGroupMembers();
    const int maximumShips = placeCount <= shipCount ? placeCount : shipCount;
    std::vector<Vector2d> cachedOffsets;
    cachedOffsets.reserve(static_cast<size_t>(maximumShips));
    for (int i = 0; i < maximumShips; ++i)
    {
        Vector2d offset(0.0f, 0.0f);
        PlayerFormationManager::getPositionOffset(currentFormationCrc, i, offset);
        cachedOffsets.push_back(offset);
    }

    // the bounds of the offsets (REAL_MAX .. -REAL_MAX when there is none)
    Vector2d minimumOffset(FLT_MAX, FLT_MAX);
    Vector2d maximumOffset(-FLT_MAX, -FLT_MAX);
    for (int i = 0; i < maximumShips; ++i)
    {
        minimumOffset = minimumValues(minimumOffset, cachedOffsets[static_cast<size_t>(i)]);
        maximumOffset = maximumValues(maximumOffset, cachedOffsets[static_cast<size_t>(i)]);
    }

    const double dx = r(static_cast<double>(maximumOffset.x) - minimumOffset.x);
    const double dy = r(static_cast<double>(maximumOffset.y) - minimumOffset.y);
    const double diagonal = r.sqrt(r.e(r(r(dy * dy) + r(dx * dx)))).v;             // fsqrt
    const float negativeSpan = static_cast<float>(-r(diagonal * 0.5));             // fmul; fchs
    const float positiveSpan = -negativeSpan;
    const float border = 1.1f;
    const float minimumX = static_cast<float>(r(static_cast<double>(positiveSpan) * border));
    const float minimumY = static_cast<float>(r(static_cast<double>(positiveSpan) * border));
    const double maximumX = r(static_cast<double>(negativeSpan) * border);         // kept in the register
    const double maximumY = r(static_cast<double>(negativeSpan) * border);
    const float spanOfOffsetsX = static_cast<float>(r(maximumX - minimumX));
    const float spanOfOffsetsY = static_cast<float>(r(maximumY - minimumY));

    const UIScalar width = m_formgraphShips->GetWidth();
    const UIScalar height = m_formgraphShips->GetHeight();
    for (int i = 0; i < maximumShips; ++i)
    {
        const Vector2d &offset = cachedOffsets[static_cast<size_t>(i)];
        UIPage *const ship = m_playerShips[static_cast<size_t>(i)];

        // (1 - (x - minimum) / span) * width and (y - minimum) * (height / span), truncated; an empty span is 0
        long x = 0;
        if (spanOfOffsetsY != 0.0f)
            x = UIFtol(r(r(1.0 - r(r(static_cast<double>(offset.x) - minimumY) / spanOfOffsetsY)) * width));      // fsub [ebp-0x44]; fdiv [ebp-0x18]; fsubr 1.0; fimul width
        long y = 0;
        if (spanOfOffsetsX != 0.0f)
            y = UIFtol(r(r(static_cast<double>(offset.y) - minimumX) * r(static_cast<double>(height) / spanOfOffsetsX)));   // fsub [ebp-0x40]; fild height; fdiv [ebp-0x1c]; fmulp
        ship->SetLocation(x, y, true);
    }
}

void SwgCuiSpaceAssignPlayerFormation::updateServer() const
{
    if (m_currentFormation < 0 || m_currentFormation >= static_cast<int>(m_formationNames.size()))
        return;                                                                    // (the original indexes the name list unchecked: see updateShipLayoutForCurrentFormation)
    const std::string &formationName = m_formationNames[static_cast<size_t>(m_currentFormation)];
    ClientCommandQueue::enqueueCommand("setFormation", NetworkId::cms_invalid, Unicode::narrowToWide(formationName));

    const int numberOfPlayerData = static_cast<int>(m_playerData.size());
    const int numberOfPlayerShips = static_cast<int>(m_playerShips.size());
    for (int i = 0; i < numberOfPlayerData; ++i)
    {
        const UIPage *const player = m_playerData[static_cast<size_t>(i)];
        if (!player)
            continue;
        const NetworkId target(getPlayerNetworkId(player));
        const int currentShipIndex = getPlayerCurrentShipIndex(player);
        if (currentShipIndex >= 0 && currentShipIndex < numberOfPlayerShips)
        {
            char text[32];
            _snprintf(text, sizeof(text), "%d", currentShipIndex);
            text[sizeof(text) - 1] = '\0';
            ClientCommandQueue::enqueueCommand("setFormationSlot", target, Unicode::narrowToWide(std::string(text)));
        }
    }
}
