// SwgCuiSpaceMissileCount.h -- the missile and countermeasure ammunition of the player's ship in the space HUD: the first two installed missile launchers and the first
// countermeasure launcher, each a name label and its current ammunition; the window is active only while the ship has one of them.
//
// Original layout (0x9c bytes): CuiMediator 0x84 | +84 UIText *"namemissilelaunch1" | +88 "valuem1" | +8c "namemissilelaunch2" | +90 "valuem2" | +94 "namecountermeasures" |
//   98 "valuecountermeasures".  The ammunition text goes through the static buffer (_itoa radix 10) and the last value is kept.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISPACEMISSILECOUNT_H
#define SWG_CLIENT_SWGUSERINTERFACE_SPACE_HUD_SWGCUISPACEMISSILECOUNT_H

#include "CuiMediator.h"
#include "SpaceHudHost.h"

class UIPage;
class UIText;

class SwgCuiSpaceMissileCount : public CuiMediator
{
public:
    explicit SwgCuiSpaceMissileCount(UIPage &page);

    virtual void update(float deltaTimeSecs);

    // the launcher slots picks: the first and second installed missile launchers and the first countermeasure launcher (0x70 = none), in slot order
    static void findLaunchers(SpaceHud::ObjectHandle ship, int &missile1, int &missile2, int &countermeasure);
    // hides the two texts for slot 0x70 (false), else shows them with the slot's current ammunition (true)
    static bool showLauncher(SpaceHud::ObjectHandle ship, UIText &name, UIText &value, int slot);

    UIText *getName(int i) const { return m_names[i]; }
    UIText *getValue(int i) const { return m_values[i]; }

protected:
    virtual ~SwgCuiSpaceMissileCount();

private:
    SwgCuiSpaceMissileCount(const SwgCuiSpaceMissileCount &);
    SwgCuiSpaceMissileCount &operator=(const SwgCuiSpaceMissileCount &);

    UIText *m_names[3];                                                          // +84 / +8c / +94
    UIText *m_values[3];                                                         // +88 / +90 / +98
};

#endif
