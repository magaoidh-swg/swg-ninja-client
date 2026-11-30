// SwgCuiSpaceConversation.cpp -- see SwgCuiSpaceConversation.h.
#include "SwgCuiSpaceConversation.h"

#include "Appearance.h"
#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "CrcStrings.h"
#include "CreatureObject.h"
#include "CuiConversationManager.h"
#include "CuiMediatorHost.h"
#include "CuiStringIdsUi.h"
#include "CuiWidget3dObjectListViewer.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectTemplate.h"
#include "ObjectTemplateList.h"
#include "Skeleton.h"
#include "SkeletalAppearance2.h"
#include "Transceiver.h"
#include "UIPage.h"
#include "UIPopupMenu.h"
#include "UIText.h"
#include "UIWidget.h"
#include "X87Precision.h"

#include <cstdio>
#include <string>

const char *const SwgCuiSpaceConversation::MediatorName = "SwgCuiSpaceConversation";
const char *const SwgCuiSpaceConversation::PagePath = "/space.convo";
const float SwgCuiSpaceConversation::MinimumTauntSeconds = 3.0f;                              // 0x40400000
const float SwgCuiSpaceConversation::TauntSecondsPerCharacter = 1.0f / 33.0f;                    // 0x3cf83e10 (0.030303031: the literal 0.030303f is 0x3cf83dff)

namespace
{
    float s_tauntTimer = 0.0f;
    bool s_fading = false;
    bool s_taunting = false;
    NetworkId s_commTarget;
    SwgCuiSpaceConversation::CommTargetHook s_commTargetHook = nullptr;

    const float kFitDistanceFactor = 1.5f;              // 0x3fc00000
    const float kFacePitch = 0.3f;                      // the pitch of a face close up
    const float kObjectRotateSpeed = 0.2f;              // 0x3e4ccccd
    const float kPi = 3.1415927f;
    const char *const kFaceFocusBone = "face_focus";
    const char *const kHeadBone = "head";

    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    void clearText(UIText &text)
    {
        if ((text.GetFlags() & UIText::F_PreLocalized) != 0)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }
}

// the comm target of the space HUD and, while the player has no target, the speaker as the player's target
static void commTargetAndAutoTarget(const NetworkId &target)
{
    SwgCuiSpaceConversation::setCommTarget(target);
    if (CreatureObject *const player = Game::getPlayerCreature())
        if (player->getLookAtTarget() == NetworkId::cms_invalid)
            player->setLookAtTarget(CachedNetworkId(target));
}

void SwgCuiSpaceConversation::setCommTarget(const NetworkId &target)
{
    s_commTarget = target;
    if (s_commTargetHook)
        s_commTargetHook(target);
}

const NetworkId &SwgCuiSpaceConversation::getCommTarget() { return s_commTarget; }
void SwgCuiSpaceConversation::setCommTargetHook(CommTargetHook hook) { s_commTargetHook = hook; }
bool SwgCuiSpaceConversation::isTauntShowing() { return s_taunting; }
bool SwgCuiSpaceConversation::isFading() { return s_fading; }
float SwgCuiSpaceConversation::getTauntTimer() { return s_tauntTimer; }
void SwgCuiSpaceConversation::clearStaticStateForTest()
{
    s_tauntTimer = 0.0f;
    s_fading = false;
    s_taunting = false;
    s_commTarget = NetworkId::cms_invalid;
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------------------
SwgCuiSpaceConversation::SwgCuiSpaceConversation(UIPage &page)
: CuiMediator(MediatorName, page),
  UIEventCallback(),
  m_callback(new MessageDispatch::Callback),                              // 0x10 bytes
  m_targetViewer(nullptr),
  m_text(nullptr),
  m_popup(nullptr),
  m_viewerPage(nullptr),
  m_textPage(nullptr),
  m_currentResponses(new StringVector),
  m_createdViewerObject(nullptr)
{
    UIWidget *viewer = nullptr;
    getCodeDataObject(TUIWidget, viewer, "viewer", false);
    m_targetViewer = dynamic_cast<CuiWidget3dObjectListViewer *>(viewer);
    registerMediatorObject(*viewer, true);

    getCodeDataObject(TUIText, m_text, "text", false);
    clearText(*m_text);
    getCodeDataObject(TUIPopupMenu, m_popup, "buttons", false);
    m_popup->ClearItems();
    m_popup->SetPopupButtonBehavior(false);

    getCodeDataObject(TUIPage, m_viewerPage, "viewerpage", false);
    getCodeDataObject(TUIPage, m_textPage, "textpage", false);

    m_callback->connect(*this, &SwgCuiSpaceConversation::onTargetChanged, static_cast<CuiConversationManager::Messages::TargetChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceConversation::onResponsesChanged, static_cast<CuiConversationManager::Messages::ResponsesChanged *>(nullptr));
    m_callback->connect(*this, &SwgCuiSpaceConversation::onConversationEnded, static_cast<CuiConversationManager::Messages::ConversationEnded *>(nullptr));

    onTargetChanged(false);

    setStickyVisible(true);
    setShowFocusedGlowRect(false);                                          // +0x80 = 0
    setState(MS_closeable);                                                 // |= 4
    setState(MS_closeDeactivates);                                          // |= 0x4000
}

SwgCuiSpaceConversation::~SwgCuiSpaceConversation()
{
    m_callback->disconnect(*this, &SwgCuiSpaceConversation::onTargetChanged, static_cast<CuiConversationManager::Messages::TargetChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceConversation::onResponsesChanged, static_cast<CuiConversationManager::Messages::ResponsesChanged *>(nullptr));
    m_callback->disconnect(*this, &SwgCuiSpaceConversation::onConversationEnded, static_cast<CuiConversationManager::Messages::ConversationEnded *>(nullptr));

    delete m_callback;                                                      // vtable +0 (deleting)
    m_callback = nullptr;
    m_targetViewer = nullptr;
    m_text = nullptr;
    m_popup = nullptr;
    m_viewerPage = nullptr;
    delete m_currentResponses;
    m_currentResponses = nullptr;

    delete m_createdViewerObject;                                           // vtable +0
    m_createdViewerObject = nullptr;
}

void SwgCuiSpaceConversation::performActivate()
{
    setIsUpdating(true);
    m_popup->AddCallback(static_cast<UIEventCallback *>(this));
}

void SwgCuiSpaceConversation::performDeactivate()
{
    setIsUpdating(false);
    m_popup->RemoveCallback(static_cast<UIEventCallback *>(this));
    setCommTarget(NetworkId::cms_invalid);
}

void SwgCuiSpaceConversation::onTargetChanged(const bool &)
{
    const NetworkId target(CuiConversationManager::getTarget().getValue());
    const uint32_t appearanceCrc = CuiConversationManager::getAppearanceOverrideTemplateCrc();
    if (target != NetworkId::cms_invalid)
    {
        setViewerTarget(target, appearanceCrc);
        m_popup->ClearItems();
        setText(CuiConversationManager::getLastMessage());
        s_taunting = false;
    }
}

void SwgCuiSpaceConversation::onResponsesChanged(const bool &) { updateResponses(); }

void SwgCuiSpaceConversation::onConversationEnded(const bool &) { closeNextFrame(); }

bool SwgCuiSpaceConversation::setViewerTarget(const NetworkId &target, uint32_t appearanceOverrideTemplateCrc)
{
    if (!m_targetViewer)
        return false;

    m_targetViewer->clearObjects();

    Object *objectForViewer = nullptr;                                      // local_18
    bool setupViewerForCreatureObject = false;                              // local_11
    bool result = false;                                                    // local_13
    bool faceFocusFound = false;                                            // local_12

    if (appearanceOverrideTemplateCrc == 0)
    {
        Object *const object = NetworkIdManager::getObjectById(target);
        ClientObject *const clientObject = object ? object->asClientObject() : nullptr;       // vtable +0x44
        if (clientObject)
        {
            if (CreatureObject *const creature = clientObject->asCreatureObject())              // vtable +0x60
            {
                setupViewerForCreatureObject = true;
                objectForViewer = creature;
            }
            else
                objectForViewer = clientObject;
        }
        m_targetViewer->setAlterObjects(false);                             // the object alters itself
    }
    else
    {
        if (const ObjectTemplate *const objectTemplate = ObjectTemplateList::fetch(appearanceOverrideTemplateCrc))
        {
            delete m_createdViewerObject;
            m_createdViewerObject = objectTemplate->createObject();         // vtable +0x18
            if (m_createdViewerObject)
            {
                if (ClientObject *const clientObject = m_createdViewerObject->asClientObject())
                    clientObject->endBaselines();                            // vtable +0x7c
                objectForViewer = m_createdViewerObject;
                setupViewerForCreatureObject = true;
            }
            objectTemplate->releaseReference();                              // vtable +8
        }
        m_targetViewer->setAlterObjects(true);                              // the viewer alters the model made for this window
    }

    if (objectForViewer)
    {
        ClientObject *const clientObject = objectForViewer->asClientObject();
        CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
        if (creature && creature->getAppearance())
        {
            if (SkeletalAppearance2 *const skeletalAppearance = static_cast<SkeletalAppearance2 *>(creature->getAppearance()->asSkeletalAppearance2()))       // vtable +0x78
            {
                skeletalAppearance->setDetailLevel(0);
                const Skeleton &skeleton = skeletalAppearance->getSkeleton(0);
                if (skeleton.findTransform(ConstCharCrcString(kFaceFocusBone)))
                    faceFocusFound = true;
            }
        }

        m_targetViewer->addObject(objectForViewer);
        if (!setupViewerForCreatureObject)
        {
            m_targetViewer->setCameraForceTarget(true);
            m_targetViewer->recomputeZoom();
            m_targetViewer->setRotateSpeed(kObjectRotateSpeed);
        }
        else
        {
            m_targetViewer->setCameraLookAtBone(faceFocusFound ? kFaceFocusBone : kHeadBone);
            m_targetViewer->setFitDistanceFactor(kFitDistanceFactor);
            m_targetViewer->setCameraFitBone(true);
            m_targetViewer->setCameraYaw(kPi, true);
            m_targetViewer->setCameraPitch(kFacePitch);
            m_targetViewer->setCameraForceTarget(true);
            m_targetViewer->recomputeZoom();
        }
        result = true;
    }

    commTargetAndAutoTarget(target);
    return result;
}

void SwgCuiSpaceConversation::setText(const Unicode::String &text)
{
    m_text->SetPreLocalized(true);
    m_text->SetLocalText(text);
    getPage().Pack();                                                       // vtable +0xec
}

const Unicode::String &SwgCuiSpaceConversation::getText() const { return m_text->GetLocalText(); }

void SwgCuiSpaceConversation::update(float deltaTimeSecs)
{
    const X87::Rounder r;
    CuiMediator::update(deltaTimeSecs);

    if (s_taunting)
    {
        // a taunt: it stays until its time is over, then the page fades out (the opacity is the fade's clock) and closes
        s_tauntTimer = static_cast<float>(r(static_cast<double>(s_tauntTimer) - deltaTimeSecs));
        if (s_tauntTimer > 0.0f || s_tauntTimer != s_tauntTimer)
        {
            if (!s_fading)
            {
                // keep the size fitted below
                UISize extent(0, 0);
                getPage().GetScrollExtent(extent);
                getPage().SetSize(extent);
                return;
            }
        }
        else
            s_fading = true;

        const float opacity = getPage().GetOpacity();
        getPage().SetOpacity(static_cast<float>(r(static_cast<double>(opacity) - deltaTimeSecs)));
        if (opacity <= 0.0f)
        {
            s_fading = false;
            s_taunting = false;
            getPage().SetOpacity(1.0f);
            closeNextFrame();
        }
    }
    else
    {
        // the window follows the conversation manager: the last message and the responses
        if (getText() != CuiConversationManager::getLastMessage())
            setText(CuiConversationManager::getLastMessage());
        if (*m_currentResponses != CuiConversationManager::getResponses())
            updateResponses();
    }

    UISize extent(0, 0);
    getPage().GetScrollExtent(extent);                                      // vtable +0x8c
    getPage().SetSize(extent);                                              // vtable +0x78
}

void SwgCuiSpaceConversation::updateResponses()
{
    clearResponses();
    m_popup->SetMinimumDesiredWidth(getPage().GetSize().x);

    *m_currentResponses = CuiConversationManager::getResponses();
    for (size_t i = 0; i < m_currentResponses->size(); ++i)
    {
        char name[64];
        std::snprintf(name, sizeof(name), "%d", static_cast<int>(i));
        m_popup->AddItem(std::string(name), (*m_currentResponses)[i]);
    }
    m_popup->AddItem(std::string("-1"), CuiStringIdsUi::convo_stop_conversing().localize());
    m_popup->Link();                                                        // vtable +0x68
    m_popup->SetFocus();

    const int height = m_textPage->GetSize().y + m_viewerPage->GetSize().y + 0x10 + m_popup->GetSize().y;
    if (height != getPage().GetSize().y)
    {
        getPage().SetHeight(height);                                        // vtable +0x80
        getPage().Pack();                                                   // vtable +0xec
    }
    if (CuiWorkspace *const workspace = dynamic_cast<CuiWorkspace *>(getContainingWorkspace()))
        workspace->updateGlowRect();
}

void SwgCuiSpaceConversation::clearResponses()
{
    m_popup->ClearItems();
    m_popup->Link();
    getPage().Pack();
    if (CuiWorkspace *const workspace = dynamic_cast<CuiWorkspace *>(getContainingWorkspace()))
        workspace->updateGlowRect();
}

void SwgCuiSpaceConversation::OnPopupMenuSelection(UIWidget *context)
{
    if (context != m_popup)
        return;
    if (!context->IsA(TUIPopupMenu))
        return;
    const long index = static_cast<UIPopupMenu *>(context)->GetSelectedIndex();       // +0x14c
    if (index < 0)
        return;
    if (index >= static_cast<long>(CuiConversationManager::getResponses().size()))
    {
        CuiConversationManager::stop();
        onConversationEnded(true);
    }
    else
        CuiConversationManager::respond(CuiConversationManager::getTarget().getNetworkId(), static_cast<int>(index));
}

bool SwgCuiSpaceConversation::setTauntInfo(const NetworkId &taunter, const Unicode::String &text, uint32_t appearanceOverrideTemplateCrc)
{
    const X87::Rounder r;
    s_taunting = true;
    // the time the text needs to be read, at least three seconds
    const float seconds = static_cast<float>(r(static_cast<double>(text.size()) * TauntSecondsPerCharacter));
    s_tauntTimer = MinimumTauntSeconds < seconds ? seconds : MinimumTauntSeconds;

    const bool result = setViewerTarget(taunter, appearanceOverrideTemplateCrc);
    if (getText() != text)
        setText(text);
    clearResponses();
    commTargetAndAutoTarget(taunter);
    return result;
}
