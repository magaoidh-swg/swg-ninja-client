// SwgCuiSpaceGroupLaunch.cpp -- see SwgCuiSpaceGroupLaunch.h.
#include "SwgCuiSpaceGroupLaunch.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ControllerPayloads.h"
#include "Game.h"
#include "GameNetwork.h"
#include "GroupObject.h"
#include "NetworkIdManager.h"
#include "ObjControllerMessages.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UIComposite.h"
#include "UIImage.h"
#include "UIPage.h"
#include "UIText.h"
#include "UIWidget.h"

#include <algorithm>
#include <memory>

namespace SwgCuiSpaceGroupLaunchNamespace
{
    const char *const HasMemberData = "HasMemberData";
    const char *const NetworkID = "NetworkID";
    const char *const ImageStateProperty = "ImageState";
    const char *const ButtonStateProperty = "ButtonState";
    const char *const InviteButton = "InviteButton";
    const char *const KickButton = "KickButton";
    const char *const ReinviteButton = "ReinviteButton";
    const char *const WaitingButton = "WaitingButton";
}

using namespace SwgCuiSpaceGroupLaunchNamespace;

namespace
{
    SwgCuiSpaceGroupLaunch::NetworkIdSet s_acceptedMembers;
    bool s_acceptedMembersWasReset = false;

    const float kUpdateAfterElapsedTimeSeconds = 0.5f;           // 0x3f000000: the compare

    UIWidget *childWidget(const UIBaseObject &parent, const char *name) { return dynamic_cast<UIWidget *>(parent.GetChild(name)); }

    void defaultInviteSender(const NetworkId &member)
    {
        CreatureObject *const player = Game::getPlayerCreature();
        if (!player || !player->getController() || !GameNetwork::isInstalled())
            return;
        NetworkIdData *const payload = new NetworkIdData(0x436);                             // MessageQueueGenericValueType<NetworkId>
        payload->networkId = member.getValue();
        const ObjControllerMessage wire(0x23, player->getNetworkId().getValue(), std::shared_ptr<ControllerMessageData>(payload));   // SEND | RELIABLE | DEST_AUTH_SERVER
        GameNetwork::send(wire, true);                                                       // Controller::appendMessage(0x436, 0.0, data, 0x23)
    }

    SwgCuiSpaceGroupLaunch::InviteSender s_inviteSender = &defaultInviteSender;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
// the row page data

void SwgCuiSpaceGroupLaunchNamespace::setBaseData(UIPage &page, const NetworkId &id, const Unicode::String &name)
{
    if (UIText *const nameText = dynamic_cast<UIText *>(page.GetChild("name")))                // vtable +0x4c
        nameText->SetText(name);
    setNetworkId(page, id);
    UIWidget *const invite = childWidget(page, "btnInvite");
    UIWidget *const kick = childWidget(page, "btnKick");
    UIWidget *const reinvite = childWidget(page, "btnReInvite");
    UIWidget *const waiting = childWidget(page, "btnWaiting");
    if (invite)
        invite->SetPropertyBoolean(UILowerString(InviteButton), true);
    if (kick)
        kick->SetPropertyBoolean(UILowerString(KickButton), true);
    if (reinvite)
        reinvite->SetPropertyBoolean(UILowerString(ReinviteButton), true);
    if (waiting)
        waiting->SetPropertyBoolean(UILowerString(WaitingButton), true);
    setImageState(page, IS_notInvited);
    setButtonState(page, BS_invite);
}

void SwgCuiSpaceGroupLaunchNamespace::updateStatus(UIPage &page)
{
    UIWidget *const notInvited = childWidget(page, "notInvited");
    UIWidget *const accepted = childWidget(page, "accepted");
    UIWidget *const kicked = childWidget(page, "kicked");
    UIWidget *const declined = childWidget(page, "declined");
    UIWidget *image = nullptr;
    switch (getImageState(page))
    {
    case IS_notInvited: image = notInvited; break;
    case IS_accepted: image = accepted; break;
    case IS_kicked: image = kicked; break;
    case IS_declinedImage: image = declined; break;
    default: break;
    }
    if (notInvited)
        notInvited->SetVisible(false);
    if (accepted)
        accepted->SetVisible(false);
    if (kicked)
        kicked->SetVisible(false);
    if (declined)
        declined->SetVisible(false);
    if (image)
        image->SetVisible(true);

    UIWidget *const invite = childWidget(page, "btnInvite");
    UIWidget *const kick = childWidget(page, "btnKick");
    UIWidget *const reinvite = childWidget(page, "btnReInvite");
    UIWidget *const waiting = childWidget(page, "btnWaiting");
    UIWidget *button = nullptr;
    switch (getButtonState(page))
    {
    case BS_invite: button = invite; break;
    case BS_kick: button = kick; break;
    case BS_reinvite: button = reinvite; break;
    case BS_waiting: button = waiting; break;
    default: break;
    }
    if (invite)
        invite->SetVisible(false);
    if (kick)
        kick->SetVisible(false);
    if (reinvite)
        reinvite->SetVisible(false);
    if (waiting)
        waiting->SetVisible(false);
    if (button)
        button->SetVisible(true);
}

bool SwgCuiSpaceGroupLaunchNamespace::getHasMemberData(const UIBaseObject &object)
{
    bool value = false;
    object.GetPropertyBoolean(UILowerString(HasMemberData), value);
    return value;
}

NetworkId SwgCuiSpaceGroupLaunchNamespace::getNetworkId(const UIBaseObject &object)
{
    std::string text;
    object.GetPropertyNarrow(UILowerString(NetworkID), text);
    return NetworkId(text);
}

void SwgCuiSpaceGroupLaunchNamespace::setNetworkId(UIBaseObject &object, const NetworkId &id)
{
    object.SetPropertyBoolean(UILowerString(HasMemberData), true);
    object.SetPropertyNarrow(UILowerString(NetworkID), id.getValueString());
    UIBaseObject::UIObjectList children;
    object.GetChildren(children);                                                            // vtable +0x50
    for (UIBaseObject::UIObjectList::const_iterator i = children.begin(); i != children.end(); ++i)
        setNetworkId(**i, id);
}

ImageState SwgCuiSpaceGroupLaunchNamespace::getImageState(const UIBaseObject &object)
{
    int value = 0;
    object.GetPropertyInteger(UILowerString(ImageStateProperty), value);
    return static_cast<ImageState>(value);
}

void SwgCuiSpaceGroupLaunchNamespace::setImageState(UIBaseObject &object, ImageState state)
{
    object.SetPropertyBoolean(UILowerString(HasMemberData), true);
    object.SetPropertyInteger(UILowerString(ImageStateProperty), static_cast<int>(state));
}

ButtonState SwgCuiSpaceGroupLaunchNamespace::getButtonState(const UIBaseObject &object)
{
    int value = 0;
    object.GetPropertyInteger(UILowerString(ButtonStateProperty), value);
    return static_cast<ButtonState>(value);
}

void SwgCuiSpaceGroupLaunchNamespace::setButtonState(UIBaseObject &object, ButtonState state)
{
    object.SetPropertyBoolean(UILowerString(HasMemberData), true);
    object.SetPropertyInteger(UILowerString(ButtonStateProperty), static_cast<int>(state));
}

bool SwgCuiSpaceGroupLaunchNamespace::getIsInviteButton(const UIBaseObject &object)
{
    bool value = false;
    object.GetPropertyBoolean(UILowerString(InviteButton), value);
    return value;
}

bool SwgCuiSpaceGroupLaunchNamespace::getIsKickButton(const UIBaseObject &object)
{
    bool value = false;
    object.GetPropertyBoolean(UILowerString(KickButton), value);
    return value;
}

bool SwgCuiSpaceGroupLaunchNamespace::getIsReinviteButton(const UIBaseObject &object)
{
    bool value = false;
    object.GetPropertyBoolean(UILowerString(ReinviteButton), value);
    return value;
}

bool SwgCuiSpaceGroupLaunchNamespace::getIsWaitingButton(const UIBaseObject &object)
{
    bool value = false;
    object.GetPropertyBoolean(UILowerString(WaitingButton), value);
    return value;
}

UIWidget *SwgCuiSpaceGroupLaunchNamespace::getInviteButton(const UIPage &page) { return childWidget(page, "btnInvite"); }
UIWidget *SwgCuiSpaceGroupLaunchNamespace::getKickButton(const UIPage &page) { return childWidget(page, "btnKick"); }
UIWidget *SwgCuiSpaceGroupLaunchNamespace::getReInviteButton(const UIPage &page) { return childWidget(page, "btnReInvite"); }

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
const char *const SwgCuiSpaceGroupLaunch::MediatorName = "SwgCuiSpaceGroupLaunch";
const char *const SwgCuiSpaceGroupLaunch::PagePath = "/space.spaceGroupLaunch";

SwgCuiSpaceGroupLaunch::SwgCuiSpaceGroupLaunch(UIPage &page)
: UIEventCallback(),
  CuiMediator(MediatorName, page),
  m_callback(new MessageDispatch::Callback),
  m_buttonCancel(nullptr),
  m_buttonOk(nullptr),
  m_sample(nullptr),
  m_members(nullptr),
  m_dirty(true),
  m_memberPagesById(),
  m_membersInSameCell(),
  m_elapsedTimeSeconds(0.0f)
{
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonOk, "buttonOk", false);
    getCodeDataObject(TUIPage, m_sample, "sample", false);
    getCodeDataObject(TUIComposite, m_members, "members", false);
    registerMediatorObject(*m_buttonCancel, true);
    registerMediatorObject(*m_buttonOk, true);
    setState(MS_closeable);                                                                  // |= 4
    setState(MS_closeDeactivates);                                                           // |= 0x4000
}

SwgCuiSpaceGroupLaunch::~SwgCuiSpaceGroupLaunch()
{
    delete m_callback;                                                                       // virtual deleting destructor
    m_callback = nullptr;
    m_buttonCancel = nullptr;
    m_buttonOk = nullptr;
    m_sample = nullptr;
    m_members = nullptr;
    m_memberPagesById.clear();
    m_membersInSameCell.clear();
}

const SwgCuiSpaceGroupLaunch::NetworkIdSet &SwgCuiSpaceGroupLaunch::getAcceptedMembers() { return s_acceptedMembers; }

void SwgCuiSpaceGroupLaunch::resetAcceptedMembers()
{
    s_acceptedMembers.clear();
    s_acceptedMembersWasReset = true;
}

SwgCuiSpaceGroupLaunch::InviteSender &SwgCuiSpaceGroupLaunch::inviteSender() { return s_inviteSender; }
void SwgCuiSpaceGroupLaunch::resetInviteSender() { s_inviteSender = &defaultInviteSender; }

void SwgCuiSpaceGroupLaunch::onMembersChanged(const GroupObject &) { m_dirty = true; }
void SwgCuiSpaceGroupLaunch::onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) { m_dirty = true; }
void SwgCuiSpaceGroupLaunch::onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) { m_dirty = true; }
void SwgCuiSpaceGroupLaunch::onGroupChanged(const CreatureObject &) { m_dirty = true; }

void SwgCuiSpaceGroupLaunch::performActivate()
{
    CuiMediator::performActivate();
    m_callback->connect(*this, &SwgCuiSpaceGroupLaunch::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroupLaunch::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroupLaunch::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroupLaunch::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceGroupLaunch::onReceivedInvitation, static_cast<GroupSpaceLaunch::Messages::InvitationAnswered *>(nullptr));
    setIsUpdating(true);
    m_dirty = true;
    GroupSpaceLaunch::openedLaunchIntoSpaceUI();
}

void SwgCuiSpaceGroupLaunch::performDeactivate()
{
    CuiMediator::performDeactivate();
    m_callback->disconnect(*this, &SwgCuiSpaceGroupLaunch::onMembersChanged, static_cast<GroupObject::Messages::MembersChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceGroupLaunch::onMemberAdded, static_cast<GroupObject::Messages::MemberAdded *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceGroupLaunch::onMemberRemoved, static_cast<GroupObject::Messages::MemberRemoved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceGroupLaunch::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceGroupLaunch::onReceivedInvitation, static_cast<GroupSpaceLaunch::Messages::InvitationAnswered *>(nullptr));
    setIsUpdating(false);
    GroupSpaceLaunch::closedLaunchIntoSpaceUI();
}

void SwgCuiSpaceGroupLaunch::findPotentialPassengersInSameCell(CreatureWatcherSet &membersInSameCell)
{
    CreatureObject *const player = Game::getPlayerCreature();
    if (!player)
        return;
    GroupObject *const group = dynamic_cast<GroupObject *>(player->getGroup().getObject());   // creature +0x7b8
    if (!group)
        return;
    const GroupObject::GroupMemberVector &members = group->getGroupMembers();                // group +0x2b8 .. +0x2bc (0x18 bytes each)
    for (GroupObject::GroupMemberVector::const_iterator i = members.begin(); i != members.end(); ++i)
    {
        Object *const object = NetworkIdManager::getObjectById(i->first);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;      // vtable +0x44
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;   // vtable +0x60
        if (creature && creature != player && creature->getParentCell() != nullptr && creature->getParentCell() == player->getParentCell())
            membersInSameCell.insert(Watcher<CreatureObject>(creature));
    }
}

void SwgCuiSpaceGroupLaunch::update(float deltaTimeSecs)
{
    m_elapsedTimeSeconds += deltaTimeSecs;
    if (m_elapsedTimeSeconds > kUpdateAfterElapsedTimeSeconds || m_dirty)
    {
        m_elapsedTimeSeconds = 0.0f;
        CreatureWatcherSet inSameCell;
        findPotentialPassengersInSameCell(inSameCell);
        bool equal = inSameCell.size() == m_membersInSameCell.size();
        if (equal)
        {
            CreatureWatcherSet::const_iterator a = inSameCell.begin();
            CreatureWatcherSet::const_iterator b = m_membersInSameCell.begin();
            for (; a != inSameCell.end(); ++a, ++b)
                equal = equal && *a == *b;
        }
        if (!equal)
        {
            m_membersInSameCell = inSameCell;
            m_dirty = true;
        }
    }
    if (m_dirty)
    {
        populate(m_membersInSameCell);
        m_dirty = false;
    }
}

void SwgCuiSpaceGroupLaunch::OnButtonPressed(UIWidget *context)
{
    if (context == m_buttonOk)
    {
        closeThroughWorkspace();
        return;
    }
    if (context == m_buttonCancel)
    {
        reset();
        closeThroughWorkspace();
        return;
    }
    if (!context || !getHasMemberData(*context))
        return;
    UIButton *const button = dynamic_cast<UIButton *>(context);
    if (!button)
        return;
    const NetworkId id = getNetworkId(*button);
    if (getIsInviteButton(*button))
        sendInviteToPlayer(id);
    else if (getIsKickButton(*button))
        kickoutInvitedPlayer(id);
    else if (getIsReinviteButton(*button))
        sendInviteToPlayer(id);
    if (UIPage *const parent = dynamic_cast<UIPage *>(button->GetParentWidget()))
        updateStatus(*parent);
}

void SwgCuiSpaceGroupLaunch::populate(const CreatureWatcherSet &membersInSameCell)
{
    if (!m_sample)
        return;
    m_sample->SetVisible(false);
    if (s_acceptedMembersWasReset)
    {
        s_acceptedMembersWasReset = false;
        m_memberPagesById.clear();
    }

    std::vector<UIPage *> pages;
    for (CreatureWatcherSet::const_iterator i = membersInSameCell.begin(); i != membersInSameCell.end(); ++i)
    {
        CreatureObject *const creature = i->getPointer();
        if (!creature)
            continue;
        UIPage *const page = dynamic_cast<UIPage *>(m_sample->DuplicateObject());           // vtable +0x6c
        const NetworkId &id = creature->getNetworkId();
        setBaseData(*page, id, creature->getLocalizedName());
        const std::map<NetworkId, UIPage *>::const_iterator previous = m_memberPagesById.find(id);
        if (previous != m_memberPagesById.end() && previous->second && getNetworkId(*previous->second) == id)
        {
            setImageState(*page, getImageState(*previous->second));
            setButtonState(*page, getButtonState(*previous->second));
            updateStatus(*page);
        }
        pages.push_back(page);
    }

    if (!m_members)
        return;
    m_members->Clear();                                                                      // vtable +0xf0
    m_memberPagesById.clear();
    for (std::vector<UIPage *>::const_iterator i = pages.begin(); i != pages.end(); ++i)
    {
        UIPage *const page = *i;
        page->SetVisible(true);
        m_members->AddChild(page);
        m_memberPagesById[getNetworkId(*page)] = page;
        if (UIWidget *const invite = getInviteButton(*page))
            registerMediatorObject(*invite, true);
        if (UIWidget *const kick = getKickButton(*page))
            registerMediatorObject(*kick, true);
        if (UIWidget *const reinvite = getReInviteButton(*page))
            registerMediatorObject(*reinvite, true);
    }
    m_members->Link();                                                                       // vtable +0x68
}

void SwgCuiSpaceGroupLaunch::sendInviteToPlayer(const NetworkId &id)
{
    const std::map<NetworkId, UIPage *>::const_iterator i = m_memberPagesById.find(id);
    if (i != m_memberPagesById.end())
    {
        setButtonState(*i->second, BS_waiting);
        updateStatus(*i->second);
    }
    s_inviteSender(id);                                                                      // Controller::appendMessage(0x436, 0.0, NetworkId, 0x23)
}

void SwgCuiSpaceGroupLaunch::onReceivedInvitation(const std::pair<NetworkId, bool> &answer)
{
    if (!answer.second)
    {
        onDeclinedInvitation(answer.first);
        return;
    }
    s_acceptedMembers.insert(answer.first);
    const std::map<NetworkId, UIPage *>::const_iterator i = m_memberPagesById.find(answer.first);
    if (i != m_memberPagesById.end())
    {
        setImageState(*i->second, IS_accepted);
        setButtonState(*i->second, BS_kick);
        updateStatus(*i->second);
    }
}

void SwgCuiSpaceGroupLaunch::onDeclinedInvitation(const NetworkId &id)
{
    s_acceptedMembers.erase(id);
    const std::map<NetworkId, UIPage *>::const_iterator i = m_memberPagesById.find(id);
    if (i != m_memberPagesById.end())
    {
        setImageState(*i->second, IS_declinedImage);
        setButtonState(*i->second, BS_reinvite);
        updateStatus(*i->second);
    }
}

void SwgCuiSpaceGroupLaunch::kickoutInvitedPlayer(const NetworkId &id)
{
    s_acceptedMembers.erase(id);
    const std::map<NetworkId, UIPage *>::const_iterator i = m_memberPagesById.find(id);
    if (i != m_memberPagesById.end())
    {
        setImageState(*i->second, IS_kicked);
        setButtonState(*i->second, BS_reinvite);
        updateStatus(*i->second);
    }
}

void SwgCuiSpaceGroupLaunch::reset()
{
    resetAcceptedMembers();
    m_memberPagesById.clear();
}

UIPage *SwgCuiSpaceGroupLaunch::findMemberPage(const NetworkId &id) const
{
    const std::map<NetworkId, UIPage *>::const_iterator i = m_memberPagesById.find(id);
    return i == m_memberPagesById.end() ? nullptr : i->second;
}
