// SwgCuiSpaceConversation.h -- the "comm" window of the space HUD: the 3D face of the NPC (or ship pilot) that talks to the player, the text it says and the answers the player can
// choose from.  It mirrors the CuiConversationManager state (target, last message, responses) and also shows the taunts of enemy pilots (setTauntInfo): such a text stays for at
// least three seconds (longer for long texts) and then fades out.
//
//
// Original layout (sizeof 0xa8): CuiMediator (0x84) | +0x84 UIEventCallback | +0x88 MessageDispatch::Callback * | +0x8c CuiWidget3dObjectListViewer *viewer | +0x90 UIText *text |
// +0x94 UIPopupMenu *buttons | +0x98 UIPage *viewerpage | +0x9c UIPage *textpage | +0xa0 vector<Unicode::String> *currentResponses | +0xa4 Object *createdViewerObject.
// Statics: float taunt timer, bool fading, bool closing (a taunt is showing).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACECONVERSATION_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_RADARGROUP_SWGCUISPACECONVERSATION_H

#include "CuiMediator.h"
#include "NetworkId.h"
#include "UIEventCallback.h"
#include "Unicode.h"

#include <cstdint>
#include <vector>

class CuiWidget3dObjectListViewer;
class Object;
class UIPage;
class UIPopupMenu;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiSpaceConversation : public CuiMediator, public UIEventCallback
{
public:
    typedef std::vector<Unicode::String> StringVector;

    static const char *const MediatorName;                  // "SwgCuiSpaceConversation"
    static const char *const PagePath;                      // "/space.convo"
    static const float MinimumTauntSeconds;                 // 3.0f: a taunt stays this long
    static const float TauntSecondsPerCharacter;            // 1 / 33 (0x3cf83e10): reading time of one character

    explicit SwgCuiSpaceConversation(UIPage &page);

    // the text of an enemy pilot over its face (the template crc names the pilot's model, 0 uses the object of `taunter`).  True when the viewer shows the target.
    bool setTauntInfo(const NetworkId &taunter, const Unicode::String &text, uint32_t appearanceOverrideTemplateCrc);

    virtual void update(float deltaTimeSecs);

    // ---- UIEventCallback (the sub-object at +0x84) ----------------------------------------------------------------------------------------------------------
    virtual void OnPopupMenuSelection(UIWidget *context);

    // CuiConversationManager messages (receivers) -
    void onTargetChanged(const bool &);
    void onResponsesChanged(const bool &);                  // updateResponses
    void onConversationEnded(const bool &);                 // closeNextFrame

    bool setViewerTarget(const NetworkId &target, uint32_t appearanceOverrideTemplateCrc);
    void setText(const Unicode::String &text);
    const Unicode::String &getText() const;
    void updateResponses();
    void clearResponses();

    // SpaceTargetBracketOverlay::setCommTarget: a two word store of the overlay's statics.
    // The overlay class lives in game/spaceVisuals, which this library does not call directly: the target is kept here and handed to the hook when one is
    // installed (SpaceRadarGroupSetup::installHudBindings installs SpaceTargetBracketOverlay::setTargetId).
    typedef void (*CommTargetHook)(const NetworkId &target);
    static void setCommTarget(const NetworkId &target);
    static const NetworkId &getCommTarget();
    static void setCommTargetHook(CommTargetHook hook);

    // the statics of the translation unit (test access)
    static bool isTauntShowing();
    static bool isFading();
    static float getTauntTimer();
    static void clearStaticStateForTest();

    // test access
    CuiWidget3dObjectListViewer *getTargetViewer() const { return m_targetViewer; }
    UIText *getTextWidget() const { return m_text; }
    UIPopupMenu *getPopup() const { return m_popup; }
    UIPage *getViewerPage() const { return m_viewerPage; }
    UIPage *getTextPage() const { return m_textPage; }
    const StringVector &getCurrentResponses() const { return *m_currentResponses; }
    Object *getCreatedViewerObject() const { return m_createdViewerObject; }

protected:
    virtual ~SwgCuiSpaceConversation();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiSpaceConversation();
    SwgCuiSpaceConversation(const SwgCuiSpaceConversation &);
    SwgCuiSpaceConversation &operator=(const SwgCuiSpaceConversation &);

    MessageDispatch::Callback *m_callback;                  // +0x88
    CuiWidget3dObjectListViewer *m_targetViewer;            // +0x8c
    UIText *m_text;                                         // +0x90
    UIPopupMenu *m_popup;                                   // +0x94
    UIPage *m_viewerPage;                                   // +0x98
    UIPage *m_textPage;                                     // +0x9c
    StringVector *m_currentResponses;                       // +0xa0
    Object *m_createdViewerObject;                          // +0xa4
};

#endif
