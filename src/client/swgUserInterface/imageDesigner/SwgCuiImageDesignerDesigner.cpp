// SwgCuiImageDesignerDesigner.cpp -- see SwgCuiImageDesignerDesigner.h.
#include "SwgCuiImageDesignerDesigner.h"

#include "CachedNetworkId.h"
#include "ClientImageDesignerManager.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiColorPicker.h"
#include "CuiManager.h"
#include "CuiMediatorFactory.h"
#include "CuiStringIdsImageDesigner.h"
#include "CuiUtils.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "CustomizationMorphParameter.h"
#include "ImageDesignerCommon.h"
#include "NetworkIdManager.h"
#include "PaletteColorCustomizationVariable.h"
#include "SharedImageDesignerManager.h"
#include "SwgCuiImageDesignerHost.h"
#include "SwgCuiImageDesignerRecipient.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIPage.h"
#include "UISliderbar.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIVolumePage.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

// the out-of-line definitions below name the class through this alias
using Designer = SwgCuiImageDesignerDesigner;

namespace
{
    using Manager = SharedImageDesignerManager;
    using Skills = SharedImageDesignerManager::SkillMods;

    // statics of the translation unit (only ever reset) and (time spent outside the tent, time of the last
    // warning)
    float s_sinceUpdate = 0.0f;
    ImageDesignerCommon::TentTimers s_tent;

    UILowerString const cs_holoEmoteProperty("holoemote");
    UILowerString const cs_onHairProperty("IsOnHair");

    // the check box names, in the order of the constructor's lookups (members +0x164 ..)
    char const *const cs_holoEmoteBoxes[Designer::c_holoEmoteCount] = {
        "holoEmoteBeehive",   "holoEmoteBrainstorm", "holoEmoteImperial",    "holoEmoteRebel",    "holoEmoteBubblehead", "holoEmoteHologlitter",
        "holoEmoteHolonotes", "holoEmoteSparky",     "holoEmoteBullhorns",   "holoEmoteChampagne", "holoEmoteTechnokitty", "holoEmotePhonytail",
        "holoEmoteBlossom",   "holoEmoteButterflies", "holoEmoteHaunted",    "holoEmoteHearts",   "holoEmoteAll",        "holoEmoteNone",
    };
    int const cs_sliderOverlays = 7;
    char const *const cs_sliderOverlayNames[cs_sliderOverlays] = {
        "overlayslider1", "overlayslider2", "overlayslider3", "overlayslider4", "overlayslider5", "overlayslider6", "overlayslider7",
    };

    // the session of the designer (the session is filed under the designer's id)
    bool designerSession(Manager::Session &out)
    {
        Object *const self = SwgCuiImageDesignerHost::get().getPlayer();
        return self != nullptr && Manager::getSession(self->getNetworkId(), out);
    }

    // the designer's skill mods; no player asks for the invalid id
    Skills designerSkills()
    {
        Object *const self = SwgCuiImageDesignerHost::get().getPlayer();
        return ClientImageDesignerManager::getSkillModsForDesigner((self != nullptr) ? self->getNetworkId() : NetworkId::cms_invalid);
    }

    // NetworkIdManager::getObjectById, then asClientObject (vtable +0x44) and asTangibleObject (vtable +0x70)
    ClientObject *clientObjectOf(NetworkId const &id)
    {
        Object *const found = NetworkIdManager::getObjectById(id);
        return (found != nullptr) ? found->asClientObject() : nullptr;
    }

    TangibleObject *tangibleOf(ClientObject *object)
    {
        return (object != nullptr) ? object->asTangibleObject() : nullptr;
    }

    // a counted reference to the object's customization data (the caller releases it)
    CustomizationData *customizationOf(Object &object)
    {
        return TangibleCustomization::fetchCustomizationData(object);
    }

    // the "Overlay" child (vtable +0x4c, cast to UIWidget) that blacks out what the designer may not use
    UIWidget *blackOutOf(UIBaseObject const *holder)
    {
        if (holder == nullptr)
            return nullptr;
        return dynamic_cast<UIWidget *>(holder->GetChild("Overlay"));
    }

    UIString wideOf(char const *text)
    {
        return Unicode::narrowToWide(std::string(text));
    }

    // _itoa(value, buffer, 10)
    UIString wideNumber(int value)
    {
        char digits[256];
        std::snprintf(digits, sizeof(digits), "%d", value);
        return Unicode::narrowToWide(std::string(digits));
    }

    // the change message of a session: populateChangeMessage, origin O_DESIGNER (0), the accepted flag; sent as message type `kind`
    // (0x238 change / 0x239 cancel: appendMessage(type, 0, message, 0x23))
    void sendChange(CreatureObject &designer, Manager::Session const &session, bool accepted, int kind)
    {
        ImageDesignChangeFields fields;
        Manager::populateChangeMessage(session, fields);
        fields.origin = 0;
        fields.accepted = accepted;
        SwgCuiImageDesignerHost::get().sendImageDesignMessage(designer, kind, fields);
    }
}

char const *Designer::getHoloEmoteName(int const index)
{
    if (index < 0 || index >= c_holoEmoteCount)
        return "";
    return cs_holoEmoteBoxes[index];
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

Designer::SwgCuiImageDesignerDesigner(UIPage &windowPage)
    : SwgCuiAvatarCustomizationBase("SwgCuiImageDesignerDesigner", windowPage),
      m_callback(new MessageDispatch::Callback),
      m_timeRemaining(nullptr),
      m_buttonCancel(nullptr),
      m_buttonRevert(nullptr),
      m_buttonCommit(nullptr),
      m_recipientId(),
      m_originalCustomizations(),
      m_forceUpdate(false),
      m_paperDollViewer(nullptr),
      m_paperDoll(nullptr),
      m_costTextBox(nullptr),
      m_checkboxDoStatMigration(nullptr),
      m_offeredMoney(nullptr),
      m_morphPageOverlay(nullptr),
      m_hairPageOverlay(nullptr),
      m_nameText(nullptr),
      m_terminalId(),
      m_currentHoloEmote(),
      m_holoEmoteCheckboxes(),
      m_committed(false),
      m_originalHairId(),
      m_originalHairCustomizations()
{
    std::fill(m_holoEmoteChecks, m_holoEmoteChecks + c_holoEmoteCount, nullptr);
    std::fill(m_sliderPageOverlay, m_sliderPageOverlay + cs_sliderOverlays, nullptr);
    std::fill(m_colorpickerPageOverlay, m_colorpickerPageOverlay + 2, nullptr);

    s_sinceUpdate = 0.0f;
    setState(MS_closeable);

    // the controls, in the original's lookup order
    getCodeDataObject(TUIText, m_timeRemaining, "timeRemaining", false);
    getCodeDataObject(TUIButton, m_buttonCancel, "buttonCancel", false);
    getCodeDataObject(TUIButton, m_buttonRevert, "buttonRevert", false);
    getCodeDataObject(TUIButton, m_buttonCommit, "buttonCommit", false);
    getCodeDataObject(TUITextbox, m_costTextBox, "costTextBox", false);
    getCodeDataObject(TUICheckbox, m_checkboxDoStatMigration, "checkboxDoStatMigration", false);
    getCodeDataObject(TUIText, m_offeredMoney, "offeredMoney", false);
    for (int box = 0; box < c_holoEmoteCount; ++box)
        getCodeDataObject(TUICheckbox, m_holoEmoteChecks[box], cs_holoEmoteBoxes[box], false);
    getCodeDataObject(TUIPage, m_morphPageOverlay, "overlaymorphpage", false);
    for (int slider = 0; slider < cs_sliderOverlays; ++slider)
        getCodeDataObject(TUIPage, m_sliderPageOverlay[slider], cs_sliderOverlayNames[slider], false);
    getCodeDataObject(TUIPage, m_colorpickerPageOverlay[0], "overlaycolorpicker0", false);
    getCodeDataObject(TUIPage, m_colorpickerPageOverlay[1], "overlaycolorpicker1", false);
    getCodeDataObject(TUIPage, m_hairPageOverlay, "overlayhairpage", false);
    getCodeDataObject(TUIText, m_nameText, "nameText", false);

    m_holoEmoteCheckboxes.insert(m_holoEmoteChecks, m_holoEmoteChecks + c_holoEmoteCount);

    s_tent.timeOutsideTent = 0.0f;
    s_tent.lastWarnTime = 0.0f;

    // every holo emote box starts unchecked and is registered; "none" is the checked one
    for (UICheckbox *const box : m_holoEmoteCheckboxes)
    {
        box->SetChecked(false, true);
        registerMediatorObject(*box, true);
    }
    getHoloEmoteNoneCheck()->SetChecked(true, true);

    // choosing a customization does not turn the camera here
    setYawOnCustomizationSelection(false);

    ImageDesignerCommon::clearText(*m_nameText);
    m_costTextBox->SetText(wideOf("0"));
    m_offeredMoney->SetText(wideOf("0"));
    m_checkboxDoStatMigration->SetChecked(false, true);

    // no black outs until setupPage / setGroup decide (vtable +0xb4)
    m_morphPageOverlay->SetVisible(false);
    for (UIPage *const overlay : m_sliderPageOverlay)
        overlay->SetVisible(false);
    for (UIPage *const overlay : m_colorpickerPageOverlay)
        overlay->SetVisible(false);
    m_hairPageOverlay->SetVisible(false);

    SetDisableSubPagesWhenNotSelected(true);
    // updates run while hidden too: the session clock keeps counting
    setIsUpdating(true);
    updateTimeLeft(0);

    // the original registers the three buttons twice
    for (UIBaseObject *const control : { static_cast<UIBaseObject *>(m_buttonCancel), static_cast<UIBaseObject *>(m_buttonRevert),
                                         static_cast<UIBaseObject *>(m_buttonCommit), static_cast<UIBaseObject *>(m_costTextBox),
                                         static_cast<UIBaseObject *>(m_checkboxDoStatMigration), static_cast<UIBaseObject *>(m_buttonCancel),
                                         static_cast<UIBaseObject *>(m_buttonRevert), static_cast<UIBaseObject *>(m_buttonCommit),
                                         static_cast<UIBaseObject *>(m_offeredMoney) })
        registerMediatorObject(*control, true);

    // the two session messages (OwnedTransceivers vtables, in this order)
    m_callback->connect(*this, &Designer::onImageDesignerChangeReceived, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));
    m_callback->connect(*this, &Designer::onImageDesignerCancelReceived, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));
}

Designer::~SwgCuiImageDesignerDesigner()
{
    m_callback->disconnect(*this, &Designer::onImageDesignerCancelReceived, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));
    m_callback->disconnect(*this, &Designer::onImageDesignerChangeReceived, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));
    delete m_callback;
    m_callback = nullptr;

    if (m_paperDoll != nullptr)
    {
        SwgCuiImageDesignerHost::get().destroyDoll(m_paperDoll);
        m_paperDoll = nullptr;
    }
    m_paperDollViewer = nullptr;

    m_buttonCancel = m_buttonRevert = m_buttonCommit = nullptr;
    m_checkboxDoStatMigration = nullptr;
    m_offeredMoney = nullptr;
    std::fill(m_holoEmoteChecks, m_holoEmoteChecks + c_holoEmoteCount, nullptr);
    m_morphPageOverlay = nullptr;
    std::fill(m_sliderPageOverlay, m_sliderPageOverlay + cs_sliderOverlays, nullptr);
    std::fill(m_colorpickerPageOverlay, m_colorpickerPageOverlay + 2, nullptr);
    m_hairPageOverlay = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// the paper doll goes to the base class with the designer's hair skill; the hair group is selected and the current group
// restored so the hair viewers pick up their colours
void Designer::performActivate()
{
    CuiManager::requestPointer(true);
    SwgCuiAvatarCustomizationBase::performActivate();
    Skills const skills = designerSkills();
    setObject(static_cast<Object *>(m_paperDoll), skills.hairSkillMod);

    std::string const shownGroup = getGroup();
    if (CustomizationGroup const *const hair = findHairCustomizationGroup())
    {
        setGroup(Unicode::wideToNarrow(hair->name));   // vtable +0x30
        setGroup(shownGroup);
    }

    setIsUpdating(true);
}

// still updated while hidden (leaving the tent is watched)
void Designer::performDeactivate()
{
    CuiManager::requestPointer(false);
    setObject(nullptr, 0);
    SwgCuiAvatarCustomizationBase::performDeactivate();
    setIsUpdating(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

void Designer::OnButtonPressed(UIWidget *const widget)
{
    SwgCuiAvatarCustomizationBase::OnButtonPressed(widget);
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();

    if (widget == m_buttonRevert)
    {
        // back to the recipient's look; the session stays open but forgets every change
        resetDefaults();
        if (m_paperDoll != nullptr)
        {
            if (CustomizationData *const dollData = customizationOf(*m_paperDoll))
            {
                dollData->loadLocalDataFromString(m_originalCustomizations);
                m_forceUpdate = true;
                dollData->release();
            }

            TangibleObject *const formerHair = tangibleOf(clientObjectOf(m_originalHairId));
            if (formerHair != nullptr)
            {
                if (CustomizationData *const hairData = customizationOf(*formerHair))
                {
                    hairData->loadLocalDataFromString(m_originalHairCustomizations);
                    hairData->release();
                }
            }
            host.replaceHair(*m_paperDoll, formerHair, false);
        }

        m_checkboxDoStatMigration->SetChecked(false, false);
        for (UICheckbox *const box : m_holoEmoteCheckboxes)
            box->SetChecked(false, false);
        getHoloEmoteNoneCheck()->SetChecked(true, false);

        Manager::Session session;
        if (designerSession(session))
        {
            session.designType = SharedImageDesignerManagerSession::DT_COSMETIC;
            session.newHairSet = false;
            session.newHairAsset.clear();
            session.accepted = false;
            session.statMigration = false;
            session.morphChanges.clear();
            session.indexChanges.clear();
            session.holoEmote.clear();
            Manager::updateSession(session);
        }

        updateSelectedHairColorState();   // vtable +0x34: every hair viewer gets the colour again
        m_forceUpdate = true;
        return;
    }

    if (widget == m_buttonCommit)
    {
        // a designer working on himself also accepts in his own recipient window
        Manager::Session session;
        if (designerSession(session) && session.designerId == session.recipientId)
        {
            CuiMediator *const window = CuiMediatorFactory::getInWorkspace("WS_ImageDesignerRecipient", false, false, true);
            if (SwgCuiImageDesignerRecipient *const recipientWindow = dynamic_cast<SwgCuiImageDesignerRecipient *>(window))
            {
                recipientWindow->setAccepted(true);
                recipientWindow->closeThroughWorkspace();
            }
        }
        buildAndSendUpdateToServer(true);
        m_committed = true;
        closeThroughWorkspace();
        return;
    }

    if (widget == m_buttonCancel)
        closeThroughWorkspace();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// the base class has already swapped the hair; the session records the server name of the new hair template (a hair-less doll is "bald")
void Designer::OnVolumePageSelectionChanged(UIWidget *const widget)
{
    SwgCuiAvatarCustomizationBase::OnVolumePageSelectionChanged(widget);
    if (widget != m_hairVolumePage)
        return;

    Object *const hairObject = static_cast<Object *>(getCurrentHair());
    // the original asks for the ClientObject straight away (no tangible test); a template-less object counts as bald
    ClientObject *const hair = (hairObject != nullptr) ? hairObject->asClientObject() : nullptr;
    char const *const templateName = (hair != nullptr) ? hair->getTemplateName() : nullptr;
    std::string const sharedName = (templateName != nullptr) ? std::string(templateName) : std::string();
    std::string const serverName = CustomizationManager::convertSharedHairTemplateNameToServerHairTemplateName(sharedName);

    Manager::Session session;
    if (designerSession(session))
    {
        session.newHairSet = true;
        session.newHairAsset = serverName;
        Manager::updateSession(session);
        m_forceUpdate = true;
    }

    checkColorPalettes();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// a morph slider stores its value (over the parameter's discrete range) in the session and re-derives the design type; the base class
// runs afterwards
void Designer::OnSliderbarChanged(UIWidget *const widget)
{
    if (widget == nullptr || !widget->IsA(TUISliderbar))   // vtable +0
        return;
    UISliderbar &slider = *static_cast<UISliderbar *>(widget);

    bool horizontal = false;
    bool vertical = false;
    CustomizationMorphParameter *morph = nullptr;
    if (findMorphSlider(slider, horizontal, vertical, morph, true) && morph != nullptr)
    {
        float const amount = dataValueToFloat(static_cast<int>(slider.GetValue()), static_cast<float>(morph->discreteRange));
        Manager::Session session;
        if (designerSession(session))
        {
            session.morphChanges[Unicode::wideToNarrow(morph->name)] = amount;
            if (CreatureObject *const recipient = getRecipientCreature())
                Manager::updateDesignType(session, CustomizationManager::getSharedSpeciesGender(*recipient));
            Manager::updateSession(session);
            m_forceUpdate = true;
        }
    }

    SwgCuiAvatarCustomizationBase::OnSliderbarChanged(widget);
}

// the price (never negative) goes into the session
void Designer::OnTextboxChanged(UIWidget *const widget)
{
    if (widget != m_costTextBox)
        return;
    Manager::Session session;
    if (!designerSession(session))
        return;
    int const price = m_costTextBox->GetNumericIntegerValue();
    session.designerRequiredCredits = (price < 0) ? 0 : price;
    Manager::updateSession(session);
    m_forceUpdate = true;
}

void Designer::OnCheckboxSet(UIWidget *const widget)
{
    Manager::Session session;
    if (!designerSession(session))
        return;

    if (widget == m_checkboxDoStatMigration)
    {
        // a recipient with any of the nine attribute wounds (the vector at +0x4b8) can not migrate: the box goes off again with a message
        bool wounded = false;
        if (CreatureObject *const recipient = getRecipientCreature())
        {
            for (int attribute = 0; attribute < 9 && !wounded; ++attribute)
                wounded = recipient->getAttributeWound(attribute) != 0;
        }
        if (wounded)
        {
            m_checkboxDoStatMigration->SetChecked(false, true);
            SwgCuiImageDesignerHost::get().sendSystemMessage(CuiStringIdsImageDesigner::imagedesigner_wounded_can_not_migrate_stats().localize(), false);
        }
        else
        {
            session.statMigration = m_checkboxDoStatMigration->IsChecked();   // box +0x108
            session.designType = SharedImageDesignerManagerSession::DT_STAT_MIGRATION;
            Manager::updateSession(session);
            m_forceUpdate = true;
        }
    }

    // a holo emote box: its "holoemote" property (none means no emote) becomes the session's emote and the only checked box
    for (UICheckbox *const box : m_holoEmoteCheckboxes)
    {
        if (widget != box)
            continue;
        if (!box->GetPropertyNarrow(cs_holoEmoteProperty, session.holoEmote))
            session.holoEmote.clear();
        setSingleHoloEmoteCheckbox(box);
        Manager::updateSession(session);
        m_forceUpdate = true;
    }
}

void Designer::setSingleHoloEmoteCheckbox(UICheckbox *const chosen) const
{
    for (UICheckbox *const box : m_holoEmoteCheckboxes)
        box->SetChecked(false, false);
    chosen->SetChecked(true, false);
}

void Designer::OnCheckboxUnset(UIWidget *const widget)
{
    Manager::Session session;
    if (!designerSession(session))
        return;

    if (widget == m_checkboxDoStatMigration)
    {
        session.statMigration = m_checkboxDoStatMigration->IsChecked();
        if (CreatureObject *const recipient = getRecipientCreature())
            Manager::updateDesignType(session, CustomizationManager::getSharedSpeciesGender(*recipient));
        Manager::updateSession(session);
        m_forceUpdate = true;
    }

    for (UICheckbox *const box : m_holoEmoteCheckboxes)
    {
        if (widget != box)
            continue;
        session.holoEmote.clear();
        Manager::updateSession(session);
        m_forceUpdate = true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// an uncommitted window ends the session and, when the session's designer is the player, tells the server (cancel message 0x239)
bool Designer::close()
{
    if (!m_committed)
    {
        CreatureObject *const designer = SwgCuiImageDesignerHost::get().getPlayerCreature();
        Manager::Session session;
        if (designer != nullptr && Manager::getSession(designer->getNetworkId(), session))
        {
            Manager::endSession(session.designerId);
            Object *const sessionDesigner = NetworkIdManager::getObjectById(session.designerId);
            if (sessionDesigner != nullptr && sessionDesigner == designer)
                sendChange(*designer, session, false, 0x239);
        }
    }
    return CuiMediator::close();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

void Designer::update(float const elapsed)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const self = host.getPlayerCreature();
    if (self == nullptr)
        return;
    CreatureObject *const recipient = getRecipientCreature();
    if (recipient == nullptr)
        return;

    // combat on either side ends the session (the recipient is only asked when the designer is not fighting)
    if (host.isInCombat(*self) || host.isInCombat(*recipient))
    {
        host.sendSystemMessage(CuiStringIdsImageDesigner::canceled_session_by_entering_combat().localize());
        closeThroughWorkspace();
        return;
    }

    int const remaining = Manager::getTimeRemaining(self->getNetworkId());
    updateTimeLeft((remaining < 0) ? 0 : remaining);

    Manager::Session session;
    if (Manager::getSession(self->getNetworkId(), session))
    {
        // the colour pickers are shared between the groups, so a user change is looked for every frame and filed under the customization it edits
        for (CuiColorPicker *const picker : m_colorPicker)
        {
            if (picker == nullptr || !picker->isActive() || !picker->checkAndResetUserChanged())
                continue;

            bool onHair = false;
            picker->getPage().GetPropertyBoolean(cs_onHairProperty, onHair);
            std::string const &variables = picker->getVariableName();
            std::string const speciesGender = CustomizationManager::getSharedSpeciesGender(*recipient);
            std::string const customizationName = CustomizationManager::getCustomizationNameForVariables(speciesGender, variables, onHair);
            if (customizationName.empty())
                continue;
            CustomizationManager::Customization customization;
            if (!CustomizationManager::getCustomization(speciesGender, customizationName, customization))
                continue;

            // records the picker's index as a change of that customization
            auto recordPick = [&]()
            {
                session.indexChanges[customizationName] = picker->getCurrentIndex();
                Manager::updateDesignType(session, speciesGender);
                Manager::updateSession(session);
                m_forceUpdate = true;
            };

            // a hair colour is read from the worn hair (slot "hair"); without hair the pick is stored for the new hair
            TangibleObject *holder = recipient;
            if (customization.isVarHairColor)
            {
                TangibleObject *const wornHair = tangibleOf(recipient->getObjectInSlot("hair"));
                if (wornHair == nullptr)
                {
                    recordPick();
                    continue;
                }
                holder = wornHair;
            }

            CustomizationData *const data = customizationOf(*holder);
            if (data == nullptr)
                continue;
            CustomizationVariable *const variable = CustomizationManager::findVariable(*data, customization.variables);
            if (PaletteColorCustomizationVariable *const palette = dynamic_cast<PaletteColorCustomizationVariable *>(variable))
            {
                // the original's own value is no change at all (erases it)
                int const worn = palette->getValue();
                int const picked = picker->getCurrentIndex();
                m_forceUpdate = true;
                if (picked == worn)
                {
                    session.indexChanges.erase(customizationName);
                    Manager::updateSession(session);
                }
                else
                {
                    session.indexChanges[customizationName] = picked;
                    Manager::updateDesignType(session, speciesGender);
                    Manager::updateSession(session);
                }
            }
            else
            {
                // the worn hair lacks the variable, the new hair will have it
                recordPick();
            }
            data->release();
        }

        // a session bound to a terminal ends after a grace period outside the tent
        if (session.terminalId != NetworkId::cms_invalid && ImageDesignerCommon::watchTent(s_tent, elapsed, *self, m_terminalId))
            closeThroughWorkspace();
    }

    if (m_forceUpdate)
    {
        buildAndSendUpdateToServer(false);
        m_forceUpdate = false;
    }

    SwgCuiAvatarCustomizationBase::update(elapsed);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// starts the session, builds the paper doll of the recipient and remembers its looks, then blacks out what the designer
// can not do
void Designer::setupPage()
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const self = host.getPlayerCreature();
    if (self == nullptr)
        return;

    Manager::Session fresh;
    fresh.designerId = self->getNetworkId();
    fresh.recipientId = m_recipientId;
    fresh.terminalId = m_terminalId;
    fresh.startingTime = host.getRealSystemTime();
    Skills const skills = ClientImageDesignerManager::getSkillModsForDesigner(self->getNetworkId());
    fresh.faceSkillMod = skills.faceSkillMod;
    fresh.bodySkillMod = skills.bodySkillMod;
    fresh.markingsSkillMod = skills.markingsSkillMod;
    fresh.hairSkillMod = skills.hairSkillMod;
    Manager::startSession(fresh);

    if (CreatureObject *const recipient = getRecipientCreature())
    {
        m_paperDoll = host.duplicateCreatureWithClothesAndCustomization(*recipient);
        if (m_paperDoll == nullptr)
            return;

        m_nameText->SetText(recipient->getLocalizedName());
        if (CustomizationData *const looks = customizationOf(*recipient))
        {
            m_originalCustomizations = looks->writeLocalDataToString();
            looks->release();
        }

        ClientObject *const hair = m_paperDoll->getObjectInSlot("hair");
        m_originalHairId = (hair != nullptr) ? hair->getNetworkId() : NetworkId::cms_invalid;
        if (m_originalHairId != NetworkId::cms_invalid)
        {
            TangibleObject *const tangibleHair = tangibleOf(hair);
            CustomizationData *const hairLooks = (tangibleHair != nullptr) ? customizationOf(*tangibleHair) : nullptr;
            if (hairLooks != nullptr)
            {
                m_originalHairCustomizations = hairLooks->writeLocalDataToString();
                hairLooks->release();
            }
        }
    }

    // holo emotes beyond the designer's hair skill are blacked out
    for (UICheckbox *const box : m_holoEmoteCheckboxes)
    {
        Unicode::String emote;
        box->GetProperty(cs_holoEmoteProperty, emote);   // vtable +0x34
        if (CustomizationManager::getRequiredHairSkillForHoloemote(Unicode::wideToNarrow(emote)) <= skills.hairSkillMod)
            continue;
        if (UIWidget *const blackOut = blackOutOf(box->GetParent()))
            blackOut->SetVisible(true);
    }

    // stat migration needs the novice image designer skill (SkillManager, CreatureObject::hasSkill), someone else as the
    // recipient, and a terminal
    bool migrationAllowed = host.hasNoviceImageDesignerSkill(*self);
    Object *const player = host.getPlayer();
    if (player != nullptr && player->getNetworkId() == m_recipientId)
        migrationAllowed = false;
    if (m_terminalId == NetworkId::cms_invalid || !migrationAllowed)
    {
        if (UIWidget *const blackOut = blackOutOf(m_checkboxDoStatMigration->GetParent()))
            blackOut->SetVisible(true);
    }

    if (host.getSinglePlayer())
    {
        // offline the designer works on himself
        setRecipient(self->getNetworkId());
    }
    else
    {
        bool const anySkill = skills.bodySkillMod != 0 || skills.faceSkillMod != 0 || skills.markingsSkillMod != 0 || skills.hairSkillMod != 0;
        if (!anySkill)
        {
            host.showInfoBox(CuiStringIdsImageDesigner::noSkill().localize());
            closeThroughWorkspace();
            return;
        }
        if (getRecipientCreature() == nullptr)
        {
            host.showInfoBox(CuiStringIdsImageDesigner::noTarget().localize());
            closeThroughWorkspace();
            return;
        }
    }

    setAssociatedObjectId(getRecipientId());
    setMaxRangeFromObject(16.0f);
    buildAndSendUpdateToServer(false);
}

void Designer::setRecipient(NetworkId const &recipientId)
{
    m_recipientId = recipientId;
    setupPage();
}

void Designer::setTerminal(NetworkId const &terminalId) { m_terminalId = terminalId; }
void Designer::setCurrentHoloemote(std::string const &holoEmote) { m_currentHoloEmote = holoEmote; }
NetworkId const &Designer::getRecipientId() const { return m_recipientId; }

// NetworkIdManager::getObjectById, vtable +0x44 (asClientObject), +0x60 (asCreatureObject)
CreatureObject *Designer::getRecipientCreature() const
{
    ClientObject *const recipient = clientObjectOf(m_recipientId);
    return (recipient != nullptr) ? recipient->asCreatureObject() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

// "ready" or the remaining time; commit needs no time left and enough money offered
void Designer::updateTimeLeft(int const seconds)
{
    if (seconds > 0)
    {
        Unicode::String shown;
        CuiUtils::FormatTimeDuration(shown, static_cast<time_t>(seconds), false, false, true, true, true);
        m_timeRemaining->SetText(shown);
    }
    else
    {
        m_timeRemaining->SetText(CuiStringIdsImageDesigner::ready().localize());
    }
    m_buttonCommit->SetEnabled(seconds <= 0 && isEnoughMoneyOffered());
}

// the session as a change message (0x238)
void Designer::buildAndSendUpdateToServer(bool const accepted) const
{
    CreatureObject *const self = SwgCuiImageDesignerHost::get().getPlayerCreature();
    if (self == nullptr)
        return;
    Manager::Session session;
    if (Manager::getSession(self->getNetworkId(), session))
        sendChange(*self, session, accepted, 0x238);
}

// the recipient's payment of the player's session is shown
void Designer::onImageDesignerChangeReceived(Session const &payload)
{
    Object *const self = SwgCuiImageDesignerHost::get().getPlayer();
    if (self == nullptr || self->getNetworkId() != payload.designerId)
        return;
    m_offeredMoney->SetText(wideNumber(payload.recipientPaidCredits));
}

// the other side ended the player's session: it is ended here too, without telling the server again
void Designer::onImageDesignerCancelReceived(Session const &payload)
{
    Object *const self = SwgCuiImageDesignerHost::get().getPlayer();
    if (self == nullptr || self->getNetworkId() != payload.designerId)
        return;
    Manager::endSession(payload.designerId);
    m_committed = true;
    closeThroughWorkspace();
}

// atoi of the offered text against the price
bool Designer::isEnoughMoneyOffered() const
{
    std::string const offered = Unicode::wideToNarrow(m_offeredMoney->GetLocalText());
    return std::atoi(offered.c_str()) >= m_costTextBox->GetNumericIntegerValue();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------

void Designer::updateSelectedHairColorState()
{
    SwgCuiAvatarCustomizationBase::updateSelectedHairColorState();
    setColorPickerColumnAndMaxIndexes();
}

// the hair page is blacked out outside the hair group; every horizontal morph slider is blacked out unless the designer's skills make
// its morph valid for the recipient; then the colour pickers
void Designer::setGroup(std::string const &groupName)
{
    SwgCuiAvatarCustomizationBase::setGroup(groupName);
    setColorPickerColumnAndMaxIndexes();

    bool const hairGroup = CustomizationManager::getCustomizationGroupSharedData(groupName).isHair;
    m_hairPageOverlay->SetVisible(!hairGroup);

    Skills const skills = designerSkills();
    CreatureObject *const recipient = getRecipientCreature();
    if (recipient == nullptr)
        return;
    std::string const speciesGender = CustomizationManager::getSharedSpeciesGender(*recipient);

    for (UISliderbar *const slider : m_morphSlidersH)
    {
        if (slider == nullptr)
            continue;
        UIWidget *const blackOut = blackOutOf(slider->GetParent());
        if (blackOut == nullptr)
            continue;
        blackOut->SetVisible(true);

        bool horizontal = false;
        bool vertical = false;
        CustomizationMorphParameter *morph = nullptr;
        if (!findMorphSlider(*slider, horizontal, vertical, morph, false) || morph == nullptr)
            continue;
        if (Manager::isMorphChangeValid(Unicode::wideToNarrow(morph->name), 0.0f, skills, speciesGender))
            blackOut->SetVisible(false);
    }

    checkColorPalettes();
}

// the columns and the highest index of each picker's palette follow the designer's skill mods (getPaletteValuesForPaletteAndLevel
// of getAvailablePaletteLevels; this code keys the palette by its name, CuiColorPicker::getPalette)
void Designer::setColorPickerColumnAndMaxIndexes() const
{
    Skills const skills = designerSkills();
    for (CuiColorPicker *const picker : m_colorPicker)
    {
        if (picker == nullptr || !picker->hasPalette())
            continue;
        Manager::PaletteValues const limits =
            Manager::getPaletteValuesForPaletteNameAndLevel(picker->getPaletteName(), Manager::getAvailablePaletteLevels(skills));
        picker->setColumns(limits.columns);
        picker->setMaximumPaletteIndex(limits.maxIndex);
        picker->layoutSwatches();
    }
}

// each picker's black out stays up unless the designer has the skill for the customization it edits
void Designer::checkColorPalettes() const
{
    CreatureObject *const recipient = getRecipientCreature();
    if (recipient == nullptr)
        return;
    std::string const speciesGender = CustomizationManager::getSharedSpeciesGender(*recipient);
    Skills const skills = designerSkills();

    for (CuiColorPicker *const picker : m_colorPicker)
    {
        if (picker == nullptr)
            continue;
        UIPage const &pickerPage = picker->getPage();
        UIWidget *const blackOut = blackOutOf(&pickerPage);
        if (blackOut == nullptr)
            continue;
        blackOut->SetVisible(true);

        bool onHair = false;
        pickerPage.GetPropertyBoolean(cs_onHairProperty, onHair);
        std::string const customizationName = CustomizationManager::getCustomizationNameForVariables(speciesGender, picker->getVariableName(), onHair);
        if (Manager::hasSkillForCustomization(customizationName, speciesGender, skills))
            blackOut->SetVisible(false);
    }
}
