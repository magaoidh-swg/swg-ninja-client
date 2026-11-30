// SwgCuiStatusSpace.h -- the space "status" MFD of one target (the target window of the space HUD, a group member's panel in space): the target's name (with the distance
// prefixed when the panel shows distances), its type and difficulty, the faction image, the shield / armour / system / chassis percentages, the targeted component, the
// "can follow / can match speed / can comm / can dock / can inspect" widgets and the 3D view of the target ship.
//
// Original layout (0x108 bytes): SwgCuiMfdStatus 0xa0 | +a0 bool (0) | +a4 Unicode::String name prefix | +b0 float last name update | +b4 bool show distance | +b8 UIImage
//   *"iconDifficulty" | +bc UIText *"targetName" | +c0 "targetType" | +c4 "targetDifficulty" | +c8 "shieldPercent" | +cc "armorPercent" | +d0 "systemPercent" |
//   +d4 "chassisPercent" | +d8 "targetComponent" | +dc UIPage *"imperialfactionimage" | +e0 "rebelfactionimage" | +e4 CuiWidget3dObjectListViewer *"ObjectViewer" |
//   +e8 CachedNetworkId the viewer's object | +f8 UIWidget *"canFollow" | +fc "canMatch" | +100 UIComposite *"buttonBar" | +104 map<int condition bit, UIWidget *>
//   ("canCom" 0x40000, "canDock" 0x80000, "canInspect" 0x200000).  All the CodeData objects are optional.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISTATUSSPACE_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISTATUSSPACE_H

#include "SpaceHudHost.h"
#include "SwgCuiMfdStatus.h"

#include <map>
#include <string>

class UIComposite;
class UIImage;
class UIPage;
class UIText;
class UIWidget;

class SwgCuiStatusSpace : public SwgCuiMfdStatus
{
public:
    // the percentages of updateShipValues (each __ftol of value * 100)
    struct ShipValues
    {
        ShipValues() : shield(0), armor(0), system(0), chassis(0), component(0), hasShield(false), hasArmor(false), hasChassis(false) {}
        int shield;            // the average of the clamped front / back shield ratios
        int armor;             // the average of the clamped front / back armour ratios (slots 4 / 5)
        int system;            // the hit points of every installed component but the armour, against their maximum
        int chassis;           // the chassis hit points
        int component;         // the targeted component: its hit points and armour weighted by their maxima
        bool hasShield;        // a shield maximum above zero (else the "na" text)
        bool hasArmor;
        bool hasChassis;
    };

    explicit SwgCuiStatusSpace(UIPage &page);

    virtual void update(float deltaTimeSecs);
    virtual void setTargetId(const NetworkId &id);
    void setTarget(SpaceHud::ObjectHandle tangible);                             // slot 13 (null: no target)
    virtual void setNamePrefix(const UIString &prefix);
    virtual void setNameText(const UIString &name);
    void updateName(SpaceHud::ObjectHandle object);
    virtual void setShowDistance(bool b);
    virtual void setShow(bool bars, bool states, bool posture);                  // slot 21 (only shows the page)

    // the arithmetic on the ship values (x87 order, bit exact at the precision control in effect)
    static void computeShipValues(SpaceHud::ObjectHandle ship, int targetSlot, ShipValues &out);
    // the distance prefix of updateName: "\#ffffff(%.0fm)\#. " of the distance between the player and the target (in the x87 order of updateName)
    static double computeDistance(const float player[3], const float target[3]);

    const UIString &getNamePrefix() const { return m_namePrefix; }
    bool getShowDistance() const { return m_showDistance; }
    float getLastNameUpdate() const { return m_lastNameUpdate; }
    UIImage *getDifficultyIcon() const { return m_iconDifficulty; }
    UIText *getText(int index) const { return m_texts[index]; }                  // 0 name, 1 type, 2 difficulty, 3 shield, 4 armour, 5 system, 6 chassis, 7 component
    UIPage *getImperialImage() const { return m_imperialImage; }
    UIPage *getRebelImage() const { return m_rebelImage; }
    UIWidget *getObjectViewer() const { return m_objectViewer; }
    const NetworkId &getViewerObjectId() const { return m_viewerObject; }
    UIWidget *getCanFollow() const { return m_canFollow; }
    UIWidget *getCanMatch() const { return m_canMatch; }
    UIComposite *getButtonBar() const { return m_buttonBar; }
    const std::map<int, UIWidget *> &getConditionWidgets() const { return m_conditionWidgets; }

protected:
    virtual ~SwgCuiStatusSpace();
    virtual void performActivate();
    virtual void performDeactivate();

private:
    SwgCuiStatusSpace(const SwgCuiStatusSpace &);
    SwgCuiStatusSpace &operator=(const SwgCuiStatusSpace &);

    enum { T_name, T_type, T_difficulty, T_shield, T_armor, T_system, T_chassis, T_component, T_count };

    void updateHitPoints(SpaceHud::ObjectHandle tangible, float deltaTime);
    void updateTarget(SpaceHud::ObjectHandle tangible, int current, int maximum, float deltaTime);
    void updateShipValues(SpaceHud::ObjectHandle ship);
    void setShipType(SpaceHud::ObjectHandle ship);
    void setViewerObject(SpaceHud::ObjectHandle object);
    void updateConditionWidgets(SpaceHud::ObjectHandle object);

    UIString m_namePrefix;                                                       // +a4
    float m_lastNameUpdate;                                                      // +b0
    bool m_showDistance;                                                         // +b4
    UIImage *m_iconDifficulty;                                                   // +b8
    UIText *m_texts[T_count];                                                    // +bc .. +d8
    UIPage *m_imperialImage;                                                     // +dc
    UIPage *m_rebelImage;                                                        // +e0
    UIWidget *m_objectViewer;                                                    // +e4
    NetworkId m_viewerObject;                                                    // +e8
    UIWidget *m_canFollow;                                                       // +f8
    UIWidget *m_canMatch;                                                        // +fc
    UIComposite *m_buttonBar;                                                    // +100
    std::map<int, UIWidget *> m_conditionWidgets;                                // +104
};

#endif
