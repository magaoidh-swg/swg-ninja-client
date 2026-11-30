// SwgCuiInventoryInfo.h -- the item information pane: a 3D view of the object (the "viewer" widget), its name ("label"), the formatted attribute list ("textAttribs") and
// its description ("textDesc"); for a player character the pane shows the title, guild and badges the server answers (GuildResponseMessage / BadgesResponseMessage)
// and the biography.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIINVENTORYINFO_H
#define SWG_CLIENT_SWGUSERINTERFACE_EXAMINE_SWGCUIINVENTORYINFO_H

#include "CuiContainerSelectionChanged.h"
#include "CuiMediator.h"
#include "ExamineHost.h"
#include "ExamineMessages.h"
#include "ObjectAttributeManager.h"
#include "Receiver.h"
#include "Unicode.h"
#include "Watcher.h"

class ClientObject;
class CuiIconManagerObjectProperties;
class DraftSchematicInfo;
class Object;
class UIComposite;
class UIPage;
class UIText;

namespace MessageDispatch
{
    class Callback;
}

class SwgCuiInventoryInfo : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    // `alterObjects` is handed to the viewer (CuiWidget3dObjectListViewer::setAlterObjects): SwgCuiExamine passes false.
    SwgCuiInventoryInfo(UIPage &page, bool alterObjects);

    // the object the pane shows (null when none / gone)
    Object *getObject() const;

    // `requestUpdate`: ask the ObjectAttributeManager for the attribute list of the object.  A character with a PlayerObject takes the player route.
    void setObject(Object *object, bool requestUpdate);

    // follow / stop following the selection of a container widget
    void connectToSelection(CuiContainerSelectionChanged::TransceiverType &emitter);
    void disconnectFromSelection(CuiContainerSelectionChanged::TransceiverType &emitter);

    // MessageDispatch::Receiver: GuildResponseMessage / BadgesResponseMessage
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    // ---- views for the tests ------------------------------------------------------------------------------------------------------------------
    ExamineHost::ObjectViewer *getViewer() const { return m_viewer; }
    UIText *getLabel() const { return m_label; }
    UIComposite *getContent() const { return m_content; }
    UIText *getTextAttribs() const { return m_textAttribs; }
    UIText *getTextDesc() const { return m_textDesc; }
    bool getAutoEnableContent() const { return m_autoEnableContent; }
    const Unicode::String &getGuildName() const { return m_guildName; }
    const Unicode::String &getTitle() const { return m_title; }
    const Unicode::String &getGuildAbbreviation() const { return m_guildAbbreviation; }
    const Unicode::String &getBiography() const { return m_biography; }
    const Unicode::String &getBadges() const { return m_badges; }
    float getDefaultCameraPitch() const { return m_defaultCameraPitch; }
    // "AutoEnableContent" (the UILowerString, string)
    static const char *const AutoEnablePropertyName;

protected:
    virtual ~SwgCuiInventoryInfo();

public:
    virtual void update(float deltaTimeSecs);
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiInventoryInfo(const SwgCuiInventoryInfo &);
    SwgCuiInventoryInfo &operator=(const SwgCuiInventoryInfo &);

    void setPlayerCreature(Object *creatureObject);
    void updateDescription();                                             // the player text
    void onBiographyRetrieved(const ExamineMessages::BiographyRetrieved::Payload &payload);
    void onSelectionChanged(const CuiContainerSelectionChanged::Payload &payload);
    void onAttributesChanged(const NetworkId &id);
    void onDraftSchematicChanged(const DraftSchematicInfo &info);
    void onGuildResponse(const MessageDispatch::MessageBase &message);
    void onBadgesResponse(const MessageDispatch::MessageBase &message);

    ExamineHost::ObjectViewer *m_viewer;                                  // +94 ("viewer", optional)
    UIText *m_label;                                                      // +98
    UIComposite *m_content;                                               // +9c
    UIText *m_textAttribs;                                                // +a0
    UIText *m_textDesc;                                                   // +a4
    MessageDispatch::Callback *m_callback;                                // +a8
    bool m_autoEnableContent;                                             // +ac
    float m_defaultCameraPitch;                                           // +b0
    Watcher<Object> *m_object;                                            // +b4
    Unicode::String m_guildName;                                          // +b8
    Unicode::String m_title;                                              // +c4
    Unicode::String m_guildAbbreviation;                                  // +d0
    Unicode::String m_biography;                                          // +dc
    Unicode::String m_badges;                                             // +e8
    CuiIconManagerObjectProperties *m_properties;                         // +f4
};

#endif
