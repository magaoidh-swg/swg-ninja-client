// SwgCuiStatusGround.h -- the ground "status" MFD: the name, distance, difficulty / posture / state icons and the health, action and mind bars (plus the Force bar) of
// one target object (the player's own status window, the target window).
//
// Virtual slots: 4 update, 8 destructor, 9 performActivate, 10 performDeactivate, 12 setTargetId, 13 setTarget,
//   14 getTargetIdAddress, 15 setNamePrefix, 16 setNameText, 17 setLastName, 18 updateName, 19 setShowDistance,
//   20 handleMfdStatusUpdate (its argument is the ClientMfdStatusUpdateMessage, see below), 21 setShow,
//   22 updateDirectionArrow, 23 updateDirection.
//
// Layout (0xf8 bytes): SwgCuiMfdStatus 0xa0 | +a0/+a4/+a8 SwgCuiMfdStatusBar * (pageH / pageM / pageA) | +ac "pageF" force bar | +b0/+b4/+b8 int attribute index per bar
//   (0, 3, 6) | +bc "volumeStates" | +c0 "sampleStateIcon" | +c4 "textName" UIText | +c8 "iconPosture" | +cc/+cd/+ce bool show bars / states / posture (1,1,1) |
//   d0 UIString name prefix | +dc float last name update | +e0 bool show distance | +e4 "iconDifficulty" | +e8 UIString last name | +f4 ClientMfdStatusUpdateMessage *
//   the last status update the server sent for a target that is out of sight; the constructor clears it, replays it every frame while the object does not resolve, the
//   first frame the object resolves deletes it, the destructor deletes it).
//
// The server sends a ClientMfdStatusUpdateMessage (scene name, source id, world coordinates) for a group member / target whose object the client does not have.  SwgCuiManager hands
// it to (onMfdStatusUpdate), which gives it to every status panel whose target is the message's source (slot 20): same scene -> the direction arrow points at the
// coordinates, with the distance shown after the name when the panel shows distances; another scene -> "<name> (<planet>)" and no arrow.  The arrow is grey (96, 96, 96).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUISTATUSGROUND_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUISTATUSGROUND_H

#include "SwgCuiHudServices.h"
#include "SwgCuiMfdStatus.h"

#include <map>
#include <set>
#include <string>

class ClientMfdStatusUpdateMessage;
class UIImage;
class UIText;
class UIWidget;

class SwgCuiStatusGround : public SwgCuiMfdStatus
{
public:
    explicit SwgCuiStatusGround(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual void setTargetId(const NetworkId &id);
    void setTarget(const NetworkId &id);                                         // slot 13 (the original takes the Object *, null = invalid id)
    virtual void setNamePrefix(const UIString &prefix);
    virtual void setNameText(const UIString &name);
    virtual void setLastName(const UIString &name);
    virtual void updateName(const SwgCuiHudServices::TargetInfo &target);
    virtual void setShowDistance(bool b);
    virtual void handleMfdStatusUpdate(const ClientMfdStatusUpdateMessage &message);
    virtual void setShow(bool bars, bool states, bool posture);
    virtual void updateDirectionArrow(const SwgCuiHudServices::TargetInfo &target);
    virtual void updateDirection(const SwgCuiHudServices::TargetInfo &target);

    void setAttributes(int first, int second, int third);
    void updateBarColors();
    void updatePostureIcon();
    void onVisualPostureChanged(const NetworkId &id);
    // calls slot 20 (handleMfdStatusUpdate) of every status panel whose target is the
    // message's source id
    static void onMfdStatusUpdate(const ClientMfdStatusUpdateMessage &message);
    const ClientMfdStatusUpdateMessage *getLastMfdStatus() const { return m_lastMfdStatus; }   // +0xf4

    SwgCuiMfdStatusBar *getBar(int index) const { return m_bars[index]; }
    SwgCuiMfdStatusBar *getForceBar() const { return m_forceBar; }
    UIWidget *getVolumeStates() const { return m_volumeStates; }
    UIText *getNameText() const { return m_nameText; }
    UIImage *getPostureIcon() const { return m_postureIcon; }
    UIImage *getDifficultyIcon() const { return m_difficultyIcon; }
    int getAttributeIndex(int bar) const { return m_attributes[bar]; }
    const UIString &getNamePrefix() const { return m_namePrefix; }
    const UIString &getLastName() const { return m_lastName; }
    bool getShowDistance() const { return m_showDistance; }
    float getLastNameUpdate() const { return m_lastNameUpdate; }
    UIWidget *findStateIcon(const std::string &stateKey) const;                  // the icon created under volumeStates for the state (null: none yet)

    static const UIColor &getAttributeColor(int attribute);                      // 0x20 (red health, green action, blue mind, white others)
    static const UIColor &getDefaultBarColor();
    static size_t getInstanceCount();                                            // the static registry

protected:
    virtual ~SwgCuiStatusGround();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    void updateCreature(const SwgCuiHudServices::TargetInfo &creature, float deltaTime);
    void updateNonCreature(const SwgCuiHudServices::TargetInfo &target, float deltaTime);
    void updateSingleBar(int current, int max, float deltaTime);
    bool updateStateIcon(const std::string &key, bool active, UIWidget *&iconCache);       // true: the layout changed
    void packContainer();                                                        // tail: UIPage::SetPackDirty on the bars' container
    // the arithmetic: the arrow turns by the angle from the viewer to the target minus the viewer's heading, in turns, minus a quarter
    void rotateDirectionArrow(float targetX, float targetZ, float viewerX, float viewerZ, float forwardX, float forwardZ);

    SwgCuiMfdStatusBar *m_bars[3];                                               // +a0
    SwgCuiMfdStatusBar *m_forceBar;                                              // +ac
    int m_attributes[3];                                                         // +b0
    UIWidget *m_volumeStates;                                                    // +bc
    UIImage *m_sampleStateIcon;                                                  // +c0
    UIText *m_nameText;                                                          // +c4
    UIImage *m_postureIcon;                                                      // +c8
    bool m_showBars;                                                             // +cc
    bool m_showStates;                                                           // +cd
    bool m_showPosture;                                                          // +ce
    UIString m_namePrefix;                                                       // +d0
    float m_lastNameUpdate;                                                      // +dc
    bool m_showDistance;                                                         // +e0
    UIImage *m_difficultyIcon;                                                   // +e4
    UIString m_lastName;                                                         // +e8
    ClientMfdStatusUpdateMessage *m_lastMfdStatus;                               // +f4
    std::map<std::string, UIWidget *> m_stateIcons;                              // the icons created under volumeStates (the original keeps them as children)
    UIWidget *m_tefIcon;
    UIWidget *m_drivingIcon;
};

#endif
