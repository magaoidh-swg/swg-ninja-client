// SwgCuiImageDesignerRecipient.cpp -- see SwgCuiImageDesignerRecipient.h.
#include "SwgCuiImageDesignerRecipient.h"

#include "CachedNetworkId.h"
#include "ClientImageDesignerManager.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "CuiManager.h"
#include "CuiStringIdsImageDesigner.h"
#include "CuiUtils.h"
#include "CustomizationData.h"
#include "CustomizationManager.h"
#include "Fatal.h"
#include "ImageDesignerCommon.h"
#include "NetworkIdManager.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "SharedImageDesignerManager.h"
#include "SwgCuiImageDesignerHost.h"
#include "SwgCuiImageDesignerViewer.h"
#include "TangibleCustomization.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UIButton.h"
#include "UICheckbox.h"
#include "UIComposite.h"
#include "UIPage.h"
#include "UIText.h"
#include "UITextbox.h"
#include "UIWidget.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <cstdlib>
#include <map>

namespace
{
    // the statics of the TU: the time outside the tent and the time of the last warning.  The recipient constructor does not reset them.
    ImageDesignerCommon::TentTimers s_tentTimers;

    const UILowerString c_defaultViewerPitch("DefaultViewerPitch");
    const UILowerString c_defaultViewerYaw("DefaultViewerYaw");

    const char *const c_rootBone = "root";
    const char *const c_headBone = "head";

    UIString narrowText(const char *s) { return Unicode::narrowToWide(std::string(s)); }

    UIString intText(int value)
    {
        char buffer[256];
        std::snprintf(buffer, sizeof(buffer), "%d", value);              // _itoa(value, buffer, 10)
        return Unicode::narrowToWide(std::string(buffer));
    }

    // dynamic_cast<TangibleObject *> of a ClientObject (vtable +0x70)
    TangibleObject *asTangible(ClientObject *object) { return object ? object->asTangibleObject() : nullptr; }

    // ClientObject * of NetworkIdManager::getObjectById
    ClientObject *clientObjectById(const NetworkId &id)
    {
        Object *const o = NetworkIdManager::getObjectById(id);
        return o ? o->asClientObject() : nullptr;
    }

    // the viewer set up of both dolls after addObject: look at the whole body, zoom to fit
    void frameDoll(SwgCuiImageDesignerViewer &viewer)
    {
        viewer.setCameraLookAtBone(c_rootBone);
        viewer.setCameraCompensateScale(true);
        viewer.setViewDirty(true);
        viewer.setCameraLookAtBoneDirty(true);
        viewer.setAutoZoomOutOnly(false);
        viewer.setCameraForceTarget(true);
        viewer.setCameraZoomInWhileTurn(true);
        viewer.recomputeZoom();
        viewer.setCameraForceTarget(false);
        viewer.setAutoZoomOutOnly(true);
    }

    // the first part of the constructor for one viewer: find it, tooltip, remember the default camera, zoom flags
    SwgCuiImageDesignerViewer *prepareViewer(UIWidget *widget)
    {
        SwgCuiImageDesignerViewer *const viewer = dynamic_cast<SwgCuiImageDesignerViewer *>(widget);
        if (!viewer)
        {
            Fatal("SwgCuiImageDesignerRecipient: the viewer widget is not a CuiWidget3dObjectListViewer");
            return nullptr;
        }
        viewer->widget().SetLocalTooltip(CuiStringIdsImageDesigner::tooltip_viewer_3d_controls().localize());
        viewer->widget().SetPropertyFloat(c_defaultViewerPitch, viewer->getCameraPitch());
        viewer->widget().SetPropertyFloat(c_defaultViewerYaw, viewer->getCameraYaw());
        viewer->setCameraZoomInWhileTurn(true);
        viewer->setAutoZoomOutOnly(true);
        return viewer;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiImageDesignerRecipient::SwgCuiImageDesignerRecipient(UIPage &page)
: CuiMediator("SwgCuiImageDesignerRecipient", page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),
  m_designerId(),
  m_viewerBefore(nullptr),
  m_viewerAfter(nullptr),
  m_beforeDoll(nullptr),
  m_afterDoll(nullptr),
  m_rejectButton(nullptr),
  m_acceptButton(nullptr),
  m_originalCustomizations(),
  m_timeLeft(nullptr),
  m_acceptedByDesigner(nullptr),
  m_cost(nullptr),
  m_labelDoingStatMigration(nullptr),
  m_purchasedHoloEmote(nullptr),
  m_offeredMoneyTextBox(nullptr),
  m_bodyCheckBox(nullptr),
  m_faceCheckBox(nullptr),
  m_dataComposite(nullptr),
  m_terminalId(),
  m_currentHoloEmote(),
  m_acceptedByDesignerBool(false),
  m_committed(false),
  m_afterDollOriginalHairId(),
  m_originalHairCustomizations(),
  m_caption(nullptr)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();

    setState(MS_closeable);

    //get the before viewer
    UIWidget *viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewerBefore", false);
    m_viewerBefore = prepareViewer(viewerWidget);

    //get the after viewer
    viewerWidget = nullptr;
    getCodeDataObject(TUIWidget, viewerWidget, "viewerAfter", false);
    m_viewerAfter = prepareViewer(viewerWidget);

    getCodeDataObject(TUIButton, m_rejectButton, "buttonReject", false);
    getCodeDataObject(TUIButton, m_acceptButton, "buttonAccept", false);
    getCodeDataObject(TUIText, m_timeLeft, "labelTimeLeft", false);
    getCodeDataObject(TUIText, m_acceptedByDesigner, "labelAcceptedByDesigner", false);
    getCodeDataObject(TUIText, m_cost, "labelCost", false);
    getCodeDataObject(TUIText, m_labelDoingStatMigration, "labelDoingStatMigration", false);
    getCodeDataObject(TUIText, m_purchasedHoloEmote, "labelPurchasedHoloEmotes", false);
    getCodeDataObject(TUITextbox, m_offeredMoneyTextBox, "paymentTextBox", false);
    getCodeDataObject(TUICheckbox, m_bodyCheckBox, "bodyCheckBox", false);
    getCodeDataObject(TUICheckbox, m_faceCheckBox, "faceCheckBox", false);
    getCodeDataObject(TUIComposite, m_dataComposite, "dataComposite", false);
    getCodeDataObject(TUIText, m_caption, "caption", false);

    //clear out the UI elements
    m_timeLeft->SetText(narrowText("0"));
    m_acceptedByDesigner->SetText(CuiStringIdsImageDesigner::no().localize());
    m_cost->SetText(narrowText("0"));
    m_labelDoingStatMigration->SetText(CuiStringIdsImageDesigner::no().localize());
    ImageDesignerCommon::clearText(*m_purchasedHoloEmote);
    m_offeredMoneyTextBox->SetText(narrowText("0"));

    //create a "before" copy of the avatar
    CreatureObject *const player = host.getPlayerCreature();
    m_beforeDoll = player ? host.duplicateCreatureWithClothesAndCustomization(*player) : nullptr;
    if (m_beforeDoll && m_viewerBefore)
    {
        host.setDollMaximumDetail(*m_beforeDoll);                                         // SkeletalAppearance2::setDetailLevel(0)
        m_viewerBefore->addObject(*m_beforeDoll);
        frameDoll(*m_viewerBefore);
    }

    //create an "after" copy of the avatar
    m_afterDoll = player ? host.duplicateCreatureWithClothesAndCustomization(*player) : nullptr;
    if (m_afterDoll && m_viewerAfter)
    {
        host.setDollMaximumDetail(*m_afterDoll);
        m_viewerAfter->addObject(*m_afterDoll);
        frameDoll(*m_viewerAfter);

        ClientObject *const hair = m_afterDoll->getObjectInSlot("hair");
        m_afterDollOriginalHairId = hair ? hair->getNetworkId() : NetworkId::cms_invalid;
        if (m_afterDollOriginalHairId != NetworkId::cms_invalid)
        {
            TangibleObject *const tangibleHair = asTangible(hair);
            CustomizationData *const hairCustomizationData = tangibleHair ? TangibleCustomization::fetchCustomizationData(*tangibleHair) : nullptr;
            if (hairCustomizationData)
            {
                m_originalHairCustomizations = hairCustomizationData->writeLocalDataToString();
                hairCustomizationData->release();
            }
        }
    }

    //update even when not visible to count down timer
    setIsUpdating(true);
    updateTimeLeft(0);

    setViewersView(c_rootBone, 1.0f);

    // OwnedTransceivers vtable, constructed in this order
    m_callback->connect(*this, &SwgCuiImageDesignerRecipient::onImageDesignerChangeReceived, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));
    m_callback->connect(*this, &SwgCuiImageDesignerRecipient::onImageDesignerCancelReceived, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));

    registerMediatorObject(*m_rejectButton, true);
    registerMediatorObject(*m_acceptButton, true);
    registerMediatorObject(*m_offeredMoneyTextBox, true);
    registerMediatorObject(*m_bodyCheckBox, true);
    registerMediatorObject(*m_faceCheckBox, true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiImageDesignerRecipient::~SwgCuiImageDesignerRecipient()
{
    m_callback->disconnect(*this, &SwgCuiImageDesignerRecipient::onImageDesignerCancelReceived, static_cast<ImageDesignerMessages::ImageDesignerCancelReceived *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiImageDesignerRecipient::onImageDesignerChangeReceived, static_cast<ImageDesignerMessages::ImageDesignerChangeReceived *>(nullptr));

    delete m_callback;
    m_callback = nullptr;

    m_viewerBefore = nullptr;
    m_viewerAfter = nullptr;

    //delete the before doll and all of its items
    if (m_beforeDoll)
    {
        SwgCuiImageDesignerHost::get().destroyDoll(m_beforeDoll);
        m_beforeDoll = nullptr;
    }
    //delete the after doll and all of its items
    if (m_afterDoll)
    {
        SwgCuiImageDesignerHost::get().destroyDoll(m_afterDoll);
        m_afterDoll = nullptr;
    }

    m_rejectButton = nullptr;
    m_acceptButton = nullptr;
    m_offeredMoneyTextBox = nullptr;
    m_bodyCheckBox = nullptr;
    m_faceCheckBox = nullptr;
    m_dataComposite = nullptr;
    m_caption = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiImageDesignerRecipient::performActivate()
{
    CuiManager::requestPointer(true);
    SwgCuiImageDesignerViewer *const viewers[2] = {m_viewerBefore, m_viewerAfter};
    for (int i = 0; i < 2; ++i)
    {
        SwgCuiImageDesignerViewer *const viewer = viewers[i];
        float f = 0.0f;
        if (viewer->widget().GetPropertyFloat(c_defaultViewerPitch, f))
            viewer->setCameraPitch(f);
        f = 0.0f;
        if (viewer->widget().GetPropertyFloat(c_defaultViewerYaw, f))
            viewer->setCameraYaw(f, true);
        viewer->setPaused(false);
    }
}

void SwgCuiImageDesignerRecipient::performDeactivate()
{
    CuiManager::requestPointer(false);
    m_viewerBefore->setPaused(true);
    m_viewerAfter->setPaused(true);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiImageDesignerRecipient::OnButtonPressed(UIWidget *const context)
{
    //tell the server to cancel the session if necessary
    if (context == m_rejectButton)
    {
        closeThroughWorkspace();
    }
    //send the update packet
    else if (context == m_acceptButton)
    {
        buildAndSendUpdateToServer(true);
        m_committed = true;
        closeThroughWorkspace();
    }
}

void SwgCuiImageDesignerRecipient::OnTextboxChanged(UIWidget *const context)
{
    //update the offered money, send server update if necessary
    if (context == m_offeredMoneyTextBox)
    {
        SharedImageDesignerManager::Session session;
        bool const result = SharedImageDesignerManager::getSession(getDesignerId(), session);
        if (result)
        {
            int const value = m_offeredMoneyTextBox->GetNumericIntegerValue();
            int const finalValue = checkMoney();
            if (value != finalValue)
                m_offeredMoneyTextBox->SetLocalText(intText(finalValue));
            session.recipientPaidCredits = value;
            SharedImageDesignerManager::updateSession(session);
            buildAndSendUpdateToServer(false);
        }
    }
}

void SwgCuiImageDesignerRecipient::OnCheckboxSet(UIWidget *const context)
{
    if (context == m_bodyCheckBox)
        setViewersView(c_rootBone, 1.0f);
    else if (context == m_faceCheckBox)
        setViewersView(c_headBone, 1.1f);                                                 // 0x3f8ccccd
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool SwgCuiImageDesignerRecipient::close()
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const player = host.getPlayerCreature();

    //cancel the session if it's not committed
    if (!m_committed && player)
    {
        SharedImageDesignerManager::Session session;
        bool const result = SharedImageDesignerManager::getSession(getDesignerId(), session);
        if (result)
        {
            SharedImageDesignerManager::endSession(session.designerId);
            Object *const recipientObj = NetworkIdManager::getObjectById(session.recipientId);
            if (recipientObj && recipientObj == player)
            {
                ImageDesignChangeFields message;
                SharedImageDesignerManager::populateChangeMessage(session, message);
                message.origin = 1;                                                       // O_RECIPIENT
                message.accepted = false;
                host.sendImageDesignMessage(*recipientObj, 0x239, message);               // appendMessage(CM_imageDesignerCancel, 0, msg, 0x23)
            }
        }
    }

    return CuiMediator::close();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiImageDesignerRecipient::update(float const deltaTimeSecs)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const player = host.getPlayerCreature();
    if (!player)
        return;

    CreatureObject *const designerObj = getDesignerCreature();
    if (!designerObj)
        return;

    if (host.isInCombat(*player) || host.isInCombat(*designerObj))                        // twice (the second only when the first is false)
    {
        host.sendSystemMessage(CuiStringIdsImageDesigner::canceled_session_by_entering_combat().localize());
        closeThroughWorkspace();
        return;
    }

    int timeLeft = SharedImageDesignerManager::getTimeRemaining(designerObj->getNetworkId());
    //update the time left UI
    if (timeLeft < 0)
        timeLeft = 0;
    updateTimeLeft(timeLeft);

    SharedImageDesignerManager::Session session;
    bool const result = SharedImageDesignerManager::getSession(designerObj->getNetworkId(), session);
    if (result)
    {
        //if they're supposed to be in a building, but they aren't, cancel the session after a grace period
        if (session.terminalId != NetworkId::cms_invalid)
        {
            if (ImageDesignerCommon::watchTent(s_tentTimers, deltaTimeSecs, *player, m_terminalId))
                closeThroughWorkspace();
        }
    }

    CuiMediator::update(deltaTimeSecs);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// both viewers look at `rootBone`, fit with `zoomFactor`; the scale is compensated for the whole body view only
void SwgCuiImageDesignerRecipient::setViewersView(const std::string &rootBone, float const zoomFactor)
{
    SwgCuiImageDesignerViewer *const viewers[2] = {m_viewerBefore, m_viewerAfter};
    for (int i = 0; i < 2; ++i)
    {
        SwgCuiImageDesignerViewer *const viewer = viewers[i];
        viewer->setCameraLookAtBone(rootBone);
        viewer->setFitDistanceFactor(zoomFactor);
        viewer->setCameraCompensateScale(rootBone == c_rootBone);
        viewer->setAutoZoomOutOnly(false);
        viewer->recomputeZoom();
        viewer->setAutoZoomOutOnly(true);
    }
}

void SwgCuiImageDesignerRecipient::setDesigner(const NetworkId &designerId)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const player = host.getPlayerCreature();
    if (!player)
        return;

    m_designerId = designerId;

    //add the designer's name to the window caption
    CreatureObject *const designer = getDesignerCreature();
    if (designer)
    {
        Unicode::String newCaption = CuiStringIdsImageDesigner::recipient_caption().localize();
        newCaption += designer->getLocalizedName();
        m_caption->SetPreLocalized(true);
        m_caption->SetLocalText(newCaption);
    }

    //start a session.  This data will get overridden by designer-sent data once they start making changes
    SharedImageDesignerManager::Session newSession;
    newSession.designerId = getDesignerId();
    newSession.recipientId = player->getNetworkId();
    newSession.terminalId = m_terminalId;
    newSession.startingTime = host.getRealSystemTime();
    SharedImageDesignerManager::startSession(newSession);

    CustomizationData *const customizationData = TangibleCustomization::fetchCustomizationData(*player);
    if (customizationData)
    {
        m_originalCustomizations = customizationData->writeLocalDataToString();
        customizationData->release();
    }

    setAssociatedObjectId(designerId);
    setMaxRangeFromObject(16.0f);
}

void SwgCuiImageDesignerRecipient::setTerminal(const NetworkId &terminalId)
{
    m_terminalId = terminalId;
}

void SwgCuiImageDesignerRecipient::setCurrentHoloemote(const std::string &currentHoloEmote)
{
    m_currentHoloEmote = currentHoloEmote;
}

const NetworkId &SwgCuiImageDesignerRecipient::getDesignerId() const
{
    return m_designerId;
}

// NetworkIdManager::getObjectById, vtable +0x44 (asClientObject), +0x60 (asCreatureObject)
CreatureObject *SwgCuiImageDesignerRecipient::getDesignerCreature() const
{
    ClientObject *const co = clientObjectById(getDesignerId());
    return co ? co->asCreatureObject() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
// the transceiver callback of ImageDesignerChangeReceived
void SwgCuiImageDesignerRecipient::onImageDesignerChangeReceived(Session const &payload)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const player = host.getPlayerCreature();
    if (!player)
        return;

    if (player->getNetworkId() != payload.recipientId)
        return;

    if (!m_afterDoll)
        return;

    //override the given recipientPaidCredits with our value (since it's the correct one)
    int value = m_offeredMoneyTextBox->GetNumericIntegerValue();
    if (value < 0)
        value = 0;
    SharedImageDesignerManager::Session session = payload;
    session.recipientPaidCredits = value;

    //get our current session, to ensure that we don't use the server-sent starting time
    SharedImageDesignerManager::Session clientSession;
    bool const result = SharedImageDesignerManager::getSession(session.designerId, clientSession);
    if (result)
        session.startingTime = clientSession.startingTime;

    SharedImageDesignerManager::updateSession(session);

    CustomizationData *const customizationData = TangibleCustomization::fetchCustomizationData(*m_afterDoll);
    if (customizationData)
    {
        customizationData->loadLocalDataFromString(m_originalCustomizations);
        customizationData->release();
        ClientObject *const clientHair = clientObjectById(m_afterDollOriginalHairId);
        TangibleObject *const tangibleHair = asTangible(clientHair);
        if (tangibleHair)
        {
            CustomizationData *const hairCustomizationData = TangibleCustomization::fetchCustomizationData(*tangibleHair);
            if (hairCustomizationData)
            {
                hairCustomizationData->loadLocalDataFromString(m_originalHairCustomizations);
                hairCustomizationData->release();
            }
            host.replaceHair(*m_afterDoll, tangibleHair, m_afterDoll->getObjectInSlot("hair") != tangibleHair);
        }
        else
            host.replaceHair(*m_afterDoll, nullptr, true);
    }

    if (session.designerId == getDesignerId() && session.recipientId == player->getNetworkId())
    {
        for (std::map<std::string, float>::const_iterator k = session.morphChanges.begin(); k != session.morphChanges.end(); ++k)
            ClientImageDesignerManager::setMorphCustomization(*m_afterDoll, k->first, k->second);

        for (std::map<std::string, int>::const_iterator l = session.indexChanges.begin(); l != session.indexChanges.end(); ++l)
            ClientImageDesignerManager::setIndexCustomization(*m_afterDoll, l->first, l->second);
    }

    if (session.newHairSet)
    {
        ClientObject *const currentHair = m_afterDoll->getObjectInSlot("hair");
        TangibleObject *const tangibleOriginalHair = asTangible(clientObjectById(m_afterDollOriginalHairId));
        std::string const sharedHairTemplateName = CustomizationManager::convertServerHairTemplateNameToSharedHairTemplateName(session.newHairAsset);
        ObjectTemplate const *const newHairOt = ObjectTemplateList::fetch(sharedHairTemplateName);
        if (newHairOt)
        {
            TangibleObject *const newHair = dynamic_cast<TangibleObject *>(newHairOt->createObject());   // vtable +0x18
            newHairOt->releaseReference();                                                // vtable +0x8
            if (newHair)
            {
                newHair->setNetworkId(ClientImageDesignerManager::getNextClientNetworkId());
                if (tangibleOriginalHair)
                {
                    CustomizationData *const sourceData = TangibleCustomization::fetchCustomizationData(*tangibleOriginalHair);
                    if (sourceData)
                    {
                        newHair->setAppearanceData(sourceData->writeLocalDataToString());
                        sourceData->release();
                    }
                }
                newHair->endBaselines();                                                  // vtable +0x7c
                host.replaceHair(*m_afterDoll, newHair, currentHair != tangibleOriginalHair);
            }
        }
        else
            host.replaceHair(*m_afterDoll, nullptr, currentHair != tangibleOriginalHair);
    }

    if (session.accepted)
    {
        m_acceptedByDesigner->SetText(CuiStringIdsImageDesigner::yes().localize());
        m_acceptedByDesignerBool = true;
    }
    else
    {
        m_acceptedByDesigner->SetText(CuiStringIdsImageDesigner::no().localize());
        m_acceptedByDesignerBool = false;
    }

    int const creditsRequiredByDesigner = session.designerRequiredCredits;
    m_cost->SetText(intText(creditsRequiredByDesigner));

    if (session.statMigration)
        m_labelDoingStatMigration->SetText(CuiStringIdsImageDesigner::yes().localize());
    else
        m_labelDoingStatMigration->SetText(CuiStringIdsImageDesigner::no().localize());

    ImageDesignerCommon::clearText(*m_purchasedHoloEmote);
    if (!session.holoEmote.empty())
    {
        StringId const s("ui_imagedesigner", session.holoEmote);
        UIString const &oldString = m_purchasedHoloEmote->GetText();
        UIString newString = oldString;
        if (!newString.empty())
            newString.push_back('\n');
        newString += s.localize();
        m_purchasedHoloEmote->SetText(newString);
    }
    m_dataComposite->Pack();                                                              // vtable +0xec
}

void SwgCuiImageDesignerRecipient::onImageDesignerCancelReceived(Session const &payload)
{
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    CreatureObject *const player = host.getPlayerCreature();
    if (!player)
        return;

    if (player->getNetworkId() != payload.recipientId)
        return;

    SharedImageDesignerManager::endSession(payload.designerId);
    //no need to tell server
    m_committed = true;
    host.sendSystemMessage(CuiStringIdsImageDesigner::designer_cancelled_session().localize());
    closeThroughWorkspace();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiImageDesignerRecipient::updateTimeLeft(int const timeLeft)
{
    if (timeLeft <= 0)
    {
        m_timeLeft->SetText(CuiStringIdsImageDesigner::ready().localize());
    }
    else
    {
        Unicode::String str;
        CuiUtils::FormatTimeDuration(str, static_cast<time_t>(timeLeft), false, false, true, true, true);
        m_timeLeft->SetText(str);
    }

    m_acceptButton->SetEnabled(timeLeft <= 0 && isEnoughMoneyOffered() && m_acceptedByDesignerBool);
}

// the change message goes to the server from the player; when accepted, a second copy goes to the designer's controller so the designer's session is forwarded
void SwgCuiImageDesignerRecipient::buildAndSendUpdateToServer(bool const accepted) const
{
    CreatureObject *const designer = getDesignerCreature();
    if (!designer)
        return;

    SharedImageDesignerManager::Session session;
    bool const result = SharedImageDesignerManager::getSession(designer->getNetworkId(), session);
    if (!result)
        return;

    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();

    ImageDesignChangeFields message;
    SharedImageDesignerManager::populateChangeMessage(session, message);
    message.origin = 1;                                                                   // O_RECIPIENT
    message.accepted = accepted;
    if (Object *const player = host.getPlayer())
        host.sendImageDesignMessage(*player, 0x238, message);                             // appendMessage(CM_imageDesignerChange, 0, msg, 0x23)

    //if accepted, also send message to designer, so they forward on the designer's session to the recipient
    if (accepted)
    {
        // the original sets origin / accepted again on the FIRST message (already queued) and sends the second one as populateChangeMessage built it
        ImageDesignChangeFields message2;
        SharedImageDesignerManager::populateChangeMessage(session, message2);
        host.sendImageDesignMessage(*designer, 0x238, message2);
    }
}

bool SwgCuiImageDesignerRecipient::isEnoughMoneyOffered() const
{
    int const offered = m_offeredMoneyTextBox->GetNumericIntegerValue();
    std::string const requiredStr = Unicode::wideToNarrow(m_cost->GetLocalText());
    int const required = std::atoi(requiredStr.c_str());
    return required <= offered;
}

void SwgCuiImageDesignerRecipient::setAccepted(bool const accepted)
{
    m_committed = accepted;
}

int SwgCuiImageDesignerRecipient::checkMoney() const
{
    int val = m_offeredMoneyTextBox->GetNumericIntegerValue();
    if (val < 0)
        val = 0;

    int cash = 0;
    int bank = 0;
    SwgCuiImageDesignerHost &host = SwgCuiImageDesignerHost::get();
    host.getPlayerMoney(cash, bank);

    if (bank + cash < val)
    {
        host.sendSystemMessage(CuiStringIdsImageDesigner::err_not_enough_money().localize());
        m_offeredMoneyTextBox->Ding();
        return cash + bank;
    }

    return val;
}
