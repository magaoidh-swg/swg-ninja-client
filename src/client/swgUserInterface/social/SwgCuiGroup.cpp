// SwgCuiGroup.cpp -- see SwgCuiGroup.h.
#include "SwgCuiGroup.h"

#include "CachedNetworkId.h"
#include "CreatureObject.h"
#include "CuiManagersHost.h"
#include "CuiMediatorHost.h"
#include "CuiMenuInfoHelper.h"
#include "CuiMenuInfoTypes.h"
#include "Fatal.h"
#include "GroupObject.h"
#include "SocialHost.h"
#include "StringId.h"
#include "SwgCuiMfdStatus.h"
#include "SwgCuiStatusGround.h"
#include "Transceiver.h"
#include "UIMenuContext.h"
#include "UIMessage.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIPopupMenuStyle.h"
#include "UIText.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

namespace
{
    typedef GroupObject::Messages GM;

    const char *const cs_groupTable = "group";
    const char *const cs_outOfRangeSuffix = "out_of_range_suffix";       // StringId("group", "out_of_range_suffix")

    UIPopupMenuStyle *findPopupStyle(UIWidget &widget)
    {
        UIBaseObject *style = nullptr;
        for (const UIWidget *w = &widget; w && !style; w = w->GetParentWidget())
            style = w->GetPopupStyle();
        return static_cast<UIPopupMenuStyle *>(style);
    }

    // CuiMenuInfoTypes::getLocalizedLabel through the service the radial menu package defines
    UIString menuLabel(int type)
    {
        if (CuiMenuInfoHelper::services().getLocalizedLabel)
            return CuiMenuInfoHelper::services().getLocalizedLabel(type, 0);
        CuiMediatorHost::reportUnimplemented("SwgCuiGroup: CuiMenuInfoTypes::getLocalizedLabel is not installed");
        return UIString();
    }

    // StringId::decodeString through the same service when installed, else the library function
    UIString decodeName(const UIString &name) { return StringId::decodeString(name); }
}

const char *const SwgCuiGroup::CommandDismiss = "dismissGroupMember";
const char *const SwgCuiGroup::CommandDisband = "disband";
const char *const SwgCuiGroup::CommandLeave = "leaveGroup";
const char *const SwgCuiGroup::ItemKick = "group_kick";
const char *const SwgCuiGroup::ItemDisband = "group_disband";
const char *const SwgCuiGroup::ItemLeave = "group_leave";
const char *const SwgCuiGroup::PropertyMemberId = "MemberId";
const char *const SwgCuiGroup::ChildIconFocus = "IconFocus";

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
Unicode::String SwgCuiGroup::getLootRuleCode(int lootRule)
{
    static const char16_t *const codes[4] = {u"FF", u"ML", u"LO", u"RN"};
    if (lootRule < 4)                                                               // a signed compare, like the original (a negative rule indexes before the table)
        return lootRule >= 0 ? Unicode::String(codes[lootRule]) : Unicode::String();
    return Unicode::String();
}

Unicode::String SwgCuiGroup::formatMemberPrefix(const GroupObject *group, const NetworkId &memberId)
{
    if (!group)
        return Unicode::String();
    const bool isLeader = group->getLeader() == memberId;
    const bool isLootMaster = group->getLootMaster() == memberId;
    if (!isLeader && !isLootMaster)
        return Unicode::String();

    Unicode::String text(u"\\#00ff44 (");
    if (isLeader)
    {
        text += u"L";
        if (isLootMaster)
            text += u":";
    }
    if (isLootMaster)
        text += getLootRuleCode(group->getLootRule());
    text += u") \\#.";
    return text;
}

Unicode::String SwgCuiGroup::formatOutOfRangeName(const std::string &memberName)    // the block taken when finds no object
{
    Unicode::String text = decodeName(Unicode::narrowToWide(memberName));
    text += u"\\#aaaaaa";
    text += StringId(cs_groupTable, cs_outOfRangeSuffix).localize();
    text += u"\\#.";
    return text;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiGroup::SwgCuiGroup(UIPage &page)
: CuiMediator("SwgCuiGroup", page),
  UIEventCallback(),
  m_composite(nullptr),
  m_sample(nullptr),
  m_panels(new std::vector<SwgCuiMfdStatus *>),
  m_callback(new MessageDispatch::Callback),
  m_mouseDown(false),
  m_contextTarget(),
  m_userResized(false),
  m_isSpace(SocialHost::get().isSpaceInterface())
{
    UIPage *sample = nullptr;
    getCodeDataObject(TUIPage, sample, "sample", false);
    UIBaseObject *const duplicate = sample->DuplicateObject();                      // vtable +0x6c
    m_sample = dynamic_cast<UIPage *>(duplicate);
    m_sample->Attach(nullptr);                                                      // vtable +0x10 (held)
    getCodeDataObject(TUIComposite, m_composite, "composite", false);
    m_composite->Clear();                                                           // vtable +0xf0

    m_callback->connect(*this, &SwgCuiGroup::onMembersChanged, static_cast<GM::MembersChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiGroup::onMemberAdded, static_cast<GM::MemberAdded *>(nullptr));
    m_callback->connect(*this, &SwgCuiGroup::onMemberRemoved, static_cast<GM::MemberRemoved *>(nullptr));
    m_callback->connect(*this, &SwgCuiGroup::onGroupChanged, static_cast<CreatureObject::Messages::GroupChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiGroup::onLootChanged, static_cast<GM::LootMasterChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiGroup::onLootChanged, static_cast<GM::LootRuleChanged *>(nullptr));

    registerMediatorObject(getPage(), true);                                        // the page is +0x10
}

SwgCuiGroup::~SwgCuiGroup()
{
    clear();
    delete m_callback;                                                              // virtual deleting destructor: every connected receiver
    m_callback = nullptr;
    if (m_sample)
        m_sample->Detach(nullptr);                                                  // vtable +0x14
    m_sample = nullptr;
    m_composite = nullptr;
    delete m_panels;                                                                // the vector storage; the panels were released by clear()
    m_panels = nullptr;
}

void SwgCuiGroup::update(float deltaTimeSecs) { CuiMediator::update(deltaTimeSecs); }

void SwgCuiGroup::performActivate()
{
    m_callback->connect(*this, &SwgCuiGroup::onLookAtTargetChanged, static_cast<CreatureObject::Messages::LookAtTargetChanged *>(nullptr));
    refresh();
}

void SwgCuiGroup::performDeactivate()
{
    m_callback->disconnect(*this, &SwgCuiGroup::onLookAtTargetChanged, static_cast<CreatureObject::Messages::LookAtTargetChanged *>(nullptr));
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiGroup::clear()
{
    for (std::vector<SwgCuiMfdStatus *>::iterator i = m_panels->begin(); i != m_panels->end(); ++i)
    {
        (*i)->getPage().RemoveCallback(this);
        (*i)->release();
    }
    m_panels->clear();
    m_composite->Clear();                                                           // vtable +0xf0
    m_mouseDown = false;
    getPage().SetHeight(0);                                                         // vtable +0x80
    m_userResized = false;
}

void SwgCuiGroup::refresh()
{
    SocialHost &host = SocialHost::get();
    if (host.isSpaceInterface() != m_isSpace)
        return;
    int previousCount = static_cast<int>(m_panels->size());
    if (!host.hasPlayerCreature())
        clear();
    else
    {
        GroupObject *const group = host.getPlayerGroup();                           // creature +0x7b8
        if (!group || group->getGroupMembers().empty())
            clear();
        else
        {
            m_composite->Clear();                                                   // vtable +0xf0
            const NetworkId playerId = host.getPlayerId();
            int index = 0;
            const GroupObject::GroupMemberVector &members = group->getGroupMembers();
            for (GroupObject::GroupMemberVector::const_iterator m = members.begin(); m != members.end(); ++m)
            {
                if (m->first == playerId)
                {
                    --index;                                                        // the player has no panel
                }
                else
                {
                    if (static_cast<int>(m_panels->size()) <= index)
                    {
                        UIPage *const memberPage = dynamic_cast<UIPage *>(m_sample->DuplicateObject());     // vtable +0x6c
                        SwgCuiMfdStatus *const created = host.createMemberStatus(m_isSpace, *memberPage);
                        if (!created)
                            continue;                                               // guard (the original has no null case): no panel, the index stays so later members still find theirs
                        created->fetch();
                        if (SwgCuiStatusGround *const ground = dynamic_cast<SwgCuiStatusGround *>(created))
                            ground->setShowDistance(true);                          // vtable +0x4c
                        m_panels->push_back(created);
                        memberPage->AddCallback(this);
                        memberPage->SetContextCapable(true, true);
                    }
                    SwgCuiMfdStatus *const panel = (*m_panels)[static_cast<size_t>(index)];
                    panel->setTargetId(m->first);                                   // vtable +0x30
                    SwgCuiStatusGround *const ground = dynamic_cast<SwgCuiStatusGround *>(panel);
                    if (ground)
                        ground->setNamePrefix(formatMemberPrefix(group, m->first)); // vtable +0x3c
                    if (!host.isObjectInWorld(m->first))
                    {
                        if (ground)
                        {
                            ground->setNameText(formatOutOfRangeName(m->second));  // vtable +0x40
                            ground->setLastName(Unicode::narrowToWide(m->second));  // vtable +0x44
                        }
                    }
                    UIPage &page = panel->getPage();
                    page.SetActivated(false);
                    page.SetPropertyNarrow(UILowerString(PropertyMemberId), m->first.getValueString());
                    m_composite->AddChild(&page);                                   // vtable +0x40
                    page.SetWidth(m_composite->GetSize().x);                        // vtable +0x7c
                    page.SetLocation(UIPoint(0, 0), false);
                    panel->activate(nullptr);
                }
                ++index;
            }
            if (index < static_cast<int>(m_panels->size()))
                m_panels->resize(static_cast<size_t>(index));                       // the surplus panels are dropped WITHOUT being released (as in the original)
            m_composite->Link();                                                    // vtable +0x68
            m_composite->Pack();                                                    // vtable +0xec
        }
    }
    updateVisibility();
    updateSize(previousCount);
    updateFocus();
}

void SwgCuiGroup::updateVisibility()
{
    SocialHost &host = SocialHost::get();
    if (host.isSpaceInterface() != m_isSpace)
        return;
    bool visible = false;
    if (host.hasPlayerCreature())
    {
        GroupObject *const group = host.getPlayerGroup();
        visible = group && !group->getGroupMembers().empty();
    }
    getPage().SetVisible(visible);                                                  // vtable +0xb4
}

void SwgCuiGroup::updateSize(int previousMemberCount)
{
    const int count = static_cast<int>(m_panels->size());
    const int delta = count - previousMemberCount;
    if (delta == 0 || m_userResized)
        return;
    UIPage &page = getPage();
    long height;
    if (previousMemberCount == 0)
    {
        page.SetHeight(0);                                                          // vtable +0x80
        height = page.GetSizeIncrement().y * (count - 1);                           // page + 0xb8 (mSizeIncrement.y)
    }
    else
        height = page.GetSizeIncrement().y * delta;
    page.SetHeight(static_cast<UIScalar>(height + page.GetSize().y));               // the page height is page +0x38
    if (CuiWorkspaceHost *const workspace = getContainingWorkspace())               // this + 0x2c
    {
        // CuiWorkspace::positionMediator(this, &location, true) on the page with the rect (location, location + size) and squash; it only
        // reads the location, so the that follows puts the page back at the location it had before (the size the workspace chose stays)
        const UIPoint location = page.GetLocation();                                // page + 0x2c / + 0x30
        workspace->autoPositionMovingRect(page, UIRect(location.x, location.y, location.x + page.GetSize().x, location.y + page.GetSize().y), true);
        page.SetLocation(location, false);
    }
}

void SwgCuiGroup::updateFocus()
{
    SocialHost &host = SocialHost::get();
    if (host.isSpaceInterface() != m_isSpace || !host.hasPlayerCreature())
        return;
    if (!host.getPlayerGroup())
        return;
    const NetworkId lookAt = host.getPlayerLookAtTarget();                          // creature +0x598 (invalid when the object is gone)
    UIWidget *focusPage = nullptr;
    for (std::vector<SwgCuiMfdStatus *>::const_iterator i = m_panels->begin(); i != m_panels->end(); ++i)
    {
        SwgCuiMfdStatus *const panel = *i;
        UIPage &page = panel->getPage();
        UIWidget *const icon = dynamic_cast<UIWidget *>(page.GetChild(ChildIconFocus));         // page, IconFocus, 0x16 = TUIImage
        const NetworkId &target = panel->getTargetId();                             // vtable +0x38
        const bool focused = target.isValid() && target == lookAt;
        if (icon)
            icon->SetVisible(focused);                                              // vtable +0xb4
        if (focused)
            focusPage = &page;
    }
    if (focusPage)
    {
        const UIPoint location = focusPage->GetLocation();
        const UISize size = focusPage->GetSize();
        const UIRect rect(location.x, location.y, location.x + size.x, location.y + size.y);
        m_composite->EnsureRectVisible(rect);
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiGroup::onMembersChanged(const GroupObject &group)
{
    if (SocialHost::get().hasPlayerCreature())
    {
        GroupObject *const own = SocialHost::get().getPlayerGroup();
        // the original compares the group id stored in the player creature (+0x7b8) with the id of the changed group
        if (own && own->getNetworkId() == group.getNetworkId())
            refresh();
    }
}

void SwgCuiGroup::onMemberAdded(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) {}
void SwgCuiGroup::onMemberRemoved(const std::pair<GroupObject *, const GroupObject::GroupMember *> &) {}

void SwgCuiGroup::onGroupChanged(const CreatureObject &creature)
{
    if (creature.getNetworkId() == SocialHost::get().getPlayerId())                 // Game::getPlayer (cast to the creature)
        refresh();
}

void SwgCuiGroup::onLootChanged(const GroupObject &group)
{
    onMembersChanged(group);
}

void SwgCuiGroup::onLookAtTargetChanged(const CreatureObject &creature)
{
    if (creature.getNetworkId() == SocialHost::get().getPlayerId())
        updateFocus();
}

void SwgCuiGroup::OnWidgetRectChanging(UIWidget *context, UIRect &rect)
{
    if (context == &getPage())
    {
        const UIPoint location = context->GetLocation();
        const UISize size = context->GetSize();
        if (location.y != rect.top || size.y + location.y != rect.bottom)           // +0x30 != rect + 4, +0x38 + +0x30 != rect + 0xc
            m_userResized = true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiGroup::OnMessage(UIWidget *context, const UIMessage &msg)
{
    if (context->GetParent() != m_composite)
        return true;

    if (msg.Type == UIMessage::LeftMouseDown)                                       // 7
    {
        m_mouseDown = true;
        context->SetActivated(true);
        return false;
    }

    if (msg.Type == UIMessage::LeftMouseUp)                                         // 0xe
    {
        if (!m_mouseDown)
            return true;
        m_mouseDown = false;
        context->SetActivated(false);
        if (!context->HitTest(msg.MouseCoords))
            return true;
        std::string idText;
        if (context->GetPropertyNarrow(UILowerString(PropertyMemberId), idText))
        {
            const NetworkId id(idText);
            if (id.isValid() && SocialHost::get().isObjectInWorld(id) && SocialHost::get().hasPlayerCreature())
            {
                SocialHost::get().setPlayerLookAtTarget(id);
                return false;
            }
        }
        return true;
    }

    if (msg.Type == UIMessage::ContextRequest)                                      // 0x16
    {
        m_contextTarget = NetworkId::cms_invalid;
        std::string idText;
        if (!context->GetPropertyNarrow(UILowerString(PropertyMemberId), idText))
            return false;
        const NetworkId id(idText);
        SocialHost &host = SocialHost::get();
        if (id.isValid() && host.isObjectInWorld(id))
        {
            const UIPoint world = context->GetWorldLocation();
            host.openObjectMenu(id, UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), true);
            return false;
        }
        m_contextTarget = id;
        bool menuShown = false;
        if (!m_panels->empty() && host.hasPlayerCreature())
        {
            GroupObject *const group = host.getPlayerGroup();
            if (group && !group->getGroupMembers().empty())
            {
                UIPage &page = getPage();
                UIPopupMenu *const menu = new UIPopupMenu(&page);
                menu->SetStyle(findPopupStyle(page));
                if (group->getLeader() == host.getPlayerId())                       // the first member is the leader
                {
                    menu->AddItem(ItemKick, menuLabel(Cui::MenuInfoTypes::GROUP_KICK));
                    menu->AddItem(ItemDisband, menuLabel(Cui::MenuInfoTypes::GROUP_DISBAND));
                }
                else
                    menu->AddItem(ItemLeave, menuLabel(Cui::MenuInfoTypes::GROUP_LEAVE));
                const UIPoint world = context->GetWorldLocation();
                menu->SetLocation(UIPoint(world.x + msg.MouseCoords.x, world.y + msg.MouseCoords.y), false);
                UIMenuContext::PushContextWidget(menu, 0, true);
                menu->AddCallback(this);
                menuShown = true;
            }
        }
        return !menuShown;                                                          // without a menu the message is not handled
    }
    return true;
}

void SwgCuiGroup::OnPopupMenuSelection(UIWidget *context)
{
    if (m_contextTarget == NetworkId::cms_invalid)
        return;
    UIPopupMenu *const menu = dynamic_cast<UIPopupMenu *>(context);                 // IsA(0x1a)
    if (!menu)
        return;
    const std::string &name = menu->GetSelectedName();
    CuiManagersHost &host = CuiManagersHost::get();
    if (name == ItemKick)
        host.enqueueCommand(std::string(CommandDismiss), m_contextTarget, Unicode::String());     // crc "dismissGroupMember", the member, ""
    else if (name == ItemDisband)
        host.enqueueCommand(std::string(CommandDisband), NetworkId::cms_invalid, Unicode::String());
    else if (name == ItemLeave)
        host.enqueueCommand(std::string(CommandLeave), NetworkId::cms_invalid, Unicode::String());
    m_contextTarget = NetworkId::cms_invalid;
}
