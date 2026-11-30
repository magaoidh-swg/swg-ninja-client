// SwgCuiInventoryInfo.cpp -- see SwgCuiInventoryInfo.h.
#include "SwgCuiInventoryInfo.h"

#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CreatureObject.h"
#include "CuiIconManagerObjectProperties.h"
#include "CuiSkillManager.h"
#include "DraftSchematicInfo.h"
#include "ExamineText.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "PlayerObject.h"
#include "StringId.h"
#include "Transceiver.h"
#include "UIComposite.h"
#include "UILowerString.h"
#include "UIPage.h"
#include "UIString.h"
#include "UIText.h"
#include "UIWidget.h"

#include <vector>

const char *const SwgCuiInventoryInfo::AutoEnablePropertyName = "AutoEnableContent";

namespace
{
    const char *const cs_guildResponseMessage = "GuildResponseMessage";
    const char *const cs_badgesResponseMessage = "BadgesResponseMessage";

    // replaces the text by the empty string (SetLocalText when the text is pre-localized, SetText otherwise)
    void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

SwgCuiInventoryInfo::SwgCuiInventoryInfo(UIPage &page, bool alterObjects)
: CuiMediator("SwgCuiInventoryInfo", page),
  UIEventCallback(),
  MessageDispatch::Receiver(),
  m_viewer(nullptr),
  m_label(nullptr),
  m_content(nullptr),
  m_textAttribs(nullptr),
  m_textDesc(nullptr),
  m_callback(new MessageDispatch::Callback),
  m_autoEnableContent(false),
  m_defaultCameraPitch(0.0f),
  m_object(new Watcher<Object>),
  m_guildName(),
  m_title(),
  m_guildAbbreviation(),
  m_biography(),
  m_badges(),
  m_properties(new CuiIconManagerObjectProperties)
{
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewer", true);
    if (viewerWidget)
        m_viewer = dynamic_cast<ExamineHost::ObjectViewer *>(viewerWidget);                        // __RTDynamicCast to CuiWidget3dObjectListViewer

    getCodeDataObject(TUIComposite, m_content, "content", false);
    m_content->SetScrollSizes(UISize(100, 100), UISize(0x12, 0x12));
    getCodeDataObject(TUIText, m_label, "label", false);
    getCodeDataObject(TUIText, m_textAttribs, "textAttribs", false);
    getCodeDataObject(TUIText, m_textDesc, "textDesc", false);
    if (getCodeData())
        getCodeData()->GetPropertyBoolean(UILowerString(AutoEnablePropertyName), m_autoEnableContent);

    if (m_viewer)
    {
        m_viewer->setCameraLodBias(2.0f);
        m_defaultCameraPitch = m_viewer->getCameraPitch();                                         // +0x128
        m_viewer->widget().SetLocalTooltip(ExamineText::Ids::viewerTooltip().localize());
        m_viewer->setAutoZoomOutOnly(false);
        m_viewer->setCameraZoomInWhileTurn(false);
        m_viewer->setAlterObjects(alterObjects);
        m_viewer->setCameraLookAtCenter(true);
        m_viewer->setDragYawOk(true);
        m_viewer->setPaused(false);
        m_viewer->widget().SetDragable(false);
        m_viewer->widget().SetContextCapable(true, false);
        m_viewer->setRotateSpeed(1.0f);
        m_viewer->setCameraForceTarget(false);
        m_viewer->setCameraTransformToObj(true);
        m_viewer->setCameraLodBias(3.0f);
        m_viewer->setCameraLodBiasOverride(true);
    }

    m_label->SetPreLocalized(true);
    m_textAttribs->SetPreLocalized(true);
    m_textDesc->SetPreLocalized(true);
    clearText(*m_label);
    clearText(*m_textAttribs);
    clearText(*m_textDesc);
    if (m_autoEnableContent)
        m_content->SetEnabled(false);
}

SwgCuiInventoryInfo::~SwgCuiInventoryInfo()
{
    delete m_callback;
    m_callback = nullptr;
    m_viewer = nullptr;
    m_label = nullptr;
    m_textAttribs = nullptr;
    m_textDesc = nullptr;
    m_content = nullptr;
    delete m_object;
    m_object = nullptr;
    delete m_properties;
    m_properties = nullptr;
}

Object *SwgCuiInventoryInfo::getObject() const
{
    return m_object->getPointer();
}

void SwgCuiInventoryInfo::update(float)                                                            // the base update is NOT called
{
    Object *const object = m_object->getPointer();
    if (!object)
        return;
    ClientObject *const clientObject = object->asClientObject();                                   // vtable +0x44
    if (clientObject && m_properties->updateAndCompareFromObject(*clientObject))
        setObject(clientObject, true);
}

void SwgCuiInventoryInfo::performActivate()
{
    m_content->ScrollToPoint(UIPoint(0, 0));
    m_callback->connect(*this, &SwgCuiInventoryInfo::onAttributesChanged, static_cast<ObjectAttributeManager::Messages::AttributesChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiInventoryInfo::onDraftSchematicChanged, static_cast<ExamineMessages::DraftSchematicInfoChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiInventoryInfo::onBiographyRetrieved, static_cast<ExamineMessages::BiographyRetrieved *>(nullptr));
    connectToMessage(cs_guildResponseMessage);
    connectToMessage(cs_badgesResponseMessage);
    setIsUpdating(true);
}

void SwgCuiInventoryInfo::performDeactivate()
{
    disconnectFromMessage(cs_badgesResponseMessage);                                               // first, then: the reverse of performActivate
    disconnectFromMessage(cs_guildResponseMessage);
    m_callback->disconnect(*this, &SwgCuiInventoryInfo::onBiographyRetrieved, static_cast<ExamineMessages::BiographyRetrieved *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiInventoryInfo::onAttributesChanged, static_cast<ObjectAttributeManager::Messages::AttributesChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiInventoryInfo::onDraftSchematicChanged, static_cast<ExamineMessages::DraftSchematicInfoChanged *>(nullptr));
    setObject(nullptr, false);
    setIsUpdating(false);
}

void SwgCuiInventoryInfo::connectToSelection(CuiContainerSelectionChanged::TransceiverType &emitter)
{
    m_callback->connect(emitter, *this, &SwgCuiInventoryInfo::onSelectionChanged);
}

void SwgCuiInventoryInfo::disconnectFromSelection(CuiContainerSelectionChanged::TransceiverType &emitter)
{
    m_callback->disconnect(emitter, *this, &SwgCuiInventoryInfo::onSelectionChanged);
}

void SwgCuiInventoryInfo::setObject(Object *object, bool requestUpdate)
{
    CreatureObject *const creature = dynamic_cast<CreatureObject *>(object);                      // __RTDynamicCast Object -> CreatureObject
    if (creature && creature->getPlayerObject())
    {
        setPlayerCreature(creature);
        return;
    }

    ClientObject *clientObject = nullptr;
    if (object)
    {
        if (requestUpdate && object->getNetworkId() != NetworkId::cms_invalid)
            ObjectAttributeManager::requestUpdate(object->getNetworkId(), false);
        clientObject = object->asClientObject();                                                   // vtable +0x44
    }

    const bool changed = object != m_object->getPointer();
    if (changed && clientObject)
        m_properties->updateFromObject(*clientObject);
    *m_object = object;                                                                            // Watcher swap

    if (m_viewer)
    {
        if (changed)
            m_viewer->setCameraPitch(m_defaultCameraPitch);
        m_viewer->setCameraForceTarget(true);
        m_viewer->setObject(object);
        if (changed)
        {
            m_viewer->setRotateSpeed(1.0f);
            m_viewer->recomputeZoom();
        }
        m_viewer->setCameraForceTarget(false);
    }

    clearText(*m_label);
    clearText(*m_textAttribs);
    clearText(*m_textDesc);

    if (!clientObject)
    {
        if (object)
        {
            // an object that is no ClientObject: the debug text (the name of the object, its debug info)
            Unicode::String debugText;
            ExamineHost::host().formatDebugInfo(*object, debugText);
            m_label->SetLocalText(UIUnicode::narrowToWide(object->getDebugName() ? object->getDebugName() : ""));      // the debug name is Object +0x18 (the original has no null guard)
            m_textAttribs->SetLocalText(debugText);
            clearText(*m_textDesc);
        }
    }
    else
    {
        Unicode::String name;
        Unicode::String attribs;
        Unicode::String desc;
        bool formatted = false;

        const NetworkId &id = object->getNetworkId();
        if (id == NetworkId::cms_invalid || ClientObject::isFakeNetworkId(id))
        {
            if (!object->isInWorld())
            {
                int frame = 0;
                formatted = ExamineHost::host().formatDraftSchematic(*clientObject, name, desc, attribs, frame);
            }
        }
        else
            formatted = ExamineText::formatDescription(id, name, desc, attribs, false);

        bool show = formatted;
        ClientWaypointObject *const waypoint = dynamic_cast<ClientWaypointObject *>(clientObject);
        if (waypoint)
        {
            const StringId &description = waypoint->getDescription();                             // +0x3a4
            if (description.isValid())
            {
                desc = description.localize();
                show = true;
            }
        }
        if (show)
        {
            m_label->SetLocalText(name);
            m_textAttribs->SetLocalText(attribs);
            m_textDesc->SetLocalText(desc);
        }
    }

    m_content->Pack();                                                                             // UIComposite vtable +0xec
    if (m_autoEnableContent)
        m_content->SetEnabled(object != nullptr);
}

void SwgCuiInventoryInfo::setPlayerCreature(Object *creatureObject)
{
    if (!creatureObject)
        return;

    const bool changed = creatureObject != m_object->getPointer();
    m_guildName = ExamineText::Ids::fetchingGuild().localize();
    m_badges = ExamineText::Ids::fetchingBadges().localize();
    m_biography = ExamineText::Ids::fetchingBio().localize();
    m_title = ExamineText::Ids::fetchingTitle().localize();

    CreatureObject *const creature = static_cast<CreatureObject *>(creatureObject);
    PlayerObject *const player = creature->getPlayerObject();
    if (player)
    {
        ExamineHost::host().requestBiography(*player);
        ExamineHost::host().requestBadges(*player);
        if (!CuiSkillManager::localizeSkillTitle(player->getTitle(), m_title))                     // on PlayerObject +0x4fc (the title string)
            m_title = ExamineText::Ids::noTitle().localize();
        ExamineHost::host().sendGuildRequest(creatureObject->getNetworkId());
    }

    *m_object = creatureObject;

    if (m_viewer)
    {
        if (changed)
            m_viewer->setCameraPitch(m_defaultCameraPitch);
        m_viewer->setCameraForceTarget(true);
        m_viewer->setObject(creatureObject);
        if (changed)
        {
            m_viewer->setRotateSpeed(1.0f);
            m_viewer->recomputeZoom();
        }
        m_viewer->setCameraForceTarget(false);
    }

    updateDescription();
    m_content->Pack();
    if (m_autoEnableContent)
        m_content->SetEnabled(true);
}

void SwgCuiInventoryInfo::updateDescription()
{
    clearText(*m_label);
    clearText(*m_textAttribs);
    clearText(*m_textDesc);

    Unicode::String text;
    text.append(ExamineText::labelColor());
    text.append(ExamineText::Ids::titleLabel().localize());
    text.append(ExamineText::labelSeparator());
    text.append(m_title);
    text.append(ExamineText::lineEnd());

    text.append(ExamineText::labelColor());
    text.append(ExamineText::Ids::guildLabel().localize());
    text.append(ExamineText::labelSeparator());
    text.append(m_guildName);
    text.append(ExamineText::lineEnd());

    text.append(ExamineText::labelColor());
    text.append(ExamineText::Ids::badgesLabel().localize());
    text.append(ExamineText::labelSeparator());
    text.append(m_badges);
    text.append(ExamineText::lineEnd());

    Object *const object = m_object->getPointer();
    if (object)
    {
        const NetworkId &id = object->getNetworkId();
        if (id != NetworkId::cms_invalid)
        {
            Unicode::String name;
            Unicode::String desc;
            Unicode::String attribs;
            if (ExamineText::formatDescription(id, name, desc, attribs, false))
                text.insert(text.begin(), attribs.begin(), attribs.end());                         // the attribute list goes first
        }
    }

    m_textAttribs->SetLocalText(text);
    m_textDesc->SetLocalText(m_biography);
    CreatureObject *const creature = dynamic_cast<CreatureObject *>(m_object->getPointer());
    if (creature)
        m_label->SetLocalText(creature->getLocalizedName());
    m_content->Pack();
}

void SwgCuiInventoryInfo::onSelectionChanged(const CuiContainerSelectionChanged::Payload &payload)
{
    setObject(payload.second, true);
}

void SwgCuiInventoryInfo::onAttributesChanged(const NetworkId &id)
{
    Object *const object = NetworkIdManager::getObjectById(id);
    if (object && object == m_object->getPointer())
        setObject(object, false);
}

void SwgCuiInventoryInfo::onDraftSchematicChanged(const DraftSchematicInfo &info)
{
    ClientObject *const clientObject = info.getClientObject();                                     // creates on demand
    if (clientObject == m_object->getPointer())
        setObject(clientObject, false);
}

void SwgCuiInventoryInfo::onBiographyRetrieved(const ExamineMessages::BiographyRetrieved::Payload &payload)
{
    Object *const object = m_object->getPointer();
    if (!object)
        return;
    const CreatureObject *const creature = dynamic_cast<const CreatureObject *>(object);          // the original calls on the Object without a cast
    const PlayerObject *const player = creature ? creature->getPlayerObject() : nullptr;
    if (!player || payload.second != player)
        return;

    const Unicode::String biography = ExamineHost::host().getBiography(*player);
    if (ExamineHost::host().isProfanityFiltered())
        m_biography = ExamineHost::host().filterText(biography);
    else
        m_biography = biography;
    m_textDesc->SetLocalText(m_biography);
    m_content->Pack();
}

void SwgCuiInventoryInfo::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (message.isType(cs_guildResponseMessage))
        onGuildResponse(message);
    else if (message.isType(cs_badgesResponseMessage))
        onBadgesResponse(message);
}

void SwgCuiInventoryInfo::onGuildResponse(const MessageDispatch::MessageBase &message)
{
    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    if (!envelope)
        return;
    Archive::ReadIterator ri = envelope->getReadIterator();
    const GuildResponseMessage response(ri);

    Object *const object = m_object->getPointer();
    if (!object || object->getNetworkId().getValue() != response.getId())
        return;

    m_guildName = UIUnicode::narrowToWide(response.getName());
    if (m_guildName.empty())                                                                       // compared with the empty wide string
        m_guildName = ExamineText::Ids::unguilded().localize();
    m_guildAbbreviation = UIUnicode::narrowToWide(response.getAbbrev());
    updateDescription();
}

void SwgCuiInventoryInfo::onBadgesResponse(const MessageDispatch::MessageBase &message)
{
    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    if (!envelope)
        return;
    Archive::ReadIterator ri = envelope->getReadIterator();
    const BadgesResponseMessage response(ri);

    Object *const object = m_object->getPointer();
    if (!object || object->getNetworkId().getValue() != response.getPlayerId())
        return;

    m_badges.clear();
    const std::vector<Unicode::String> descriptions = ExamineHost::host().getBadgeDescriptions(response.getBitmasks());
    for (std::vector<Unicode::String>::const_iterator i = descriptions.begin(); i != descriptions.end(); ++i)
    {
        m_badges.append(*i);
        m_badges.push_back(static_cast<Unicode::unicode_char_t>(10));
    }
    if (m_badges.empty())                                                                          // compared with the empty wide string
        m_badges = ExamineText::Ids::noBadges().localize();
    updateDescription();
}
