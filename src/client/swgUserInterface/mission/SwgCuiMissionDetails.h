// SwgCuiMissionDetails.h -- the mission details window: title, description, a 3d view of the target and one of eight type specific pages (destroy, deliver, bounty,
// survey, entertainer, crafting, hunting, assassin) with creator, target, reward, locations and difficulty, plus the accept / abort / waypoint buttons.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONDETAILS_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_SWGCUIMISSIONDETAILS_H

#include "ClientWaypointObject.h"
#include "CuiMediator.h"
#include "Receiver.h"
#include "UIEventCallback.h"
#include "Watcher.h"

#include <string>

class ClientMissionObject;
class MessageQueueMissionGenericResponse;
class MessageQueueDataId;
class Object;
class UIButton;
class UIPage;
class UIText;
class UIWidget;
namespace MessageDispatch { class Callback; }

class SwgCuiMissionDetails : public CuiMediator, public UIEventCallback, public MessageDispatch::Receiver
{
public:
    static const char *const MediatorName;       // "MissionDetails"  (CuiMediatorTypes)
    static const char *const PagePath;           // "/Mission.Details"
    static const char *const CreateIntoPath;     // "/Mission.details" (used by createInto)

    // a duplicate of the "/Mission.details" page below `parent` and the window on it; nullptr when the page cannot be duplicated
    static SwgCuiMissionDetails *createInto(UIPage &parent);

    explicit SwgCuiMissionDetails(UIPage &page);

    virtual void OnButtonPressed(UIWidget *context);
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);

    void updateDetails();
    void setDetails(const ClientMissionObject &mission);

    // unreferenced in the image: the id (1 .. 8) of the mission type name (case blind: Destroy, Deliver, Bounty, Entertainer, Survey, Crafting, Hunting, Assassin), 0 for any other
    static int findMissionTypeId(const std::string &name);

    // MessageDispatch::Transceiver targets: public so the tests can drive them without the transceivers
    void onMissionAccept(const MessageQueueMissionGenericResponse &);
    void onMissionRemove(const MessageQueueMissionGenericResponse &);
    void onMissionAbort(const MessageQueueDataId &);

    // read-only views for the tests
    UIPage *getPageDestroy() const { return m_pageDestroy; }
    UIPage *getPageDeliver() const { return m_pageDeliver; }
    UIPage *getPageBounty() const { return m_pageBounty; }
    UIPage *getPageSurvey() const { return m_pageSurvey; }
    UIPage *getPageEntertainer() const { return m_pageEntertainer; }
    UIPage *getPageCrafting() const { return m_pageCrafting; }
    UIPage *getPageHunting() const { return m_pageHunting; }
    UIPage *getPageAssassin() const { return m_pageAssassin; }
    UIText *getTextDescription() const { return m_textDescription; }
    UIText *getTextTitle() const { return m_textTitle; }
    UIButton *getButtonExit() const { return m_buttonExit; }
    UIButton *getButtonAccept() const { return m_buttonAccept; }
    UIButton *getButtonAbort() const { return m_buttonAbort; }
    UIButton *getButtonWaypoint() const { return m_buttonWaypoint; }
    const ClientMissionObject *getMissionObject() const { return m_missionObjectDetails; }
    ClientWaypointObject *getWaypoint() const { return m_waypoint.getPointer(); }
    Object *getTarget() const { return m_target; }
    float getDefaultViewerPitch() const { return m_defaultViewerPitch; }
    static int getDetailsType();                                                   // 0 mission object, 1 none

protected:
    virtual ~SwgCuiMissionDetails();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiMissionDetails();
    SwgCuiMissionDetails(const SwgCuiMissionDetails &);
    SwgCuiMissionDetails &operator=(const SwgCuiMissionDetails &);

    void clearDetails();
    void showDetailsPage(UIPage *page);
    void setSharedDetails(UIPage *page, const ClientMissionObject &details);
    void addCreatorToDetails(UIPage *page, const ClientMissionObject &details) const;
    void addRewardToDetails(UIPage *page, const ClientMissionObject &details) const;
    void addTargetToDetails(UIPage *page, const ClientMissionObject &details, bool pitch);
    void addStartLocationToDetails(UIPage *page) const;
    void addDestLocationToDetails(UIPage *page) const;
    void addDifficultyToDetails(UIPage *page, const ClientMissionObject &details) const;
    void setDestroyDetails(const ClientMissionObject &details);
    void setDeliverDetails(const ClientMissionObject &details);
    void setBountyDetails(const ClientMissionObject &details);
    void setSurveyDetails(const ClientMissionObject &details);
    void setEntertainerDetails(const ClientMissionObject &details);
    void setCraftingDetails(const ClientMissionObject &details);
    void setHuntingDetails(const ClientMissionObject &details);
    void setAssassinDetails(const ClientMissionObject &details);

    UIPage *m_pageDestroy;                                                         // +0x94  "compDestroy"
    UIPage *m_pageDeliver;                                                         // +0x98  "compDeliver"
    UIPage *m_pageBounty;                                                          // +0x9c  "compBounty"
    UIPage *m_pageSurvey;                                                          // +0xa0  "compSurvey"
    UIPage *m_pageEntertainer;                                                     // +0xa4  "compEntertainer"
    UIPage *m_pageCrafting;                                                        // +0xa8  "compCrafting"
    UIPage *m_pageHunting;                                                         // +0xac  "compHunting"
    UIPage *m_pageAssassin;                                                        // +0xb0  "compAssassin"
    UIText *m_textDescription;                                                     // +0xb4  "textDescription"
    UIText *m_textTitle;                                                           // +0xb8  "labelTitle"
    UIButton *m_buttonExit;                                                        // +0xbc  "buttonExit"
    UIButton *m_buttonAccept;                                                      // +0xc0  "buttonAccept"
    UIButton *m_buttonAbort;                                                       // +0xc4  "buttonDelete"
    UIButton *m_buttonWaypoint;                                                    // +0xc8  "buttonWaypoint"
    void *m_messageBox;                                                            // +0xcc
    MessageDispatch::Callback *m_callback;                                         // +0xd0
    const ClientMissionObject *m_missionObjectDetails;                             // +0xd4
    UIWidget *m_viewer;                                                            // +0xd8  "viewer"
    Object *m_target;                                                              // +0xdc
    Watcher<ClientWaypointObject> m_waypoint;                                      // +0xe0
    float m_defaultViewerPitch;                                                    // +0xe8
};

#endif
